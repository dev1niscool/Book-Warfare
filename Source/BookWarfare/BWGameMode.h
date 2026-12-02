#pragma once

#include "CoreMinimal.h"
#include "Engine/TimerHandle.h"
#include "GameFramework/GameModeBase.h"
#include "BWGameMode.generated.h"

class ABWBook;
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
    bool ClaimBook(ABWCharacter* Reader, ABWBook* Book);
    bool IsPlayActive() const;
    const TArray<TObjectPtr<ABWBook>>& GetBooks() const { return Books; }

private:
    UPROPERTY() TArray<TObjectPtr<ABWBook>> Books;
    TArray<double> AvailableAt;
    TArray<int32> Editions;
    FTimerHandle Clock;
    int32 SpawnSerial = 0;
    bool bCampusReady = false;
    bool bRecordedFirstStamp = false;
    double NextRecovery = 0;

    void BalanceRoster();
    void AssignHouse(ABWPlayerState* Reader) const;
    void StartRound();
    void EndRound();
    void Refresh();
    void ReturnBook(int32 Slot);
    FTransform NextStart();
};
