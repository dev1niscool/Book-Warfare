#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameStateBase.h"
#include "BWGameState.generated.h"

class ABWCampus;

UCLASS()
class BOOKWARFARE_API ABWGameState : public AGameStateBase
{
    GENERATED_BODY()
public:
    UPROPERTY(ReplicatedUsing=OnRep_TeamScores) int32 RiverKills = 0;
    UPROPERTY(ReplicatedUsing=OnRep_TeamScores) int32 QuadKills = 0;
    UPROPERTY(Replicated) bool bLobby = true;
    UPROPERTY(Replicated) bool bDuel = false;
    UPROPERTY(Replicated) bool bPreparingDuel = false;
    UPROPERTY(Replicated) TObjectPtr<ABWCampus> PreparingCampus;
    UPROPERTY(Replicated) bool bPracticeDuel = false;
    UPROPERTY(Replicated) int32 KillTarget = 25;
    UPROPERTY(Replicated) float LobbyStartsAt = 0;
    UPROPERTY(Replicated) int32 RoundNumber = 0;
    UPROPERTY(Replicated) int32 WinningHouse = INDEX_NONE;
    UPROPERTY(Replicated) int32 DuelLoadSerial = 0;
    UPROPERTY(Replicated) float PhaseEndsAt = 0.0f;
    UPROPERTY(Replicated) bool bIntermission = true;
    UPROPERTY(Replicated) FString LastBulletin;
    UPROPERTY(Replicated) TArray<FString> RecentEliminations;
    UPROPERTY(Replicated) int32 EventId = 0;

    virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

private:
    UFUNCTION() void OnRep_TeamScores();
    bool bLoggedReceivedScore = false;
};
