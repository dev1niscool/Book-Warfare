#include "BWGameMode.h"

#include "BWBotController.h"
#include "BWCampus.h"
#include "BWCharacter.h"
#include "BWDuelRules.h"
#include "BWGameState.h"
#include "BWInkBolt.h"
#include "BWPlayerState.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"

FString ABWGameMode::DuelJoinError() const
{
    if (!IsDuelPlaylist()) return {};
    const ABWGameState* State = GetGameState<ABWGameState>();
    if (State && !State->bLobby) return TEXT("Duel already in progress");
    int32 Humans = 0;
    for (FConstPlayerControllerIterator It = GetWorld()->GetPlayerControllerIterator(); It; ++It)
        if (IsValid(It->Get()) && !It->Get()->IsActorBeingDestroyed()) ++Humans;
    const int32 Occupied = Humans + (Playlist == EPlaylist::DuelPractice ? 1 : 0);
    return BWDuel::CanJoin(Occupied, true) ? FString() : FString(TEXT("Duel room is full"));
}

void ABWGameMode::PreLogin(const FString& Options, const FString& Address, const FUniqueNetIdRepl& UniqueId, FString& ErrorMessage)
{
    Super::PreLogin(Options, Address, UniqueId, ErrorMessage);
    if (!ErrorMessage.IsEmpty()) return;
    ErrorMessage = DuelJoinError();
    if (!ErrorMessage.IsEmpty()) UE_LOG(LogTemp, Display, TEXT("BookWarfare: duel join refused (%s)"), *ErrorMessage);
}

APlayerController* ABWGameMode::Login(UPlayer* NewPlayer, ENetRole InRemoteRole, const FString& Portal,
    const FString& Options, const FUniqueNetIdRepl& UniqueId, FString& ErrorMessage)
{
    // Two connections can complete PreLogin before either gets a seat. Login is the commit point.
    ErrorMessage = DuelJoinError();
    if (!ErrorMessage.IsEmpty())
    {
        UE_LOG(LogTemp, Display, TEXT("BookWarfare: duel join refused (%s)"), *ErrorMessage);
        return nullptr;
    }
    return Super::Login(NewPlayer, InRemoteRole, Portal, Options, UniqueId, ErrorMessage);
}

void ABWGameMode::ResetLobbyReady(AController* Leaving)
{
    for (FConstControllerIterator It = GetWorld()->GetControllerIterator(); It; ++It)
    {
        AController* Controller = It->Get();
        if (Controller && Controller != Leaving)
            if (ABWPlayerState* PS = Controller->GetPlayerState<ABWPlayerState>())
            {
                PS->bLobbyReady = PS->IsABot() && Playlist == EPlaylist::DuelPractice;
                PS->ForceNetUpdate();
            }
    }
}

void ABWGameMode::OpenDuelLobby(const FString& Notice, AController* Leaving)
{
    ABWGameState* State = GetGameState<ABWGameState>();
    if (!State) return;
    const bool bCountdown = State->LobbyStartsAt > 0;
    State->bLobby = true;
    State->bPreparingDuel = false;
    State->PreparingCampus = nullptr;
    ConfirmedDuelPlayers.Reset();
    DuelLoadDeadline = 0;
    State->bIntermission = true;
    State->PhaseEndsAt = 0;
    State->LobbyStartsAt = 0;
    State->LastBulletin = Notice;
    if (Leaving) State->WinningHouse = INDEX_NONE;
    bCampusReady = false;
    for (TActorIterator<ABWInkBolt> It(GetWorld()); It; ++It) It->Destroy();
    for (FConstControllerIterator It = GetWorld()->GetControllerIterator(); It; ++It)
    {
        AController* Controller = It->Get();
        if (!Controller || Controller == Leaving) continue;
        if (ABWCharacter* Book = Cast<ABWCharacter>(Controller->GetPawn()))
        {
            Controller->UnPossess();
            Book->Destroy();
        }
    }
    if (IsValid(ActiveCampus)) ActiveCampus->Destroy();
    ActiveCampus = nullptr;
    ResetLobbyReady(Leaving);
    LastLobbySeats = LastLobbyReady = INDEX_NONE;
    State->ForceNetUpdate();
    if (bCountdown) UE_LOG(LogTemp, Display, TEXT("BookWarfare: duel countdown cancelled"));
    UE_LOG(LogTemp, Display, TEXT("BookWarfare: duel lobby opened"));
    RefreshDuelLobby(Leaving);
}

void ABWGameMode::SetLobbyReady(APlayerController* Player, bool bReady)
{
    ABWGameState* State = GetGameState<ABWGameState>();
    if (!IsDuelPlaylist() || !State || !State->bLobby || !IsValid(Player) || Player->IsActorBeingDestroyed()) return;
    ABWPlayerState* PS = Player->GetPlayerState<ABWPlayerState>();
    if (!PS || PS->House == INDEX_NONE || PS->bLobbyReady == bReady) return;
    PS->bLobbyReady = bReady;
    PS->ForceNetUpdate();
    RefreshDuelLobby();
}

void ABWGameMode::SelectDuelVenue(APlayerController* Player, int32 Direction)
{
    ABWGameState* State = GetGameState<ABWGameState>();
    const int32 Count = ABWCampus::GetVenues().Num();
    if (!State || !State->bDuel || !State->bLobby || State->bPreparingDuel || !IsValid(Player) || !Player->IsLocalController() ||
        (Direction != -1 && Direction != 1) || Count < 2) return;
    State->VenueIndex = (State->VenueIndex + Direction + Count) % Count;
    State->LastBulletin = TEXT("Field changed. Ready up for the new field.");
    ResetLobbyReady();
    State->ForceNetUpdate();
    RefreshDuelLobby();
}

void ABWGameMode::RefreshDuelLobby(AController* Leaving)
{
    ABWGameState* State = GetGameState<ABWGameState>();
    if (!State || !State->bLobby || !State->bDuel) return;
    int32 Humans = 0, Bots = 0, Ready = 0;
    for (FConstControllerIterator It = GetWorld()->GetControllerIterator(); It; ++It)
    {
        AController* C = It->Get();
        if (!IsValid(C) || C == Leaving || C->IsActorBeingDestroyed()) continue;
        const ABWPlayerState* PS = C->GetPlayerState<ABWPlayerState>();
        if (!PS || PS->House == INDEX_NONE) continue;
        if (C->IsPlayerController()) ++Humans;
        else if (State->bPracticeDuel && C->IsA<ABWBotController>()) ++Bots;
        else continue;
        if (PS->bLobbyReady) ++Ready;
    }
    const int32 Seats = Humans + Bots;
    if (Seats != LastLobbySeats || Ready != LastLobbyReady)
    {
        LastLobbySeats = Seats;
        LastLobbyReady = Ready;
        UE_LOG(LogTemp, Display, TEXT("BookWarfare: duel seats %d/2, ready %d/2"), Seats, Ready);
    }
    if (State->bPreparingDuel)
    {
        if (!BWDuel::AllReady(Seats, Ready))
        {
            OpenDuelLobby(TEXT("The duel was cancelled. Ready up to start again."), Leaving);
            return;
        }
        switch (BWDuel::LoadDecision(Humans, ConfirmedDuelPlayers.Num(), FPlatformTime::Seconds() >= DuelLoadDeadline))
        {
        case BWDuel::ELoadAction::Start: FinishDuelPreparation(Humans, Bots); break;
        case BWDuel::ELoadAction::Abort: OpenDuelLobby(TEXT("Campus loading timed out. Both players can ready up to retry.")); break;
        default: break;
        }
        return;
    }
    const double Now = GetWorld()->GetTimeSeconds();
    const bool bCounting = State->LobbyStartsAt > 0;
    switch (BWDuel::CountdownDecision(Seats, Ready, bCounting, bCounting && Now >= State->LobbyStartsAt))
    {
    case BWDuel::ECountdownAction::Begin:
        State->LobbyStartsAt = Now + BWDuel::CountdownSeconds;
        State->LastBulletin.Reset();
        UE_LOG(LogTemp, Display, TEXT("BookWarfare: duel countdown started"));
        break;
    case BWDuel::ECountdownAction::Cancel:
        State->LobbyStartsAt = 0;
        UE_LOG(LogTemp, Display, TEXT("BookWarfare: duel countdown cancelled"));
        break;
    case BWDuel::ECountdownAction::StartRound:
        State->LobbyStartsAt = 0;
        if (LoadCampus())
        {
            State->bPreparingDuel = true;
            State->PreparingCampus = ActiveCampus;
            DuelLoadDeadline = FPlatformTime::Seconds() + BWDuel::LoadTimeoutSeconds;
            ConfirmedDuelPlayers.Reset();
        }
        else ResetLobbyReady();
        break;
    default:
        return;
    }
    State->ForceNetUpdate();
}

void ABWGameMode::ReportDuelSurvey(APlayerController* Player, ABWCampus* Campus, bool bLoaded)
{
    ABWGameState* State = GetGameState<ABWGameState>();
    if (!State || !State->bPreparingDuel || !IsValid(Campus) || ActiveCampus.Get() != Campus ||
        !IsValid(Player) || Player->IsActorBeingDestroyed()) return;
    const auto* PS = Player->GetPlayerState<ABWPlayerState>();
    if (!PS || !PS->bLobbyReady || (PS->House != 0 && PS->House != 1)) return;
    const TWeakObjectPtr<APlayerController> Seat(Player);
    if (ConfirmedDuelPlayers.Contains(Seat)) return;
    if (!bLoaded)
    {
        OpenDuelLobby(TEXT("A player could not load the campus. Check the game files and ready up again."));
        return;
    }
    ConfirmedDuelPlayers.Add(Seat);
    UE_LOG(LogTemp, Display, TEXT("BookWarfare: duel campus confirmed by %d/%d players"),
        ConfirmedDuelPlayers.Num(), State->bPracticeDuel ? 1 : BWDuel::Seats);
    RefreshDuelLobby();
}

void ABWGameMode::FinishDuelPreparation(int32 Humans, int32 Bots)
{
    ABWGameState* State = GetGameState<ABWGameState>();
    State->bPreparingDuel = false;
    State->PreparingCampus = nullptr;
    State->bLobby = false;
    ConfirmedDuelPlayers.Reset();
    StartRound();
    int32 PlayingHumans = 0, PlayingBots = 0;
    for (TActorIterator<ABWCharacter> It(GetWorld()); It; ++It)
    {
        const AController* Player = It->GetController();
        if (!Player || !It->IsInPlay()) continue;
        if (Player->IsPlayerController()) ++PlayingHumans;
        else if (Player->IsA<ABWBotController>()) ++PlayingBots;
    }
    if (PlayingHumans != Humans || PlayingBots != Bots)
    {
        UE_LOG(LogTemp, Error, TEXT("BookWarfare: duel could not place both players on the field"));
        OpenDuelLobby(TEXT("Could not place both books on the field. Choose a field and ready up again."));
        return;
    }
    UE_LOG(LogTemp, Display, TEXT("BookWarfare: duel started (%d humans, %d bots)"), PlayingHumans, PlayingBots);
}
