#pragma once

namespace BWContest
{
    constexpr int Target = 25;
    constexpr int RoundSeconds = 180;
    constexpr int RecessSeconds = 10;
    constexpr int RosterSize = 6;
    constexpr int MaxPages = 3;
    constexpr float RespawnSeconds = 3.f;
    constexpr float ProtectionSeconds = 1.5f;

    struct FHit
    {
        int Pages;
        bool Accepted;
        bool Kill;
    };

    constexpr FHit ResolveHit(int Pages, bool bRival, bool bProtected, bool bLive)
    {
        if (!bLive || !bRival || bProtected || Pages <= 0 || Pages > MaxPages)
            return { Pages, false, false };
        return { Pages - 1, true, Pages == 1 };
    }

    constexpr bool IsMilestone(int Streak)
    {
        return Streak == 3 || Streak == 5 || Streak == 8;
    }

    constexpr int Winner(int River, int Quad)
    {
        return River == Quad ? -1 : River > Quad ? 0 : 1;
    }

    constexpr int Field(int RoundNumber, int FieldCount)
    {
        return RoundNumber > 0 && FieldCount > 0 ? (RoundNumber - 1) % FieldCount : 0;
    }
}
