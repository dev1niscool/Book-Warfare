#if WITH_DEV_AUTOMATION_TESTS

#include "BWCampus.h"
#include "BWCharacter.h"
#include "BWContestRules.h"
#include "BWGameMode.h"
#include "BWInkBolt.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Misc/AutomationTest.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBWRoundRules, "BookWarfare.Rules.PagesAndStandings",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FBWRoundRules::RunTest(const FString& Parameters)
{
    using namespace BWContest;
    const FHit Friendly = ResolveHit(MaxPages, false, false, true);
    TestFalse(TEXT("friendly ink leaves a teammate alone"), Friendly.Accepted);
    TestEqual(TEXT("teammate keeps every page"), Friendly.Pages, MaxPages);
    const FHit Protected = ResolveHit(MaxPages, true, true, true);
    TestFalse(TEXT("a protected book cannot lose a page"), Protected.Accepted);
    TestEqual(TEXT("protected pages stay intact"), Protected.Pages, MaxPages);
    int Pages = MaxPages;
    for (int Remaining = MaxPages - 1; Remaining >= 0; --Remaining)
    {
        const FHit Hit = ResolveHit(Pages, true, false, true);
        TestTrue(TEXT("ordinary rival tag accepted"), Hit.Accepted);
        TestEqual(TEXT("each tag takes one page"), Hit.Pages, Remaining);
        TestTrue(TEXT("only the final page scores"), Hit.Kill == (Remaining == 0));
        Pages = Hit.Pages;
    }
    const FHit Duplicate = ResolveHit(Pages, true, false, true);
    TestFalse(TEXT("zero-page book cannot score twice"), Duplicate.Kill);
    TestFalse(TEXT("recess prevents a tag"), ResolveHit(MaxPages, true, false, false).Accepted);
    TestEqual(TEXT("tie"), Winner(10, 10), -1);
    TestEqual(TEXT("blue wins"), Winner(10, 11), 1);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBWBookLifeCycle, "BookWarfare.Books.PlayerLifecycle",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FBWBookLifeCycle::RunTest(const FString& Parameters)
{
    UWorld* World = UWorld::CreateWorld(EWorldType::Game, false);
    if (!TestNotNull(TEXT("isolated game world"), World)) return false;
    FActorSpawnParameters Spawn;
    Spawn.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
    const ABWGameMode* Mode = GetDefault<ABWGameMode>();
    APawn* Pawn = World->SpawnActor<APawn>(Mode->DefaultPawnClass.Get(), FVector(0, 0, 200), FRotator::ZeroRotator, Spawn);
    ABWCharacter* Book = Cast<ABWCharacter>(Pawn);
    if (TestNotNull(TEXT("the normal game mode spawns a playable book pawn"), Book))
    {
        Book->SetDuelState(true, true);
        TestTrue(TEXT("a newly spawned book participates"), Book->IsInPlay());
        TestTrue(TEXT("spawn protection is active"), Book->IsProtected());

        Book->SetDuelState(true, false);
        TestFalse(TEXT("protection expires"), Book->IsProtected());
        TestTrue(TEXT("an active book can collide"), Book->GetActorEnableCollision());
        TestFalse(TEXT("an active book is visible"), Book->IsHidden());

        Book->SetDuelState(false, true);
        TestFalse(TEXT("an out-of-play book is inactive"), Book->IsInPlay());
        TestFalse(TEXT("an inactive book cannot retain spawn protection"), Book->IsProtected());
        TestFalse(TEXT("an inactive book cannot block play"), Book->GetActorEnableCollision());
        TestTrue(TEXT("an inactive book is hidden"), Book->IsHidden());
        TestTrue(TEXT("an inactive book stops moving"), Book->GetCharacterMovement()->MovementMode == MOVE_None);

        Book->SetDuelState(true, true);
        TestTrue(TEXT("a respawned book rejoins play"), Book->IsInPlay());
        TestTrue(TEXT("respawn restores protection"), Book->IsProtected());
        TestTrue(TEXT("respawn restores collision"), Book->GetActorEnableCollision());
        TestFalse(TEXT("respawn restores visibility"), Book->IsHidden());
        TestTrue(TEXT("respawn restores movement"), Book->GetCharacterMovement()->MovementMode != MOVE_None);
        TestTrue(TEXT("book pawn replicates"), Book->GetIsReplicated());
    }
    TestTrue(TEXT("ink bolt actor replication is enabled"), GetDefault<ABWInkBolt>()->GetIsReplicated());
    World->DestroyWorld(false);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBWCampusLandmarks, "BookWarfare.Campus.LandmarkLookup",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FBWCampusLandmarks::RunTest(const FString& Parameters)
{
    const auto& Venues = ABWCampus::GetVenues();
    TestTrue(TEXT("multiple campus landmarks"), Venues.Num() > 1);
    TSet<FString> Names;
    for (int32 I = 0; I < Venues.Num(); ++I)
    {
        const auto& Venue = Venues[I];
        TestTrue(TEXT("landmark has a name"), !Venue.Name.IsEmpty());
        TestFalse(TEXT("distinct landmark names"), Names.Contains(Venue.Name));
        Names.Add(Venue.Name);
        TestTrue(TEXT("certified clearing can accommodate books"), Venue.Radius >= 500.f);
        TestFalse(TEXT("valid landmark center"), Venue.Center.ContainsNaN());
        TestEqual(TEXT("standing on the landmark identifies it"),
            ABWCampus::NearestLandmarkIndex(Venue.Center), I);
        TestEqual(TEXT("standing just beside the landmark identifies it"),
            ABWCampus::NearestLandmarkIndex(Venue.Center + FVector(120., -80., 92.)), I);
    }
    return true;
}

#endif
