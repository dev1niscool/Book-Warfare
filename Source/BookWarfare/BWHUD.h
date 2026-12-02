#pragma once

#include "CoreMinimal.h"
#include "GameFramework/HUD.h"
#include "BWHUD.generated.h"

class ABWCharacter;
class ABWGameState;
class ABWPlayerState;

UCLASS()
class BOOKWARFARE_API ABWHUD : public AHUD
{
    GENERATED_BODY()

public:
    virtual void DrawHUD() override;

private:
    void Label(const FString& Text, float X, float Y, float Size, FLinearColor Color, bool bCentered = false, float MaxWidth = 0.f);
    void Panel(float X, float Y, float W, float H, FLinearColor Color);
    void Rule(float X1, float Y1, float X2, float Y2, FLinearColor Color, float Thickness = 1.f);
    void DrawDuelResult(const ABWGameState& Match, int32 ReturnSeconds);
    FString DuelistName(int32 House) const;
    void DrawScoreSheet(const ABWGameState& Match, const ABWPlayerState* Viewer);
    void DrawLibraryCard(const ABWPlayerState& Local, float Now);
    void DrawReticle(APlayerController& PC, const ABWCharacter& Book, const ABWPlayerState& Viewer, float Now);
    void DrawFeed(const ABWGameState& Match);
    void UpdateFeedback(const ABWGameState& Match, const ABWPlayerState* Viewer, float Now);

    float Scale = 1.f;
    float Width = 1280.f;
    float Height = 720.f;
    int32 LastRound = INDEX_NONE;
    int32 LastEvent = INDEX_NONE;
    int32 LastKills = INDEX_NONE;
    int32 LastPages = INDEX_NONE;
    FString EarnedHonor;
    FString DuelNames[2];
    float AnnouncementUntil = -1.f;
    float ScoreFlashUntil = -1.f;
    float PageFlashUntil = -1.f;
};
