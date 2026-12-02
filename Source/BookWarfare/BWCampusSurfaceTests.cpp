#if WITH_DEV_AUTOMATION_TESTS
#include "BWCampusSurfaces.h"
#include "Engine/Texture.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Misc/AutomationTest.h"
#include "Misc/Compression.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBWNativeSurfaceTest,"BookWarfare.Campus.NativeSurfaceAssets",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FBWNativeSurfaceTest::RunTest(const FString&)
{
    TArray<uint8> Packed,Raw;
    if (!TestTrue(TEXT("staged native survey"),FFileHelper::LoadFileToArray(Packed,*(FPaths::ProjectContentDir()/TEXT("Campus/Survey.bwm")))) ||
        Packed.Num()<8) return false;
    uint32 N=0;
    FMemory::Memcpy(&N,Packed.GetData()+4,4);
    if (!N || N>180*1024*1024) return false;
    Raw.SetNumUninitialized(N);
    if (!TestTrue(TEXT("native geometry decompresses"),FCompression::UncompressMemory(NAME_Zlib,Raw.GetData(),N,Packed.GetData()+8,Packed.Num()-8))) return false;
    FBWCampusSurfaces Materials;
    if (!TestTrue(TEXT("registered photo stream matches the actual survey and all cooked textures load"),Materials.Load(GetTransientPackage(),Raw))) return false;
    auto* Brick=Materials.PaletteMaterial(GetTransientPackage(),2,FColor(159,92,78));
    auto* Glass=Materials.PaletteMaterial(GetTransientPackage(),40,FColor(89,101,108));
    if (!TestNotNull(TEXT("brick material"),Brick) || !TestNotNull(TEXT("glass material"),Glass)) return false;
    auto* BrickNormal=Brick->K2_GetTextureParameterValue(TEXT("NormalMap"));
    if (!TestNotNull(TEXT("brick tangent normal map"),BrickNormal)) return false;
    TestEqual(TEXT("pore and mortar normals"),BrickNormal->GetName(),FString(TEXT("T_Brick_Normal")));
    TestTrue(TEXT("glass reflects more sharply than masonry"),Glass->K2_GetScalarParameterValue(TEXT("Roughness"))<Brick->K2_GetScalarParameterValue(TEXT("Roughness")));
    FProcMeshVertex V; V.Position=FVector(96,0,192);V.Normal=FVector(0,-1,0);
    FBWCampusSurfaces::ProjectUV(V,2);
    TestTrue(TEXT("running bond uses 96 cm chart and top-origin V"),V.UV0.Equals(FVector2D(1,-2)));
    TestTrue(TEXT("masonry keeps white vertex tint"),V.Color==FColor::White);
    return true;
}
#endif
