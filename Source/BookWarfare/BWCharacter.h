#pragma once

#include "CoreMinimal.h"
#include "Engine/NetSerialization.h"
#include "GameFramework/Character.h"
#include "BWTravelRules.h"
#include "BWCharacter.generated.h"

class UCameraComponent;
class USceneComponent;
class USphereComponent;
class UStaticMeshComponent;
enum class EBWInkCue : uint8;

UCLASS()
class BOOKWARFARE_API ABWCharacter : public ACharacter
{
    GENERATED_BODY()

public:
    ABWCharacter();
    static constexpr float BoltSpeed = 1850.f;
    static constexpr float BoltLifetime = 2.4f;
    static constexpr float CastRange = BoltSpeed * BoltLifetime;
    static constexpr float FireInterval = .38f;
    static constexpr float ScooterSpeed = 1600.f;

    void TryFire();
    bool IsInPlay() const { return (DuelFlags & BWTravel::Active) != 0; }
    bool IsProtected() const { return (DuelFlags & BWTravel::Protected) != 0; }
    bool IsRidingScooter() const { return (DuelFlags & BWTravel::Riding) != 0; }
    bool CanCastInk() const { return BWTravel::CanCast(DuelFlags); }
    void ToggleScooter();
    void SetRidingScooter(bool bRide);
    void SetDuelState(bool bActive, bool bProtected);
    FVector GetAimPoint() const;
    void PlayInkCue(FVector Where, EBWInkCue Cue);
    virtual FVector GetPawnViewLocation() const override;
    virtual void SetupPlayerInputComponent(UInputComponent* Input) override;
    virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
    virtual void Tick(float DeltaSeconds) override;

protected:
    virtual void BeginPlay() override;
    virtual void UnPossessed() override;

private:
    void MoveForward(float Axis);
    void MoveRight(float Axis);
    void BeginSprint();
    void EndSprint();
    void SetSprint(bool bSprint);
    void ApplyTravelMode();
    void BeginCasting();
    void EndCasting();
    void CastInk(const FVector& Direction);
    void UpdateAppearance();

    UFUNCTION(Server, Reliable) void ServerSetSprint(bool bSprint);
    UFUNCTION(Server, Reliable) void ServerToggleScooter();
    UFUNCTION(Client, Reliable) void ClientAcknowledgeScooter();
    UFUNCTION(Server, Unreliable) void ServerTryFire(FVector_NetQuantizeNormal Direction);
    UFUNCTION(NetMulticast, Unreliable) void MulticastInkCue(FVector_NetQuantize Where, uint8 Cue, uint8 House);
    UFUNCTION() void OnRep_DuelState();

    UPROPERTY(ReplicatedUsing=OnRep_DuelState) uint8 DuelFlags = 1;
    UPROPERTY() TObjectPtr<UCameraComponent> Camera;
    UPROPERTY() TObjectPtr<USphereComponent> BookTarget;
    UPROPERTY() TObjectPtr<USceneComponent> Quill;
    UPROPERTY() TObjectPtr<USceneComponent> Scooter;
    UPROPERTY() TObjectPtr<USceneComponent> FrontWheel;
    UPROPERTY() TObjectPtr<USceneComponent> RearWheel;
    UPROPERTY() TObjectPtr<USceneComponent> Book;
    UPROPERTY() TObjectPtr<USceneComponent> LeftLeaf;
    UPROPERTY() TObjectPtr<USceneComponent> RightLeaf;
    UPROPERTY() TArray<TObjectPtr<UStaticMeshComponent>> Covers;
    UPROPERTY() TArray<TObjectPtr<UStaticMeshComponent>> Paper;
    UPROPERTY() TArray<TObjectPtr<UStaticMeshComponent>> Ink;
    UPROPERTY() TArray<TObjectPtr<UStaticMeshComponent>> Gilt;
    UPROPERTY() TArray<TObjectPtr<UStaticMeshComponent>> Eyes;
    UPROPERTY() TArray<TObjectPtr<UStaticMeshComponent>> Tabs;
    UPROPERTY() TArray<TObjectPtr<UStaticMeshComponent>> RiverSeal;
    UPROPERTY() TArray<TObjectPtr<UStaticMeshComponent>> QuadSeal;
    bool bHoldingFire = false;
    bool bSprinting = false;
    bool bScooterInputPending = false;
    float WheelPitch = 0.f;
    int32 PaintedHouse = INDEX_NONE;
    int32 VisibleTabs = INDEX_NONE;
    bool bPaintedWard = false;
    double LastAuthorityCast = -100.0;
    double LastLocalCast = -100.0;
    float FloatPhase = 0.f;
    float QuillDip = 0.f;
};
