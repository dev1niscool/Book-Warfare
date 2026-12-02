#include "../Source/BookWarfare/BWContestRules.h"
#include <cassert>
#include <iostream>

int main()
{
    using namespace BWContest;
    assert(Stamp(0, 0, false).Points == 1);
    assert(Stamp(0, 0, true).Points == 2);
    assert(Stamp(2, 8.0, false).Points == 2);
    assert(Stamp(2, 8.00001, false).Streak == 1);
    assert(Stamp(7, -1.0, true).Points == 2);
    assert(Stamp(4, 1.0, true).Points == 4);
    assert(Stamp(7, 1.0, false).Points == 4);
    assert(Stamp(8, 1.0, false).Points == 1);
    assert(Stamp(12, 1.0, true).Points == 5);
    assert(Winner(35, 35) == -1 && Winner(36, 34) == 0 && Winner(34, 36) == 1);
    assert(Field(0, 0) == 0 && Field(1, 12) == 0 && Field(12, 12) == 11 && Field(13, 12) == 0);
    std::cout << "Contest scoring, timeout, tie and field rotation checks passed.\n";
}
