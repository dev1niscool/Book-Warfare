#include "../Source/BookWarfare/BWDuelRules.h"
#include <iostream>

using namespace BWDuel;

static_assert(Seats == 2 && Target == 10 && RoundSeconds == 180 && CountdownSeconds == 3);
static_assert(CanJoin(0, true) && CanJoin(1, true));
static_assert(!CanJoin(2, true) && !CanJoin(0, false) && !CanJoin(1, false));
static_assert(!CanJoin(-1, true) && !CanJoin(3, true));
static_assert(!AllReady(0, 0) && !AllReady(1, 1));
static_assert(!AllReady(2, 0) && !AllReady(2, 1) && AllReady(2, 2));
static_assert(!AllReady(-1, -1) && !AllReady(1, 2) && !AllReady(2, 3) && !AllReady(3, 3));

// A second ready message during an existing countdown must preserve its deadline.
static_assert(CountdownDecision(1, 1, false, false) == ECountdownAction::Wait);
static_assert(CountdownDecision(2, 2, false, false) == ECountdownAction::Begin);
static_assert(CountdownDecision(2, 2, true, false) == ECountdownAction::Continue);
static_assert(CountdownDecision(2, 2, true, true) == ECountdownAction::StartRound);

// Unreadying or leaving wins a race with the final countdown tick.
static_assert(CountdownDecision(2, 1, true, false) == ECountdownAction::Cancel);
static_assert(CountdownDecision(2, 1, true, true) == ECountdownAction::Cancel);
static_assert(CountdownDecision(1, 1, true, true) == ECountdownAction::Cancel);
static_assert(CountdownDecision(1, 1, false, true) == ECountdownAction::Wait);
// A stale deadline from the old pair cannot launch a newly ready pair immediately.
static_assert(CountdownDecision(2, 2, false, true) == ECountdownAction::Begin);

static_assert(LoadTimeoutSeconds == 60);
static_assert(LoadDecision(1, 0, false) == ELoadAction::Wait);
static_assert(LoadDecision(1, 1, false) == ELoadAction::Start);
static_assert(LoadDecision(2, 0, false) == ELoadAction::Wait);
static_assert(LoadDecision(2, 1, false) == ELoadAction::Wait);
static_assert(LoadDecision(2, 2, false) == ELoadAction::Start);
static_assert(LoadDecision(2, 1, true) == ELoadAction::Abort);
static_assert(LoadDecision(1, 0, true) == ELoadAction::Abort);
static_assert(LoadDecision(2, 2, true) == ELoadAction::Start);
static_assert(LoadDecision(0, 0, false) == ELoadAction::Abort);
static_assert(LoadDecision(3, 3, false) == ELoadAction::Abort);
static_assert(LoadDecision(2, -1, false) == ELoadAction::Abort);
static_assert(LoadDecision(1, 2, false) == ELoadAction::Abort);

int main()
{
    std::cout << "Duel admission, readiness, countdown, departure and loading checks passed.\n";
}
