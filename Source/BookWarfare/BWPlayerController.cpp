#include "BWPlayerController.h"

#include "BWCampus.h"
#include "BWGameMode.h"
#include "BWGameState.h"
#include "BWLobbyWidget.h"
#include "BWMenuAddress.h"
#include "BWMenuSession.h"
#include "BWPlayerState.h"
#include "Components/InputComponent.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/GameViewportClient.h"
#include "Engine/World.h"
#include "GameFramework/PlayerInput.h"
#include "HAL/PlatformApplicationMisc.h"
#include "IPAddress.h"
#include "Kismet/GameplayStatics.h"
#include "Kismet/KismetSystemLibrary.h"
#include "SocketSubsystem.h"
#include "TimerManager.h"
#if !UE_BUILD_SHIPPING
#include "HAL/FileManager.h"
#include "Misc/CommandLine.h"
#include "Misc/FileHelper.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"
#endif

void ABWPlayerController::BeginPlay()
{
    Super::BeginPlay();
    if (!IsLocalController() || !GEngine) return;
    NetworkFailureHandle = GEngine->OnNetworkFailure().AddUObject(this, &ABWPlayerController::NetworkFailed);
    TravelFailureHandle = GEngine->OnTravelFailure().AddUObject(this, &ABWPlayerController::TravelFailed);
    if (UBWMenuSession* Session = GetGameInstance()->GetSubsystem<UBWMenuSession>())
    {
        if (!Session->TravelIssue.IsEmpty() && FPlatformTime::Seconds() - Session->ReportedAt < 30.0)
        {
            MenuMessage = Session->TravelIssue;
            OpenFieldMenu();
        }
        Session->TravelIssue.Reset();
    }
#if !UE_BUILD_SHIPPING
    FParse::Value(FCommandLine::Get(), TEXT("BWDuelSmokeControl="), SmokeControlFile);
    if (FPaths::IsRelative(SmokeControlFile) || SmokeControlFile.StartsWith(TEXT("\\\\")) ||
        SmokeControlFile.StartsWith(TEXT("//")) || SmokeControlFile.Contains(TEXT("://"))) SmokeControlFile.Reset();
#endif
    GetWorldTimerManager().SetTimer(LobbyScreenTimer, this, &ABWPlayerController::SyncLobbyScreen, .16f, true);
    SyncLobbyScreen();
}

void ABWPlayerController::EndPlay(const EEndPlayReason::Type Reason)
{
    GetWorldTimerManager().ClearTimer(LobbyScreenTimer);
    SetMenuPage(EBWMenuPage::Closed);
    if (GEngine)
    {
        GEngine->OnNetworkFailure().Remove(NetworkFailureHandle);
        GEngine->OnTravelFailure().Remove(TravelFailureHandle);
    }
    Super::EndPlay(Reason);
}

void ABWPlayerController::SetupInputComponent()
{
    Super::SetupInputComponent();
    if (!InputComponent) return;
    InputComponent->BindAction("FieldMenu", IE_Pressed, this, &ABWPlayerController::OpenFieldMenu);
    InputComponent->BindAction("Scoreboard", IE_Pressed, this, &ABWPlayerController::ShowScores);
    InputComponent->BindAction("Scoreboard", IE_Released, this, &ABWPlayerController::HideScores);
}

void ABWPlayerController::SyncLobbyScreen()
{
    if (bTravelPending || !GetWorld() || GetWorld()->bIsTearingDown) return;
    const ABWGameState* State = GetWorld()->GetGameState<ABWGameState>();
    if (!State) return;
    const bool bLoadingDuel = State->bDuel && State->bLobby && State->bPreparingDuel;
    const int32 Phase = !State->bDuel ? 0 : !State->bLobby ? 3 : bLoadingDuel ? 4 : State->LobbyStartsAt > 0.f ? 2 : 1;
    if (Phase != LastDuelPhase)
    {
        LastDuelPhase = Phase;
        if (Phase == 1) UE_LOG(LogTemp, Display, TEXT("BookWarfare: local duel room waiting"));
        if (Phase == 2) UE_LOG(LogTemp, Display, TEXT("BookWarfare: local duel room countdown"));
        if (Phase == 3) UE_LOG(LogTemp, Display, TEXT("BookWarfare: local duel field active"));
        if (Phase == 4) UE_LOG(LogTemp, Display, TEXT("BookWarfare: local duel loading campus"));
    }
    if (bLoadingDuel) PollDuelSurvey(State->PreparingCampus.Get());
    else ReportedDuelSurvey.Reset();
    if (State->bLobby)
    {
        if (State->bDuel) SetMenuPage(EBWMenuPage::Room);
        else if (GetNetMode() == NM_Standalone) SetMenuPage(EBWMenuPage::Front);
    }
    else if (CurrentPage == EBWMenuPage::Front || CurrentPage == EBWMenuPage::Room)
    {
        MenuMessage.Reset();
        SetMenuPage(EBWMenuPage::Closed);
    }
#if !UE_BUILD_SHIPPING
    if (State->bDuel && !SmokeControlFile.IsEmpty()) PollDuelSmokeControl();
#endif
}

void ABWPlayerController::PollDuelSurvey(ABWCampus* Campus)
{
    // The preparation flag can arrive before its actor reference resolves.
    if (!IsValid(Campus) || Campus->IsActorBeingDestroyed() || ReportedDuelSurvey.Get() == Campus) return;
    const bool bLoaded = Campus->IsSurveyReady();
    if (!bLoaded && !Campus->HasSurveyFailed()) return;
    ReportedDuelSurvey = Campus;
    UE_LOG(LogTemp, Display, TEXT("BookWarfare: local duel survey reported %s"), bLoaded ? TEXT("ready") : TEXT("failed"));
    ServerReportDuelSurvey(Campus, bLoaded);
}

void ABWPlayerController::ServerReportDuelSurvey_Implementation(ABWCampus* Campus, bool bLoaded)
{
    if (auto* Mode = GetWorld()->GetAuthGameMode<ABWGameMode>()) Mode->ReportDuelSurvey(this, Campus, bLoaded);
}

void ABWPlayerController::OpenFieldMenu()
{
    if (!IsLocalController() || bTravelPending) return;
    if (const auto* State = GetWorld()->GetGameState<ABWGameState>())
    {
        if (State->bLobby)
        {
            SyncLobbyScreen();
            return;
        }
    }
    SetMenuPage(EBWMenuPage::Field);
}

void ABWPlayerController::SetMenuPage(EBWMenuPage Page)
{
    if (CurrentPage == Page || (Page != EBWMenuPage::Closed && !IsLocalController())) return;
    UGameViewportClient* Viewport = GetWorld() ? GetWorld()->GetGameViewport() : nullptr;
    if (!Viewport && Page != EBWMenuPage::Closed) return;
    if (Menu.IsValid())
    {
        if (auto* Previous = MenuViewport.Get()) Previous->RemoveViewportWidgetContent(Menu.ToSharedRef());
        Menu.Reset();
        MenuViewport.Reset();
    }
    bShowScores = false;
    CurrentPage = Page;
    if (PlayerInput) PlayerInput->FlushPressedKeys();
    if (Page == EBWMenuPage::Closed)
    {
        bShowMouseCursor = false;
        if (IsLocalController() && GetWorld() && !GetWorld()->bIsTearingDown) SetInputMode(FInputModeGameOnly());
        return;
    }
    RefreshShareAddress();
    SAssignNew(Menu, SBWLobbyWidget).Owner(TWeakObjectPtr<ABWPlayerController>(this)).Page(Page);
    MenuViewport = Viewport;
    Viewport->AddViewportWidgetContent(Menu.ToSharedRef(), 100);
    FInputModeUIOnly Mode;
    Mode.SetWidgetToFocus(Menu->InitialFocus());
    Mode.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
    SetInputMode(Mode);
    bShowMouseCursor = true;
}

void ABWPlayerController::CloseFieldMenu()
{
    if (CurrentPage != EBWMenuPage::Field || bTravelPending) return;
    MenuMessage.Reset();
    SetMenuPage(EBWMenuPage::Closed);
}
void ABWPlayerController::ShowScores() { bShowScores = !IsFieldMenuOpen(); }
void ABWPlayerController::HideScores() { bShowScores = false; }

void ABWPlayerController::OpenPlaylist(const FString& Options)
{
    if (!IsLocalController() || bTravelPending) return;
    ClearTravelIssue();
    bTravelPending = true;
    MenuMessage = TEXT("Opening the reading room…");
    UGameplayStatics::OpenLevel(this, FName(TEXT("/Engine/Maps/Entry")), true, Options);
}

void ABWPlayerController::HostDuel() { OpenPlaylist(TEXT("listen?Playlist=Duel")); }
void ABWPlayerController::PracticeDuel() { OpenPlaylist(TEXT("Playlist=DuelPractice")); }
void ABWPlayerController::HostMatch() { OpenPlaylist(TEXT("listen?Playlist=Team")); }
void ABWPlayerController::ReturnToPractice() { OpenPlaylist(TEXT("Playlist=Team")); }
void ABWPlayerController::ReturnToFront() { OpenPlaylist(TEXT("")); }

void ABWPlayerController::JoinMatch(const FString& Address)
{
    if (!IsLocalController() || bTravelPending) return;
    std::string Endpoint;
    if (!BWMenuAddress::TryParse(TCHAR_TO_UTF8(*Address), Endpoint))
    {
        MenuMessage = TEXT("Enter an IPv4 address or DNS name and an optional port from 1 to 65535.");
        return;
    }
    ClearTravelIssue();
    bTravelPending = true;
    bJoiningRemote = true;
    const FString Destination(UTF8_TO_TCHAR(Endpoint.c_str()));
    MenuMessage = FString::Printf(TEXT("Connecting to %s…"), *Destination);
    ClientTravel(Destination, TRAVEL_Absolute);
}

void ABWPlayerController::CancelJoin()
{
    if (!IsLocalController() || !bJoiningRemote || !GEngine) return;
    GEngine->CancelPending(GetWorld());
    bJoiningRemote = bTravelPending = false;
    ClearTravelIssue();
    MenuMessage = TEXT("Connection cancelled.");
}

void ABWPlayerController::ToggleDuelReady()
{
    const auto* Local = GetPlayerState<ABWPlayerState>();
    const auto* State = GetWorld()->GetGameState<ABWGameState>();
    if (Local && State && !State->bPreparingDuel && CurrentPage == EBWMenuPage::Room && !bTravelPending)
        ServerSetLobbyReady(!Local->bLobbyReady);
}

void ABWPlayerController::ServerSetLobbyReady_Implementation(bool bReady)
{
    if (auto* Mode = GetWorld()->GetAuthGameMode<ABWGameMode>()) Mode->SetLobbyReady(this, bReady);
}

void ABWPlayerController::ChangeDuelVenue(int32 Direction)
{
    const auto* State = GetWorld()->GetGameState<ABWGameState>();
    if (HasAuthority() && State && !State->bPreparingDuel && CurrentPage == EBWMenuPage::Room && !bTravelPending)
        ServerSelectDuelVenue(Direction);
}

void ABWPlayerController::ServerSelectDuelVenue_Implementation(int32 Direction)
{
    if (!IsLocalController() || (Direction != -1 && Direction != 1)) return;
    if (auto* Mode = GetWorld()->GetAuthGameMode<ABWGameMode>()) Mode->SelectDuelVenue(this, Direction);
}

void ABWPlayerController::QuitGame()
{
    UKismetSystemLibrary::QuitGame(this, this, EQuitPreference::Quit, false);
}

void ABWPlayerController::RefreshShareAddress()
{
    ShareAddress.Reset();
    ShareEndpoints.Reset();
    const UWorld* World = GetWorld();
    if (GetNetMode() == NM_Client)
    {
        if (!World->URL.Host.IsEmpty()) ShareAddress = FString::Printf(TEXT("%s:%d"), *World->URL.Host, World->URL.Port);
        return;
    }
    if (GetNetMode() != NM_ListenServer) return;
    if (ISocketSubsystem* Sockets = ISocketSubsystem::Get(PLATFORM_SOCKETSUBSYSTEM))
    {
        TArray<TSharedPtr<FInternetAddr>> Addresses;
        Sockets->GetLocalAdapterAddresses(Addresses);
        for (const TSharedPtr<FInternetAddr>& Adapter : Addresses)
        {
            if (!Adapter.IsValid()) continue;
            const FString IP = Adapter->ToString(false);
            if (BWMenuAddress::IsIPv4(TCHAR_TO_UTF8(*IP)) && !IP.StartsWith(TEXT("127.")) && IP != TEXT("0.0.0.0"))
            {
                ShareEndpoints.AddUnique(FString::Printf(TEXT("%s:%d"), *IP, World->URL.Port));
            }
        }
    }
    if (!ShareEndpoints.IsEmpty()) ShareAddress = ShareEndpoints[0];
}

void ABWPlayerController::NextHostAddress()
{
    if (!HasAlternateAddresses()) return;
    const int32 Index = ShareEndpoints.IndexOfByKey(ShareAddress);
    ShareAddress = ShareEndpoints[(Index + 1) % ShareEndpoints.Num()];
    MenuMessage.Reset();
}

FString ABWPlayerController::GetSessionDescription() const
{
    if (GetNetMode() == NM_Standalone) return TEXT("Practice with book bots");
    if (GetNetMode() == NM_Client) return TEXT("Connected to a Harvard book match");
    return TEXT("Hosting a Harvard book match");
}

void ABWPlayerController::CopyHostAddress()
{
    if (ShareAddress.IsEmpty()) return;
    FPlatformApplicationMisc::ClipboardCopy(*ShareAddress);
    MenuMessage = TEXT("Host address copied.");
}

void ABWPlayerController::ReportTravelIssue(const FString& Message)
{
    bJoiningRemote = bTravelPending = false;
    OpenFieldMenu();
    MenuMessage = Message;
    if (UBWMenuSession* Session = GetGameInstance()->GetSubsystem<UBWMenuSession>())
    {
        Session->TravelIssue = Message;
        Session->ReportedAt = FPlatformTime::Seconds();
    }
}

void ABWPlayerController::ClearTravelIssue()
{
    if (UBWMenuSession* Session = GetGameInstance()->GetSubsystem<UBWMenuSession>()) Session->TravelIssue.Reset();
}

void ABWPlayerController::NetworkFailed(UWorld* FailedWorld, UNetDriver* Driver, ENetworkFailure::Type Type, const FString& Message)
{
    if (FailedWorld && FailedWorld != GetWorld()) return;
    ReportTravelIssue(TEXT("Connection failed. ") + Message);
}

void ABWPlayerController::TravelFailed(UWorld* FailedWorld, ETravelFailure::Type Type, const FString& Message)
{
    if (FailedWorld && FailedWorld != GetWorld()) return;
    ReportTravelIssue(TEXT("Could not open the match. ") + Message);
}

#if !UE_BUILD_SHIPPING
void ABWPlayerController::PollDuelSmokeControl()
{
    const int64 Bytes = IFileManager::Get().FileSize(*SmokeControlFile);
    if (Bytes < 4 || Bytes > 32) return;
    FString Command;
    if (!FFileHelper::LoadFileToString(Command, *SmokeControlFile)) return;
    Command.TrimStartAndEndInline();
    if (Command == LastSmokeCommand) return;
    if (Command == TEXT("leave"))
    {
        LastSmokeCommand = Command;
        ReturnToFront();
        return;
    }
    const auto* State = GetWorld()->GetGameState<ABWGameState>();
    if ((Command != TEXT("ready") && Command != TEXT("unready")) || !State || !State->bDuel || !State->bLobby || State->bPreparingDuel) return;
    const auto* Local = GetPlayerState<ABWPlayerState>();
    if (!Local || Local->House == INDEX_NONE) return;
    LastSmokeCommand = Command;
    ServerSetLobbyReady(Command == TEXT("ready"));
}
#endif
