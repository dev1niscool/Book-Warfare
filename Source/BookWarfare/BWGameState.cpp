#include "BWGameState.h"
#include "Net/UnrealNetwork.h"

void ABWGameState::OnRep_TeamScores()
{
    if (!bLoggedReceivedScore && GetNetMode() == NM_Client && (CrimsonScore > 0 || BlueScore > 0))
    {
        UE_LOG(LogTemp, Display, TEXT("BookWarfare: client received team score (%d, %d)"), CrimsonScore, BlueScore);
        bLoggedReceivedScore = true;
    }
}

void ABWGameState::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& Out) const
{
    Super::GetLifetimeReplicatedProps(Out);
    DOREPLIFETIME(ABWGameState, CrimsonScore);
    DOREPLIFETIME(ABWGameState, BlueScore);
    DOREPLIFETIME(ABWGameState, RoundNumber);
    DOREPLIFETIME(ABWGameState, WinningHouse);
    DOREPLIFETIME(ABWGameState, VenueIndex);
    DOREPLIFETIME(ABWGameState, PhaseEndsAt);
    DOREPLIFETIME(ABWGameState, bIntermission);
    DOREPLIFETIME(ABWGameState, LastBulletin);
    DOREPLIFETIME(ABWGameState, EventId);
}
