#include "BWGameMode.h"
#include "BWInkBolt.h"
#include "BWMatchText.h"
#include "BWBotController.h"
#include "BWCampus.h"
#include "BWCharacter.h"
#include "BWContestRules.h"
#include "BWDuelRules.h"
#include "BWGameState.h"
#include "BWPlayerState.h"
#include "BWHUD.h"
#include "BWPlayerController.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerStart.h"
#include "Kismet/GameplayStatics.h"
#include "TimerManager.h"

ABWGameMode::ABWGameMode()
{
    GameStateClass = ABWGameState::StaticClass();
    PlayerStateClass = ABWPlayerState::StaticClass();
    PlayerControllerClass = ABWPlayerController::StaticClass();
    DefaultPawnClass = ABWCharacter::StaticClass();
    HUDClass = ABWHUD::StaticClass();
}

void ABWGameMode::InitGame(const FString& MapName, const FString& Options, FString& ErrorMessage)
{
    Super::InitGame(MapName, Options, ErrorMessage);
    const FString Requested = UGameplayStatics::ParseOption(Options, TEXT("Playlist"));
    if (Requested.Equals(TEXT("Duel"), ESearchCase::IgnoreCase)) Playlist = EPlaylist::Duel;
    else if (Requested.Equals(TEXT("DuelPractice"), ESearchCase::IgnoreCase)) Playlist = EPlaylist::DuelPractice;
    else if (Requested.Equals(TEXT("Team"), ESearchCase::IgnoreCase) || IsRunningDedicatedServer() ||
             UGameplayStatics::HasOption(Options, TEXT("listen"))) Playlist = EPlaylist::Team;
    // Engine Entry is an empty cookable map. Supply an initial login spot before
    // PostLogin and before the field actors are available for RestartPlayer.
    if (!ABWCampus::GetVenues().IsEmpty())
    {
        FActorSpawnParameters Spawn;
        Spawn.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
        GetWorld()->SpawnActor<APlayerStart>(ABWCampus::GetVenues()[0].Center + FVector(0,0,108),
            FRotator::ZeroRotator, Spawn);
    }
}

bool ABWGameMode::IsDuelPlaylist() const
{
    return Playlist == EPlaylist::Duel || Playlist == EPlaylist::DuelPractice;
}

void ABWGameMode::InitGameState()
{
    Super::InitGameState();
    ABWGameState* State = GetGameState<ABWGameState>();
    State->bDuel = IsDuelPlaylist();
    State->bPracticeDuel = Playlist == EPlaylist::DuelPractice;
    State->bLobby = Playlist != EPlaylist::Team;
    State->KillTarget = State->bDuel ? BWDuel::Target : BWContest::Target;
}

void ABWGameMode::StartPlay()
{
    Super::StartPlay();
    if (Playlist == EPlaylist::FrontEnd) return;
    if (IsDuelPlaylist())
    {
        OpenDuelLobby(TEXT(""));
        BalanceRoster();
    }
    else
    {
        if (!LoadCampus()) return;
        StartRound();
        BalanceRoster();
    }
    GetWorldTimerManager().SetTimer(Clock, this, &ABWGameMode::Refresh, .20f, true);
}

bool ABWGameMode::LoadCampus()
{
    if (bCampusReady) return true;
    FActorSpawnParameters Spawn;
    Spawn.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
    ActiveCampus = GetWorld()->SpawnActor<ABWCampus>(FVector::ZeroVector, FRotator::ZeroRotator, Spawn);
    bCampusReady = IsValid(ActiveCampus) && ActiveCampus->IsSurveyReady() && !ABWCampus::GetVenues().IsEmpty();
    if (!bCampusReady)
    {
        if (IsValid(ActiveCampus)) ActiveCampus->Destroy();
        ActiveCampus = nullptr;
        ABWGameState* State = GetGameState<ABWGameState>();
        State->LastBulletin = TEXT("Campus data could not load. Check the survey files in this build.");
        State->ForceNetUpdate();
        UE_LOG(LogTemp, Error, TEXT("BookWarfare: campus initialization failed"));
    }
    return bCampusReady;
}

void ABWGameMode::AssignHouse(ABWPlayerState* Reader) const
{
    const ABWGameState* State = GetGameState<ABWGameState>();
    if (!Reader || !State || Reader->House != INDEX_NONE) return;
    int32 Sizes[2] = {};
    for (APlayerState* Player : State->PlayerArray)
    {
        const ABWPlayerState* Other = Cast<ABWPlayerState>(Player);
        if (Other && Other != Reader && (Other->House == 0 || Other->House == 1)) ++Sizes[Other->House];
    }
    Reader->House = Sizes[0] <= Sizes[1] ? 0 : 1;
    Reader->ForceNetUpdate();
}

void ABWGameMode::PostLogin(APlayerController* NewPlayer)
{
    // PostLogin can immediately call RestartPlayer. Give a joining human the
    // less-populated human side before the engine possesses the new pawn.
    if (ABWPlayerState* Incoming = NewPlayer->GetPlayerState<ABWPlayerState>())
    {
        int32 HumanSides[2] = {};
        for (FConstPlayerControllerIterator It = GetWorld()->GetPlayerControllerIterator(); It; ++It)
        {
            const APlayerController* Other = It->Get();
            const ABWPlayerState* PS = Other ? Other->GetPlayerState<ABWPlayerState>() : nullptr;
            if (PS && PS != Incoming && !Other->IsActorBeingDestroyed() && (PS->House == 0 || PS->House == 1))
                ++HumanSides[PS->House];
        }
        Incoming->House = HumanSides[0] <= HumanSides[1] ? 0 : 1;
        Incoming->ForceNetUpdate();
    }
    Super::PostLogin(NewPlayer);
    BalanceRoster();
    if (IsDuelPlaylist() && GetGameState<ABWGameState>()->bLobby) RefreshDuelLobby();
    UE_LOG(LogTemp, Display, TEXT("BookWarfare: human joined"));
}

void ABWGameMode::Logout(AController* Exiting)
{
    const bool bHuman = Exiting && Exiting->IsPlayerController();
    Super::Logout(Exiting);
    if (GetWorld()->bIsTearingDown) return;
    if (IsDuelPlaylist() && bHuman)
        OpenDuelLobby(TEXT("Opponent left. The open seat is available."), Exiting);
    else if (bCampusReady && Playlist == EPlaylist::Team)
        GetWorldTimerManager().SetTimerForNextTick(this, &ABWGameMode::BalanceRoster);
}

void ABWGameMode::BalanceRoster()
{
    const bool bPractice = Playlist == EPlaylist::DuelPractice;
    if (GetWorld()->bIsTearingDown || (!bPractice && (Playlist != EPlaylist::Team || !bCampusReady))) return;
    int32 Humans = 0;
    int32 HumanHouses[2] = {};
    TArray<ABWPlayerState*> NewReaders;
    for (FConstPlayerControllerIterator It = GetWorld()->GetPlayerControllerIterator(); It; ++It)
    {
        if (APlayerController* Player = It->Get())
        {
            ++Humans;
            ABWPlayerState* PS = Player->GetPlayerState<ABWPlayerState>();
            if (PS && (PS->House == 0 || PS->House == 1)) ++HumanHouses[PS->House];
            else if (PS) NewReaders.Add(PS);
        }
    }
    // Distribute the human readers first. A joining reader can take a bot's roster spot.
    for (ABWPlayerState* PS : NewReaders)
    {
        PS->House = HumanHouses[0] <= HumanHouses[1] ? 0 : 1;
        ++HumanHouses[PS->House];
        PS->ForceNetUpdate();
    }
    int32 Sizes[2] = {HumanHouses[0], HumanHouses[1]};
    TArray<ABWBotController*> Bots;
    for (TActorIterator<ABWBotController> It(GetWorld()); It; ++It)
    {
        Bots.Add(*It);
        if (const auto* PS = It->GetPlayerState<ABWPlayerState>())
            if (PS->House == 0 || PS->House == 1) ++Sizes[PS->House];
    }
    const int32 Wanted = bPractice ? (Humans > 0 ? 1 : 0) : FMath::Max(0, BWContest::RosterSize - Humans);
    while (Bots.Num() > Wanted)
    {
        const int32 FullerHouse = Sizes[0] > Sizes[1] ? 0 : 1;
        int32 Index = Bots.IndexOfByPredicate([FullerHouse](const ABWBotController* Bot)
        {
            const auto* PS = Bot->GetPlayerState<ABWPlayerState>();
            return PS && PS->House == FullerHouse;
        });
        if (Index == INDEX_NONE) Index = Bots.Num() - 1;
        ABWBotController* Bot = Bots[Index];
        if (const auto* PS = Bot->GetPlayerState<ABWPlayerState>())
            if (PS->House == 0 || PS->House == 1) --Sizes[PS->House];
        if (APawn* Pawn = Bot->GetPawn()) { Bot->UnPossess(); Pawn->Destroy(); }
        Bot->Destroy();
        Bots.RemoveAtSwap(Index);
    }
    static const TCHAR* Names[] = {TEXT("Annenberg Tray"), TEXT("Quad Shuttle"), TEXT("HOLLIS Hold"), TEXT("Lamont Reserve"), TEXT("Widener Folio"), TEXT("Hollis Footnote")};
    while (Bots.Num() < Wanted)
    {
        ABWBotController* Bot = GetWorld()->SpawnActor<ABWBotController>();
        if (!Bot) break;
        ABWPlayerState* PS = Bot->GetPlayerState<ABWPlayerState>();
        if (!PS) { Bot->Destroy(); break; }
        AssignHouse(PS);
        for (const TCHAR* Name : Names)
        {
            if (!Bots.ContainsByPredicate([Name](const ABWBotController* Other)
            {
                const APlayerState* OtherState = Other->GetPlayerState<APlayerState>();
                return OtherState && OtherState->GetPlayerName() == Name;
            }))
            {
                PS->SetPlayerName(Name);
                break;
            }
        }
        PS->SetIsABot(true);
        PS->bLobbyReady = bPractice;
        PS->ForceNetUpdate();
        RestartPlayer(Bot);
        Bots.Add(Bot);
    }
    const int32 Ready = Bots.FilterByPredicate([](const ABWBotController* Bot){ return IsValid(Bot->GetPawn()); }).Num();
    UE_LOG(LogTemp, Display, TEXT("BookWarfare: %d bots ready"), Ready);
}

FTransform ABWGameMode::NextStart()
{
    const FBWVenue& Field = ABWCampus::GetVenues()[GetGameState<ABWGameState>()->VenueIndex];
    FTransform Start;
    for (int32 Attempt = 0; Attempt < 8; ++Attempt)
    {
        const double Angle = (++SpawnSerial) * 2.39996323;
        const FVector Out(FMath::Cos(Angle), FMath::Sin(Angle), 0);
        Start = FTransform((-Out).Rotation(), Field.Center + Out * (Field.Radius * .70) + FVector(0,0,108));
        bool bOccupied = false;
        for (TActorIterator<ABWCharacter> It(GetWorld()); It; ++It)
        {
            if (It->IsInPlay() && FVector::DistSquared2D(It->GetActorLocation(), Start.GetLocation()) < 160. * 160.)
            {
                bOccupied = true;
                break;
            }
        }
        if (!bOccupied) break;
    }
    return Start;
}

void ABWGameMode::PlaceOnField(ABWCharacter* Book)
{
    const FTransform Start = NextStart();
    const FRotator Rotation = Start.Rotator();
    Book->SetActorLocationAndRotation(Start.GetLocation(), Rotation, false, nullptr, ETeleportType::TeleportPhysics);
    Book->GetCharacterMovement()->StopMovementImmediately();
    if (AController* Controller = Book->GetController())
    {
        Controller->SetControlRotation(Rotation);
        if (APlayerController* PC = Cast<APlayerController>(Controller)) PC->ClientSetRotation(Rotation);
    }
    Book->ForceNetUpdate();
}

void ABWGameMode::OpenEdition(ABWCharacter* Book)
{
    if (ABWPlayerState* PS = Book->GetPlayerState<ABWPlayerState>())
    {
        PS->Pages = BWContest::MaxPages;
        PS->RespawnAt = 0;
        PS->ShieldUntil = GetWorld()->GetTimeSeconds() + BWContest::ProtectionSeconds;
        Book->SetDuelState(true, true);
        PS->ForceNetUpdate();
    }
}

void ABWGameMode::RestartPlayer(AController* Player)
{
    if (!bCampusReady || GetGameState<ABWGameState>()->bLobby || !IsValid(Player) || Player->GetPawn()) return;
    ABWPlayerState* PS = Player->GetPlayerState<ABWPlayerState>();
    if (!PS || PS->RespawnAt > GetWorld()->GetTimeSeconds()) return;
    AssignHouse(PS);
    for (int32 Attempt = 0; Attempt < 3 && !Player->GetPawn(); ++Attempt)
        RestartPlayerAtTransform(Player, NextStart());
    if (ABWCharacter* Book = Cast<ABWCharacter>(Player->GetPawn())) OpenEdition(Book);
}

void ABWGameMode::StartRound()
{
    ABWGameState* State = GetGameState<ABWGameState>();
    ++State->RoundNumber;
    if (!State->bDuel) State->VenueIndex = BWContest::Field(State->RoundNumber, ABWCampus::GetVenues().Num());
    State->RiverKills = State->QuadKills = 0;
    State->RecentEliminations.Reset();
    bAnnouncedReadingPeriod = false;
    State->WinningHouse = INDEX_NONE;
    State->bIntermission = false;
    State->PhaseEndsAt = GetWorld()->GetTimeSeconds() + (State->bDuel ? BWDuel::RoundSeconds : BWContest::RoundSeconds);
    const FBWVenue& Field = ABWCampus::GetVenues()[State->VenueIndex];
    State->LastBulletin = State->bDuel ? FString::Printf(TEXT("Duel at %s. First to %d mascot kills."), *Field.Name, State->KillTarget) :
        FString::Printf(TEXT("Housing Day draw: %s. First to %d mascot kills."), *Field.Name, State->KillTarget);
    ++State->EventId;
    SpawnSerial = 0;
    for (TActorIterator<ABWInkBolt> It(GetWorld()); It; ++It) It->Destroy();
    for (FConstControllerIterator It = GetWorld()->GetControllerIterator(); It; ++It)
    {
        AController* Controller = It->Get();
        if (!Controller || (!Controller->IsPlayerController() && !Controller->IsA<ABWBotController>())) continue;
        if (ABWPlayerState* PS = Controller->GetPlayerState<ABWPlayerState>())
        {
            PS->SetScore(0);
            PS->Kills = PS->Deaths = PS->Streak = 0;
            PS->RespawnAt = 0;
            PS->ForceNetUpdate();
        }
        if (ABWCharacter* Book = Cast<ABWCharacter>(Controller->GetPawn()))
        {
            PlaceOnField(Book);
            OpenEdition(Book);
        }
        else RestartPlayer(Controller);
    }
    State->ForceNetUpdate();
    UE_LOG(LogTemp, Display, TEXT("BookWarfare: round %d started at %s"), State->RoundNumber, *Field.Name);
}

bool ABWGameMode::IsPlayActive() const
{
    const ABWGameState* State = GetGameState<ABWGameState>();
    return bCampusReady && State && !State->bLobby && !State->bIntermission && GetWorld()->GetTimeSeconds() < State->PhaseEndsAt;
}

bool ABWGameMode::HitBook(ABWCharacter* Shooter, ABWCharacter* Target)
{
    if (!IsValid(Shooter) || !IsValid(Target) || Shooter == Target || !Shooter->GetController() || !Target->GetController())
        return false;
    ABWPlayerState* Attacker = Shooter->GetPlayerState<ABWPlayerState>();
    ABWPlayerState* Defender = Target->GetPlayerState<ABWPlayerState>();
    if (!Attacker || !Defender || Attacker->House < 0 || Attacker->House > 1 || Defender->House < 0 || Defender->House > 1)
        return false;

    const auto Hit = BWContest::ResolveHit(Defender->Pages, Attacker->House != Defender->House, Target->IsProtected(),
                                           Target->IsInPlay() && IsPlayActive());
    if (!Hit.Accepted) return false;
    Defender->Pages = Hit.Pages;
    Defender->ForceNetUpdate();
    if (!Hit.Kill) return true;

    ++Defender->Deaths;
    Defender->Streak = 0;
    Defender->ShieldUntil = 0;
    Defender->RespawnAt = GetWorld()->GetTimeSeconds() + BWContest::RespawnSeconds;
    Target->SetDuelState(false, false);

    ++Attacker->Kills;
    // A bolt already in flight can earn a trade after its caster has been knocked out.
    if (Shooter->IsInPlay()) ++Attacker->Streak;
    Attacker->SetScore(Attacker->Kills);
    Attacker->ForceNetUpdate();

    ABWGameState* State = GetGameState<ABWGameState>();
    int32& TeamKills = Attacker->House == 0 ? State->RiverKills : State->QuadKills;
    ++TeamKills;
    if (State->RecentEliminations.Num() >= 4) State->RecentEliminations.RemoveAt(0);
    State->RecentEliminations.Add(FString::Printf(TEXT("%s  inked  %s"), *Attacker->GetPlayerName(), *Defender->GetPlayerName()));
    if (BWContest::IsMilestone(Attacker->Streak))
    {
        State->LastBulletin = FString::Printf(TEXT("%s  /  %s  /  %d-kill streak"),
            *Attacker->GetPlayerName(), *BWMatchText::Streak(Attacker->Streak), Attacker->Streak);
        ++State->EventId;
    }
    if (!bRecordedFirstKill)
    {
        bRecordedFirstKill = true;
        UE_LOG(LogTemp, Display, TEXT("BookWarfare: first mascot kill (%s vs %s)"), *Attacker->GetPlayerName(), *Defender->GetPlayerName());
    }
    if (TeamKills >= State->KillTarget) EndRound();
    State->ForceNetUpdate();
    return true;
}

void ABWGameMode::EndRound()
{
    ABWGameState* State = GetGameState<ABWGameState>();
    if (State->bIntermission) return;
    State->WinningHouse = BWContest::Winner(State->RiverKills, State->QuadKills);
    State->bIntermission = true;
    State->PhaseEndsAt = GetWorld()->GetTimeSeconds() + BWContest::RecessSeconds;
    if (State->bDuel)
    {
        const bool bTie = State->WinningHouse == INDEX_NONE;
        FString Winner = bTie ? TEXT("Draw") : BWMatchText::Team(State->WinningHouse);
        for (const APlayerState* Player : State->PlayerArray)
        {
            const ABWPlayerState* Seat = Cast<ABWPlayerState>(Player);
            if (!bTie && Seat && Seat->House == State->WinningHouse && !Seat->GetPlayerName().IsEmpty())
            {
                Winner = Seat->GetPlayerName();
                break;
            }
        }
        const int32 High = FMath::Max(State->RiverKills, State->QuadKills);
        const int32 Low = FMath::Min(State->RiverKills, State->QuadKills);
        State->LastBulletin = bTie ? FString::Printf(TEXT("Draw, %d–%d. Ready up for a rematch."), High, Low) :
            FString::Printf(TEXT("%s won %d–%d. Ready up for a rematch."), *Winner, High, Low);
    }
    else
    {
        State->LastBulletin = State->WinningHouse == INDEX_NONE ? TEXT("Joint honours. Brain Break before the next field.") :
            FString::Printf(TEXT("%s win! Brain Break before the next field."), *BWMatchText::Team(State->WinningHouse));
    }
    ++State->EventId;
    State->ForceNetUpdate();
}

void ABWGameMode::Refresh()
{
    ABWGameState* State = GetGameState<ABWGameState>();
    const double Now = GetWorld()->GetTimeSeconds();
    if (State->bLobby)
    {
        if (State->bDuel) RefreshDuelLobby();
        return;
    }
    if (Now >= State->PhaseEndsAt)
    {
        if (!State->bIntermission) EndRound();
        else if (State->bDuel) OpenDuelLobby(State->LastBulletin);
        else StartRound();
        return;
    }
    if (State->bIntermission) return;
    if (!bAnnouncedReadingPeriod && State->PhaseEndsAt - Now <= 30)
    {
        bAnnouncedReadingPeriod = true;
        State->LastBulletin = TEXT("Reading Period: 30 seconds left on the clock.");
        ++State->EventId;
        State->ForceNetUpdate();
    }
    for (FConstControllerIterator It = GetWorld()->GetControllerIterator(); It; ++It)
    {
        AController* Controller = It->Get();
        if (!Controller || (!Controller->IsPlayerController() && !Controller->IsA<ABWBotController>())) continue;
        ABWPlayerState* PS = Controller->GetPlayerState<ABWPlayerState>();
        if (!PS) continue;
        ABWCharacter* Book = Cast<ABWCharacter>(Controller->GetPawn());
        if (!Book)
        {
            RestartPlayer(Controller);
            continue;
        }
        if (!Book->IsInPlay() && PS->RespawnAt > 0 && Now >= PS->RespawnAt)
        {
            PlaceOnField(Book);
            OpenEdition(Book);
            UE_LOG(LogTemp, Display, TEXT("BookWarfare: mascot respawned (%s)"), *PS->GetPlayerName());
        }
        else if (Book->IsInPlay())
        {
            if (Book->IsProtected() && Now >= PS->ShieldUntil) Book->SetDuelState(true, false);
            if (Book->GetActorLocation().Z < -800) PlaceOnField(Book);
        }
    }
}
