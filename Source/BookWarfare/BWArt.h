// Original geometric prop art and the short-lived paper flourish for a stamp.
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "BWArt.generated.h"

class UAudioComponent;
class UInstancedStaticMeshComponent;
class USceneComponent;
class USoundWaveProcedural;
class UStaticMeshComponent;

namespace BWArt
{
    enum class EShape : uint8 { Block, Sphere, Cylinder, Cone };
    // Called from an actor's constructor. Size is the full extent in centimetres.
    UStaticMeshComponent* Shape(AActor* Owner, FName Name, EShape Kind, USceneComponent* Parent,
        FVector Position, FVector Size, FRotator Rotation = FRotator::ZeroRotator);
    void Tint(UStaticMeshComponent* Part, FColor Color);
    FColor HouseColor(int32 House);
}

UCLASS(NotPlaceable, Transient)
class BOOKWARFARE_API ABWStampEffect : public AActor
{
    GENERATED_BODY()
public:
    ABWStampEffect();
    // The entry point is cosmetic. A result of 0 = dry stamp, 1 = return, 2 = first edition.
    void Start(const FVector& From, const FVector& To, uint8 Result, int32 House, bool bHearStamp);
    virtual void Tick(float DeltaSeconds) override;
    virtual void EndPlay(const EEndPlayReason::Type Reason) override;
private:
    UPROPERTY() TObjectPtr<UInstancedStaticMeshComponent> Tickets;
    UPROPERTY() TObjectPtr<UInstancedStaticMeshComponent> Foil;
    UPROPERTY() TObjectPtr<UAudioComponent> Sound;
    UPROPERTY(Transient) TObjectPtr<USoundWaveProcedural> Voice;
    FVector OriginOffset = FVector::ZeroVector;
    float Age = 0.f;
    uint8 StampResult = 0;
};
