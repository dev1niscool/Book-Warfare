#include "BWArt.h"
#include "Components/AudioComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/SceneComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "Sound/SoundWaveProcedural.h"
#include "UObject/ConstructorHelpers.h"

namespace
{
    UStaticMesh* ShapeMesh(BWArt::EShape Kind)
    {
        static ConstructorHelpers::FObjectFinder<UStaticMesh> Block(TEXT("/Engine/BasicShapes/Cube.Cube"));
        static ConstructorHelpers::FObjectFinder<UStaticMesh> Ball(TEXT("/Engine/BasicShapes/Sphere.Sphere"));
        static ConstructorHelpers::FObjectFinder<UStaticMesh> Rod(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
        static ConstructorHelpers::FObjectFinder<UStaticMesh> Point(TEXT("/Engine/BasicShapes/Cone.Cone"));
        switch (Kind)
        {
        case BWArt::EShape::Sphere: return Ball.Object;
        case BWArt::EShape::Cylinder: return Rod.Object;
        case BWArt::EShape::Cone: return Point.Object;
        default: return Block.Object;
        }
    }

    UMaterialInterface* PaperMaterial()
    {
        static ConstructorHelpers::FObjectFinder<UMaterialInterface> Material(TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"));
        return Material.Object;
    }

    void SetShapeDefaults(UStaticMeshComponent* Part, BWArt::EShape Kind)
    {
        Part->SetStaticMesh(ShapeMesh(Kind));
        if (UMaterialInterface* Material = PaperMaterial()) Part->SetMaterial(0, Material);
        Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        Part->SetGenerateOverlapEvents(false);
        Part->SetCanEverAffectNavigation(false);
        Part->SetMobility(EComponentMobility::Movable);
    }

    // A rubber thump followed by an ascending library-desk bell chord.
    // Samples are computed once. Each voice gets its own playback queue.
    TArray<int16> MakeClip(uint8 Result)
    {
        constexpr int32 Rate = 22050;
        const int32 Count = FMath::RoundToInt(Rate * (Result == 0 ? .14f : .44f));
        TArray<int16> Clip;
        Clip.SetNumUninitialized(Count);
        for (int32 I = 0; I < Count; ++I)
        {
            const float T = float(I) / Rate;
            float S = .45f * FMath::Exp(-52.f*T) * FMath::Sin(2.f*PI*(122.f*T-130.f*T*T));
            if (Result)
            {
                const int32 Notes = Result == 2 ? 3 : 2;
                for (int32 N = 0; N < Notes; ++N)
                {
                    const float A = T - .033f - .054f * N;
                    if (A < 0.f) continue;
                    constexpr float Hz[] = {659.25f, 830.61f, 1108.73f};
                    const float Phase = 2.f*PI*Hz[N]*A;
                    S += .19f*(1.f-FMath::Exp(-155.f*A))*FMath::Exp(-14.f*A)*
                        (FMath::Sin(Phase) + .16f*FMath::Sin(2.02f*Phase));
                }
            }
            const float Fade = FMath::Min(1.f, (Count-I)/180.f);
            Clip[I] = int16(FMath::Clamp(S * Fade, -1.f, 1.f) * 30000.f);
        }
        return Clip;
    }
}

UStaticMeshComponent* BWArt::Shape(AActor* Owner, FName Name, EShape Kind, USceneComponent* Parent,
    FVector Position, FVector Size, FRotator Rotation)
{
    UStaticMeshComponent* Part = Owner->CreateDefaultSubobject<UStaticMeshComponent>(Name);
    Part->SetupAttachment(Parent);
    SetShapeDefaults(Part, Kind);
    Part->SetRelativeLocationAndRotation(Position, Rotation);
    Part->SetRelativeScale3D(Size / 100.);
    return Part;
}

void BWArt::Tint(UStaticMeshComponent* Part, FColor Color)
{
    if (!Part) return;
    // Shared immutable swatches let matching books, gowns and confetti use the same material.
    static TMap<uint32,TWeakObjectPtr<UMaterialInstanceDynamic>> Swatches;
    auto& Swatch = Swatches.FindOrAdd(Color.ToPackedARGB());
    if (!Swatch.IsValid())
    {
        UMaterialInterface* Parent = PaperMaterial();
        if (!Parent) return;
        UMaterialInstanceDynamic* NewSwatch = UMaterialInstanceDynamic::Create(Parent,GetTransientPackage());
        NewSwatch->SetVectorParameterValue(TEXT("Color"),FLinearColor(Color));
        Swatch = NewSwatch;
    }
    Part->SetMaterial(0,Swatch.Get());
}

FColor BWArt::HouseColor(int32 House)
{
    return House == 1 ? FColor(39, 135, 181) : FColor(180, 44, 72);
}

ABWStampEffect::ABWStampEffect()
{
    PrimaryActorTick.bCanEverTick = true;
    bReplicates = false;
    RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Paper burst"));
    Tickets = CreateDefaultSubobject<UInstancedStaticMeshComponent>(TEXT("Borrower slips"));
    Foil = CreateDefaultSubobject<UInstancedStaticMeshComponent>(TEXT("Foil flecks"));
    for (UInstancedStaticMeshComponent* Batch : {Tickets.Get(), Foil.Get()})
    {
        Batch->SetupAttachment(RootComponent);
        SetShapeDefaults(Batch, BWArt::EShape::Block);
        Batch->SetCastShadow(false);
    }
    Sound = CreateDefaultSubobject<UAudioComponent>(TEXT("Original desk bell"));
    Sound->SetupAttachment(RootComponent);
    Sound->bAutoActivate = false;
}

void ABWStampEffect::Start(const FVector& From, const FVector& To, uint8 Result, int32 House, bool bHearStamp)
{
    SetActorLocation(To);
    OriginOffset = From-To;
    StampResult = Result;
    BWArt::Tint(Tickets, Result == 2 ? FColor(255, 195, 53) : FColor(253, 242, 207));
    BWArt::Tint(Foil, BWArt::HouseColor(House));
    const int32 PaperCount = Result == 0 ? 3 : (Result == 2 ? 19 : 11);
    for (int32 I = 0; I < PaperCount; ++I)
        Tickets->AddInstance(FTransform::Identity);
    if (Result) for (int32 I = 0; I < 7; ++I) Foil->AddInstance(FTransform::Identity);
    if (bHearStamp)
    {
        static const TArray<int16> Dry = MakeClip(0), Regular = MakeClip(1), Rare = MakeClip(2);
        const TArray<int16>& Clip = Result == 0 ? Dry : (Result == 2 ? Rare : Regular);
        Voice = NewObject<USoundWaveProcedural>(this);
        Voice->SetSampleRate(22050); Voice->NumChannels = 1; Voice->Duration = float(Clip.Num()) / 22050.f;
        Voice->bLooping = false;
        Voice->QueueAudio(reinterpret_cast<const uint8*>(Clip.GetData()), Clip.Num()*sizeof(int16));
        Sound->SetSound(Voice);
        Sound->SetVolumeMultiplier(.55f);
        Sound->Play();
    }
    Tick(0.f);
    SetLifeSpan(.55f);
}

void ABWStampEffect::Tick(float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);
    Age += DeltaSeconds;
    for (int32 I = 0; I < Tickets->GetInstanceCount(); ++I)
    {
        const float T = FMath::Clamp(Age/.53f, 0.f, 1.f);
        const float Angle = I*2.39996f;
        const float Radius = (StampResult ? 95.f : 19.f) * (1.f-FMath::Square(1.f-T));
        const FVector Position(FMath::Cos(Angle)*Radius, FMath::Sin(Angle)*Radius,
            (I%3+1)*27.f*T-68.f*T*T);
        const FVector Size = FVector(.16,.076,.012)*(1.f-T);
        Tickets->UpdateInstanceTransform(I,FTransform(FRotator(360.f*T+I*22.f, I*53.f, 190.f*T), Position, Size),
            false,I==Tickets->GetInstanceCount()-1);
    }
    for (int32 I = 0; I < Foil->GetInstanceCount(); ++I)
    {
        const float T = FMath::Clamp(Age/.19f*1.6f-I*.085f, 0.f, 1.f);
        const FVector Position = FMath::Lerp(OriginOffset, FVector::ZeroVector, T) +
            FVector(0., 0., 35.f*FMath::Sin(PI*T));
        const FVector Size = FVector(.15,.044,.044)*FMath::Sin(PI*T);
        Foil->UpdateInstanceTransform(I,FTransform(OriginOffset.Rotation(), Position, Size),
            false,I==Foil->GetInstanceCount()-1);
    }
}

void ABWStampEffect::EndPlay(const EEndPlayReason::Type Reason)
{
    if (Sound) Sound->Stop();
    Super::EndPlay(Reason);
}
