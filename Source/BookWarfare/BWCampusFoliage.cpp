#include "BWCampusFoliage.h"
#include "BWCampus.h"

#include "Components/HierarchicalInstancedStaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "GameFramework/Actor.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"

#if WITH_EDITOR
#include "MaterialExpressionIO.h"
#include "Materials/Material.h"
#include "Materials/MaterialExpression.h"
#endif

bool ABWCampus::ConnectBarkWorldOffset(UObject* OffsetExpression)
{
#if WITH_EDITOR
    UMaterialExpression* Expression = Cast<UMaterialExpression>(OffsetExpression);
    UMaterial* Material = Expression ? Expression->GetTypedOuter<UMaterial>() : nullptr;
    FExpressionInput* Input = Material ? Material->GetExpressionInputForProperty(MP_WorldPositionOffset) : nullptr;
    if (Input)
    {
        Material->Modify();
        Input->Connect(0,Expression);
        return true;
    }
#endif
    return false;
}

namespace
{
    constexpr const TCHAR* TreeNames[] = {
        TEXT("Elm"), TEXT("Compound"), TEXT("Oak"), TEXT("Round"), TEXT("Plane"),
        TEXT("Small"), TEXT("Conifer"), TEXT("GardenBeech")
    };
    constexpr int32 HeaderBytes = 8 + sizeof(TreeNames) / sizeof(TreeNames[0]) * sizeof(float);
    constexpr int32 RecordBytes = 11;

    template<class T> T Read(const uint8* Address)
    {
        T Value;
        FMemory::Memcpy(&Value, Address, sizeof(T));
        return Value;
    }
}

bool FBWCampusFoliage::Load(uint32 TreeCount)
{
    static_assert(UE_ARRAY_COUNT(TreeNames) == FormCount);
    const FString Path = FPaths::Combine(FPaths::ProjectContentDir(),TEXT("Campus/FoliageInventory.bwg"));
    if (!FFileHelper::LoadFileToArray(Inventory,*Path) ||
        Inventory.Num() != HeaderBytes + int64(TreeCount)*RecordBytes ||
        FMemory::Memcmp(Inventory.GetData(),"BWG1",4) != 0 || Read<uint32>(Inventory.GetData()+4) != TreeCount)
        return false;

    for (int32 I=0; I<FormCount; ++I)
    {
        StemRadii[I] = Read<float>(Inventory.GetData()+8+I*sizeof(float));
        if (!(StemRadii[I] > .005f && StemRadii[I] < .15f)) return false;
        const FString Asset = FString::Printf(TEXT("/Game/CampusMaterials/Foliage/SM_Campus%s.SM_Campus%s"),TreeNames[I],TreeNames[I]);
        Meshes[I] = LoadObject<UStaticMesh>(nullptr,*Asset);
        if (!Meshes[I] || Meshes[I]->GetNumLODs() != 3) return false;
    }
    return true;
}

void FBWCampusFoliage::Add(uint32 Index, int32 East, int32 South, double Height, double Radius,
                            double TrunkRadius, uint8 OriginalKind, uint8 Seed)
{
    const uint8* Record = Inventory.GetData() + HeaderBytes + Index*RecordBytes;
    const bool bSameRoot = FMath::Abs(int64(East)-Read<int32>(Record)) <= 1 &&
                           FMath::Abs(int64(South)-Read<int32>(Record+4)) <= 1 && Record[10] < FormCount;
    const int32 Form = bSameRoot ? Record[10] : (OriginalKind == 4 ? 6 : 3);
    const double Ground = bSameRoot ? Read<int16>(Record+8) : 0.;
    // The authored crown spans one metre of radius and one metre of height.
    Placements[Form].Emplace(FRotator(0,Seed*(360./256.),0), FVector(East,South,Ground),
                              FVector(Radius,Radius,Height)/100.);
    BarkOffsets[Form].Add(float(TrunkRadius-Radius*StemRadii[Form]));
}

void FBWCampusFoliage::Register(AActor& Campus) const
{
    for (int32 I=0; I<FormCount; ++I)
    {
        if (Placements[I].IsEmpty()) continue;
        auto* Batch = NewObject<UHierarchicalInstancedStaticMeshComponent>(&Campus);
        Batch->SetupAttachment(Campus.GetRootComponent());
        Batch->SetMobility(EComponentMobility::Static);
        Batch->SetStaticMesh(Meshes[I]);
        Batch->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        Batch->SetGenerateOverlapEvents(false);
        Batch->SetCanEverAffectNavigation(false);
        Batch->SetCullDistances(39000,53000);
        Batch->NumCustomDataFloats = 1;
        Batch->AddInstances(Placements[I],false,false);
        for (int32 J=0; J<BarkOffsets[I].Num(); ++J)
            Batch->SetCustomDataValue(J,0,BarkOffsets[I][J],false);
        Batch->RegisterComponent();
    }
}
