#pragma once

#include "CoreMinimal.h"
#include "GameFramework/HUD.h"
#include "BWHUD.generated.h"

class ABWGameState;
class ABWPlayerState;

UCLASS()
class BOOKWARFARE_API ABWHUD : public AHUD
{
    GENERATED_BODY()

public:
    virtual void DrawHUD() override;

private:
    void Label(const FString& Text, float X, float Y, float Size, FLinearColor Color, bool bCentered = false);
    void Panel(float X, float Y, float Width, float Height, FLinearColor Color);
    void Rule(float X1, float Y1, float X2, float Y2, FLinearColor Color, float Thickness = 1.f);
    void DrawScoreSheet(const ABWGameState& Match, const ABWPlayerState* Viewer);
    void DrawBooks(APlayerController& PC, const ABWPlayerState* Viewer, float Now);

    float Scale = 1.f;
    float Width = 1280.f;
    float Height = 720.f;
    int32 LastRound = INDEX_NONE;
    int32 LastEvent = INDEX_NONE;
    int32 LastLocalScore = INDEX_NONE;
    int32 LastGain = 0;
    float AnnouncementUntil = -1.f;
    float ScoreFlashUntil = -1.f;
};
