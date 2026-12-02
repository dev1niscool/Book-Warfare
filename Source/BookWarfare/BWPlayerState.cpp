#include "BWPlayerState.h"
#include "Net/UnrealNetwork.h"

void ABWPlayerState::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
    Super::GetLifetimeReplicatedProps(OutLifetimeProps);
    DOREPLIFETIME(ABWPlayerState, bLobbyReady);
    DOREPLIFETIME(ABWPlayerState, House);
    DOREPLIFETIME(ABWPlayerState, Streak);
    DOREPLIFETIME(ABWPlayerState, Kills);
    DOREPLIFETIME(ABWPlayerState, Deaths);
    DOREPLIFETIME(ABWPlayerState, Pages);
    DOREPLIFETIME(ABWPlayerState, RespawnAt);
}
