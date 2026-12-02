#include "BWPlayerState.h"
#include "Net/UnrealNetwork.h"

void ABWPlayerState::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& Out) const
{
    Super::GetLifetimeReplicatedProps(Out);
    DOREPLIFETIME(ABWPlayerState, House);
    DOREPLIFETIME(ABWPlayerState, Streak);
    DOREPLIFETIME(ABWPlayerState, TotalStamps);
}
