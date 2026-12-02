#include "BWCampusSurfaces.h"
#include "Engine/Texture2D.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Misc/Compression.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Misc/SecureHash.h"
#include "ProceduralMeshComponent.h"

namespace
{
    struct FSurface
    {
        const TCHAR* Map;
        double RepeatCm;
        float Roughness;
        float Metallic;
        float Specular;
    };
    FSurface Surface(uint32 Id)
    {
        if (Id<=4 || Id==19 || Id==27) return {TEXT("Brick"),96,1,0,.42f};
        if (Id==5 || Id==6 || Id==17) return {TEXT("Stone"),240,1,0,.43f};
        if (Id==9) return {TEXT("Slate"),160,1,0,.47f};
        if (Id==10 || Id==14 || Id==15 || Id==38) return {TEXT("Neutral"),100,.43f,.64f,.52f};
        if (Id==11 || Id==12 || (Id>=39 && Id<=41)) return {TEXT("Neutral"),100,.16f,.035f,.86f};
        if (Id==20 || Id==21 || Id==22) return {TEXT("Lawn"),210,1,0,.32f};
        if (Id==23 || Id==24) return {TEXT("Water"),520,1,0,.78f};
        if (Id==25) return {TEXT("Asphalt"),170,1,0,.31f};
        if (Id==26) return {TEXT("Paving"),245,1,0,.37f};
        if (Id==28 || Id==29 || (Id>=35 && Id<=37)) return {TEXT("Aggregate"),110,1,0,.42f};
        if (Id>=31 && Id<=34) return {TEXT("Board"),144,1,0,.42f};
        return {TEXT("Neutral"),100,Id==42?.34f:.71f,0,.41f};
    }

    template<class T> T* Asset(const FString& Directory, const FString& Name)
    {
        const FString Path=FString::Printf(TEXT("/Game/CampusMaterials/%s%s.%s"),*Directory,*Name,*Name);
        return LoadObject<T>(nullptr,*Path);
    }

    class FReader
    {
    public:
        explicit FReader(const TArray<uint8>& Source):Data(Source){}
        const uint8* Bytes(int32 N)
        {
            if (N<0 || N>Data.Num()-Offset) { Good=false; return nullptr; }
            const uint8* P=Data.GetData()+Offset; Offset+=N; return P;
        }
        template<class T> T Value()
        {
            T V{}; if (const uint8* P=Bytes(sizeof(T))) FMemory::Memcpy(&V,P,sizeof(T)); return V;
        }
        bool End() const { return Good && Offset==Data.Num(); }
        bool Good=true;
    private:
        const TArray<uint8>& Data;
        int32 Offset=0;
    };
}

bool FBWCampusSurfaces::Load(UObject* Owner, const TArray<uint8>& Survey)
{
    TArray<uint8> Packed, Raw;
    const FString Path=FPaths::ProjectContentDir()/TEXT("Campus/Surfaces.bws");
    if (!FFileHelper::LoadFileToArray(Packed,*Path) || Packed.Num()<=8 || FMemory::Memcmp(Packed.GetData(),"BWS1",4)) return false;
    uint32 Size=0; FMemory::Memcpy(&Size,Packed.GetData()+4,4);
    if (Size<28 || Size>32*1024*1024) return false;
    Raw.SetNumUninitialized(Size);
    if (!FCompression::UncompressMemory(NAME_Zlib,Raw.GetData(),Size,Packed.GetData()+8,Packed.Num()-8)) return false;
    FReader R(Raw);
    uint8 Digest[20]; FSHA1::HashBuffer(Survey.GetData(),Survey.Num(),Digest);
    if (FMemory::Memcmp(Digest,R.Bytes(20),20)) return false;
    UMaterialInterface* Base=Asset<UMaterialInterface>(TEXT(""),TEXT("M_SurveySurface"));
    if (!Base) return false;
    const uint32 N=R.Value<uint32>();
    if (!N || N>512) return false;
    for (uint32 I=0; I<N; ++I)
    {
        const uint8 Count=R.Value<uint8>();
        const uint8* Text=R.Bytes(Count);
        if (!Text || !Count) return false;
        FString Name; Name.Reserve(Count);
        for (uint8 J=0;J<Count;++J)
        {
            const TCHAR C=static_cast<TCHAR>(Text[J]);
            if (!FChar::IsAlnum(C) && C!=TEXT('_')) return false;
            Name.AppendChar(C);
        }
        const float Rough=R.Value<float>();
        auto* Map=Asset<UTexture2D>(TEXT("Photos/"),Name);
        auto* M=UMaterialInstanceDynamic::Create(Base,Owner);
        if (!Map || !M || !(Rough>0 && Rough<=1)) return false;
        M->SetTextureParameterValue(TEXT("BaseMap"),Map);
        M->SetScalarParameterValue(TEXT("Roughness"),Rough);
        M->SetScalarParameterValue(TEXT("Specular"),Rough<.3f?.82f:.43f);
        M->SetScalarParameterValue(TEXT("UseVertexRoughness"),1.f);
        PhotoMaterials.Add(M);
        PhotoFinishes.Add(FPhotoFinish{static_cast<uint8>(FMath::RoundToInt(Rough*255)),
            Name==TEXT("T_currier_glass") || Name==TEXT("T_leverett_grid")});
    }
    const uint32 Groups=R.Value<uint32>();
    if (!Groups || Groups>20000) return false;
    for (uint32 G=0;G<Groups;++G)
    {
        const int32 X=R.Value<int32>(), Y=R.Value<int32>();
        const uint32 Mat=R.Value<uint32>(), Count=R.Value<uint32>();
        const FIntVector Key(X,Y,Mat);
        if (Mat>=255 || Count>500000 || !Count || Sections.Contains(Key)) return false;
        auto& Faces=Sections.Add(Key); Faces.Reserve(Count);
        for (uint32 I=0;I<Count;++I)
        {
            FFace F; F.Triangle=R.Value<uint32>(); F.Photo=R.Value<uint16>();
            const uint8* Colour=R.Bytes(4);
            if (!Colour || F.Photo>=N || (I && F.Triangle<=Faces.Last().Triangle)) return false;
            F.Tint=FLinearColor::FromSRGBColor(FColor(Colour[0],Colour[1],Colour[2])).ToFColor(false);
            for (auto& UV:F.UV)
            {
                const float U=R.Value<float>(), V=R.Value<float>();
                if (!(FMath::Abs(U)<10000 && FMath::Abs(V)<10000)) return false;
                UV=FVector2D(U,V);
            }
            Faces.Add(F);
        }
    }
    if (!R.End()) return false;
    Master=Base;
    return true;
}

UMaterialInstanceDynamic* FBWCampusSurfaces::PaletteMaterial(UObject* Owner, uint32 Id, FColor Colour) const
{
    auto* M=UMaterialInstanceDynamic::Create(Master,Owner);
    if (!M) return nullptr;
    const FSurface S=Surface(Id);
    M->SetVectorParameterValue(TEXT("Tint"),FLinearColor::FromSRGBColor(Colour));
    M->SetScalarParameterValue(TEXT("Roughness"),S.Roughness);
    M->SetScalarParameterValue(TEXT("Metallic"),S.Metallic);
    M->SetScalarParameterValue(TEXT("Specular"),S.Specular);
    const TCHAR* Parameters[]={TEXT("BaseMap"),TEXT("NormalMap"),TEXT("RMA")};
    const TCHAR* Suffixes[]={TEXT("Base"),TEXT("Normal"),TEXT("RMA")};
    for (int32 I=0;I<3;++I)
    {
        auto* Texture=Asset<UTexture2D>(TEXT("Maps/"),FString::Printf(TEXT("T_%s_%s"),S.Map,Suffixes[I]));
        if (!Texture) return nullptr;
        M->SetTextureParameterValue(Parameters[I],Texture);
    }
    return M;
}

void FBWCampusSurfaces::ProjectUV(FProcMeshVertex& V, uint32 Id)
{
    const double Scale=Surface(Id).RepeatCm;
    V.Color=FColor::White;
    if (FMath::Abs(V.Normal.Z)>.74)
    {
        V.UV0=FVector2D(V.Position.X,V.Position.Y)/Scale;
        V.Tangent=FProcMeshTangent(FVector::ForwardVector,false);
    }
    else
    {
        const FVector Along=FVector::CrossProduct(FVector::UpVector,V.Normal).GetSafeNormal();
        V.UV0=FVector2D(FVector::DotProduct(V.Position,Along),-V.Position.Z)/Scale;
        V.Tangent=FProcMeshTangent(Along,true);
    }
}

UMaterialInterface* FBWCampusSurfaces::GetPhotoMaterial(int32 Id) const { return PhotoMaterials[Id]; }

bool FBWCampusSurfaces::MovePhotographedFaces(int32 X,int32 Y,uint32 BaseId,FProcMeshSection& Section,
                                              TMap<int32,FProcMeshSection>& Photos) const
{
    if (!Master) return true;
    const auto* Faces=Sections.Find(FIntVector(X,Y,BaseId));
    if (!Faces) return true;
    auto& Indices=Section.ProcIndexBuffer;
    if (Faces->Last().Triangle>=uint32(Indices.Num()/3)) return false;
    int32 Read=0, Write=0;
    for (const FFace& F:*Faces)
    {
        const int32 Start=3*F.Triangle;
        while (Read<Start) Indices[Write++]=Indices[Read++];
        FProcMeshSection& Photo=Photos.FindOrAdd(F.Photo);
        const int32 First=Photo.ProcVertexBuffer.Num();
        for (int32 J=0;J<3;++J)
        {
            FProcMeshVertex V=Section.ProcVertexBuffer[Indices[Read++]];
            V.UV0=F.UV[J];V.Color=F.Tint;
            // The registered Currier and Leverett swatches span brick and glazing.
            // Material alpha carries the original surface finish for this triangle.
            const FPhotoFinish& Finish=PhotoFinishes[F.Photo];
            const bool Glass=BaseId==11 || BaseId==12 || (BaseId>=39 && BaseId<=41);
            const bool Brick=BaseId<=4 || BaseId==19;
            V.Color.A=Glass ? 44 : (Finish.bMixedBrick && Brick ? 215 : Finish.Roughness);
            Photo.SectionLocalBox+=V.Position;
            Photo.ProcVertexBuffer.Add(V);Photo.ProcIndexBuffer.Add(First+J);
        }
        // Tangent frame follows the registered photograph, including reversed UV charts.
        auto* V=Photo.ProcVertexBuffer.GetData()+First;
        const auto A=V[1].Position-V[0].Position, B=V[2].Position-V[0].Position;
        const auto U=F.UV[1]-F.UV[0], W=F.UV[2]-F.UV[0];
        const double Det=U.X*W.Y-U.Y*W.X;
        if (FMath::Abs(Det)>1.e-9)
        {
            const FVector Tangent=((A*W.Y-B*U.Y)/Det).GetSafeNormal();
            const FVector Bitangent=(B*U.X-A*W.X)/Det;
            const bool Flip=FVector::DotProduct(FVector::CrossProduct(V[0].Normal,Tangent),Bitangent)<0;
            for (int32 J=0;J<3;++J) V[J].Tangent=FProcMeshTangent(Tangent,Flip);
        }
    }
    while (Read<Indices.Num()) Indices[Write++]=Indices[Read++];
    Indices.SetNum(Write,EAllowShrinking::No);
    return true;
}
