#include "BWLobbyWidget.h"

#include "BWCampus.h"
#include "BWGameState.h"
#include "BWMatchText.h"
#include "BWPlayerState.h"
#include "Brushes/SlateColorBrush.h"
#include "Engine/World.h"
#include "Input/Events.h"
#include "Input/Reply.h"
#include "InputCoreTypes.h"
#include "Styling/CoreStyle.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/Input/SEditableTextBox.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Layout/SScrollBox.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/SNullWidget.h"
#include "Widgets/Text/STextBlock.h"

namespace BWLobbyStyle
{
const FLinearColor Paper(.96f, .94f, .84f);
const FLinearColor Quiet(.64f, .73f, .70f);
const FLinearColor Mint(.47f, .97f, .77f);
const FLinearColor Crimson(.98f, .47f, .43f);
const FLinearColor Blue(.51f, .75f, .99f);
const FLinearColor Ink(.016f, .028f, .036f);
const FLinearColor Card(.039f, .068f, .074f);
const FLinearColor Surface(.024f, .044f, .050f);
using Action = void (ABWPlayerController::*)();

FSlateFontInfo Face(int32 Size, bool bBold = false)
{
    return FCoreStyle::GetDefaultFontStyle(bBold ? "Bold" : "Regular", Size);
}

FButtonStyle ButtonStyle(FLinearColor Normal, FLinearColor Hover, FLinearColor Pressed)
{
    FButtonStyle Style;
    Style.SetNormal(FSlateColorBrush(Normal));
    Style.SetHovered(FSlateColorBrush(Hover));
    Style.SetPressed(FSlateColorBrush(Pressed));
    Style.SetDisabled(FSlateColorBrush(Card));
    return Style;
}

TSharedRef<STextBlock> Text(const FString& Value, int32 Size, FLinearColor Color, bool bBold = false)
{
    return SNew(STextBlock).Text(FText::FromString(Value)).Font(Face(Size, bBold)).ColorAndOpacity(Color).AutoWrapText(true);
}

const FSlateBrush* White()
{
    return FCoreStyle::Get().GetBrush("WhiteBrush");
}
}

void SBWLobbyWidget::Construct(const FArguments& Args)
{
    using namespace BWLobbyStyle;
    Owner = Args._Owner;
    Page = Args._Page;
    PrimaryStyle = ButtonStyle(Mint, FLinearColor(.66f, 1.f, .86f), FLinearColor(.37f, .83f, .65f));
    SecondaryStyle = ButtonStyle(FLinearColor(.063f, .111f, .119f), FLinearColor(.097f, .173f, .176f), Card);

    TSharedRef<SWidget> Contents = Page == EBWMenuPage::Front ? Front() : Page == EBWMenuPage::Room ? Room() : Field();
    ChildSlot
    [
        SNew(SBorder).BorderImage(White()).BorderBackgroundColor(FLinearColor(.006f, .014f, .018f, .96f))
        .Padding(FMargin(20, 14)).HAlign(HAlign_Center).VAlign(VAlign_Center)
        [
            SNew(SBox).WidthOverride(562.f)
            [
                SNew(SScrollBox)
                + SScrollBox::Slot()
                [
                    SNew(SBorder).BorderImage(White()).BorderBackgroundColor(Surface).Padding(FMargin(22, 16))
                    [
                        SNew(SVerticalBox)
                        + SVerticalBox::Slot().AutoHeight()[ Contents ]
                        + SVerticalBox::Slot().AutoHeight().Padding(0, 8, 0, 0)
                        [
                            SNew(STextBlock).Font(Face(11)).ColorAndOpacity(Mint).AutoWrapText(true)
                            .Text_Lambda([Weak = Owner]()
                            {
                                return FText::FromString(Weak.IsValid() ? Weak->GetMenuMessage() : FString());
                            })
                        ]
                    ]
                ]
            ]
        ]
    ];
}

TSharedRef<SWidget> SBWLobbyWidget::InitialFocus() const
{
    return FirstButton.IsValid() ? StaticCastSharedRef<SWidget>(FirstButton.ToSharedRef()) : SNullWidget::NullWidget;
}

FReply SBWLobbyWidget::OnPreviewKeyDown(const FGeometry& Geometry, const FKeyEvent& Key)
{
    if (Page == EBWMenuPage::Field && Key.GetKey() == EKeys::Escape && Owner.IsValid())
    {
        Owner->CloseFieldMenu();
        return FReply::Handled();
    }
    return SCompoundWidget::OnPreviewKeyDown(Geometry, Key);
}

TSharedRef<SWidget> SBWLobbyWidget::Button(const FString& Caption, BWLobbyStyle::Action Action, bool bPrimary, bool bFocus)
{
    using namespace BWLobbyStyle;
    TSharedPtr<SButton> NewButton;
    SAssignNew(NewButton, SButton)
        .ButtonStyle(bPrimary ? &PrimaryStyle : &SecondaryStyle).ContentPadding(FMargin(12, 9))
        .HAlign(HAlign_Center)
        .IsEnabled_Lambda([Weak = Owner]() { return Weak.IsValid() && !Weak->IsTravelPending(); })
        .OnClicked_Lambda([Weak = Owner, Action]()
        {
            if (auto* PC = Weak.Get()) (PC->*Action)();
            return FReply::Handled();
        })
        [ Text(Caption, 12, bPrimary ? Ink : Paper, true) ];
    if (bFocus) FirstButton = NewButton;
    return NewButton.ToSharedRef();
}

TSharedRef<SWidget> SBWLobbyWidget::JoinRow()
{
    using namespace BWLobbyStyle;
    return SNew(SHorizontalBox)
        + SHorizontalBox::Slot().FillWidth(1.f).VAlign(VAlign_Fill)
        [
            SAssignNew(Address, SEditableTextBox)
            .HintText(FText::FromString(TEXT("Host IP or DNS name, optional :port")))
            .OnTextCommitted_Lambda([Weak = Owner](const FText& Value, ETextCommit::Type Type)
            {
                if (Type == ETextCommit::OnEnter && Weak.IsValid()) Weak->JoinMatch(Value.ToString());
            })
        ]
        + SHorizontalBox::Slot().AutoWidth().Padding(7, 0, 0, 0)
        [
            SNew(SButton).ButtonStyle(&SecondaryStyle).ContentPadding(FMargin(16, 9))
            .IsEnabled_Lambda([Weak = Owner]()
            {
                return Weak.IsValid() && (!Weak->IsTravelPending() || Weak->IsJoiningRemote());
            })
            .OnClicked_Lambda([this]()
            {
                if (auto* PC = Owner.Get())
                {
                    if (PC->IsJoiningRemote()) PC->CancelJoin();
                    else PC->JoinMatch(Address->GetText().ToString());
                }
                return FReply::Handled();
            })
            [
                SNew(STextBlock).Font(Face(12, true)).ColorAndOpacity(Paper)
                .Text_Lambda([Weak = Owner]()
                {
                    return FText::FromString(Weak.IsValid() && Weak->IsJoiningRemote() ? TEXT("Cancel") : TEXT("Join"));
                })
            ]
        ];
}

TSharedRef<SWidget> SBWLobbyWidget::Front()
{
    using namespace BWLobbyStyle;
    return SNew(SVerticalBox)
        + SVerticalBox::Slot().AutoHeight()[ Text(TEXT("Book Warfare"), 32, Paper, true) ]
        + SVerticalBox::Slot().AutoHeight().Padding(0, 3, 0, 22)
        [ Text(TEXT("Play as a floating book on the Harvard campus."), 13, Quiet) ]
        + SVerticalBox::Slot().AutoHeight()[ Text(TEXT("One-on-one"), 18, Paper, true) ]
        + SVerticalBox::Slot().AutoHeight().Padding(0, 4, 0, 9)
        [ Text(TEXT("Open a two-seat room for a friend or face a bot."), 12, Quiet) ]
        + SVerticalBox::Slot().AutoHeight()
        [
            SNew(SHorizontalBox)
            + SHorizontalBox::Slot().FillWidth(1.f)[ Button(TEXT("Host 1v1"), &ABWPlayerController::HostDuel, true, true) ]
            + SHorizontalBox::Slot().FillWidth(1.f).Padding(7, 0, 0, 0)
            [ Button(TEXT("Practice 1v1 with a bot"), &ABWPlayerController::PracticeDuel) ]
        ]
        + SVerticalBox::Slot().AutoHeight().Padding(0, 20, 0, 6)[ Text(TEXT("Join by address"), 16, Paper, true) ]
        + SVerticalBox::Slot().AutoHeight()[ JoinRow() ]
        + SVerticalBox::Slot().AutoHeight().Padding(0, 20, 0, 6)[ Text(TEXT("Team deathmatch"), 16, Paper, true) ]
        + SVerticalBox::Slot().AutoHeight()
        [
            SNew(SHorizontalBox)
            + SHorizontalBox::Slot().FillWidth(1.f)[ Button(TEXT("Play solo with bots"), &ABWPlayerController::ReturnToPractice) ]
            + SHorizontalBox::Slot().FillWidth(1.f).Padding(7, 0, 0, 0)[ Button(TEXT("Host team deathmatch"), &ABWPlayerController::HostMatch) ]
        ]
        + SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Left).Padding(0, 19, 0, 0)
        [ Button(TEXT("Quit game"), &ABWPlayerController::QuitGame) ];
}

const ABWGameState* SBWLobbyWidget::Match() const
{
    const ABWPlayerController* PC = Owner.Get();
    return PC && PC->GetWorld() ? PC->GetWorld()->GetGameState<ABWGameState>() : nullptr;
}

const ABWPlayerState* SBWLobbyWidget::Occupant(int32 House) const
{
    if (const auto* State = Match())
    {
        for (const APlayerState* Raw : State->PlayerArray)
        {
            const auto* Seat = Cast<ABWPlayerState>(Raw);
            if (Seat && !Seat->IsOnlyASpectator() && Seat->House == House) return Seat;
        }
    }
    return nullptr;
}

TSharedRef<SWidget> SBWLobbyWidget::Seat(int32 House)
{
    using namespace BWLobbyStyle;
    const auto Accent = House == 0 ? Crimson : Blue;
    return SNew(SBorder).BorderImage(White()).BorderBackgroundColor(Card).Padding(12)
        [
            SNew(SVerticalBox)
            + SVerticalBox::Slot().AutoHeight()[ Text(BWMatchText::Team(House).ToUpper(), 11, Accent, true) ]
            + SVerticalBox::Slot().AutoHeight().Padding(0, 8, 0, 4)
            [
                SNew(STextBlock).Font(Face(16, true)).ColorAndOpacity(Paper).AutoWrapText(true)
                .Text_Lambda([this, House]()
                {
                    const auto* P = Occupant(House);
                    if (!P) return FText::FromString(TEXT("Open seat"));
                    FString Name = P->GetPlayerName();
                    if (Name.IsEmpty()) Name = TEXT("Joining…");
                    return FText::FromString(Name.Left(36));
                })
            ]
            + SVerticalBox::Slot().AutoHeight()
            [
                SNew(STextBlock).Font(Face(11)).ColorAndOpacity(Quiet)
                .Text_Lambda([this, House]()
                {
                    const auto* P = Occupant(House);
                    if (!P) return FText::FromString(TEXT("Waiting for a player"));
                    const auto* Local = Owner.IsValid() ? Owner->GetPlayerState<ABWPlayerState>() : nullptr;
                    const FString Prefix = P->IsABot() ? TEXT("Bot   •   ") : P == Local ? TEXT("You   •   ") : TEXT("");
                    return FText::FromString(Prefix + (P->bLobbyReady ? TEXT("Ready") : TEXT("Not ready")));
                })
            ]
        ];
}

FText SBWLobbyWidget::ReadinessText() const
{
    const ABWGameState* State = Match();
    if (!State) return FText::FromString(TEXT("Connecting…"));
    if (State->bPreparingDuel) return FText::FromString(TEXT("Loading the campus for both players…"));
    if (State->LobbyStartsAt > 0.f)
    {
        const float Remaining = static_cast<float>(State->LobbyStartsAt - State->GetServerWorldTimeSeconds());
        const int32 Seconds = FMath::Max(0, FMath::CeilToInt(Remaining));
        return FText::FromString(Seconds ? FString::Printf(TEXT("Starting in %d…"), Seconds) : FString(TEXT("Opening the field…")));
    }
    const auto* River = Occupant(0);
    const auto* Quad = Occupant(1);
    const int32 Filled = (River ? 1 : 0) + (Quad ? 1 : 0);
    const int32 Ready = (River && River->bLobbyReady ? 1 : 0) + (Quad && Quad->bLobbyReady ? 1 : 0);
    return FText::FromString(FString::Printf(TEXT("%d / 2 seats filled     •     %d ready"), Filled, Ready));
}

TSharedRef<SWidget> SBWLobbyWidget::VenueButton(int32 Direction)
{
    using namespace BWLobbyStyle;
    return SNew(SButton).ButtonStyle(&SecondaryStyle).ContentPadding(FMargin(10, 5))
        .IsEnabled_Lambda([this]()
        {
            const auto* State = Match();
            return State && !State->bPreparingDuel && Owner.IsValid() && !Owner->IsTravelPending();
        })
        .OnClicked_Lambda([Weak = Owner, Direction]()
        {
            if (Weak.IsValid()) Weak->ChangeDuelVenue(Direction);
            return FReply::Handled();
        })
        [Text(Direction < 0 ? TEXT("Previous") : TEXT("Next"), 11, Paper)];
}

TSharedRef<SWidget> SBWLobbyWidget::ShareRow()
{
    using namespace BWLobbyStyle;
    if (!Owner.IsValid() || Owner->GetShareAddress().IsEmpty()) return SNullWidget::NullWidget;
    return SNew(SHorizontalBox)
        + SHorizontalBox::Slot().FillWidth(1.f).VAlign(VAlign_Center)
        [
            SNew(STextBlock).Font(Face(12)).ColorAndOpacity(Quiet).AutoWrapText(true)
            .Text_Lambda([Weak = Owner]()
            {
                return FText::FromString(Weak.IsValid() ? TEXT("Host address   ") + Weak->GetShareAddress() : FString());
            })
        ]
        + SHorizontalBox::Slot().AutoWidth().Padding(4, 0, 0, 0)
        [ Owner->HasAlternateAddresses() ? Button(TEXT("Next address"), &ABWPlayerController::NextHostAddress) : SNullWidget::NullWidget ]
        + SHorizontalBox::Slot().AutoWidth().Padding(4, 0, 0, 0)[ Button(TEXT("Copy address"), &ABWPlayerController::CopyHostAddress) ];
}

TSharedRef<SWidget> SBWLobbyWidget::Room()
{
    using namespace BWLobbyStyle;
    const bool bHost = Owner.IsValid() && Owner->HasAuthority();
    return SNew(SVerticalBox)
        + SVerticalBox::Slot().AutoHeight()
        [
            SNew(STextBlock).Font(Face(29, true)).ColorAndOpacity(Paper)
            .Text_Lambda([this]()
            {
                const auto* State = Match();
                return FText::FromString(State && State->bPracticeDuel ? TEXT("1v1 practice room") : TEXT("1v1 reading room"));
            })
        ]
        + SVerticalBox::Slot().AutoHeight().Padding(0, 3, 0, 15)
        [ SNew(STextBlock).Font(Face(13, true)).ColorAndOpacity(Mint).Text(this, &SBWLobbyWidget::ReadinessText) ]
        + SVerticalBox::Slot().AutoHeight()
        [
            SNew(SHorizontalBox)
            + SHorizontalBox::Slot().FillWidth(1.f)[ Seat(0) ]
            + SHorizontalBox::Slot().FillWidth(1.f).Padding(7, 0, 0, 0)[ Seat(1) ]
        ]
        + SVerticalBox::Slot().AutoHeight().Padding(0, 16, 0, 4)[ Text(TEXT("Duel field"), 13, Quiet) ]
        + SVerticalBox::Slot().AutoHeight()
        [
            SNew(SHorizontalBox)
            + SHorizontalBox::Slot().FillWidth(1.f).VAlign(VAlign_Center)
            [
                SNew(STextBlock).Font(Face(16, true)).ColorAndOpacity(Paper).AutoWrapText(true)
                .Text_Lambda([this]()
                {
                    const auto* State = Match();
                    const auto& Venues = ABWCampus::GetVenues();
                    return FText::FromString(State && Venues.IsValidIndex(State->VenueIndex) ?
                        Venues[State->VenueIndex].Name : FString(TEXT("Selecting a field…")));
                })
            ]
            + SHorizontalBox::Slot().AutoWidth().Padding(6, 0, 0, 0)
            [ bHost ? VenueButton(-1) : SNullWidget::NullWidget ]
            + SHorizontalBox::Slot().AutoWidth().Padding(4, 0, 0, 0)
            [ bHost ? VenueButton(1) : SNullWidget::NullWidget ]
        ]
        + SVerticalBox::Slot().AutoHeight().Padding(0, 15, 0, 0)[ ShareRow() ]
        + SVerticalBox::Slot().AutoHeight().Padding(0, 10, 0, 9)
        [
            SNew(STextBlock).Font(Face(12)).ColorAndOpacity(Quiet).AutoWrapText(true)
            .Text_Lambda([this]()
            {
                const auto* State = Match();
                return FText::FromString(State ? State->LastBulletin : FString());
            })
        ]
        + SVerticalBox::Slot().AutoHeight()
        [
            SNew(SHorizontalBox)
            + SHorizontalBox::Slot().FillWidth(1.f)
            [
                SAssignNew(FirstButton, SButton).ButtonStyle(&PrimaryStyle).ContentPadding(FMargin(12, 10)).HAlign(HAlign_Center)
                .IsEnabled_Lambda([this]()
                {
                    const auto* State = Match();
                    const auto* P = Owner.IsValid() ? Owner->GetPlayerState<ABWPlayerState>() : nullptr;
                    return State && !State->bPreparingDuel && P && P->House != INDEX_NONE && !Owner->IsTravelPending();
                })
                .OnClicked_Lambda([Weak = Owner]()
                {
                    if (Weak.IsValid()) Weak->ToggleDuelReady();
                    return FReply::Handled();
                })
                [
                    SNew(STextBlock).Font(Face(13, true)).ColorAndOpacity(Ink)
                    .Text_Lambda([Weak = Owner]()
                    {
                        const auto* P = Weak.IsValid() ? Weak->GetPlayerState<ABWPlayerState>() : nullptr;
                        return FText::FromString(P && P->bLobbyReady ? TEXT("Unready") : TEXT("Ready"));
                    })
                ]
            ]
            + SHorizontalBox::Slot().AutoWidth().Padding(7, 0, 0, 0)
            [ Button(TEXT("Leave room"), &ABWPlayerController::ReturnToFront) ]
        ];
}

TSharedRef<SWidget> SBWLobbyWidget::Field()
{
    using namespace BWLobbyStyle;
    const FString Session = Owner.IsValid() ? Owner->GetSessionDescription() : FString();
    return SNew(SVerticalBox)
        + SVerticalBox::Slot().AutoHeight()[ Text(TEXT("Match menu"), 28, Paper, true) ]
        + SVerticalBox::Slot().AutoHeight().Padding(0, 3, 0, 13)[ Text(Session, 12, Mint) ]
        + SVerticalBox::Slot().AutoHeight()[ Button(TEXT("Resume match"), &ABWPlayerController::CloseFieldMenu, true, true) ]
        + SVerticalBox::Slot().AutoHeight().Padding(0, 12, 0, 0)[ ShareRow() ]
        + SVerticalBox::Slot().AutoHeight().Padding(0, 15, 0, 6)[ Text(TEXT("Join by address"), 16, Paper, true) ]
        + SVerticalBox::Slot().AutoHeight()[ JoinRow() ]
        + SVerticalBox::Slot().AutoHeight().Padding(0, 15, 0, 6)[ Text(TEXT("Team deathmatch"), 16, Paper, true) ]
        + SVerticalBox::Slot().AutoHeight()
        [
            SNew(SHorizontalBox)
            + SHorizontalBox::Slot().FillWidth(1.f)[ Button(TEXT("Play solo with bots"), &ABWPlayerController::ReturnToPractice) ]
            + SHorizontalBox::Slot().FillWidth(1.f).Padding(7, 0, 0, 0)[ Button(TEXT("Host team deathmatch"), &ABWPlayerController::HostMatch) ]
        ]
        + SVerticalBox::Slot().AutoHeight().Padding(0, 16, 0, 12)
        [ Text(TEXT("WASD move   •   Shift sprint   •   Space jump   •   Hold click to cast   •   Tab standings"), 11, Quiet) ]
        + SVerticalBox::Slot().AutoHeight()
        [
            SNew(SHorizontalBox)
            + SHorizontalBox::Slot().FillWidth(1.f)[ Button(TEXT("Leave match for main lobby"), &ABWPlayerController::ReturnToFront) ]
            + SHorizontalBox::Slot().AutoWidth().Padding(7, 0, 0, 0)[ Button(TEXT("Quit game"), &ABWPlayerController::QuitGame) ]
        ];
}
