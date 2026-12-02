#if WITH_DEV_AUTOMATION_TESTS

#include "BWDuelRules.h"
#include "BWGameMode.h"
#include "BWGameState.h"
#include "BWPlayerState.h"
#include "Misc/AutomationTest.h"
#include "UObject/CoreNet.h"
#include "UObject/UnrealType.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBWDuelLobbyState, "BookWarfare.Duel.LobbyReplication",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FBWDuelLobbyState::RunTest(const FString& Parameters)
{
    const ABWGameMode* Mode = GetDefault<ABWGameMode>();
    const ABWGameState* Match = Cast<ABWGameState>(Mode->GameStateClass.GetDefaultObject());
    const ABWPlayerState* Player = Cast<ABWPlayerState>(Mode->PlayerStateClass.GetDefaultObject());
    if (!TestNotNull(TEXT("configured duel match state"), Match) ||
        !TestNotNull(TEXT("configured duel player state"), Player))
        return false;

    TestFalse(TEXT("a new seat starts unready"), Player->bLobbyReady);
    TestFalse(TEXT("a new world is not preparing a duel"), Match->bPreparingDuel);
    TestTrue(TEXT("a new world has no countdown deadline"), Match->LobbyStartsAt <= 0.f);

    auto CheckNetFields = [this](const AActor* State, const TArray<FName>& Names)
    {
        UClass* Class = State->GetClass();
        Class->SetUpRuntimeReplicationData();
        TArray<FLifetimeProperty> Registered;
        State->GetLifetimeReplicatedProps(Registered);
        for (const FName Name : Names)
        {
            const FProperty* Field = FindFProperty<FProperty>(Class, Name);
            const FString Label = FString::Printf(TEXT("%s.%s replicates to both seats"), *Class->GetName(), *Name.ToString());
            TestTrue(Label, Field && Field->HasAnyPropertyFlags(CPF_Net) &&
                Registered.ContainsByPredicate([Field](const FLifetimeProperty& Entry)
                {
                    return Entry.RepIndex == Field->RepIndex && Entry.Condition == COND_None;
                }));
        }
    };
    CheckNetFields(Player, {GET_MEMBER_NAME_CHECKED(ABWPlayerState, bLobbyReady)});
    CheckNetFields(Match, {
        GET_MEMBER_NAME_CHECKED(ABWGameState, bDuel),
        GET_MEMBER_NAME_CHECKED(ABWGameState, bLobby),
        GET_MEMBER_NAME_CHECKED(ABWGameState, bPreparingDuel),
        GET_MEMBER_NAME_CHECKED(ABWGameState, PreparingCampus),
        GET_MEMBER_NAME_CHECKED(ABWGameState, bPracticeDuel),
        GET_MEMBER_NAME_CHECKED(ABWGameState, KillTarget),
        GET_MEMBER_NAME_CHECKED(ABWGameState, DuelLoadSerial),
        GET_MEMBER_NAME_CHECKED(ABWGameState, LobbyStartsAt)
    });

    using namespace BWDuel;
    TestTrue(TEXT("both seats ready begins a countdown"),
             CountdownDecision(Seats, Seats, false, false) == ECountdownAction::Begin);
    TestTrue(TEXT("a departure at the deadline cancels"),
             CountdownDecision(Seats - 1, Seats - 1, true, true) == ECountdownAction::Cancel);
    return true;
}

#endif
