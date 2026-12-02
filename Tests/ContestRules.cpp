#include "../Source/BookWarfare/BWContestRules.h"
#include <cassert>
#include <iostream>

int main()
{
    using namespace BWContest;
    for (int Pages = 0; Pages <= MaxPages; ++Pages)
    {
        for (int Rival = 0; Rival <= 1; ++Rival)
            for (int Protected = 0; Protected <= 1; ++Protected)
                for (int Live = 0; Live <= 1; ++Live)
                {
                    const FHit Hit = ResolveHit(Pages, Rival, Protected, Live);
                    const bool Accepted = Pages > 0 && Rival && !Protected && Live;
                    assert(Hit.Accepted == Accepted);
                    assert(Hit.Pages == Pages - (Accepted ? 1 : 0));
                    assert(Hit.Kill == (Accepted && Pages == 1));
                }
    }
    int Pages = MaxPages, TeamKills = 0;
    for (int Shot = 0; Shot < 5; ++Shot)
    {
        const FHit Hit = ResolveHit(Pages, true, false, true);
        Pages = Hit.Pages;
        TeamKills += Hit.Kill;
    }
    assert(TeamKills == 1 && Pages == 0);
    assert(!ResolveHit(MaxPages+1, true, false, true).Accepted);
    assert(!ResolveHit(-1, true, false, true).Accepted);
    assert(!IsMilestone(2) && IsMilestone(3) && IsMilestone(5) && IsMilestone(8) && !IsMilestone(9));
    assert(Winner(19,19) == -1 && Winner(Target,24) == 0 && Winner(8,Target) == 1);
    assert(Field(1,12) == 0 && Field(12,12) == 11 && Field(13,12) == 0);
    std::cout << "Deathmatch damage, single kill credit, team immunity, spawn protection, streaks and standings passed.\n";
}
