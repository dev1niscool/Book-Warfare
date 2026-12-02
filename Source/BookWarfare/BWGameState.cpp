#include "BWGameState.h"
#include "BWCampus.h"
#include "Net/UnrealNetwork.h"

void ABWGameState::OnRep_TeamScores()
{
    if (!bLoggedReceivedScore && GetNetMode() == NM_Client && (RiverKills > 0 || QuadKills > 0))
    {
        UE_LOG(LogTemp, Display, TEXT("BookWarfare: client received team score (%d, %d)"), RiverKills, QuadKills);
        bLoggedReceivedScore = true;
    }
}

void ABWGameState::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
    Super::GetLifetimeReplicatedProps(OutLifetimeProps);
    DOREPLIFETIME(ABWGameState, RiverKills);
    DOREPLIFETIME(ABWGameState, QuadKills);
    DOREPLIFETIME(ABWGameState, bLobby);
    DOREPLIFETIME(ABWGameState, bDuel);
    DOREPLIFETIME(ABWGameState, bPracticeDuel);
    DOREPLIFETIME(ABWGameState, bPreparingDuel);
    DOREPLIFETIME(ABWGameState, PreparingCampus);
    DOREPLIFETIME(ABWGameState, KillTarget);
    DOREPLIFETIME(ABWGameState, LobbyStartsAt);
    DOREPLIFETIME(ABWGameState, RoundNumber);
    DOREPLIFETIME(ABWGameState, WinningHouse);
    DOREPLIFETIME(ABWGameState, DuelLoadSerial);
    DOREPLIFETIME(ABWGameState, PhaseEndsAt);
    DOREPLIFETIME(ABWGameState, bIntermission);
    DOREPLIFETIME(ABWGameState, LastBulletin);
    DOREPLIFETIME(ABWGameState, RecentEliminations);
    DOREPLIFETIME(ABWGameState, EventId);
}
