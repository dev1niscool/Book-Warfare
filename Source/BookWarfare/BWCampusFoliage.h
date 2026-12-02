#pragma once

#include "CoreMinimal.h"

class AActor;
class UStaticMesh;

// All placement values are in centimetres, in the survey's east/south/up frame.
class FBWCampusFoliage
{
public:
    bool Load(uint32 TreeCount);
    void Add(uint32 Index, int32 East, int32 South, double Height, double Radius,
             double TrunkRadius, uint8 OriginalKind, uint8 Seed);
    void Register(AActor& Campus) const;

private:
    static constexpr int32 FormCount = 8;
    TArray<uint8> Inventory;
    UStaticMesh* Meshes[FormCount]{};
    float StemRadii[FormCount]{};
    TArray<FTransform> Placements[FormCount];
    TArray<float> BarkOffsets[FormCount];
};
