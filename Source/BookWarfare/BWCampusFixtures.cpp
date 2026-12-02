#include "BWCampusFixtures.h"

#include "Components/HierarchicalInstancedStaticMeshComponent.h"
#include "CoreMinimal.h"
#include "Engine/StaticMesh.h"
#include "GameFramework/Actor.h"
#include "Materials/MaterialInterface.h"

namespace
{
    enum class EStreetHead : uint8 { Cobra, Acorn, Teardrop };

    struct FStreetLight
    {
        int32 EastCm;
        int32 SouthCm;
        int16 Yaw;
        EStreetHead Profile;
        uint8 Heads;
    };

    constexpr FStreetLight StreetLights[] = {
#include "BWCampusFixturesData.inl"
    };

    enum EBatch { IronPole, AluminumPole, IronGlobe, AluminumShell, OpalGlass, BatchCount };
    using FParts = TArray<FTransform>[BatchCount];

    // Engine basic shapes are centered and span 100 cm. All model dimensions below are cm.
    void Shaft(TArray<FTransform>& Parts, const FVector& Start, const FVector& End, double Diameter)
    {
        const FVector Span = End - Start;
        const FQuat Rotation = FQuat::FindBetweenNormals(FVector::UpVector, Span.GetSafeNormal());
        Parts.Emplace(Rotation, (Start + End) * .5, FVector(Diameter, Diameter, Span.Size()) / 100.);
    }

    void Oval(TArray<FTransform>& Parts, const FVector& Center, const FVector& Size, double Yaw = 0.)
    {
        Parts.Emplace(FRotator(0., Yaw, 0.).Quaternion(), Center, Size / 100.);
    }

    void AddAcorn(FParts& Parts, const FVector& Base, const FVector& Inward, uint8 Heads)
    {
        const FVector Up = FVector::UpVector;
        Shaft(Parts[IronPole], Base, Base + Up * 348., 12.);
        Shaft(Parts[IronPole], Base, Base + Up * 41., 31.);
        Shaft(Parts[IronPole], Base + Up * 41., Base + Up * 59., 23.);
        const FVector Along(-Inward.Y, Inward.X, 0.);
        if (Heads == 2)
            Shaft(Parts[IronPole], Base + Up * 335. - Along * 49., Base + Up * 335. + Along * 49., 7.);
        for (uint8 I = 0; I < Heads; ++I)
        {
            const FVector Foot = Base + Up * 334. + Along * (Heads == 1 ? 0. : (I == 0 ? 49. : -49.));
            Shaft(Parts[IronPole], Foot, Foot + Up * 26., 16.);
            Oval(Parts[IronGlobe], Foot + Up * 29., FVector(29., 29., 17.));
            Oval(Parts[OpalGlass], Foot + Up * 53., FVector(38., 38., 53.));
            Oval(Parts[IronGlobe], Foot + Up * 77., FVector(26., 26., 10.));
            Shaft(Parts[IronPole], Foot + Up * 79., Foot + Up * 91., 5.);
        }
    }

    void AddCobra(FParts& Parts, const FVector& Base, const FVector& Inward, uint8 Heads, double Yaw)
    {
        const FVector Up = FVector::UpVector;
        Shaft(Parts[AluminumPole], Base, Base + Up * 729., 16.);
        Shaft(Parts[AluminumPole], Base, Base + Up * 37., 26.);
        for (uint8 I = 0; I < Heads; ++I)
        {
            const FVector Arm = I == 0 ? Inward : -Inward;
            const FVector Elbow = Base + Arm * 116. + Up * 797.;
            const FVector Lamp = Base + Arm * 205. + Up * 802.;
            Shaft(Parts[AluminumPole], Base + Up * 715., Elbow, 8.);
            Shaft(Parts[AluminumPole], Elbow, Lamp, 7.);
            Oval(Parts[AluminumShell], Lamp, FVector(89., 37., 20.), Yaw);
            Oval(Parts[OpalGlass], Lamp - Up * 7., FVector(61., 27., 12.), Yaw);
        }
    }

    void AddTeardrop(FParts& Parts, const FVector& Base, const FVector& Inward)
    {
        const FVector Up = FVector::UpVector;
        Shaft(Parts[IronPole], Base, Base + Up * 691., 15.);
        Shaft(Parts[IronPole], Base, Base + Up * 52., 31.);
        const FVector Arm = Base + Inward * 163. + Up * 662.;
        Shaft(Parts[IronPole], Base + Up * 662., Arm, 8.);
        Shaft(Parts[IronPole], Base + Up * 611., Base + Inward * 70. + Up * 662., 4.);
        Shaft(Parts[IronPole], Arm, Arm - Up * 35., 8.);
        Oval(Parts[IronGlobe], Arm - Up * 40., FVector(46., 46., 25.));
        Oval(Parts[OpalGlass], Arm - Up * 56., FVector(37., 37., 34.));
    }
}

void BWCampusFixtures::AddStreetLights(AActor& Campus, UStaticMesh* Cylinder, UStaticMesh* Sphere,
    UMaterialInterface* Iron, UMaterialInterface* Aluminum, UMaterialInterface* Glass)
{
    if (!Cylinder || !Sphere || !Iron || !Aluminum || !Glass) return;
    FParts Parts;
    for (const FStreetLight& Light : StreetLights)
    {
        const FVector Base(Light.EastCm, Light.SouthCm, 0.);
        const double Radians = FMath::DegreesToRadians(static_cast<double>(Light.Yaw));
        const FVector Inward(FMath::Cos(Radians), FMath::Sin(Radians), 0.);
        switch (Light.Profile)
        {
        case EStreetHead::Cobra: AddCobra(Parts, Base, Inward, Light.Heads, Light.Yaw); break;
        case EStreetHead::Acorn: AddAcorn(Parts, Base, Inward, Light.Heads); break;
        case EStreetHead::Teardrop: AddTeardrop(Parts, Base, Inward); break;
        }
    }

    UMaterialInterface* Materials[BatchCount] = {Iron, Aluminum, Iron, Aluminum, Glass};
    for (int32 I = 0; I < BatchCount; ++I)
    {
        auto* Batch = NewObject<UHierarchicalInstancedStaticMeshComponent>(&Campus);
        Batch->SetupAttachment(Campus.GetRootComponent());
        Batch->SetMobility(EComponentMobility::Static);
        Batch->SetStaticMesh(I == IronPole || I == AluminumPole ? Cylinder : Sphere);
        Batch->SetMaterial(0, Materials[I]);
        Batch->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        Batch->SetGenerateOverlapEvents(false);
        Batch->SetCanEverAffectNavigation(false);
        Batch->SetCullDistances(15500, 25500);
        Batch->AddInstances(Parts[I], false, false);
        Batch->RegisterComponent();
    }
}
