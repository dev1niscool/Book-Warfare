#pragma once

#include "CoreMinimal.h"
#include "Engine/EngineBaseTypes.h"
#include "GameFramework/PlayerController.h"
#include "BWPlayerController.generated.h"

class SWidget;
class UNetDriver;
class SBWFieldMenu;

UCLASS()
class BOOKWARFARE_API ABWPlayerController : public APlayerController
{
    GENERATED_BODY()

public:
    bool IsScoreboardOpen() const { return bShowScores; }
    bool IsFieldMenuOpen() const { return FieldMenu.IsValid(); }
    void CloseFieldMenu();
    void HostMatch();
    void JoinMatch(const FString& Address);
    void ReturnToPractice();
    void QuitGame();
    FString GetSessionDescription() const;
    const FString& GetMenuMessage() const { return MenuMessage; }

protected:
    virtual void BeginPlay() override;
    virtual void EndPlay(const EEndPlayReason::Type Reason) override;
    virtual void SetupInputComponent() override;

private:
    void OpenFieldMenu();
    void ShowScores();
    void HideScores();
    void ReportTravelIssue(const FString& Message);
    void ClearTravelIssue();
    void NetworkFailed(UWorld* FailedWorld, UNetDriver* Driver, ENetworkFailure::Type Type, const FString& Message);
    void TravelFailed(UWorld* FailedWorld, ETravelFailure::Type Type, const FString& Message);

    bool bShowScores = false;
    TSharedPtr<SBWFieldMenu> FieldMenu;
    FString MenuMessage;
    FDelegateHandle NetworkFailureHandle;
    FDelegateHandle TravelFailureHandle;
};
