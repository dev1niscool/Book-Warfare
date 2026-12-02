#pragma once

#include "BWPlayerController.h"
#include "Styling/SlateTypes.h"
#include "Widgets/SCompoundWidget.h"

class ABWGameState;
class ABWPlayerState;
class SEditableTextBox;
class SButton;

// All roster and countdown values in this widget come from replicated match state.
class SBWLobbyWidget : public SCompoundWidget
{
public:
    SLATE_BEGIN_ARGS(SBWLobbyWidget) {}
        SLATE_ARGUMENT(TWeakObjectPtr<ABWPlayerController>, Owner)
        SLATE_ARGUMENT(EBWMenuPage, Page)
    SLATE_END_ARGS()
    void Construct(const FArguments& Args);
    TSharedRef<SWidget> InitialFocus() const;
    virtual FReply OnPreviewKeyDown(const FGeometry& Geometry, const FKeyEvent& Key) override;

private:
    TSharedRef<SWidget> Front();
    TSharedRef<SWidget> Room();
    TSharedRef<SWidget> Field();
    TSharedRef<SWidget> Seat(int32 House);
    TSharedRef<SWidget> JoinRow();
    TSharedRef<SWidget> ShareRow();
    TSharedRef<SWidget> Button(const FString& Caption, void (ABWPlayerController::*Action)(), bool bPrimary = false, bool bFocus = false);
    TSharedRef<SWidget> VenueButton(int32 Direction);
    const ABWGameState* Match() const;
    const ABWPlayerState* Occupant(int32 House) const;
    FText ReadinessText() const;

    TWeakObjectPtr<ABWPlayerController> Owner;
    EBWMenuPage Page = EBWMenuPage::Closed;
    TSharedPtr<SButton> FirstButton;
    TSharedPtr<SEditableTextBox> Address;
    FButtonStyle PrimaryStyle;
    FButtonStyle SecondaryStyle;
};
