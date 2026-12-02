#pragma once

#include "CoreMinimal.h"
#include "Engine/NetSerialization.h"
#include "GameFramework/Character.h"
#include "BWCharacter.generated.h"

class UCameraComponent;
class USceneComponent;
class UStaticMeshComponent;

UCLASS()
class BOOKWARFARE_API ABWCharacter : public ACharacter
{
    GENERATED_BODY()

public:
    ABWCharacter();
    static constexpr float StampRange = 4000.f;
    void TryStamp();
    virtual FVector GetPawnViewLocation() const override;
    virtual void SetupPlayerInputComponent(UInputComponent* Input) override;
    virtual void Tick(float DeltaSeconds) override;

protected:
    virtual void BeginPlay() override;

private:
    void MoveForward(float Axis);
    void MoveRight(float Axis);
    void BeginSprint();
    void EndSprint();
    void SetSprint(bool bSprint);
    void ResolveStamp(const FVector& Direction);
    void UpdateLivery();
    UFUNCTION(Server, Reliable) void ServerSetSprint(bool bSprint);
    UFUNCTION(Server, Unreliable) void ServerTryStamp(FVector_NetQuantizeNormal Direction);
    UFUNCTION(NetMulticast, Unreliable) void MulticastStamp(FVector_NetQuantize End, uint8 Result);

    UPROPERTY() TObjectPtr<UCameraComponent> Camera;
    UPROPERTY() TObjectPtr<USceneComponent> Hand;
    UPROPERTY() TObjectPtr<USceneComponent> Uniform;
    UPROPERTY() TArray<TObjectPtr<UStaticMeshComponent>> HouseTrim;
    UPROPERTY() TArray<TObjectPtr<UStaticMeshComponent>> Parchment;
    UPROPERTY() TArray<TObjectPtr<UStaticMeshComponent>> Lacquer;
    UPROPERTY() TArray<TObjectPtr<UStaticMeshComponent>> Wood;
    UPROPERTY() TArray<TObjectPtr<UStaticMeshComponent>> Brass;
    UPROPERTY() TArray<TObjectPtr<UStaticMeshComponent>> Leather;
    int32 PaintedHouse = INDEX_NONE;
    double LastAuthorityStamp = -100.0;
    double LastLocalStamp = -100.0;
    float StepPhase = 0.f;
    float HandPress = 0.f;
};
