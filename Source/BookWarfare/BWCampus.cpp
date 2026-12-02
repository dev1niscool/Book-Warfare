#include "BWCampus.h"
#include "BWCampusFixtures.h"
#include "BWCampusSurfaces.h"
#include "BWCampusFoliage.h"

#include "Components/DirectionalLightComponent.h"
#include "Components/ExponentialHeightFogComponent.h"
#include "Components/HierarchicalInstancedStaticMeshComponent.h"
#include "Components/SceneComponent.h"
#include "Components/SkyAtmosphereComponent.h"
#include "Components/SkyLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/Engine.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Misc/Compression.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "ProceduralMeshComponent.h"
#include "UObject/ConstructorHelpers.h"

DEFINE_LOG_CATEGORY_STATIC(LogBWCampus, Log, All);

namespace
{
    // The export is little endian, matching UE5's Win64 and Linux targets.
    class FSurveyReader
    {
    public:
        explicit FSurveyReader(const TArray<uint8>& Bytes)
            : Data(Bytes.GetData()), Remaining(Bytes.Num()) {}

        const uint8* Take(int64 Count)
        {
            if (Count < 0 || Count > Remaining)
            {
                bOK = false;
                return nullptr;
            }
            const uint8* Result = Data;
            Data += Count;
            Remaining -= Count;
            return Result;
        }

        template<typename T> T Value()
        {
            T Result{};
            if (const uint8* Bytes = Take(sizeof(T))) FMemory::Memcpy(&Result, Bytes, sizeof(T));
            return Result;
        }

        bool HasExactly(int64 Count) const { return bOK && Remaining == Count; }

    private:
        const uint8* Data;
        int64 Remaining;
        bool bOK = true;
    };

    bool ReadSurvey(TArray<uint8>& Output)
    {
        const FString Filename = FPaths::Combine(FPaths::ProjectContentDir(), TEXT("Campus"), TEXT("Survey.bwm"));
        TArray<uint8> Packed;
        if (!FFileHelper::LoadFileToArray(Packed, *Filename) || Packed.Num() <= 8 ||
            FMemory::Memcmp(Packed.GetData(), "BWM1", 4) != 0) return false;

        uint32 Size;
        FMemory::Memcpy(&Size, Packed.GetData()+4, 4);
        if (Size < 16 || Size > 180 * 1024 * 1024) return false;
        Output.SetNumUninitialized(Size);
        return FCompression::UncompressMemory(NAME_Zlib, Output.GetData(), Size,
                                              Packed.GetData()+8, Packed.Num()-8);
    }

    UMaterialInstanceDynamic* Paint(UObject* Owner, UMaterialInterface* Base, FColor Color)
    {
        UMaterialInstanceDynamic* Material = UMaterialInstanceDynamic::Create(Base, Owner);
        if (Material) Material->SetVectorParameterValue(TEXT("Color"), FLinearColor::FromSRGBColor(Color));
        return Material;
    }

    // X, Y and Z are in centimetres. The final integer contains three signed
    // normal components. Read via memcpy because the stream need not be aligned.
    struct FPackedVertex { int32 X, Y, Z; uint32 Normal; };
    static_assert(sizeof(FPackedVertex) == 16);
    bool MakeSection(FProcMeshSection& Section, const uint8* Vertices, uint32 VertexCount,
                     const uint8* Indices, uint32 IndexCount, bool bCollision, uint32 MaterialId)
    {
        Section.bEnableCollision = bCollision;
        Section.bSectionVisible = !bCollision;
        Section.ProcVertexBuffer.SetNumUninitialized(VertexCount);
        for (uint32 I = 0; I < VertexCount; ++I)
        {
            FPackedVertex In;
            FMemory::Memcpy(&In, Vertices + I*sizeof(In), sizeof(In));
            FProcMeshVertex V;
            V.Position = FVector(In.X, In.Y, In.Z);
            if (!bCollision)
            {
                const FVector Normal(static_cast<int8>(In.Normal & 255),
                                     static_cast<int8>((In.Normal >> 8) & 255),
                                     static_cast<int8>((In.Normal >> 16) & 255));
                V.Normal = Normal / 127.0;
                V.Tangent = FProcMeshTangent(FMath::Abs(V.Normal.Z) > .97 ? FVector::ForwardVector :
                                              FVector::CrossProduct(FVector::UpVector, V.Normal).GetSafeNormal(), false);
            }
            if (!bCollision) FBWCampusSurfaces::ProjectUV(V,MaterialId);
            Section.SectionLocalBox += V.Position;
            Section.ProcVertexBuffer[I] = V;
        }
        Section.ProcIndexBuffer.SetNumUninitialized(IndexCount);
        FMemory::Memcpy(Section.ProcIndexBuffer.GetData(), Indices, IndexCount*sizeof(uint32));
        for (uint32 Index : Section.ProcIndexBuffer) if (Index >= VertexCount) return false;
        return true;
    }

    bool ReadTile(FSurveyReader& Reader, ABWCampus* Campus, const TArray<UMaterialInterface*>& Materials,
                  const FBWCampusSurfaces& Surfaces, bool bCollisionOnly, TArray<UActorComponent*>& Created)
    {
        const int32 X = Reader.Value<int32>();
        const int32 Y = Reader.Value<int32>();
        const uint32 GroupCount = Reader.Value<uint32>();
        if (GroupCount == 0 || GroupCount > uint32(Materials.Num()+1)) return false;

        const FName Name(*FString::Printf(TEXT("Survey_%d_%d"), X, Y));
        auto* Tile = NewObject<UProceduralMeshComponent>(Campus, Name);
        Created.Add(Tile);
        Tile->SetupAttachment(Campus->GetRootComponent());
        Tile->SetMobility(EComponentMobility::Static);
        Tile->SetCanEverAffectNavigation(false);
        Tile->SetGenerateOverlapEvents(false);
        Tile->bUseAsyncCooking = false; // Match collisions must be ready when the first pawn arrives.
        Tile->bUseComplexAsSimpleCollision = true;
        Tile->SetCollisionProfileName(TEXT("BlockAll"));
        int32 SectionIndex = 0;
        bool bAnyCollision = false;
        TMap<int32,FProcMeshSection> PhotoSections;
        for (uint32 I = 0; I < GroupCount; ++I)
        {
            const uint32 Material = Reader.Value<uint32>();
            const uint32 VertexCount = Reader.Value<uint32>();
            const uint32 IndexCount = Reader.Value<uint32>();
            const bool bCollision = Material == 255;
            if ((!bCollision && Material >= uint32(Materials.Num())) || VertexCount == 0 || VertexCount > 500000 ||
                IndexCount == 0 || IndexCount > 2500000 || IndexCount % 3) return false;
            const uint8* Vertices = Reader.Take(int64(VertexCount)*sizeof(FPackedVertex));
            const uint8* Indices = Reader.Take(int64(IndexCount)*sizeof(uint32));
            if (!Vertices || !Indices) return false;
            if (bCollisionOnly && !bCollision) continue;

            FProcMeshSection Section;
            if (!MakeSection(Section, Vertices, VertexCount, Indices, IndexCount, bCollision, Material)) return false;
            if (!bCollision && !Surfaces.MovePhotographedFaces(X,Y,Material,Section,PhotoSections)) return false;
            if (Section.ProcIndexBuffer.IsEmpty()) continue;
            Tile->SetProcMeshSection(SectionIndex, Section);
            if (!bCollision) Tile->SetMaterial(SectionIndex, Materials[Material]);
            bAnyCollision |= bCollision;
            ++SectionIndex;
        }
        for (auto& Entry:PhotoSections)
        {
            Entry.Value.bEnableCollision=false;
            Entry.Value.bSectionVisible=true;
            Tile->SetProcMeshSection(SectionIndex,Entry.Value);
            Tile->SetMaterial(SectionIndex++,Surfaces.GetPhotoMaterial(Entry.Key));
        }
        if (!bAnyCollision) Tile->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        Tile->RegisterComponent();
        return true;
    }

    bool ReadTrees(FSurveyReader& Reader, uint32 TreeCount, bool bRender, ABWCampus* Campus,
                   UStaticMesh* Stem, UStaticMesh* Crown, UStaticMesh* Pine, UMaterialInterface* Base)
    {
        // The tree inventory is the last section. Reject trailing or missing bytes
        // before any tree instances are registered.
        if (!Reader.HasExactly(int64(TreeCount)*16)) return false;

        FBWCampusFoliage SurveyCanopy;
        const bool bDetailed = bRender && SurveyCanopy.Load(TreeCount);
        // Older or partially built content can still render the basic-shape canopy.
        constexpr int32 Kinds = 6;
        TArray<FTransform> Transforms[Kinds];
        for (uint32 I = 0; I < TreeCount; ++I)
        {
            const int32 X = Reader.Value<int32>();
            const int32 Y = Reader.Value<int32>();
            const double Height = Reader.Value<uint16>();
            const double Radius = Reader.Value<uint16>();
            const double Trunk = Reader.Value<uint16>();
            const uint8 Kind = Reader.Value<uint8>();
            const uint8 Seed = Reader.Value<uint8>();
            if (Kind > 4 || Height < 150 || Height >= 7000 || Radius < 25 || Radius >= 3500 || !Trunk) return false;
            if (!bRender) continue;
            if (bDetailed)
            {
                SurveyCanopy.Add(I,X,Y,Height,Radius,Trunk,Kind,Seed);
                continue;
            }

            const FVector Root(X,Y,0);
            const double Angle = Seed * (2.0 * PI / 256.0);
            auto Add = [&](int32 Group, const FVector& Offset, const FVector& Size, double Yaw = 0.0)
            {
                Transforms[Group].Emplace(FRotator(0,Yaw,0), Root+Offset, Size/100.0);
            };
            Add(0, FVector(0,0,Height*.275), FVector(2*Trunk,2*Trunk,Height*.55));
            if (Kind == 4)
            {
                Add(5,FVector(0,0,Height*.48),FVector(Radius*2,Radius*2,Height*.65));
                Add(5,FVector(0,0,Height*.72),FVector(Radius*1.45,Radius*1.45,Height*.56));
            }
            else
            {
                const int32 CrownGroup = Kind + 1;
                Add(CrownGroup,FVector(0,0,Height*.72),FVector(Radius*1.62,Radius*1.63,Height*.56),Seed);
                for (int32 Lobe = 0; Lobe < 2; ++Lobe)
                {
                    const double Direction = Angle + Lobe*2.68;
                    const FVector Offset(Radius*.40*FMath::Cos(Direction),Radius*.40*FMath::Sin(Direction),Height*.57);
                    Add(CrownGroup,Offset,FVector(Radius*1.37,Radius*1.18,Height*.43),Seed+Lobe*53);
                }
            }
        }
        if (!bRender) return true;
        if (bDetailed)
        {
            SurveyCanopy.Register(*Campus);
            return true;
        }
        UE_LOG(LogBWCampus, Warning, TEXT("Photographic foliage assets unavailable; using basic engine shapes."));
        const FColor Colors[Kinds] = {
            FColor(101,77,58), FColor(90,127,86), FColor(115,141,90),
            FColor(103,136,95), FColor(126,146,91), FColor(70,106,88)
        };
        for (int32 I = 0; I < Kinds; ++I)
        {
            auto* Trees = NewObject<UHierarchicalInstancedStaticMeshComponent>(Campus);
            Trees->SetupAttachment(Campus->GetRootComponent());
            Trees->SetMobility(EComponentMobility::Static);
            Trees->SetStaticMesh(I == 0 ? Stem : I == 5 ? Pine : Crown);
            Trees->SetMaterial(0,Paint(Campus,Base,Colors[I]));
            Trees->SetCollisionEnabled(ECollisionEnabled::NoCollision);
            Trees->SetCanEverAffectNavigation(false);
            Trees->SetGenerateOverlapEvents(false);
            Trees->SetCullDistances(28000,53000);
            Trees->AddInstances(Transforms[I],false,false);
            Trees->RegisterComponent();
        }
        return true;
    }
}

ABWCampus::ABWCampus()
{
    PrimaryActorTick.bCanEverTick = false;
    bReplicates = true;
    bAlwaysRelevant = true;
    SetReplicateMovement(false);
    auto* Origin = CreateDefaultSubobject<USceneComponent>(TEXT("CambridgeDatum"));
    Origin->SetMobility(EComponentMobility::Static);
    SetRootComponent(Origin);

    static ConstructorHelpers::FObjectFinder<UMaterialInterface> Basic(TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"));
    static ConstructorHelpers::FObjectFinder<UStaticMesh> Cube(TEXT("/Engine/BasicShapes/Cube.Cube"));
    static ConstructorHelpers::FObjectFinder<UStaticMesh> Sphere(TEXT("/Engine/BasicShapes/Sphere.Sphere"));
    static ConstructorHelpers::FObjectFinder<UStaticMesh> Cylinder(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
    static ConstructorHelpers::FObjectFinder<UStaticMesh> Cone(TEXT("/Engine/BasicShapes/Cone.Cone"));
    SurveyMaterial = Basic.Object; TreeCrown = Sphere.Object; TreeStem = Cylinder.Object; Evergreen = Cone.Object;

    SurveyGround = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("PlayableGround"));
    SurveyGround->SetupAttachment(Origin);
    SurveyGround->SetStaticMesh(Cube.Object);
    SurveyGround->SetRelativeLocation(FromMap(-150,-400,-.5));
    SurveyGround->SetRelativeScale3D(FVector(1750,2400,1));
    SurveyGround->SetMobility(EComponentMobility::Static);
    SurveyGround->SetCollisionProfileName(TEXT("BlockAll"));
    SurveyGround->SetCanEverAffectNavigation(false);
    SurveyGround->SetGenerateOverlapEvents(false);
    SurveyGround->SetCastShadow(false);

    auto* Sun = CreateDefaultSubobject<UDirectionalLightComponent>(TEXT("CambridgeAfternoonSun"));
    Sun->SetupAttachment(Origin);
    Sun->SetMobility(EComponentMobility::Movable);
    Sun->SetRelativeRotation(FRotator(-39,-52,0));
    Sun->SetIntensity(5.4f);
    Sun->SetLightColor(FLinearColor(1.f,.92f,.80f));
    Sun->bAtmosphereSunLight = true;
    Sun->DynamicShadowDistanceMovableLight = 18000.f;
    Sun->ContactShadowLengthInWS = true;
    Sun->ContactShadowLength = 18.f;

    auto* Atmosphere = CreateDefaultSubobject<USkyAtmosphereComponent>(TEXT("ClearSky"));
    Atmosphere->SetupAttachment(Origin);
    Daylight = CreateDefaultSubobject<USkyLightComponent>(TEXT("OpenSkyFill"));
    Daylight->SetupAttachment(Origin);
    Daylight->SetMobility(EComponentMobility::Movable);
    Daylight->SetIntensity(1.35f);
    auto* Haze = CreateDefaultSubobject<UExponentialHeightFogComponent>(TEXT("CharlesRiverHaze"));
    Haze->SetupAttachment(Origin);
    Haze->SetFogDensity(.007f);
    Haze->SetStartDistance(35000.f);
}

FVector ABWCampus::FromMap(float EastM, float SouthM, float HeightM)
{
    return FVector(EastM*100., SouthM*100., HeightM*100.);
}

const TArray<FBWVenue>& ABWCampus::GetVenues()
{
    static const TArray<FBWVenue> Venues = {
#include "BWCampusVenues.inl"
    };
    return Venues;
}

void ABWCampus::BeginPlay()
{
    Super::BeginPlay();
    const bool bRender = GetNetMode() != NM_DedicatedServer;
    TArray<UActorComponent*> Created;
    const auto Failure = [this,bRender,&Created](const TCHAR* Reason)
    {
        SurveyState = ESurveyState::Failed;
        for (UActorComponent* Component : Created) Component->DestroyComponent();
        SetActorEnableCollision(false);
        SetActorHiddenInGame(true);
        UE_LOG(LogBWCampus, Error, TEXT("%s"), Reason);
        if (bRender && GEngine)
        {
            GEngine->AddOnScreenDebugMessage(-1,90.f,FColor(255,178,114),
                TEXT("Campus data could not load. Verify the game files and restart."));
        }
    };
    TArray<uint8> Raw;
    if (!SurveyGround->GetStaticMesh() || (bRender && (!SurveyMaterial || !TreeCrown || !TreeStem || !Evergreen)) || !ReadSurvey(Raw))
    {
        Failure(TEXT("Could not open staged Content/Campus/Survey.bwm or its required engine assets."));
        return;
    }
    FSurveyReader Reader(Raw);
    const uint32 ColorCount = Reader.Value<uint32>();
    const uint32 TileCount = Reader.Value<uint32>();
    const uint32 TreeCount = Reader.Value<uint32>();
    const uint32 FootprintCount = Reader.Value<uint32>();
    if (ColorCount == 0 || ColorCount >= 255 || TileCount == 0 || TileCount > 400 || TreeCount > 20000)
    {
        Failure(TEXT("Invalid campus survey inventory."));
        return;
    }
    FBWCampusSurfaces Surfaces;
    if (bRender && !Surfaces.Load(this,Raw))
    {
        Failure(TEXT("Could not load the native campus surface registration or cooked material assets."));
        return;
    }
    TArray<UMaterialInterface*> Materials;
    for (uint32 I = 0; I < ColorCount; ++I)
    {
        const uint8* RGBA = Reader.Take(4);
        if (!RGBA)
        {
            Failure(TEXT("Invalid campus colour palette."));
            return;
        }
        UMaterialInterface* Material=bRender ? Surfaces.PaletteMaterial(this,I,FColor(RGBA[0],RGBA[1],RGBA[2])) : nullptr;
        if (bRender && !Material) { Failure(TEXT("A required native campus material map is missing.")); return; }
        Materials.Add(Material);
    }
    if (bRender)
    {
        auto* Ground=Surfaces.PaletteMaterial(this,20,FColor(144,145,111));
        if (!Ground) { Failure(TEXT("The native ground material is missing.")); return; }
        const FVector Bounds=SurveyGround->GetRelativeScale3D();
        Ground->SetVectorParameterValue(TEXT("UVScale"),FLinearColor(Bounds.X*100.f/210.f,Bounds.Y*100.f/210.f,0,0));
        SurveyGround->SetMaterial(0,Ground);
    }
    bool bGood = true;
    for (uint32 I = 0; I < TileCount && bGood; ++I) bGood = ReadTile(Reader,this,Materials,Surfaces,!bRender,Created);
    if (!bGood || !ReadTrees(Reader,TreeCount,bRender,this,TreeStem,TreeCrown,Evergreen,SurveyMaterial))
    {
        Failure(TEXT("Invalid packed campus mesh."));
        return;
    }
    if (bRender)
    {
        BWCampusFixtures::AddStreetLights(*this, TreeStem, TreeCrown,
            Paint(this,SurveyMaterial,FColor(57,67,68)), Paint(this,SurveyMaterial,FColor(147,155,159)),
            Paint(this,SurveyMaterial,FColor(230,221,192)));
        Daylight->RecaptureSky();
    }
    SurveyState = ESurveyState::Ready;
    UE_LOG(LogBWCampus, Display, TEXT("Campus survey ready: %u tiles, %u source building footprints, %u trees, %d campus landmarks."),
           TileCount, FootprintCount, TreeCount, GetVenues().Num());
}

int32 ABWCampus::NearestLandmarkIndex(const FVector& Location)
{
    const TArray<FBWVenue>& Landmarks = GetVenues();
    int32 Nearest = INDEX_NONE;
    double Best = TNumericLimits<double>::Max();
    for (int32 I = 0; I < Landmarks.Num(); ++I)
    {
        const double Distance = FVector::DistSquared2D(Location, Landmarks[I].Center);
        if (Distance < Best) { Nearest = I; Best = Distance; }
    }
    return Nearest;
}
