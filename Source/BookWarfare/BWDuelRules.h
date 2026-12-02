#pragma once

namespace BWDuel
{
    constexpr int Seats = 2;
    constexpr int Target = 10;
    constexpr int RoundSeconds = 180;
    constexpr int CountdownSeconds = 3;
    constexpr int LoadTimeoutSeconds = 60;

    constexpr bool CanJoin(int Occupied, bool bLobbyOpen)
    {
        return bLobbyOpen && Occupied >= 0 && Occupied < Seats;
    }

    constexpr bool AllReady(int Occupied, int Ready)
    {
        return Occupied == Seats && Ready == Seats;
    }

    enum class ECountdownAction { Wait, Begin, Continue, Cancel, StartRound };

    constexpr ECountdownAction CountdownDecision(int Occupied, int Ready, bool bCountingDown, bool bExpired)
    {
        if (!AllReady(Occupied, Ready))
            return bCountingDown ? ECountdownAction::Cancel : ECountdownAction::Wait;
        if (!bCountingDown)
            return ECountdownAction::Begin;
        return bExpired ? ECountdownAction::StartRound : ECountdownAction::Continue;
    }

    enum class ELoadAction { Wait, Start, Abort };

    constexpr ELoadAction LoadDecision(int ExpectedHumans, int Acknowledged, bool bTimedOut)
    {
        if (ExpectedHumans < 1 || ExpectedHumans > Seats || Acknowledged < 0 || Acknowledged > ExpectedHumans)
            return ELoadAction::Abort;
        if (Acknowledged == ExpectedHumans)
            return ELoadAction::Start;
        return bTimedOut ? ELoadAction::Abort : ELoadAction::Wait;
    }
}
