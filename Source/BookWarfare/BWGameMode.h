#pragma once

#include "CoreMinimal.h"
#include "Engine/TimerHandle.h"
#include "GameFramework/GameModeBase.h"
#include "BWGameMode.generated.h"

class ABWCharacter;
class ABWPlayerState;

UCLASS()
class BOOKWARFARE_API ABWGameMode : public AGameModeBase
{
    GENERATED_BODY()
public:
    ABWGameMode();
    virtual void InitGame(const FString& MapName, const FString& Options, FString& ErrorMessage) override;
    virtual void StartPlay() override;
    virtual void RestartPlayer(AController* Player) override;
    virtual void PostLogin(APlayerController* NewPlayer) override;
    virtual void Logout(AController* Exiting) override;
    bool HitBook(ABWCharacter* Shooter, ABWCharacter* Target);
    bool IsPlayActive() const;

private:
    FTimerHandle Clock;
    int32 SpawnSerial = 0;
    bool bCampusReady = false;
    bool bRecordedFirstKill = false;
    bool bAnnouncedReadingPeriod = false;

    void BalanceRoster();
    void AssignHouse(ABWPlayerState* Reader) const;
    void StartRound();
    void EndRound();
    void Refresh();
    FTransform NextStart();
    void PlaceOnField(ABWCharacter* Book);
    void OpenEdition(ABWCharacter* Book);
};
