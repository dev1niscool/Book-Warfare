#pragma once

#include "CoreMinimal.h"
#include "GameFramework/PlayerState.h"
#include "BWContestRules.h"
#include "BWPlayerState.generated.h"

UCLASS()
class BOOKWARFARE_API ABWPlayerState : public APlayerState
{
    GENERATED_BODY()
public:
    UPROPERTY(Replicated) bool bLobbyReady = false;
    UPROPERTY(Replicated) int32 House = INDEX_NONE;
    UPROPERTY(Replicated) int32 Streak = 0;
    UPROPERTY(Replicated) int32 Kills = 0;
    UPROPERTY(Replicated) int32 Deaths = 0;
    UPROPERTY(Replicated) int32 Pages = BWContest::MaxPages;
    UPROPERTY(Replicated) float RespawnAt = 0.f;
    double ShieldUntil = 0;
    virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
};
