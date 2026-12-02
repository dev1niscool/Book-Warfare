#include "BWGameMode.h"
#include "BWBook.h"
#include "BWBotController.h"
#include "BWCampus.h"
#include "BWCharacter.h"
#include "BWContestRules.h"
#include "BWGameState.h"
#include "BWPlayerState.h"
#include "BWHUD.h"
#include "BWPlayerController.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerStart.h"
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

void ABWGameMode::StartPlay()
{
    Super::StartPlay();
    FActorSpawnParameters Spawn;
    Spawn.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
    ABWCampus* Campus = GetWorld()->SpawnActor<ABWCampus>(FVector::ZeroVector, FRotator::ZeroRotator, Spawn);
    if (!Campus || !Campus->IsSurveyReady() || ABWCampus::GetVenues().IsEmpty())
    {
        ABWGameState* State = GetGameState<ABWGameState>();
        State->LastBulletin = TEXT("Campus data could not load. Check the survey files in this build.");
        State->ForceNetUpdate();
        UE_LOG(LogTemp, Error, TEXT("BookWarfare: campus initialization failed"));
        return;
    }
    for (int32 I = 0; I < BWContest::MascotCount; ++I)
    {
        if (ABWBook* Book = GetWorld()->SpawnActor<ABWBook>(FVector::ZeroVector, FRotator::ZeroRotator, Spawn))
        {
            Books.Add(Book);
            AvailableAt.Add(0);
            Editions.Add(I);
        }
    }
    bCampusReady = true;
    StartRound();
    BalanceRoster();
    GetWorldTimerManager().SetTimer(Clock, this, &ABWGameMode::Refresh, .20f, true);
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
            if (PS && PS != Incoming && (PS->House == 0 || PS->House == 1)) ++HumanSides[PS->House];
        }
        Incoming->House = HumanSides[0] <= HumanSides[1] ? 0 : 1;
        Incoming->ForceNetUpdate();
    }
    Super::PostLogin(NewPlayer);
    if (bCampusReady) BalanceRoster();
    UE_LOG(LogTemp, Display, TEXT("BookWarfare: human joined"));
}

void ABWGameMode::Logout(AController* Exiting)
{
    Super::Logout(Exiting);
    if (bCampusReady && !GetWorld()->bIsTearingDown)
        GetWorldTimerManager().SetTimerForNextTick(this, &ABWGameMode::BalanceRoster);
}

void ABWGameMode::BalanceRoster()
{
    if (!bCampusReady || GetWorld()->bIsTearingDown) return;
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
    const int32 Wanted = FMath::Max(0, BWContest::RosterSize - Humans);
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
    static const TCHAR* Names[] = {TEXT("Prof. Footnote"),TEXT("Dr. Et Al."),TEXT("Office Hours"),TEXT("Dean Dogear"),TEXT("Margin Note"),TEXT("The TA")};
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
        RestartPlayer(Bot);
        Bots.Add(Bot);
    }
    const int32 Ready = Bots.FilterByPredicate([](const ABWBotController* Bot){ return IsValid(Bot->GetPawn()); }).Num();
    UE_LOG(LogTemp, Display, TEXT("BookWarfare: %d bots ready"), Ready);
}

FTransform ABWGameMode::NextStart()
{
    const FBWVenue& Field = ABWCampus::GetVenues()[GetGameState<ABWGameState>()->VenueIndex];
    const double Angle = (++SpawnSerial) * 2.39996323;
    const FVector Facing(FMath::Cos(Angle), FMath::Sin(Angle), 0);
    return FTransform((-Facing).Rotation(), Field.Center + Facing * (Field.Radius * .64) + FVector(0,0,108));
}

void ABWGameMode::RestartPlayer(AController* Player)
{
    if (!bCampusReady || !IsValid(Player) || Player->GetPawn()) return;
    AssignHouse(Player->GetPlayerState<ABWPlayerState>());
    for (int32 Attempt = 0; Attempt < 3 && !Player->GetPawn(); ++Attempt)
        RestartPlayerAtTransform(Player, NextStart());
}

void ABWGameMode::StartRound()
{
    ABWGameState* State = GetGameState<ABWGameState>();
    ++State->RoundNumber;
    State->VenueIndex = BWContest::Field(State->RoundNumber, ABWCampus::GetVenues().Num());
    State->CrimsonScore = State->BlueScore = 0;
    State->WinningHouse = INDEX_NONE;
    State->bIntermission = false;
    State->PhaseEndsAt = GetWorld()->GetTimeSeconds() + BWContest::RoundSeconds;
    const FBWVenue& Field = ABWCampus::GetVenues()[State->VenueIndex];
    State->LastBulletin = FString::Printf(TEXT("Office hours at %s. First team to %d!"), *Field.Name, BWContest::Target);
    ++State->EventId;
    SpawnSerial = 0;
    for (FConstControllerIterator It = GetWorld()->GetControllerIterator(); It; ++It)
    {
        AController* Controller = It->Get();
        if (!Controller || (!Controller->IsPlayerController() && !Controller->IsA<ABWBotController>())) continue;
        if (ABWPlayerState* PS = Controller->GetPlayerState<ABWPlayerState>())
        {
            PS->SetScore(0);
            PS->Streak = PS->TotalStamps = 0;
            PS->LastStampAt = -100000;
            PS->ForceNetUpdate();
        }
        if (APawn* Pawn = Controller->GetPawn())
        {
            const FTransform Start = NextStart();
            const FRotator Rotation = Start.Rotator();
            Pawn->SetActorLocationAndRotation(Start.GetLocation(), Rotation, false, nullptr, ETeleportType::TeleportPhysics);
            if (ABWCharacter* Reader = Cast<ABWCharacter>(Pawn)) Reader->GetCharacterMovement()->StopMovementImmediately();
            Controller->SetControlRotation(Rotation);
            if (APlayerController* PC = Cast<APlayerController>(Controller)) PC->ClientSetRotation(Rotation);
        }
        else RestartPlayer(Controller);
    }
    for (int32 I = 0; I < Books.Num(); ++I) ReturnBook(I);
    State->ForceNetUpdate();
    UE_LOG(LogTemp, Display, TEXT("BookWarfare: round %d started at %s (%d mascots)"), State->RoundNumber, *Field.Name, Books.Num());
}

void ABWGameMode::ReturnBook(int32 Slot)
{
    const FBWVenue& Field = ABWCampus::GetVenues()[GetGameState<ABWGameState>()->VenueIndex];
    const int32 Edition = ++Editions[Slot];
    // Each mascot has its own angular sector to keep neighbouring returns distinct.
    const double Angle = 2.0 * PI * (Slot + .25 * FMath::Sin(Edition * 1.7)) / Books.Num();
    const double Radius = Field.Radius * (.39 + .14 * FMath::Cos(Edition * 1.25));
    const FVector Offset(FMath::Cos(Angle) * Radius, FMath::Sin(Angle) * Radius, 135 + 26 * (Edition % 4));
    Books[Slot]->ResetBook(Field.Center + Offset, Edition % 5 == 0);
    AvailableAt[Slot] = 0;
}

bool ABWGameMode::IsPlayActive() const
{
    const ABWGameState* State = GetGameState<ABWGameState>();
    return bCampusReady && State && !State->bIntermission && GetWorld()->GetTimeSeconds() < State->PhaseEndsAt;
}

bool ABWGameMode::ClaimBook(ABWCharacter* Reader, ABWBook* Book)
{
    if (!IsPlayActive() || !IsValid(Reader) || !IsValid(Book) || !Reader->GetController()) return false;
    ABWPlayerState* PS = Reader->GetPlayerState<ABWPlayerState>();
    if (!PS || (PS->House != 0 && PS->House != 1)) return false;
    const int32 Slot = Books.IndexOfByKey(Book);
    if (Slot == INDEX_NONE || !Book->ClaimOnce()) return false;

    const double Now = GetWorld()->GetTimeSeconds();
    const auto Award = BWContest::Stamp(PS->Streak, Now - PS->LastStampAt, Book->IsSpecial());
    PS->LastStampAt = Now;
    PS->Streak = Award.Streak;
    ++PS->TotalStamps;
    PS->SetScore(PS->GetScore() + Award.Points);
    PS->ForceNetUpdate();
    AvailableAt[Slot] = Now + BWContest::ReturnDelay;
    if (!bRecordedFirstStamp)
    {
        bRecordedFirstStamp = true;
        UE_LOG(LogTemp, Display, TEXT("BookWarfare: first stamp accepted (%s, +%d)"), *PS->GetPlayerName(), Award.Points);
    }
    ABWGameState* State = GetGameState<ABWGameState>();
    int32& Score = PS->House == 0 ? State->CrimsonScore : State->BlueScore;
    Score += Award.Points;
    if (Award.Bonus || Book->IsSpecial())
    {
        const TCHAR* Title = !Award.Bonus ? TEXT("First Edition") : Award.Streak == 3 ? TEXT("Dean's List") :
            Award.Streak == 5 ? TEXT("Double Major") : TEXT("Tenure Track");
        State->LastBulletin = FString::Printf(TEXT("%s  /  %s  +%d"), *PS->GetPlayerName(), Title, Award.Points);
        ++State->EventId;
    }
    if (Score >= BWContest::Target) EndRound();
    State->ForceNetUpdate();
    return true;
}

void ABWGameMode::EndRound()
{
    ABWGameState* State = GetGameState<ABWGameState>();
    if (State->bIntermission) return;
    State->WinningHouse = BWContest::Winner(State->CrimsonScore, State->BlueScore);
    State->bIntermission = true;
    State->PhaseEndsAt = GetWorld()->GetTimeSeconds() + BWContest::RecessSeconds;
    State->LastBulletin = State->WinningHouse == INDEX_NONE ? TEXT("Joint honours. The field is tied.") :
        State->WinningHouse == 0 ? TEXT("Crimson Quills take the field!") : TEXT("Blue Margins take the field!");
    ++State->EventId;
    for (ABWBook* Book : Books) Book->ClaimOnce();
    State->ForceNetUpdate();
}

void ABWGameMode::Refresh()
{
    ABWGameState* State = GetGameState<ABWGameState>();
    const double Now = GetWorld()->GetTimeSeconds();
    if (Now >= State->PhaseEndsAt)
    {
        if (State->bIntermission) StartRound();
        else EndRound();
        return;
    }
    if (State->bIntermission) return;
    if (Now >= NextRecovery)
    {
        NextRecovery = Now + 2;
        for (FConstControllerIterator It = GetWorld()->GetControllerIterator(); It; ++It)
        {
            AController* Controller = It->Get();
            if (!Controller || (!Controller->IsPlayerController() && !Controller->IsA<ABWBotController>())) continue;
            APawn* Pawn = Controller->GetPawn();
            if (Pawn && Pawn->GetActorLocation().Z < -800)
            {
                const FTransform Start = NextStart();
                Pawn->SetActorLocationAndRotation(Start.GetLocation(), Start.Rotator(), false, nullptr, ETeleportType::TeleportPhysics);
                if (ABWCharacter* Reader = Cast<ABWCharacter>(Pawn)) Reader->GetCharacterMovement()->StopMovementImmediately();
            }
            else if (!Pawn) RestartPlayer(Controller);
        }
    }
    for (int32 Slot = 0; Slot < Books.Num(); ++Slot)
        if (AvailableAt[Slot] > 0 && Now >= AvailableAt[Slot]) ReturnBook(Slot);
    for (APlayerState* Player : State->PlayerArray)
        if (ABWPlayerState* PS = Cast<ABWPlayerState>(Player))
            if (PS->Streak && Now - PS->LastStampAt > BWContest::StreakSeconds)
            {
                PS->Streak = 0;
                PS->ForceNetUpdate();
            }
}
