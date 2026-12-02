#pragma once

#include "CoreMinimal.h"
#include "Engine/TimerHandle.h"
#include "GameFramework/GameModeBase.h"
#include "BWGameMode.generated.h"

class ABWCampus;
class ABWCharacter;
class ABWPlayerState;

UCLASS()
class BOOKWARFARE_API ABWGameMode : public AGameModeBase
{
    GENERATED_BODY()
public:
    ABWGameMode();
    virtual void InitGame(const FString& MapName, const FString& Options, FString& ErrorMessage) override;
    virtual void InitGameState() override;
    virtual void StartPlay() override;
    virtual void PreLogin(const FString& Options, const FString& Address, const FUniqueNetIdRepl& UniqueId,
        FString& ErrorMessage) override;
    virtual APlayerController* Login(UPlayer* NewPlayer, ENetRole InRemoteRole, const FString& Portal,
        const FString& Options, const FUniqueNetIdRepl& UniqueId, FString& ErrorMessage) override;
    void SetLobbyReady(APlayerController* Player, bool bReady);
    void ReportDuelSurvey(APlayerController* Player, ABWCampus* Campus, int32 LoadSerial, bool bLoaded);
    virtual void RestartPlayer(AController* Player) override;
    virtual void PostLogin(APlayerController* NewPlayer) override;
    virtual void Logout(AController* Exiting) override;
    bool HitBook(ABWCharacter* Shooter, ABWCharacter* Target);
    bool IsPlayActive() const;
    bool FindCampusArrival(const FVector& NearLocation, AActor* Ignore, FTransform& Out);
    bool RegroupMascot(ABWCharacter* Book, const FVector& NearLocation);

private:
    UPROPERTY() TObjectPtr<ABWCampus> ActiveCampus;
    FTimerHandle Clock;
    enum class EPlaylist { FrontEnd, Team, Duel, DuelPractice };
    EPlaylist Playlist = EPlaylist::FrontEnd;
    bool IsDuelPlaylist() const;
    bool LoadCampus();
    FString DuelJoinError() const;
    void OpenDuelLobby(const FString& Notice, AController* Leaving = nullptr, bool bDiscardSurvey = false);
    void RefreshDuelLobby(AController* Leaving = nullptr);
    void FinishDuelPreparation(int32 Humans, int32 Bots);
    TSet<TWeakObjectPtr<APlayerController>> ConfirmedDuelPlayers;
    double DuelLoadDeadline = 0;
    void ResetLobbyReady(AController* Leaving = nullptr);
    int32 LastLobbySeats = INDEX_NONE;
    int32 LastLobbyReady = INDEX_NONE;
    int32 SpawnSerial = 0;
    bool bCampusReady = false;
    bool bRecordedFirstKill = false;
    bool bAnnouncedReadingPeriod = false;

    void BalanceRoster();
    void AssignHouse(ABWPlayerState* Reader) const;
    void StartRound();
    void EndRound();
    void Refresh();
    FVector ArrivalFocus(AController* Reader) const;
    bool PlaceOnCampus(ABWCharacter* Book);
    void OpenEdition(ABWCharacter* Book, bool bFreshArrival = true);
};
