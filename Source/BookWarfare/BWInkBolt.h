#pragma once

#include "CoreMinimal.h"
#include "Engine/NetSerialization.h"
#include "GameFramework/Actor.h"
#include "BWInkBolt.generated.h"

class USceneComponent;
class UStaticMeshComponent;

// One replicated launch describes the straight, finite flight on every machine.
// Only the authority sweeps the traveled segment and settles the result.
USTRUCT()
struct FBWInkFlight
{
    GENERATED_BODY()
    UPROPERTY() FVector_NetQuantize10 Origin = FVector::ZeroVector;
    UPROPERTY() FVector_NetQuantizeNormal Heading = FVector::ForwardVector;
    UPROPERTY() float StartTime = -1.f;
    UPROPERTY() uint8 House = 0;
};

UCLASS(NotPlaceable)
class BOOKWARFARE_API ABWInkBolt : public AActor
{
    GENERATED_BODY()
public:
    ABWInkBolt();
    void Launch(const FVector& Origin,const FVector& Direction,int32 House);
    virtual void Tick(float DeltaSeconds) override;
    virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

private:
    UFUNCTION() void OnRep_Flight();
    bool SweepTo(const FVector& Destination);
    float CurrentAge() const;

    UPROPERTY(ReplicatedUsing=OnRep_Flight) FBWInkFlight Flight;
    UPROPERTY() TObjectPtr<USceneComponent> Swirl;
    UPROPERTY() TArray<TObjectPtr<UStaticMeshComponent>> Droplets;
    UPROPERTY() TArray<TObjectPtr<UStaticMeshComponent>> Flecks;
};
