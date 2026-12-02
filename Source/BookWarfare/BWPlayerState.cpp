#include "BWPlayerState.h"
#include "Net/UnrealNetwork.h"

void ABWPlayerState::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& Out) const
{
    Super::GetLifetimeReplicatedProps(Out);
    DOREPLIFETIME(ABWPlayerState, bLobbyReady);
    DOREPLIFETIME(ABWPlayerState, House);
    DOREPLIFETIME(ABWPlayerState, Streak);
    DOREPLIFETIME(ABWPlayerState, Kills);
    DOREPLIFETIME(ABWPlayerState, Deaths);
    DOREPLIFETIME(ABWPlayerState, Pages);
    DOREPLIFETIME(ABWPlayerState, RespawnAt);
}
