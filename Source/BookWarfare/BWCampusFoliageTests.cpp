#if WITH_DEV_AUTOMATION_TESTS
#include "BWCampusFoliage.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInterface.h"
#include "Misc/AutomationTest.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "StaticMeshResources.h"
#if WITH_EDITOR
#include "Materials/Material.h"
#endif

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBWCanopyAssets, "BookWarfare.Campus.PhotographicTreeLODs",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FBWCanopyAssets::RunTest(const FString&)
{
    TArray<uint8> Inventory;
    if (!TestTrue(TEXT("species companion is staged"),FFileHelper::LoadFileToArray(Inventory,
        *(FPaths::ProjectContentDir()/TEXT("Campus/FoliageInventory.bwg")))) || Inventory.Num()<40) return false;
    uint32 TreeCount=0;
    FMemory::Memcpy(&TreeCount,Inventory.GetData()+4,sizeof(TreeCount));
    FBWCampusFoliage Canopy;
    if (!TestTrue(TEXT("all eight cookable tree assets and their three LODs load"),Canopy.Load(TreeCount))) return false;

    auto* Elm = LoadObject<UStaticMesh>(nullptr,TEXT("/Game/CampusMaterials/Foliage/SM_CampusElm.SM_CampusElm"));
    if (!TestNotNull(TEXT("elm mesh"),Elm) || !TestNotNull(TEXT("elm render data"),Elm->GetRenderData())) return false;
    const auto& Levels=Elm->GetRenderData()->LODResources;
    TestTrue(TEXT("distance rendering is cheaper than individual boughs"),Levels[1].GetNumTriangles()<Levels[0].GetNumTriangles());
    TestEqual(TEXT("three crossed images and overhead image at distance"),static_cast<int32>(Levels[2].GetNumTriangles()),8);
    if (!TestNotNull(TEXT("bark material"),Elm->GetMaterial(0)) ||
        !TestNotNull(TEXT("close foliage material"),Elm->GetMaterial(1)) ||
        !TestNotNull(TEXT("distance canopy material"),Elm->GetMaterial(2))) return false;
    TestEqual(TEXT("native bough photography"),Elm->GetMaterial(1)->GetName(),FString(TEXT("MI_CampusBoughs")));
    TestEqual(TEXT("native distance photographs"),Elm->GetMaterial(2)->GetName(),FString(TEXT("MI_CampusCrownDistance")));
#if WITH_EDITOR
    auto* Bark = Cast<UMaterial>(Elm->GetMaterial(0));
    const FExpressionInput* Width = Bark ? Bark->GetExpressionInputForProperty(MP_WorldPositionOffset) : nullptr;
    TestTrue(TEXT("the bark graph connects measured stem widths to world position offset"), Width && Width->Expression != nullptr);
#endif
    return true;
}
#endif
