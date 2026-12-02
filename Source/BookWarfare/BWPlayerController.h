#pragma once

#include "CoreMinimal.h"
#include "Engine/EngineBaseTypes.h"
#include "Engine/TimerHandle.h"
#include "GameFramework/PlayerController.h"
#include "BWPlayerController.generated.h"

class ABWCampus;
class UGameViewportClient;
class UNetDriver;
class SBWLobbyWidget;
enum class EBWMenuPage : uint8 { Closed, Front, Room, Field };

UCLASS()
class BOOKWARFARE_API ABWPlayerController : public APlayerController
{
    GENERATED_BODY()

public:
    bool IsScoreboardOpen() const { return bShowScores; }
    bool IsFieldMenuOpen() const { return Menu.IsValid(); }
    bool IsTravelPending() const { return bTravelPending; }
    bool IsJoiningRemote() const { return bJoiningRemote; }
    void CloseFieldMenu();
    void HostDuel();
    void PracticeDuel();
    void HostMatch();
    void ReturnToPractice();
    void ReturnToFront();
    void JoinMatch(const FString& Address);
    void CancelJoin();
    void ToggleDuelReady();
    void CopyHostAddress();
    void NextHostAddress();
    bool HasAlternateAddresses() const { return ShareEndpoints.Num() > 1; }
    void QuitGame();
    FString GetSessionDescription() const;
    const FString& GetShareAddress() const { return ShareAddress; }
    const FString& GetMenuMessage() const { return MenuMessage; }
    UFUNCTION(Server, Reliable) void ServerSetLobbyReady(bool bReady);
    UFUNCTION(Server, Reliable) void ServerReportDuelSurvey(ABWCampus* Campus, int32 LoadSerial, bool bLoaded);

protected:
    virtual void BeginPlay() override;
    virtual void EndPlay(const EEndPlayReason::Type Reason) override;
    virtual void SetupInputComponent() override;

private:
    void SyncLobbyScreen();
    void PollDuelSurvey(ABWCampus* Campus, int32 LoadSerial);
    void SetMenuPage(EBWMenuPage Page);
    void OpenFieldMenu();
    void ShowScores();
    void HideScores();
    void OpenPlaylist(const FString& Options);
    void RefreshShareAddress();
    void ReportTravelIssue(const FString& Message);
    void ClearTravelIssue();
    void NetworkFailed(UWorld* FailedWorld, UNetDriver* Driver, ENetworkFailure::Type Type, const FString& Message);
    void TravelFailed(UWorld* FailedWorld, ETravelFailure::Type Type, const FString& Message);
#if !UE_BUILD_SHIPPING
    void PollDuelSmokeControl();
    FString SmokeControlFile;
    FString LastSmokeCommand;
    TWeakObjectPtr<APawn> SmokeTrackedRider;
    FVector SmokeRiderStart = FVector::ZeroVector;
#endif
    bool bShowScores = false;
    bool bTravelPending = false;
    bool bJoiningRemote = false;
    int32 LastDuelPhase = 0;
    TWeakObjectPtr<ABWCampus> ReportedDuelSurvey;
    int32 ReportedLoadSerial = INDEX_NONE;
    EBWMenuPage CurrentPage = EBWMenuPage::Closed;
    TSharedPtr<SBWLobbyWidget> Menu;
    TWeakObjectPtr<UGameViewportClient> MenuViewport;
    TArray<FString> ShareEndpoints;
    FString MenuMessage;
    FString ShareAddress;
    FTimerHandle LobbyScreenTimer;
    FDelegateHandle NetworkFailureHandle;
    FDelegateHandle TravelFailureHandle;
};
