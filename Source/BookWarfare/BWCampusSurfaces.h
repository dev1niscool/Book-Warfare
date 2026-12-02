#pragma once
#include "CoreMinimal.h"
#include "ProceduralMeshComponent.h"

class UMaterialInterface;
class UMaterialInstanceDynamic;

// Rendering companion to the immutable survey. The collision-only server never opens it.
class FBWCampusSurfaces
{
public:
    bool Load(UObject* Owner, const TArray<uint8>& Survey);
    UMaterialInstanceDynamic* PaletteMaterial(UObject* Owner, uint32 Id, FColor Colour) const;
    static void ProjectUV(FProcMeshVertex& V, uint32 Id);
    bool MovePhotographedFaces(int32 X, int32 Y, uint32 BaseId, FProcMeshSection& Section,
                              TMap<int32,FProcMeshSection>& Photos) const;
    UMaterialInterface* GetPhotoMaterial(int32 Id) const;

private:
    struct FFace
    {
        uint32 Triangle;
        uint16 Photo;
        FColor Tint;
        FVector2D UV[3];
    };
    UMaterialInterface* Master = nullptr;
    TArray<UMaterialInterface*> PhotoMaterials;
    struct FPhotoFinish { uint8 Roughness; bool bMixedBrick; };
    TArray<FPhotoFinish> PhotoFinishes;
    TMap<FIntVector,TArray<FFace>> Sections;
};
