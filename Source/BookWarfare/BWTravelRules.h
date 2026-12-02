#pragma once

namespace BWTravel
{
    // Lives, wards and transport share one replicated byte. A receiver cannot
    // observe a reshelved player with the previous edition's scooter.
    using Flags = unsigned char;
    constexpr Flags Active = 1;
    constexpr Flags Protected = 2;
    constexpr Flags Riding = 4;

    constexpr bool CanCast(Flags State)
    {
        return (State & (Active | Protected | Riding)) == Active;
    }

    constexpr Flags SetScooter(Flags State, bool bRide)
    {
        if (!(State & Active)) return 0;
        return bRide ? State | Riding : State & ~Riding;
    }

    constexpr Flags SetLife(Flags State, bool bActive, bool bProtected)
    {
        if (!bActive) return 0;
        if (bProtected) return Active | Protected;
        return Active | (State & Riding);
    }
}
