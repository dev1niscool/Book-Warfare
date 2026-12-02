#include "BWArt.h"
#include "Components/AudioComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/SceneComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/TextRenderComponent.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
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

    constexpr float FlourishTime = .58f;
    constexpr int32 AudioRate = 22050;

    struct FInkAccent
    {
        const TCHAR* Glyph;
        int32 Drops;
        int32 Dashes;
        float Radius;
        float GlyphSize;
        float Notes[4];
        int32 NoteCount;
    };

    const FInkAccent& GetAccent(EBWInkCue Cue)
    {
        static const FInkAccent Cast{TEXT(""), 4, 8, 16.f, 0.f, {587.33f}, 1};
        static const FInkAccent Surface{TEXT(""), 7, 10, 30.f, 0.f, {440.f, 329.63f}, 2};
        static const FInkAccent Page{TEXT("!"), 9, 12, 45.f, 23.f, {659.25f, 830.61f}, 2};
        static const FInkAccent Rebind{TEXT("\u00B6"), 14, 16, 63.f, 35.f, {523.25f, 659.25f, 783.99f, 1046.50f}, 4};
        switch (Cue)
        {
        case EBWInkCue::Surface: return Surface;
        case EBWInkCue::Page: return Page;
        case EBWInkCue::Rebind: return Rebind;
        default: return Cast;
        }
    }

    TArray<int16> MakeChime(EBWInkCue Cue)
    {
        const FInkAccent& Style = GetAccent(Cue);
        const float Spacing = .057f;
        const float Duration = .21f + Spacing * (Style.NoteCount - 1);
        TArray<int16> Samples;
        Samples.SetNumUninitialized(FMath::RoundToInt(Duration * AudioRate));
        for (int32 I = 0; I < Samples.Num(); ++I)
        {
            const float Time = float(I) / AudioRate;
            float Value = 0.f;
            for (int32 Note = 0; Note < Style.NoteCount; ++Note)
            {
                const float T = Time - Note * Spacing;
                if (T <= 0.f) continue;
                // A gently rising nib whistle, with two softer glass harmonics.
                const float Phase = 2.f * PI * Style.Notes[Note] * (T - .003f * (1.f - FMath::Exp(-35.f * T)));
                const float Envelope = (1.f - FMath::Exp(-310.f * T)) * FMath::Exp(-19.f * T);
                Value += Envelope * (.29f * FMath::Sin(Phase) + .065f * FMath::Sin(2.f * Phase)
                    + .034f * FMath::Sin(3.03f * Phase));
            }
            const float Fade = FMath::Min(1.f, (Samples.Num() - I) / 160.f);
            Samples[I] = int16(30000.f * FMath::Clamp(Value * Fade, -1.f, 1.f));
        }
        return Samples;
    }

    const TArray<int16>& Chime(EBWInkCue Cue)
    {
        static const TArray<int16> Cast = MakeChime(EBWInkCue::Cast);
        static const TArray<int16> Surface = MakeChime(EBWInkCue::Surface);
        static const TArray<int16> Page = MakeChime(EBWInkCue::Page);
        static const TArray<int16> Rebind = MakeChime(EBWInkCue::Rebind);
        switch (Cue)
        {
        case EBWInkCue::Surface: return Surface;
        case EBWInkCue::Page: return Page;
        case EBWInkCue::Rebind: return Rebind;
        default: return Cast;
        }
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
    // Shared immutable swatches let matching books, quills and ink use the same material.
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

ABWInkFlourish::ABWInkFlourish()
{
    PrimaryActorTick.bCanEverTick = true;
    bReplicates = false;
    RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Spell punctuation"));
    Ink = CreateDefaultSubobject<UInstancedStaticMeshComponent>(TEXT("Violet or turquoise ink pearls"));
    Orbit = CreateDefaultSubobject<UInstancedStaticMeshComponent>(TEXT("Gilt pen strokes"));
    Ink->SetupAttachment(RootComponent);
    SetShapeDefaults(Ink, BWArt::EShape::Sphere);
    Ink->SetCastShadow(false);
    Orbit->SetupAttachment(RootComponent);
    SetShapeDefaults(Orbit, BWArt::EShape::Block);
    Orbit->SetCastShadow(false);

    Mark = CreateDefaultSubobject<UTextRenderComponent>(TEXT("Margin annotation"));
    Mark->SetupAttachment(RootComponent);
    Mark->SetHorizontalAlignment(EHTA_Center);
    Mark->SetVerticalAlignment(EVRTA_TextCenter);
    Mark->SetCastShadow(false);
    Mark->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Mark->SetCanEverAffectNavigation(false);
    Sound = CreateDefaultSubobject<UAudioComponent>(TEXT("Quill chime"));
    Sound->SetupAttachment(RootComponent);
    Sound->bAutoActivate = false;
}

void ABWInkFlourish::Play(UWorld* World, const FVector& Where, int32 House, EBWInkCue Cue, bool bHear)
{
    if (!World || World->GetNetMode() == NM_DedicatedServer) return;
    FActorSpawnParameters Spawn;
    Spawn.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
    if (ABWInkFlourish* Effect = World->SpawnActor<ABWInkFlourish>(ABWInkFlourish::StaticClass(),
        Where, FRotator::ZeroRotator, Spawn))
    {
        Effect->Start(House, Cue, bHear);
    }
}

void ABWInkFlourish::Start(int32 House, EBWInkCue Cue, bool bHear)
{
    Accent = Cue;
    const FInkAccent& Style = GetAccent(Cue);
    BWArt::Tint(Ink, House == 1 ? FColor(78, 220, 255) : FColor(195, 126, 255));
    BWArt::Tint(Orbit, Cue == EBWInkCue::Rebind ? FColor(255, 201, 74) : FColor(253, 239, 185));
    for (int32 I = 0; I < Style.Drops; ++I) Ink->AddInstance(FTransform::Identity);
    for (int32 I = 0; I < Style.Dashes; ++I) Orbit->AddInstance(FTransform::Identity);
    Mark->SetVisibility(Style.GlyphSize > 0.f);
    if (Style.GlyphSize > 0.f)
    {
        Mark->SetText(FText::FromString(Style.Glyph));
        Mark->SetTextRenderColor(FColor(255, 231, 143));
        Mark->SetWorldSize(Style.GlyphSize);
    }
    if (bHear)
    {
        const TArray<int16>& Clip = Chime(Cue);
        Voice = NewObject<USoundWaveProcedural>(this);
        Voice->SetSampleRate(AudioRate);
        Voice->NumChannels = 1;
        Voice->Duration = float(Clip.Num()) / AudioRate;
        Voice->bLooping = false;
        Voice->QueueAudio(reinterpret_cast<const uint8*>(Clip.GetData()), Clip.Num() * sizeof(int16));
        Sound->SetSound(Voice);
        Sound->SetVolumeMultiplier(.55f);
        Sound->Play();
    }
    Animate();
    SetLifeSpan(FlourishTime);
}

void ABWInkFlourish::Tick(float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);
    Age += DeltaSeconds;
    Animate();
}

void ABWInkFlourish::Animate()
{
    const FInkAccent& Style = GetAccent(Accent);
    const float T = FMath::Clamp(Age / FlourishTime, 0.f, 1.f);
    const float Travel = 1.f - FMath::Square(1.f - T);
    const float Fade = 1.f - T;
    for (int32 I = 0; I < Ink->GetInstanceCount(); ++I)
    {
        const float Angle = I * 2.39996f + .6f * Travel;
        const float Radius = Style.Radius * (.48f + (I % 4) * .16f) * Travel;
        const FVector Position(FMath::Cos(Angle) * Radius, FMath::Sin(Angle) * Radius,
            Style.Radius * ((.4f + .19f * (I % 3)) * Travel - .57f * T * T));
        const float Size = (.038f + .014f * (I % 3)) * Fade;
        const FRotator Tilt(20.f + 95.f * T, FMath::RadiansToDegrees(Angle), 0.f);
        Ink->UpdateInstanceTransform(I, FTransform(Tilt, Position, FVector(1.55f, 1.f, 1.f) * Size),
            false, I + 1 == Ink->GetInstanceCount());
    }

    // A tilted, broken ellipse reads like a single calligraphic stroke in space.
    const float Radius = Style.Radius * (.12f + .88f * Travel);
    for (int32 I = 0; I < Orbit->GetInstanceCount(); ++I)
    {
        const float Angle = (2.f * PI * I) / Style.Dashes + .56f * Travel;
        const float X = FMath::Cos(Angle), Y = FMath::Sin(Angle);
        const FVector Position(X * Radius, Y * Radius * .78f, Y * Radius * .64f);
        const FRotator Tangent = FVector(-Y, X * .78f, X * .64f).Rotation();
        const FVector Size(2.f * PI * Radius / Style.Dashes * .78f * Fade / 100.f, .019f * Fade, .019f * Fade);
        Orbit->UpdateInstanceTransform(I, FTransform(Tangent, Position, Size), false, I + 1 == Orbit->GetInstanceCount());
    }

    if (Style.GlyphSize > 0.f)
    {
        Mark->SetRelativeLocation(FVector(0.f, 0.f, Style.GlyphSize * (.4f + Travel)));
        Mark->SetRelativeScale3D(FVector(FMath::Min(1.f, .62f + 3.f * T) * FMath::Min(1.f, Fade * 4.f)));
        if (const APlayerController* PC = GetWorld()->GetFirstPlayerController())
        {
            FVector Eye;
            FRotator Look;
            PC->GetPlayerViewPoint(Eye, Look);
            Mark->SetWorldRotation((Eye - Mark->GetComponentLocation()).Rotation());
        }
    }
}

void ABWInkFlourish::EndPlay(const EEndPlayReason::Type Reason)
{
    if (Sound) Sound->Stop();
    Super::EndPlay(Reason);
}
