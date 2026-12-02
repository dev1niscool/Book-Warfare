#include "BWHUD.h"

#include "BWCampus.h"
#include "BWCharacter.h"
#include "BWContestRules.h"
#include "BWGameState.h"
#include "BWMatchText.h"
#include "BWPlayerState.h"
#include "BWPlayerController.h"
#include "CollisionQueryParams.h"
#include "Engine/Canvas.h"
#include "Engine/Engine.h"
#include "Engine/Font.h"
#include "Engine/HitResult.h"
#include "Engine/World.h"

namespace BWHudStyle
{
const FLinearColor Ink(.016f, .030f, .036f, .94f);
const FLinearColor PanelFill(.032f, .062f, .070f, .94f);
const FLinearColor Paper(.98f, .95f, .82f);
const FLinearColor Muted(.70f, .78f, .75f);
const FLinearColor Mint(.47f, .98f, .78f);
const FLinearColor River(1.f, .44f, .44f);
const FLinearColor Quad(.48f, .77f, 1.f);
const FLinearColor Gold(1.f, .79f, .30f);

FLinearColor HouseInk(int32 House)
{
    if (House == 0) return River;
    if (House == 1) return Quad;
    return Muted;
}

int32 SecondsLeft(double End, double Now)
{
    return FMath::Max(0, FMath::CeilToInt(static_cast<float>(End - Now)));
}
}

void ABWHUD::Label(const FString& Text, float X, float Y, float Size, FLinearColor Color, bool bCentered, float MaxWidth)
{
    UFont* Font = GEngine->GetMediumFont();
    if (!Font || Text.IsEmpty()) return;
    float SampleWidth, SampleHeight;
    GetTextSize(TEXT("Ag"), SampleWidth, SampleHeight, Font);
    float FontScale = Size * Scale / FMath::Max(SampleHeight, 1.f);
    float DrawX = X * Scale;
    if (bCentered || MaxWidth > 0.f)
    {
        float TextWidth, TextHeight;
        GetTextSize(Text, TextWidth, TextHeight, Font, FontScale);
        if (MaxWidth > 0.f && TextWidth > MaxWidth * Scale)
        {
            FontScale *= MaxWidth * Scale / TextWidth;
            TextWidth = MaxWidth * Scale;
        }
        if (bCentered) DrawX -= TextWidth * .5f;
    }
    DrawText(Text, Color, DrawX, Y * Scale, Font, FontScale);
}

void ABWHUD::Panel(float X, float Y, float W, float H, FLinearColor Color)
{
    DrawRect(Color, X * Scale, Y * Scale, W * Scale, H * Scale);
}

void ABWHUD::Rule(float X1, float Y1, float X2, float Y2, FLinearColor Color, float Thickness)
{
    DrawLine(X1 * Scale, Y1 * Scale, X2 * Scale, Y2 * Scale, Color, Thickness * Scale);
}

void ABWHUD::UpdateFeedback(const ABWGameState& Match, const ABWPlayerState* Viewer, float Now)
{
    if (Match.RoundNumber != LastRound)
    {
        LastRound = Match.RoundNumber;
        LastKills = LastPages = INDEX_NONE;
        ScoreFlashUntil = PageFlashUntil = -1.f;
        EarnedHonor.Reset();
        DuelNames[0].Reset();
        DuelNames[1].Reset();
    }
    if (Match.bDuel)
    {
        // Keep the last known names for the result if a duelist disconnects.
        for (const APlayerState* State : Match.PlayerArray)
        {
            const auto* Player = Cast<ABWPlayerState>(State);
            if (!Player || (Player->House != 0 && Player->House != 1) || Player->IsOnlyASpectator()) continue;
            const FString Name = Player->GetPlayerName();
            if (!Name.IsEmpty()) DuelNames[Player->House] = Name;
        }
    }
    if (Viewer)
    {
        if (LastPages != INDEX_NONE && Viewer->Pages < LastPages) PageFlashUntil = Now + .65f;
        if (LastKills != INDEX_NONE && Viewer->Kills > LastKills)
        {
            EarnedHonor = BWContest::IsMilestone(Viewer->Streak) ? BWMatchText::Streak(Viewer->Streak) : FString();
            ScoreFlashUntil = Now + (EarnedHonor.IsEmpty() ? 1.25f : 2.5f);
        }
        LastKills = Viewer->Kills;
        LastPages = Viewer->Pages;
    }
    if (Match.EventId != LastEvent)
    {
        LastEvent = Match.EventId;
        AnnouncementUntil = Now + 3.f;
    }
}

void ABWHUD::DrawHUD()
{
    using namespace BWHudStyle;
    Super::DrawHUD();
    ABWPlayerController* PC = Cast<ABWPlayerController>(GetOwningPlayerController());
    if (!Canvas || !GEngine || !PC || Canvas->ClipX <= 0 || Canvas->ClipY <= 0) return;
    const ABWGameState* Match = GetWorld()->GetGameState<ABWGameState>();
    if (Match && Match->bLobby)
    {
        LastRound = LastEvent = INDEX_NONE;
        return;
    }
    if (PC->IsFieldMenuOpen()) return;

    Scale = FMath::Min(Canvas->ClipX / 1280.f, Canvas->ClipY / 720.f);
    Width = Canvas->ClipX / Scale;
    Height = Canvas->ClipY / Scale;
    const float CX = Width * .5f;
    const float CY = Height * .5f;
    if (!Match || Match->RoundNumber <= 0)
    {
        const bool bFailed = Match && !Match->LastBulletin.IsEmpty();
        const float Box = bFailed ? 680.f : 348.f;
        Panel(CX - Box * .5f, 32, Box, 46, Ink);
        Label(bFailed ? Match->LastBulletin : FString(TEXT("Opening the Harvard stacks…")), CX, 44, 18, Paper, true, Box - 24);
        return;
    }

    const ABWPlayerState* Local = PC->GetPlayerState<ABWPlayerState>();
    const ABWCharacter* Book = Cast<ABWCharacter>(PC->GetPawn());
    const float Now = GetWorld()->GetTimeSeconds();
    const double ServerNow = Match->GetServerWorldTimeSeconds();
    UpdateFeedback(*Match, Local, Now);
    const auto& Landmarks = ABWCampus::GetVenues();
    const int32 Nearest = Book ? ABWCampus::NearestLandmarkIndex(Book->GetActorLocation()) : INDEX_NONE;
    FString Location(TEXT("Harvard campus"));
    if (Landmarks.IsValidIndex(Nearest))
    {
        const FBWVenue& Place = Landmarks[Nearest];
        const int32 Metres = FMath::RoundToInt(FVector::Dist2D(Book->GetActorLocation(),Place.Center)/100.);
        Location = Metres < 25 ? Place.Name : FString::Printf(TEXT("%dm from %s"),Metres,*Place.Name);
    }
    const int32 Seconds = SecondsLeft(Match->PhaseEndsAt, ServerNow);

    Panel(CX - 206, 16, 412, 71, Ink);
    Panel(CX - 206, 16, 4, 71, River);
    Panel(CX + 202, 16, 4, 71, Quad);
    Label(Match->bDuel ? DuelistName(0) : BWMatchText::Team(0).ToUpper(), CX - 137, 24, 13, River, true, 126);
    Label(FString::FromInt(Match->RiverKills), CX - 137, 40, 33, Paper, true);
    const FString Mode = Match->bDuel ? FString(TEXT("1V1 / DUEL")) : FString::Printf(TEXT("ROUND %02d"), Match->RoundNumber);
    Label(Mode, CX, 24, 13, Muted, true);
    const bool bDuelFinished = Match->bDuel && Match->bIntermission;
    const FString Clock = bDuelFinished ? FString(TEXT("FINAL")) : FString::Printf(TEXT("%d:%02d"), Seconds / 60, Seconds % 60);
    Label(Clock, CX, 40, 29, !bDuelFinished && Seconds < 16 ? Gold : Paper, true);
    Label(Match->bDuel ? DuelistName(1) : BWMatchText::Team(1).ToUpper(), CX + 137, 24, 13, Quad, true, 126);
    Label(FString::FromInt(Match->QuadKills), CX + 137, 40, 33, Paper, true);
    Panel(CX - 206, 87, 412, 25, PanelFill);
    Label(FString::Printf(TEXT("%s    •    First to %d tags"), *Location, Match->KillTarget), CX, 90, 16, Paper, true, 394);

    if (Local) DrawLibraryCard(*Local, Now);
    if (bDuelFinished)
    {
        DrawDuelResult(*Match, Seconds);
        return;
    }
    if (PC->IsScoreboardOpen())
    {
        DrawScoreSheet(*Match, Local);
        return;
    }
    DrawFeed(*Match);
    if (Match->bIntermission)
    {
        Panel(CX - 280, CY - 72, 560, 144, Ink);
        Panel(CX - 280, CY - 72, 560, 4, Match->WinningHouse >= 0 ? HouseInk(Match->WinningHouse) : Gold);
        Label(TEXT("FINAL GRADES"), CX, CY - 51, 14, Muted, true);
        const FString Outcome = Match->WinningHouse < 0 ? TEXT("Joint honours. The teams tied.") :
            BWMatchText::Team(Match->WinningHouse) + TEXT(" take the round!");
        Label(Outcome, CX, CY - 27, 33, Paper, true, 520);
        Label(FString::Printf(TEXT("Brain Break   •   Next round in %ds"), Seconds), CX, CY + 33, 16, Mint, true);
        return;
    }

    if (Now < AnnouncementUntil && !Match->LastBulletin.IsEmpty() && !Match->RecentEliminations.Contains(Match->LastBulletin))
    {
        Panel(CX - 226, 122, 452, 26, Ink);
        Label(Match->LastBulletin, CX, 126, 15, Paper, true, 424);
    }
    if (Local && (Local->Pages <= 0 || Local->RespawnAt > ServerNow))
    {
        Panel(CX - 191, CY - 46, 382, 92, Ink);
        Panel(CX - 191, CY - 46, 382, 3, HouseInk(Local->House));
        Label(TEXT("OUT OF CIRCULATION"), CX, CY - 29, 15, Muted, true);
        const int32 Wait = SecondsLeft(Local->RespawnAt, ServerNow);
        Label(Wait ? FString::Printf(TEXT("New edition in %d…"), Wait) : FString(TEXT("Returning to the stacks…")),
              CX, CY - 1, 25, Paper, true);
    }
    else if (Local && Book && Book->IsInPlay() && !Book->IsRidingScooter())
    {
        DrawReticle(*PC, *Book, *Local, Now);
    }
    const bool bRiding = Book && Book->IsRidingScooter();
    const float ControlsX = Width - 346;
    Panel(ControlsX, Height - 101, 322, 77, Ink);
    Label(bRiding ? TEXT("Scooter   •   WASD steer") : TEXT("On foot   •   WASD move    Shift run"), ControlsX + 14, Height - 96, 15, bRiding ? Mint : Paper);
    Label(bRiding ? TEXT("Q dismount to cast   •   Space jump") : TEXT("Q ride scooter   •   Hold click to cast"), ControlsX + 14, Height - 72, 15, Paper);
    Label(bRiding ? TEXT("Tab scores    M menu") : TEXT("Space jump    Tab scores    M menu"), ControlsX + 14, Height - 50, 15, Muted);
}

FString ABWHUD::DuelistName(int32 House) const
{
    if (!DuelNames[House].IsEmpty()) return DuelNames[House];
    return House == 0 ? TEXT("River duelist") : TEXT("Quad duelist");
}

void ABWHUD::DrawDuelResult(const ABWGameState& Match, int32 ReturnSeconds)
{
    using namespace BWHudStyle;
    const float CX = Width * .5f;
    const float CY = Height * .5f;
    const bool bWinner = Match.WinningHouse == 0 || Match.WinningHouse == 1;
    const FString Outcome = bWinner ? DuelistName(Match.WinningHouse) + TEXT(" wins the duel") : FString(TEXT("Draw"));
    Panel(CX - 285, CY - 96, 570, 192, Ink);
    Panel(CX - 285, CY - 96, 570, 4, bWinner ? HouseInk(Match.WinningHouse) : Gold);
    Label(Match.bPracticeDuel ? TEXT("PRACTICE DUEL RESULT") : TEXT("1V1 DUEL RESULT"), CX, CY - 77, 14, Muted, true);
    Label(Outcome, CX, CY - 54, 32, Paper, true, 529);

    Panel(CX - 261, CY - 8, 522, 43, PanelFill);
    Label(DuelistName(0), CX - 155, CY + 4, 18, River, true, 181);
    Label(FString::FromInt(Match.RiverKills), CX - 34, CY - 1, 29, Paper, true);
    Label(TEXT("–"), CX, CY + 5, 19, Muted, true);
    Label(FString::FromInt(Match.QuadKills), CX + 34, CY - 1, 29, Paper, true);
    Label(DuelistName(1), CX + 155, CY + 4, 18, Quad, true, 181);

    const FString Return = ReturnSeconds > 0 ? FString::Printf(TEXT("Returning to the lobby in %d:%02d"),
        ReturnSeconds / 60, ReturnSeconds % 60) : FString(TEXT("Returning to the lobby…"));
    Label(Return, CX, CY + 56, 17, Mint, true);
}

void ABWHUD::DrawLibraryCard(const ABWPlayerState& Local, float Now)
{
    using namespace BWHudStyle;
    const float Y = Height - 119;
    const auto Team = HouseInk(Local.House);
    const FString Honor = BWMatchText::Streak(Local.Streak);
    if (!Honor.IsEmpty())
    {
        Panel(24, Y - 26, 283, 26, PanelFill);
        Label(Honor, 40, Y - 22, 16, Gold);
    }
    Panel(24, Y, 283, 95, Ink);
    Panel(24, Y, 4, 95, Team);
    Label(BWMatchText::Team(Local.House).ToUpper(), 40, Y + 8, 14, Team);
    Label(TEXT("PAGES"), 40, Y + 34, 15, Muted);
    for (int32 Index = 0; Index < BWContest::MaxPages; ++Index)
    {
        const bool bFull = Index < Local.Pages;
        const float X = 97 + Index * 23;
        Panel(X, Y + 31, 16, 22, bFull ? Paper : Now < PageFlashUntil ? River : PanelFill);
        if (bFull)
        {
            Rule(X + 3, Y + 37, X + 11, Y + 37, Ink);
            Rule(X + 3, Y + 41, X + 9, Y + 41, Ink);
        }
    }
    Label(FString::Printf(TEXT("%d / %d"), Local.Pages, BWContest::MaxPages), 184, Y + 31, 19, Paper);
    Label(FString::Printf(TEXT("%d K   /   %d D"), Local.Kills, Local.Deaths), 40, Y + 68, 16, Paper);
    Label(FString::Printf(TEXT("Streak   ×%d"), Local.Streak), 167, Y + 68, 15, Mint);
}

void ABWHUD::DrawReticle(APlayerController& PC, const ABWCharacter& Book, const ABWPlayerState& Viewer, float Now)
{
    using namespace BWHudStyle;
    FVector Eye;
    FRotator Look;
    PC.GetPlayerViewPoint(Eye, Look);
    FCollisionQueryParams Query(SCENE_QUERY_STAT(BWEditionReticle), true, &Book);
    FHitResult Hit;
    GetWorld()->LineTraceSingleByChannel(Hit, Eye, Eye + Look.Vector() * ABWCharacter::CastRange, ECC_Visibility, Query);
    const ABWCharacter* Focus = Cast<ABWCharacter>(Hit.GetActor());
    const ABWPlayerState* Target = Focus && Focus->IsInPlay() ? Focus->GetPlayerState<ABWPlayerState>() : nullptr;
    const bool bOpponent = Target && Target->House != INDEX_NONE && Viewer.House != INDEX_NONE && Viewer.House != Target->House;
    const bool bShieldedOpponent = bOpponent && Focus->IsProtected();
    const bool bCanTag = bOpponent && !bShieldedOpponent && Book.CanCastInk();
    const FLinearColor Mark = bCanTag ? Gold : Target ? Mint : Paper;
    const float CX = Width * .5f;
    const float CY = Height * .5f;
    const float Gap = bCanTag ? 7.f : 4.f;
    for (int32 Sign : {-1, 1})
    {
        Rule(CX + Sign * Gap, CY, CX + Sign * (Gap + 6), CY, Ink, 4);
        Rule(CX, CY + Sign * Gap, CX, CY + Sign * (Gap + 6), Ink, 4);
        Rule(CX + Sign * Gap, CY, CX + Sign * (Gap + 6), CY, Mark, 2);
        Rule(CX, CY + Sign * Gap, CX, CY + Sign * (Gap + 6), Mark, 2);
    }
    Panel(CX - 1, CY - 1, 2, 2, Mark);
    if (Target)
    {
        const TCHAR* Category = bOpponent ? (bShieldedOpponent ? TEXT("PROTECTED RIVAL") : TEXT("RIVAL BOOK")) : TEXT("TEAMMATE");
        Panel(CX - 126, CY + 25, 252, 24, Ink);
        Label(FString::Printf(TEXT("%s   •   %s"), Category, *Target->GetPlayerName()), CX, CY + 28, 15, Mark, true, 232);
    }
    if (Now < PageFlashUntil)
    {
        Rule(CX - 31, CY - 18, CX - 31, CY + 18, River, 3);
        Rule(CX + 31, CY - 18, CX + 31, CY + 18, River, 3);
    }
    if (Now < ScoreFlashUntil)
    {
        const FString Message = EarnedHonor.IsEmpty() ? TEXT("Mascot kill   +1") : EarnedHonor;
        Panel(CX - 152, CY - 64, 304, 32, Ink);
        Label(Message, CX, CY - 58, 20, EarnedHonor.IsEmpty() ? Mint : Gold, true, 282);
    }
    else if (Book.IsProtected())
    {
        Panel(CX - 123, CY - 60, 246, 25, Ink);
        Label(TEXT("New edition   •   Protected"), CX, CY - 56, 15, Mint, true);
    }
}

void ABWHUD::DrawFeed(const ABWGameState& Match)
{
    using namespace BWHudStyle;
    if (Match.RecentEliminations.IsEmpty()) return;
    const int32 Count = FMath::Min(Match.RecentEliminations.Num(), 4);
    const float X = Width - 364;
    Panel(X, 16, 340, 30 + Count * 23, Ink);
    Label(TEXT("CIRCULATION DESK   /   KILL FEED"), X + 13, 23, 13, Muted);
    for (int32 Row = 0; Row < Count; ++Row)
    {
        const int32 Index = Match.RecentEliminations.Num() - 1 - Row;
        Label(Match.RecentEliminations[Index], X + 13, 45 + Row * 23, 15, Row == 0 ? Paper : Muted, false, 313);
    }
}

void ABWHUD::DrawScoreSheet(const ABWGameState& Match, const ABWPlayerState* Viewer)
{
    using namespace BWHudStyle;
    TArray<const ABWPlayerState*> Entries;
    for (const APlayerState* State : Match.PlayerArray)
    {
        const auto* Record = Cast<ABWPlayerState>(State);
        if (!Record || (Match.bDuel && (Record->IsOnlyASpectator() || (Record->House != 0 && Record->House != 1)))) continue;
        Entries.Add(Record);
    }
    Entries.Sort([](const ABWPlayerState& A, const ABWPlayerState& B)
    {
        if (A.Kills != B.Kills) return A.Kills > B.Kills;
        if (A.Deaths != B.Deaths) return A.Deaths < B.Deaths;
        return A.GetPlayerName().Compare(B.GetPlayerName(), ESearchCase::IgnoreCase) < 0;
    });
    const int32 Count = FMath::Min(Entries.Num(), 12);
    const float BoxWidth = 734;
    const float X = (Width - BoxWidth) * .5f;
    const float BoxHeight = 112 + 32 * FMath::Max(Count, 1) + 35;
    const float Y = FMath::Max(125.f, (Height - BoxHeight) * .5f);
    Panel(X, Y, BoxWidth, BoxHeight, Ink);
    Panel(X, Y, BoxWidth, 4, Mint);
    Label(Match.bDuel ? TEXT("Duel score sheet") : TEXT("Registrar's score sheet"), X + 22, Y + 16, 28, Paper);
    const FString Summary = Match.bDuel ? FString::Printf(TEXT("%s    •    First to %d kills"),
        Match.bPracticeDuel ? TEXT("1v1 practice") : TEXT("1v1 duel"), Match.KillTarget) :
        FString::Printf(TEXT("Round %02d    •    %d books in circulation"), Match.RoundNumber, Entries.Num());
    Label(Summary, X + 24, Y + 51, 15, Muted);
    Panel(X, Y + 79, BoxWidth, 26, PanelFill);
    Label(TEXT("EDITION"), X + 24, Y + 83, 13, Muted);
    Label(TEXT("TEAM"), X + 278, Y + 83, 13, Muted);
    Label(TEXT("KILLS"), X + 494, Y + 83, 13, Muted, true);
    Label(TEXT("DEATHS"), X + 575, Y + 83, 13, Muted, true);
    Label(TEXT("K/D"), X + 677, Y + 83, 13, Muted, true);
    for (int32 Index = 0; Index < Count; ++Index)
    {
        const ABWPlayerState* P = Entries[Index];
        const float Row = Y + 108 + Index * 32;
        if (P == Viewer)
        {
            Panel(X + 5, Row, BoxWidth - 10, 30, PanelFill);
            Panel(X + 5, Row, 3, 30, Mint);
        }
        const FString Suffix = P == Viewer ? TEXT("  (you)") : P->IsABot() ? TEXT("  (bot)") : TEXT("");
        Label(P->GetPlayerName() + Suffix, X + 24, Row + 4, 18, Paper, false, 239);
        Label(BWMatchText::Team(P->House), X + 278, Row + 5, 16, HouseInk(P->House), false, 169);
        Label(FString::FromInt(P->Kills), X + 494, Row + 4, 19, Paper, true);
        Label(FString::FromInt(P->Deaths), X + 575, Row + 5, 17, Paper, true);
        const FString Ratio = P->Deaths > 0 ? FString::Printf(TEXT("%.2f"), double(P->Kills) / P->Deaths) : FString(TEXT("—"));
        Label(Ratio, X + 677, Row + 5, 17, Paper, true);
    }
    if (Count == 0) Label(TEXT("Waiting for the roster…"), X + 24, Y + 116, 16, Muted);
    Label(Entries.Num() > Count ? TEXT("Top 12 shown   •   Release Tab to return") : TEXT("Release Tab to return"),
          X + 24, Y + BoxHeight - 27, 14, Muted);
}
