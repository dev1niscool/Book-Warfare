#pragma once

#include "CoreMinimal.h"
#include "Engine/NetSerialization.h"
#include "GameFramework/Actor.h"
#include "BWBook.generated.h"

class USceneComponent;
class USphereComponent;
class UPointLightComponent;
class UStaticMeshComponent;

USTRUCT()
struct FBWBookReturn
{
    GENERATED_BODY()
    UPROPERTY() FVector_NetQuantize10 Center = FVector::ZeroVector;
    UPROPERTY() int32 Edition = 0;
    UPROPERTY() uint8 Binding = 0;
    UPROPERTY() bool bFirstEdition = false;
    UPROPERTY() bool bAvailable = false;
};

UCLASS()
class BOOKWARFARE_API ABWBook : public AActor
{
    GENERATED_BODY()
public:
    ABWBook();
    virtual void Tick(float DeltaSeconds) override;
    virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& Props) const override;
    bool IsAvailable() const { return Return.bAvailable; }
    bool IsSpecial() const { return Return.bFirstEdition; }
    FVector GetAimPoint() const { return GetActorLocation(); }
    FString GetMascotName() const;
    void ResetBook(const FVector& NewPosition, bool bIsSpecial);
    bool ClaimOnce();

protected:
    virtual void BeginPlay() override;

private:
    UPROPERTY(ReplicatedUsing=OnRep_Return) FBWBookReturn Return;
    UFUNCTION() void OnRep_Return();

    UPROPERTY() TObjectPtr<USphereComponent> Target;
    UPROPERTY() TObjectPtr<USceneComponent> Display;
    UPROPERTY() TObjectPtr<UPointLightComponent> PaperGlow;
    UPROPERTY() TObjectPtr<USceneComponent> LeftLeaf;
    UPROPERTY() TObjectPtr<USceneComponent> RightLeaf;
    UPROPERTY() TArray<TObjectPtr<UStaticMeshComponent>> Covers;
    UPROPERTY() TArray<TObjectPtr<UStaticMeshComponent>> Pages;
    UPROPERTY() TArray<TObjectPtr<UStaticMeshComponent>> Gilt;
    UPROPERTY() TArray<TObjectPtr<UStaticMeshComponent>> Ink;
    UPROPERTY() TArray<TObjectPtr<UStaticMeshComponent>> Eyes;
    UPROPERTY() TArray<TObjectPtr<UStaticMeshComponent>> Ribbons;
    UPROPERTY() TArray<TObjectPtr<UStaticMeshComponent>> Crown;
    bool bAppearanceReady = false;
    float Age = 0.f;
};
