#include "../Source/BookWarfare/BWTravelRules.h"
#include <cassert>
#include <iostream>

int main()
{
    using namespace BWTravel;
    for (Flags Initial : {Flags(0), Active, Flags(Active | Protected), Flags(Active | Riding), Flags(Active | Protected | Riding)})
    {
        assert(CanCast(Initial) == (Initial == Active));
        assert(SetLife(Initial, false, true) == 0);
        assert(SetLife(Initial, true, true) == (Active | Protected));
        assert(SetScooter(Initial, true) == ((Initial & Active) ? (Initial | Riding) : 0));
        assert(SetScooter(Initial, false) == (Initial & ~Riding));
        assert(SetScooter(SetScooter(Initial, true), true) == SetScooter(Initial, true));
    }
    Flags State = SetLife(0, true, true);
    State = SetScooter(State, true);
    State = SetLife(State, true, false);
    assert(State == (Active | Riding)); // Ward expiry while crossing campus.
    assert(!CanCast(State));
    State = SetScooter(State, false);
    assert(CanCast(State));
    State = SetLife(SetScooter(State, true), false, false);
    assert(!CanCast(State) && SetScooter(State, true) == 0);
    State = SetLife(State, true, true);
    assert(State == (Active | Protected)); // A newly bound book is on foot.
    std::cout << "Scooter casting, mounting, ward expiry, reshelving and respawn passed.\n";
}
