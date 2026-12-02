#include "BWPlayerController.h"

#include "BWMenuAddress.h"
#include "BWMenuSession.h"

#include "Components/InputComponent.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/GameViewportClient.h"
#include "Engine/World.h"
#include "GameFramework/PlayerInput.h"
#include "Input/Events.h"
#include "Input/Reply.h"
#include "InputCoreTypes.h"
#include "IPAddress.h"
#include "Kismet/GameplayStatics.h"
#include "Kismet/KismetSystemLibrary.h"
#include "SocketSubsystem.h"
#include "Styling/CoreStyle.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/Input/SEditableTextBox.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Layout/SScrollBox.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/SCompoundWidget.h"
#include "Widgets/Text/STextBlock.h"

namespace BWFieldMenuStyle
{
const FName MatchMap(TEXT("/Engine/Maps/Entry"));

const FLinearColor Cream(.96f,.91f,.79f);
const FLinearColor Mint(.46f,.92f,.78f);
const FLinearColor Muted(.69f,.76f,.74f);

TSharedRef<STextBlock> Copy(const FString& Text, int32 Size, FLinearColor Color, bool bBold = false)
{
    return SNew(STextBlock)
        .Text(FText::FromString(Text))
        .Font(FCoreStyle::GetDefaultFontStyle(bBold ? "Bold" : "Regular", Size))
        .ColorAndOpacity(Color)
        .AutoWrapText(true);
}
}

// A viewport widget keeps host/address editing out of gameplay input while the match continues.
class SBWFieldMenu : public SCompoundWidget
{
public:
    SLATE_BEGIN_ARGS(SBWFieldMenu) {}
        SLATE_ARGUMENT(TWeakObjectPtr<ABWPlayerController>, Owner)
    SLATE_END_ARGS()

    void Construct(const FArguments& Args)
    {
        using namespace BWFieldMenuStyle;
        Owner = Args._Owner;
        const FString Session = Owner.IsValid() ? Owner->GetSessionDescription() : FString();
        const FSlateBrush* White = FCoreStyle::Get().GetBrush("WhiteBrush");
        ChildSlot
        [
            SNew(SBorder)
            .BorderImage(White)
            .BorderBackgroundColor(FLinearColor(.006f,.012f,.016f,.86f))
            .Padding(FMargin(20.f))
            .HAlign(HAlign_Center)
            .VAlign(VAlign_Center)
            [
                SNew(SBox).WidthOverride(472.f).MaxDesiredHeight(590.f)
                [
                    SNew(SBorder)
                    .BorderImage(White)
                    .BorderBackgroundColor(FLinearColor(.031f,.068f,.076f))
                    .Padding(FMargin(22.f,18.f))
                    [
                        SNew(SScrollBox)
                        + SScrollBox::Slot()
                        [
                            SNew(SVerticalBox)
                            + SVerticalBox::Slot().AutoHeight()[ Copy(TEXT("Book-Warfare"),29,Cream,true) ]
                            + SVerticalBox::Slot().AutoHeight().Padding(0,4,0,5)[ Copy(Session,12,Mint) ]
                            + SVerticalBox::Slot().AutoHeight().Padding(0,0,0,14)
                            [ Copy(TEXT("Cast at rival books. Each hit loosens a page. Returning an entire edition earns your team a point."),12,Muted) ]
                            + SVerticalBox::Slot().AutoHeight()
                            [
                                SAssignNew(ResumeButton,SButton).ContentPadding(FMargin(12,7))
                                .Text(FText::FromString(TEXT("Resume match")))
                                .OnClicked_Lambda([this](){ if (Owner.IsValid()) Owner->CloseFieldMenu(); return FReply::Handled(); })
                            ]
                            + SVerticalBox::Slot().AutoHeight().Padding(0,14,0,3)[ Copy(TEXT("Play together"),18,Cream,true) ]
                            + SVerticalBox::Slot().AutoHeight().Padding(0,0,0,6)
                            [ Copy(TEXT("Enter a friend's LAN address or public IP or DNS name. Internet hosts need a reachable UDP port."),11,Muted) ]
                            + SVerticalBox::Slot().AutoHeight()
                            [
                                SNew(SButton).ContentPadding(FMargin(12,7))
                                .Text(FText::FromString(TEXT("Host new match")))
                                .OnClicked_Lambda([this](){ if (Owner.IsValid()) Owner->HostMatch(); return FReply::Handled(); })
                            ]
                            + SVerticalBox::Slot().AutoHeight().Padding(0,9,0,0)
                            [
                                SNew(SHorizontalBox)
                                + SHorizontalBox::Slot().FillWidth(1.f)
                                [
                                    SAssignNew(Address,SEditableTextBox)
                                    .HintText(FText::FromString(TEXT("Host IP or DNS name, optional :port")))
                                    .OnTextCommitted_Lambda([this](const FText& Text,ETextCommit::Type How){
                                        if (How == ETextCommit::OnEnter && Owner.IsValid()) Owner->JoinMatch(Text.ToString());
                                    })
                                ]
                                + SHorizontalBox::Slot().AutoWidth().Padding(6,0,0,0)
                                [
                                    SNew(SButton).ContentPadding(FMargin(12,5)).Text(FText::FromString(TEXT("Join")))
                                    .OnClicked_Lambda([this](){ if (Owner.IsValid()) Owner->JoinMatch(Address->GetText().ToString()); return FReply::Handled(); })
                                ]
                            ]
                            + SVerticalBox::Slot().AutoHeight().Padding(0,5,0,5)
                            [
                                SNew(STextBlock).AutoWrapText(true).ColorAndOpacity(Mint)
                                .Text_Lambda([Weak = Owner](){ return FText::FromString(Weak.IsValid() ? Weak->GetMenuMessage() : FString()); })
                            ]
                            + SVerticalBox::Slot().AutoHeight().Padding(0,5,0,0)
                            [ ActionButton(TEXT("Start solo practice"), &ABWPlayerController::ReturnToPractice) ]
                            + SVerticalBox::Slot().AutoHeight().Padding(0,5,0,0)
                            [ ActionButton(TEXT("Quit to desktop"), &ABWPlayerController::QuitGame) ]
                            + SVerticalBox::Slot().AutoHeight().Padding(0,12,0,0)
                            [ Copy(TEXT("WASD move   •   Shift sprint   •   Space jump   •   Hold click to cast   •   Tab scores"),10,Muted) ]
                        ]
                    ]
                ]
            ]
        ];
    }

    TSharedRef<SWidget> InitialFocus() const { return ResumeButton.ToSharedRef(); }

    virtual FReply OnPreviewKeyDown(const FGeometry& Geometry, const FKeyEvent& Key) override
    {
        if (Key.GetKey() == EKeys::Escape && Owner.IsValid())
        {
            Owner->CloseFieldMenu();
            return FReply::Handled();
        }
        return SCompoundWidget::OnPreviewKeyDown(Geometry,Key);
    }

private:
    TSharedRef<SWidget> ActionButton(const FString& Label, void (ABWPlayerController::*Action)())
    {
        return SNew(SButton).ContentPadding(FMargin(12,5)).Text(FText::FromString(Label))
            .OnClicked_Lambda([this,Action](){ if (auto* PC = Owner.Get()) (PC->*Action)(); return FReply::Handled(); });
    }

    TWeakObjectPtr<ABWPlayerController> Owner;
    TSharedPtr<SButton> ResumeButton;
    TSharedPtr<SEditableTextBox> Address;
};

void ABWPlayerController::BeginPlay()
{
    Super::BeginPlay();
    if (IsLocalController() && GEngine)
    {
        NetworkFailureHandle = GEngine->OnNetworkFailure().AddUObject(this,&ABWPlayerController::NetworkFailed);
        TravelFailureHandle = GEngine->OnTravelFailure().AddUObject(this,&ABWPlayerController::TravelFailed);
        if (UBWMenuSession* Session = GetGameInstance()->GetSubsystem<UBWMenuSession>())
        {
            if (!Session->TravelIssue.IsEmpty() && FPlatformTime::Seconds() - Session->ReportedAt < 15.0)
            {
                OpenFieldMenu();
                MenuMessage = Session->TravelIssue;
            }
            Session->TravelIssue.Reset();
        }
    }
}

void ABWPlayerController::EndPlay(const EEndPlayReason::Type Reason)
{
    CloseFieldMenu();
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
    InputComponent->BindAction("FieldMenu",IE_Pressed,this,&ABWPlayerController::OpenFieldMenu);
    InputComponent->BindAction("Scoreboard",IE_Pressed,this,&ABWPlayerController::ShowScores);
    InputComponent->BindAction("Scoreboard",IE_Released,this,&ABWPlayerController::HideScores);
}

void ABWPlayerController::ShowScores() { bShowScores = true; }
void ABWPlayerController::HideScores() { bShowScores = false; }

void ABWPlayerController::OpenFieldMenu()
{
    if (FieldMenu.IsValid() || !IsLocalController() || !GEngine || !GEngine->GameViewport) return;
    bShowScores = false;
    MenuMessage.Empty();
    if (PlayerInput) PlayerInput->FlushPressedKeys();
    SAssignNew(FieldMenu,SBWFieldMenu).Owner(TWeakObjectPtr<ABWPlayerController>(this));
    GEngine->GameViewport->AddViewportWidgetContent(FieldMenu.ToSharedRef(),100);
    FInputModeUIOnly Mode;
    Mode.SetWidgetToFocus(FieldMenu->InitialFocus());
    Mode.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
    SetInputMode(Mode);
    bShowMouseCursor = true;
}

void ABWPlayerController::CloseFieldMenu()
{
    if (!FieldMenu.IsValid()) return;
    if (GEngine && GEngine->GameViewport) GEngine->GameViewport->RemoveViewportWidgetContent(FieldMenu.ToSharedRef());
    FieldMenu.Reset();
    if (PlayerInput) PlayerInput->FlushPressedKeys();
    bShowMouseCursor = false;
    SetInputMode(FInputModeGameOnly());
}

void ABWPlayerController::HostMatch()
{
    if (!IsLocalController()) return;
    ClearTravelIssue();
    CloseFieldMenu();
    UGameplayStatics::OpenLevel(this,BWFieldMenuStyle::MatchMap,true,TEXT("listen"));
}

void ABWPlayerController::ReturnToPractice()
{
    if (!IsLocalController()) return;
    ClearTravelIssue();
    CloseFieldMenu();
    UGameplayStatics::OpenLevel(this,BWFieldMenuStyle::MatchMap,true);
}

void ABWPlayerController::JoinMatch(const FString& Address)
{
    if (!IsLocalController()) return;
    std::string Endpoint;
    if (!BWMenuAddress::TryParse(TCHAR_TO_UTF8(*Address), Endpoint))
    {
        MenuMessage = TEXT("Enter an IPv4 address or DNS name and an optional port from 1 to 65535.");
        return;
    }
    ClearTravelIssue();
    const FString Destination(UTF8_TO_TCHAR(Endpoint.c_str()));
    MenuMessage = FString::Printf(TEXT("Connecting to %s…"),*Destination);
    ClientTravel(Destination,TRAVEL_Absolute);
}

void ABWPlayerController::QuitGame()
{
    UKismetSystemLibrary::QuitGame(this,this,EQuitPreference::Quit,false);
}

FString ABWPlayerController::GetSessionDescription() const
{
    if (GetNetMode() == NM_Standalone) return TEXT("Shopping Week  •  Solo practice with rival book bots.");
    if (GetNetMode() == NM_Client) return TEXT("Connected to a Harvard book match.");
    TArray<FString> Endpoints;
    if (ISocketSubsystem* Sockets = ISocketSubsystem::Get(PLATFORM_SOCKETSUBSYSTEM))
    {
        TArray<TSharedPtr<FInternetAddr>> Addresses;
        Sockets->GetLocalAdapterAddresses(Addresses);
        for (const TSharedPtr<FInternetAddr>& Adapter : Addresses)
        {
            if (!Adapter.IsValid()) continue;
            const FString IP = Adapter->ToString(false);
            if (BWMenuAddress::IsIPv4(TCHAR_TO_UTF8(*IP)) && !IP.StartsWith(TEXT("127.")) && IP != TEXT("0.0.0.0"))
                Endpoints.AddUnique(FString::Printf(TEXT("%s:%d"),*IP,GetWorld()->URL.Port));
        }
    }
    return Endpoints.IsEmpty() ? FString::Printf(TEXT("Hosting a match on UDP port %d."), GetWorld()->URL.Port)
        : TEXT("Hosting   •   Local addresses   ") + FString::Join(Endpoints,TEXT("  /  "));
}

void ABWPlayerController::ReportTravelIssue(const FString& Message)
{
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
    ReportTravelIssue(TEXT("Connection failed. Check the host address, game version and Windows firewall. ") + Message);
}

void ABWPlayerController::TravelFailed(UWorld* FailedWorld, ETravelFailure::Type Type, const FString& Message)
{
    if (FailedWorld && FailedWorld != GetWorld()) return;
    ReportTravelIssue(TEXT("Could not open the match. ") + Message);
}
