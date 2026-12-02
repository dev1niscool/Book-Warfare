#pragma once

#include "CoreMinimal.h"

namespace BWMatchText
{
    inline FString Team(int32 House)
    {
        if (House == 0) return TEXT("River Rapscallions");
        if (House == 1) return TEXT("Quad Crusaders");
        return TEXT("Unassigned");
    }

    inline FString Streak(int32 Kills)
    {
        if (Kills >= 8) return TEXT("Hoopes Prize");
        if (Kills >= 5) return TEXT("Double Concentration");
        if (Kills >= 3) return TEXT("John Harvard Scholar");
        return {};
    }
}
