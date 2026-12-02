// Shared shapes and local spell feedback for the enchanted books.
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "BWArt.generated.h"

class UAudioComponent;
class UInstancedStaticMeshComponent;
class USceneComponent;
class USoundWaveProcedural;
class UStaticMeshComponent;
class UTextRenderComponent;
class UWorld;

namespace BWArt
{
    enum class EShape : uint8 { Block, Sphere, Cylinder, Cone };
    // Called from an actor's constructor. Size is the full extent in centimetres.
    UStaticMeshComponent* Shape(AActor* Owner, FName Name, EShape Kind, USceneComponent* Parent,
        FVector Position, FVector Size, FRotator Rotation = FRotator::ZeroRotator);
    void Tint(UStaticMeshComponent* Part, FColor Color);
    FColor HouseColor(int32 House);
}

UENUM()
enum class EBWInkCue : uint8
{
    Cast, Surface, Page, Rebind
};

UCLASS(NotPlaceable, Transient)
class BOOKWARFARE_API ABWInkFlourish : public AActor
{
    GENERATED_BODY()
public:
    ABWInkFlourish();
    static void Play(UWorld* World, const FVector& Where, int32 House, EBWInkCue Cue, bool bHear);
    virtual void Tick(float DeltaSeconds) override;
    virtual void EndPlay(const EEndPlayReason::Type Reason) override;
private:
    void Start(int32 House, EBWInkCue Cue, bool bHear);
    void Animate();
    UPROPERTY() TObjectPtr<UInstancedStaticMeshComponent> Ink;
    UPROPERTY() TObjectPtr<UInstancedStaticMeshComponent> Orbit;
    UPROPERTY() TObjectPtr<UTextRenderComponent> Mark;
    UPROPERTY() TObjectPtr<UAudioComponent> Sound;
    UPROPERTY(Transient) TObjectPtr<USoundWaveProcedural> Voice;
    float Age = 0.f;
    EBWInkCue Accent = EBWInkCue::Cast;
};
