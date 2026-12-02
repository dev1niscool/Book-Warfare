#if WITH_DEV_AUTOMATION_TESTS

#include "BWBook.h"
#include "BWCampus.h"
#include "BWContestRules.h"
#include "Engine/World.h"
#include "Misc/AutomationTest.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBWRoundRules, "BookWarfare.Rules.ReturnsAndStandings",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FBWRoundRules::RunTest(const FString& Parameters)
{
    using namespace BWContest;
    TestEqual(TEXT("ordinary return"), Stamp(0, 0, false).Points, 1);
    TestEqual(TEXT("first edition"), Stamp(0, 0, true).Points, 2);
    TestEqual(TEXT("inclusive combo window"), Stamp(2, 8, false).Points, 2);
    TestEqual(TEXT("expired combo"), Stamp(2, 8.01, false).Streak, 1);
    TestEqual(TEXT("five consecutive"), Stamp(4, 1, true).Points, 4);
    TestEqual(TEXT("tie"), Winner(10, 10), -1);
    TestEqual(TEXT("blue wins"), Winner(10, 11), 1);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBWBookClaim, "BookWarfare.Books.OnlyOneReturnPerEdition",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FBWBookClaim::RunTest(const FString& Parameters)
{
    UWorld* World = UWorld::CreateWorld(EWorldType::Game, false);
    if (!TestNotNull(TEXT("isolated game world"), World)) return false;
    ABWBook* Book = World->SpawnActor<ABWBook>();
    if (TestNotNull(TEXT("native book actor"), Book))
    {
        const FVector Position(300, 1200, 175);
        Book->ResetBook(Position, true);
        TestTrue(TEXT("edition replicated state starts available"), Book->IsAvailable());
        TestTrue(TEXT("first edition flag"), Book->IsSpecial());
        TestTrue(TEXT("book placed at requested coordinates"), Book->GetActorLocation().Equals(Position));
        TestTrue(TEXT("first claim accepted"), Book->ClaimOnce());
        TestFalse(TEXT("second claim rejected"), Book->ClaimOnce());
        Book->ResetBook(Position + FVector(100, 0, 0), false);
        TestFalse(TEXT("regular edition restored"), Book->IsSpecial());
        TestTrue(TEXT("returned book can score again"), Book->ClaimOnce());
    }
    World->DestroyWorld(false);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBWVenueSchedule, "BookWarfare.Campus.FieldCircuit",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FBWVenueSchedule::RunTest(const FString& Parameters)
{
    const auto& Venues = ABWCampus::GetVenues();
    TestTrue(TEXT("more than one playable field"), Venues.Num() > 1);
    TSet<FString> Names;
    for (int32 I = 0; I < Venues.Num(); ++I)
    {
        const auto& Venue = Venues[I];
        TestTrue(TEXT("field has a name"), !Venue.Name.IsEmpty());
        TestFalse(TEXT("distinct fields"), Names.Contains(Venue.Name));
        Names.Add(Venue.Name);
        TestTrue(TEXT("enough room for team spawns"), Venue.Radius >= 500.f);
        TestFalse(TEXT("valid spawn center"), Venue.Center.ContainsNaN());
        TestEqual(TEXT("each field gets a round"), BWContest::Field(I + 1, Venues.Num()), I);
    }
    TestEqual(TEXT("circuit repeats"), BWContest::Field(Venues.Num() + 1, Venues.Num()), 0);
    return true;
}

#endif
