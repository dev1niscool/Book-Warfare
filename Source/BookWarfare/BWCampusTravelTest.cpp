#if WITH_DEV_AUTOMATION_TESTS

#include "BWCampus.h"
#include "BWCharacter.h"
#include "BWGameMode.h"
#include "CollisionQueryParams.h"
#include "CollisionShape.h"
#include "Components/CapsuleComponent.h"
#include "Engine/HitResult.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Misc/AutomationTest.h"
#include "Misc/ScopeExit.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBWScooterLifecycle, "BookWarfare.Travel.RiderLifecycle",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FBWScooterLifecycle::RunTest(const FString& Parameters)
{
    UWorld* World = UWorld::CreateWorld(EWorldType::Game, false);
    if (!TestNotNull(TEXT("isolated authority world"), World)) return false;
    ON_SCOPE_EXIT { World->DestroyWorld(false); };

    FActorSpawnParameters Spawn;
    Spawn.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
    const ABWGameMode* Config = GetDefault<ABWGameMode>();
    ABWCharacter* Book = World->SpawnActor<ABWCharacter>(Config->DefaultPawnClass.Get(),
        FVector(0, 0, 200), FRotator::ZeroRotator, Spawn);
    if (!TestNotNull(TEXT("normal playable book"), Book)) return false;
    const float WalkingSpeed = Book->GetCharacterMovement()->MaxWalkSpeed;
    const FVector Start = Book->GetActorLocation();
    const auto* Capsule = Book->GetCapsuleComponent();
    const float WalkingRadius = Capsule->GetScaledCapsuleRadius();

    Book->SetDuelState(true, true);
    Book->SetRidingScooter(true);
    TestTrue(TEXT("a reader may mount during spawn protection"), Book->IsRidingScooter());
    Book->SetDuelState(true, false);
    TestTrue(TEXT("ward expiry preserves the rider"), Book->IsRidingScooter());
    TestFalse(TEXT("riding blocks the ordinary fire action"), Book->CanCastInk());
    TestEqual(TEXT("mounting sets the movement component's scooter speed"),
        Book->GetCharacterMovement()->MaxWalkSpeed, ABWCharacter::ScooterSpeed);
    TestTrue(TEXT("the scooter travels faster than walking"), ABWCharacter::ScooterSpeed > WalkingSpeed);
    TestTrue(TEXT("mounting keeps the same pawn position"), Book->GetActorLocation().Equals(Start));
    TestEqual(TEXT("the rider keeps the walker's collision radius"), Capsule->GetScaledCapsuleRadius(), WalkingRadius);

    const FVector Binding = Book->GetAimPoint();
    FHitResult Target;
    World->LineTraceSingleByChannel(Target, Binding - FVector(0, 180, 0), Binding + FVector(0, 180, 0), ECC_Visibility);
    TestTrue(TEXT("a hit trace can still tag the rider's binding"), Target.GetActor() == Book);

    Book->SetRidingScooter(false);
    TestTrue(TEXT("dismount enables casting again"), Book->CanCastInk());
    TestEqual(TEXT("dismount restores walking speed"), Book->GetCharacterMovement()->MaxWalkSpeed, WalkingSpeed);

    Book->SetRidingScooter(true);
    Book->SetDuelState(false, false);
    Book->SetRidingScooter(true);
    TestFalse(TEXT("a reshelved book cannot retain or mount a scooter"), Book->IsRidingScooter());
    Book->SetDuelState(true, true);
    TestFalse(TEXT("the next edition starts on foot"), Book->IsRidingScooter());
    TestFalse(TEXT("respawn protection still blocks fire on foot"), Book->CanCastInk());
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBWSharedCampusArrivals, "BookWarfare.Travel.SharedCampusArrivals",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FBWSharedCampusArrivals::RunTest(const FString& Parameters)
{
    UWorld* World = UWorld::CreateWorld(EWorldType::Game, false);
    if (!TestNotNull(TEXT("isolated campus world"), World)) return false;
    ON_SCOPE_EXIT { World->DestroyWorld(false); };

    ABWCampus* Campus = World->SpawnActor<ABWCampus>();
    ABWGameMode* Mode = World->SpawnActor<ABWGameMode>();
    if (!TestNotNull(TEXT("campus"), Campus) || !TestNotNull(TEXT("match mode"), Mode)) return false;
    Campus->DispatchBeginPlay();
    if (!TestTrue(TEXT("the real packed campus and collision loaded"), Campus->IsSurveyReady())) return false;

    const auto& Landmarks = ABWCampus::GetVenues();
    for (const TCHAR* Name : {TEXT("Tercentenary Theatre"), TEXT("Kirkland Court"), TEXT("Radcliffe Quadrangle")})
    {
        const int32 Index = Landmarks.IndexOfByPredicate([Name](const FBWVenue& Landmark)
        {
            return Landmark.Name == Name;
        });
        if (!TestTrue(FString::Printf(TEXT("%s has a certified clearing"), Name), Landmarks.IsValidIndex(Index)))
            return false;
        const FVector Focus = Landmarks[Index].Center;
        FTransform Arrival;
        if (!TestTrue(FString::Printf(TEXT("%s has a playable arrival on this campus"), Name),
            Mode->FindCampusArrival(Focus, nullptr, Arrival))) return false;
        TestEqual(TEXT("arrival stays at the requested landmark"),
            ABWCampus::NearestLandmarkIndex(Arrival.GetLocation()), Index);
        TestTrue(TEXT("arrival is within a short walk of the requested point"),
            FVector::DistSquared2D(Focus, Arrival.GetLocation()) < FMath::Square(1500.0));

        FActorSpawnParameters Spawn;
        Spawn.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::DontSpawnIfColliding;
        ABWCharacter* Occupant = World->SpawnActor<ABWCharacter>(ABWCharacter::StaticClass(),
            Arrival.GetLocation(), Arrival.Rotator(), Spawn);
        if (!TestNotNull(TEXT("the normal book capsule fits the arrival"), Occupant)) return false;
        FTransform Joining;
        if (!TestTrue(TEXT("another reader can join someone already there"),
            Mode->FindCampusArrival(Occupant->GetActorLocation(), nullptr, Joining))) return false;
        const double Diameter = Occupant->GetCapsuleComponent()->GetScaledCapsuleRadius() * 2.;
        TestTrue(TEXT("the new reader has clearance from the first"),
            FVector::DistSquared2D(Joining.GetLocation(), Occupant->GetActorLocation()) > FMath::Square(Diameter));
        TestEqual(TEXT("the second reader joins the same location"),
            ABWCampus::NearestLandmarkIndex(Joining.GetLocation()), Index);
    }
    // This continuous 594 m route was traced on the survey from the Yard to
    // Winthrop Courts. Sweep the real pawn shape over the packed Unreal
    // collision, allowing the same curb clearance as CharacterMovement.
    const FVector2D RouteMetres[] = {{38,-363}, {-6,-299}, {-46,-271}, {-62,-239}, {-102,-191},
        {-98,-187}, {-206,77}, {-178,105}, {-170,105}, {-143,91.2}};
    const auto* Book = GetDefault<ABWCharacter>();
    const auto* Capsule = Book->GetCapsuleComponent();
    const double StepHeight = Book->GetCharacterMovement()->MaxStepHeight;
    const double HalfHeight = Capsule->GetUnscaledCapsuleHalfHeight();
    const FCollisionShape Shape = FCollisionShape::MakeCapsule(Capsule->GetUnscaledCapsuleRadius(), HalfHeight);
    const FCollisionObjectQueryParams Static(ECC_WorldStatic);
    const FCollisionQueryParams Query(SCENE_QUERY_STAT(TestCampusRoute), false);
    FVector PreviousCenter = FVector::ZeroVector;
    bool bFirst = true;
    for (int32 Leg = 1; Leg < UE_ARRAY_COUNT(RouteMetres); ++Leg)
    {
        const FVector2D Start = RouteMetres[Leg-1], End = RouteMetres[Leg];
        const int32 Steps = FMath::CeilToInt(FVector2D::Distance(Start, End) * 2.);
        for (int32 I = bFirst ? 0 : 1; I <= Steps; ++I)
        {
            const FVector2D Point = FMath::Lerp(Start, End, double(I) / Steps) * 100.;
            const FVector At(Point.X, Point.Y, 0.);
            FHitResult Floor;
            if (!World->LineTraceSingleByObjectType(Floor, At + FVector(0,0,75), At - FVector(0,0,100),
                Static, Query) || Floor.ImpactNormal.Z < Book->GetCharacterMovement()->GetWalkableFloorZ())
            {
                AddError(FString::Printf(TEXT("No walkable ground on Yard–Winthrop route at %.1f, %.1f m"),
                    Point.X / 100., Point.Y / 100.));
                return false;
            }
            const FVector Center = Floor.ImpactPoint + FVector(0,0,HalfHeight + StepHeight + 2.);
            if (!bFirst && (FMath::Abs(Center.Z - PreviousCenter.Z) > StepHeight ||
                World->SweepTestByObjectType(PreviousCenter, Center, FQuat::Identity, Static, Shape, Query)))
            {
                AddError(FString::Printf(TEXT("Book capsule blocked on Yard–Winthrop route at %.1f, %.1f m"),
                    Point.X / 100., Point.Y / 100.));
                return false;
            }
            PreviousCenter = Center;
            bFirst = false;
        }
    }
    return true;
}

#endif
