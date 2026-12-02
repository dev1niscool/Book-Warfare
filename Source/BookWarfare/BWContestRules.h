#pragma once

namespace BWContest
{
    constexpr int Target = 36;
    constexpr int RoundSeconds = 150;
    constexpr int RecessSeconds = 10;
    constexpr int RosterSize = 6;
    constexpr int MascotCount = 7;
    constexpr double StreakSeconds = 8.0;
    constexpr double ReturnDelay = 2.5;

    struct FAward { int Streak; int Points; int Bonus; };

    constexpr FAward Stamp(int PreviousStreak, double SinceLast, bool FirstEdition)
    {
        const int Next = PreviousStreak > 0 && SinceLast >= 0 && SinceLast <= StreakSeconds ? PreviousStreak + 1 : 1;
        const int Bonus = Next == 3 ? 1 : Next == 5 ? 2 : Next >= 8 && (Next - 8) % 5 == 0 ? 3 : 0;
        return { Next, (FirstEdition ? 2 : 1) + Bonus, Bonus };
    }

    constexpr int Winner(int Crimson, int Blue)
    {
        return Crimson == Blue ? -1 : Crimson > Blue ? 0 : 1;
    }

    constexpr int Field(int RoundNumber, int FieldCount)
    {
        return RoundNumber > 0 && FieldCount > 0 ? (RoundNumber - 1) % FieldCount : 0;
    }
}
