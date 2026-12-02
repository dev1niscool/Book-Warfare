#include "BWHUD.h"

#include "BWBook.h"
#include "BWCampus.h"
#include "BWCharacter.h"
#include "BWContestRules.h"
#include "BWGameState.h"
#include "BWPlayerState.h"
#include "BWPlayerController.h"
#include "Engine/Canvas.h"
#include "Engine/Engine.h"
#include "Engine/Font.h"
#include "Engine/World.h"
#include "EngineUtils.h"

namespace BWHudStyle
{
const FLinearColor Ink(.016f, .030f, .036f, .94f);
const FLinearColor PanelFill(.032f, .062f, .070f, .94f);
const FLinearColor Paper(.98f, .95f, .82f);
const FLinearColor Muted(.70f, .78f, .75f);
const FLinearColor Mint(.47f, .98f, .78f);
const FLinearColor Crimson(1.f, .44f, .44f);
const FLinearColor Blue(.48f, .77f, 1.f);
const FLinearColor Gold(1.f, .79f, .30f);

FString HouseName(int32 House)
{
    if (House == 0) return TEXT("Crimson Quills");
    if (House == 1) return TEXT("Blue Margins");
    return TEXT("Unassigned");
}

FLinearColor HouseInk(int32 House)
{
    if (House == 0) return Crimson;
    if (House == 1) return Blue;
    return Muted;
}

FString FitText(const FString& Text, int32 Limit)
{
    return Text.Len() <= Limit ? Text : Text.Left(Limit - 1) + TEXT("…");
}

FString StreakTitle(int32 Streak)
{
    if (Streak >= 8) return TEXT("Tenure track");
    if (Streak >= 5) return TEXT("Double major");
    if (Streak >= 3) return TEXT("Dean's list");
    return TEXT("In circulation");
}
}

void ABWHUD::Label(const FString& Text, float X, float Y, float Size, FLinearColor Color, bool bCentered)
{
    UFont* Font = GEngine->GetMediumFont();
    if (!Font || Text.IsEmpty()) return;
    float SampleWidth, SampleHeight;
    GetTextSize(TEXT("Ag"), SampleWidth, SampleHeight, Font);
    const float FontScale = Size * Scale / FMath::Max(SampleHeight, 1.f);
    float DrawX = X * Scale;
    if (bCentered)
    {
        float TextWidth, TextHeight;
        GetTextSize(Text, TextWidth, TextHeight, Font, FontScale);
        DrawX -= TextWidth * .5f;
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

void ABWHUD::DrawHUD()
{
    using namespace BWHudStyle;
    Super::DrawHUD();
    ABWPlayerController* PC = Cast<ABWPlayerController>(GetOwningPlayerController());
    if (!Canvas || !GEngine || !PC || PC->IsFieldMenuOpen() || Canvas->ClipX <= 0 || Canvas->ClipY <= 0) return;
    Scale = FMath::Min(Canvas->ClipX / 1280.f, Canvas->ClipY / 720.f);
    Width = Canvas->ClipX / Scale;
    Height = Canvas->ClipY / Scale;
    const float CX = Width * .5f;

    const ABWGameState* Match = GetWorld()->GetGameState<ABWGameState>();
    if (!Match || Match->RoundNumber <= 0)
    {
        const bool bFailed = Match && !Match->LastBulletin.IsEmpty();
        const float WidthNeeded = bFailed ? 680.f : 348.f;
        Panel(CX - WidthNeeded * .5f, 32, WidthNeeded, 46, Ink);
        Label(bFailed ? Match->LastBulletin : FString(TEXT("Opening the campus library…")), CX, 44, 18, Paper, true);
        return;
    }

    const ABWPlayerState* Local = PC->GetPlayerState<ABWPlayerState>();
    const int32 Score = Local ? FMath::RoundToInt(Local->GetScore()) : 0;
    const float Now = GetWorld()->GetTimeSeconds();
    if (Match->RoundNumber != LastRound)
    {
        LastRound = Match->RoundNumber;
        LastLocalScore = Score;
        ScoreFlashUntil = -1.f;
    }
    if (Score > LastLocalScore && LastLocalScore != INDEX_NONE)
    {
        ScoreFlashUntil = Now + 1.0f;
        LastGain = Score - LastLocalScore;
    }
    LastLocalScore = Score;
    if (Match->EventId != LastEvent)
    {
        LastEvent = Match->EventId;
        AnnouncementUntil = Now + 3.25f;
    }

    const auto& Venues = ABWCampus::GetVenues();
    const FString Venue = Venues.IsValidIndex(Match->VenueIndex) ? Venues[Match->VenueIndex].Name : TEXT("Campus");
    const int32 Seconds = FMath::Max(0, FMath::CeilToInt(static_cast<float>(Match->PhaseEndsAt - Match->GetServerWorldTimeSeconds())));
    const FString Clock = FString::Printf(TEXT("%d:%02d"), Seconds / 60, Seconds % 60);
    Panel(CX - 192, 16, 384, 71, Ink);
    Panel(CX - 192, 16, 4, 71, Crimson);
    Panel(CX + 188, 16, 4, 71, Blue);
    Label(TEXT("CRIMSON QUILLS"), CX - 130, 23, 12, Crimson, true);
    Label(FString::FromInt(Match->CrimsonScore), CX - 130, 38, 36, Paper, true);
    Label(FString::Printf(TEXT("ROUND %02d"), Match->RoundNumber), CX, 24, 13, Muted, true);
    Label(Clock, CX, 40, 29, Seconds < 16 ? Gold : Paper, true);
    Label(TEXT("BLUE MARGINS"), CX + 130, 23, 12, Blue, true);
    Label(FString::FromInt(Match->BlueScore), CX + 130, 38, 36, Paper, true);
    Panel(CX - 192, 87, 384, 25, PanelFill);
    Label(FString::Printf(TEXT("%s    •    First to %d"), *FitText(Venue, 27), BWContest::Target), CX, 90, 16, Paper, true);

    Panel(24, Height - 94, 245, 70, Ink);
    Panel(24, Height - 94, 4, 70, Local ? HouseInk(Local->House) : Muted);
    Label(Local ? HouseName(Local->House).ToUpper() + TEXT("  /  LIBRARY CARD") : TEXT("LIBRARY CARD"),
          39, Height - 85, 13, Local ? HouseInk(Local->House) : Muted);
    Label(FString::Printf(TEXT("%d pts"), Score), 39, Height - 63, 24, Paper);
    const int32 Streak = Local ? Local->Streak : 0;
    Label(FString::Printf(TEXT("Streak  ×%d"), Streak), 143, Height - 58, 17, Mint);

    if (PC->IsScoreboardOpen())
    {
        DrawScoreSheet(*Match, Local);
        return;
    }
    if (Match->bIntermission)
    {
        Panel(CX - 250, Height * .43f - 24, 500, 138, Ink);
        Panel(CX - 250, Height * .43f - 24, 500, 4, Match->WinningHouse >= 0 ? HouseInk(Match->WinningHouse) : Gold);
        Label(TEXT("FINAL GRADES"), CX, Height * .43f - 5, 14, Muted, true);
        const FString Outcome = Match->WinningHouse < 0 ? TEXT("The houses tied.") : HouseName(Match->WinningHouse) + TEXT(" take the round!");
        Label(Outcome, CX, Height * .43f + 18, 32, Paper, true);
        Label(FString::Printf(TEXT("Next round in %ds   •   Hold Tab for scores"), Seconds),
              CX, Height * .43f + 72, 16, Mint, true);
        return;
    }
    DrawBooks(*PC, Local, Now);

    if (Now < AnnouncementUntil && !Match->LastBulletin.IsEmpty())
    {
        Panel(CX - 240, 124, 480, 28, Ink);
        Label(FitText(Match->LastBulletin, 53), CX, 128, 16, Paper, true);
    }
    const float ControlsX = Width - 313;
    Panel(ControlsX, Height - 80, 289, 56, Ink);
    Label(TEXT("WASD  move    Shift  sprint    Space  jump"), ControlsX + 14, Height - 73, 15, Paper);
    Label(TEXT("Tab  scores    M  menu"), ControlsX + 14, Height - 50, 15, Muted);
}

void ABWHUD::DrawBooks(APlayerController& PC, const ABWPlayerState* Viewer, float Now)
{
    using namespace BWHudStyle;
    const APawn* Pawn = PC.GetPawn();
    if (!Pawn) return;
    FVector Eye;
    FRotator Look;
    PC.GetPlayerViewPoint(Eye, Look);
    FCollisionQueryParams Query(SCENE_QUERY_STAT(BWBookReticle), true, Pawn);
    FHitResult Hit;
    GetWorld()->LineTraceSingleByChannel(Hit, Eye, Eye + Look.Vector() * ABWCharacter::StampRange, ECC_Visibility, Query);
    const ABWBook* Focus = Cast<ABWBook>(Hit.GetActor());
    if (Focus && !Focus->IsAvailable()) Focus = nullptr;
    const float CX = Width * .5f;
    const float CY = Height * .5f;
    const bool bScored = Now < ScoreFlashUntil;
    const FLinearColor Mark = Focus && Focus->IsSpecial() ? Gold : Focus || bScored ? Mint : Paper;
    const float Gap = Focus ? 6.f : 4.f;
    for (int32 Sign : {-1, 1})
    {
        Rule(CX + Sign * Gap, CY, CX + Sign * (Gap + 6), CY, Ink, 4);
        Rule(CX, CY + Sign * Gap, CX, CY + Sign * (Gap + 6), Ink, 4);
        Rule(CX + Sign * Gap, CY, CX + Sign * (Gap + 6), CY, Mark, 2);
        Rule(CX, CY + Sign * Gap, CX, CY + Sign * (Gap + 6), Mark, 2);
    }
    Panel(CX - 1.f, CY - 1.f, 2.f, 2.f, Mark);
    if (bScored)
    {
        const FString Caption = FString::Printf(TEXT("+%d   %s"), LastGain, *StreakTitle(Viewer ? Viewer->Streak : 0));
        Label(Caption, CX, CY - 45.f, 21, Mint, true);
    }
    if (Focus)
    {
        Panel(CX - 150, CY + 29, 300, 32, Ink);
        Label(FitText(Focus->GetMascotName(), 22) + TEXT("   •   Click to stamp"), CX, CY + 36, 15, Mark, true);
        return;
    }

    const ABWBook* Nearest = nullptr;
    double BestSquared = TNumericLimits<double>::Max();
    for (TActorIterator<ABWBook> It(GetWorld()); It; ++It)
    {
        if (!It->IsAvailable()) continue;
        const double D2 = FVector::DistSquared(Eye, It->GetAimPoint());
        if (D2 < BestSquared)
        {
            Nearest = *It;
            BestSquared = D2;
        }
    }

    FString Guide = TEXT("The library is reshelving its books…");
    if (Nearest)
    {
        const FVector Delta = Nearest->GetAimPoint() - Eye;
        const float Bearing = FMath::FindDeltaAngleDegrees(static_cast<float>(Look.Yaw), static_cast<float>(Delta.Rotation().Yaw));
        const TCHAR* Direction = TEXT("ahead");
        if (FMath::Abs(Bearing) > 135.f) Direction = TEXT("behind");
        else if (Bearing > 22.5f) Direction = TEXT("to your right");
        else if (Bearing < -22.5f) Direction = TEXT("to your left");
        Guide = FString::Printf(TEXT("%s  •  %d m %s"), *Nearest->GetMascotName(),
                                FMath::RoundToInt(static_cast<float>(FMath::Sqrt(BestSquared) / 100.0)), Direction);
    }
    Panel(CX - 203, Height - 67, 406, 43, Ink);
    Label(Guide, CX, Height - 62, 16, Paper, true);
    Label(TEXT("Aim at a floating book and click to stamp it"), CX, Height - 43, 13, Muted, true);
}

void ABWHUD::DrawScoreSheet(const ABWGameState& Match, const ABWPlayerState* Viewer)
{
    using namespace BWHudStyle;
    TArray<const ABWPlayerState*> Entries;
    for (const APlayerState* State : Match.PlayerArray)
        if (const auto* Record = Cast<ABWPlayerState>(State)) Entries.Add(Record);
    Entries.Sort([](const ABWPlayerState& A, const ABWPlayerState& B)
    {
        if (A.GetScore() != B.GetScore()) return A.GetScore() > B.GetScore();
        if (A.TotalStamps != B.TotalStamps) return A.TotalStamps > B.TotalStamps;
        return A.GetPlayerName().Compare(B.GetPlayerName(), ESearchCase::IgnoreCase) < 0;
    });

    const int32 Count = FMath::Min(Entries.Num(), 12);
    const float BoxWidth = 614;
    const float X = (Width - BoxWidth) * .5f;
    const float BoxHeight = 112 + 32 * FMath::Max(Count, 1) + 35;
    const float Y = FMath::Max(125.f, (Height - BoxHeight) * .5f);
    Panel(X, Y, BoxWidth, BoxHeight, Ink);
    Panel(X, Y, BoxWidth, 4, Mint);
    Label(TEXT("Registrar's score sheet"), X + 22, Y + 16, 28, Paper);
    Label(FString::Printf(TEXT("Round %02d    •    %d participants"), Match.RoundNumber, Entries.Num()),
          X + 24, Y + 51, 15, Muted);
    Panel(X, Y + 79, BoxWidth, 26, PanelFill);
    Label(TEXT("PARTICIPANT"), X + 24, Y + 83, 13, Muted);
    Label(TEXT("HOUSE"), X + 317, Y + 83, 13, Muted);
    Label(TEXT("STAMPS"), X + 463, Y + 83, 13, Muted, true);
    Label(TEXT("POINTS"), X + 555, Y + 83, 13, Muted, true);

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
        Label(FitText(P->GetPlayerName(), 22) + Suffix,
              X + 24, Row + 4, 18, Paper);
        Label(HouseName(P->House), X + 317, Row + 5, 16, HouseInk(P->House));
        Label(FString::FromInt(P->TotalStamps), X + 463, Row + 5, 17, Paper, true);
        Label(FString::FromInt(FMath::RoundToInt(P->GetScore())), X + 555, Row + 4, 20, Paper, true);
    }
    if (Count == 0) Label(TEXT("Waiting for the roster…"), X + 24, Y + 116, 16, Muted);
    Label(Entries.Num() > Count ? TEXT("Top 12 shown   •   Release Tab to return") : TEXT("Release Tab to return"),
          X + 24, Y + BoxHeight - 27, 14, Muted);
}
