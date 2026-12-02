#include "BWGameMode.h"

#include "BWBotController.h"
#include "BWCampus.h"
#include "BWCharacter.h"
#include "BWContestRules.h"
#include "BWPlayerState.h"
#include "CollisionQueryParams.h"
#include "Components/CapsuleComponent.h"
#include "CollisionShape.h"
#include "Engine/HitResult.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"

namespace
{
    const FVector Up(0, 0, 1);

    bool CanArrive(UWorld& World, const FVector& Focus, const FVector& Spot, AActor* Ignore, FVector& Center)
    {
        const auto* Capsule = GetDefault<ABWCharacter>()->GetCapsuleComponent();
        const double Radius = Capsule->GetUnscaledCapsuleRadius(), HalfHeight = Capsule->GetUnscaledCapsuleHalfHeight();
        const FCollisionQueryParams Query(SCENE_QUERY_STAT(CampusArrival), false, Ignore);
        const FCollisionObjectQueryParams Static(ECC_WorldStatic);
        FHitResult Floor;
        if (!World.LineTraceSingleByObjectType(Floor, Spot + Up * 125., Spot - Up * 450., Static, Query) ||
            Floor.ImpactNormal.Z < .48 || Floor.bStartPenetrating) return false;
        Center = Floor.ImpactPoint + Up * (HalfHeight + 6. + Radius * (1. / Floor.ImpactNormal.Z - 1.));
        if (World.OverlapBlockingTestByChannel(Center, FQuat::Identity, ECC_Pawn,
            FCollisionShape::MakeCapsule(Radius+4., HalfHeight+2.), Query)) return false;
        // A floor trace alone could put an arriving book inside the building on
        // the other side of a thin wall. Require a clear shoulder-height approach.
        FVector From = Focus;
        From.Z = FMath::Max(Focus.Z, Center.Z);
        return !World.SweepTestByObjectType(From, Center, FQuat::Identity, Static,
            FCollisionShape::MakeSphere(21.f), Query);
    }
}

FVector ABWGameMode::ArrivalFocus(AController* Reader) const
{
    const auto& Landmarks = ABWCampus::GetVenues();
    const FVector Yard = Landmarks.IsEmpty() ? FVector::ZeroVector : Landmarks[0].Center;
    const APawn* OldBook = Reader ? Reader->GetPawn() : nullptr;
    const FVector OldPlace = OldBook ? OldBook->GetActorLocation() : Yard;
    const bool bCanReturn = OldBook && OldPlace.Z > -500 && !OldPlace.ContainsNaN();
    // Readers resume near their last edition. A new reader joins the active
    // group. Bots that lost their readers return near the nearest human.
    if (bCanReturn && Reader->IsPlayerController()) return OldPlace;
    const ABWCharacter* Closest = nullptr;
    double Best = TNumericLimits<double>::Max();
    for (FConstPlayerControllerIterator It=GetWorld()->GetPlayerControllerIterator(); It; ++It)
    {
        const APlayerController* PC = It->Get();
        const auto* Book = PC ? Cast<ABWCharacter>(PC->GetPawn()) : nullptr;
        if (!Book || Book==OldBook || !Book->IsInPlay() || Book->GetActorLocation().Z < -500.) continue;
        const double Distance = FVector::DistSquared2D(bCanReturn ? OldPlace : Yard, Book->GetActorLocation());
        if (Distance < Best) { Best=Distance; Closest=Book; }
    }
    if (Closest && (!bCanReturn || Best > FMath::Square(1600.))) return Closest->GetActorLocation();
    return bCanReturn ? OldPlace : Yard;
}

bool ABWGameMode::FindCampusArrival(const FVector& NearLocation, AActor* Ignore, FTransform& Out)
{
    UWorld* World = GetWorld();
    const auto& Landmarks = ABWCampus::GetVenues();
    if (!World || Landmarks.IsEmpty() || NearLocation.ContainsNaN()) return false;
    const auto Search = [&](const FVector& Focus, double Spread)
    {
        for (int32 I=0; I<24; ++I)
        {
            const double Angle=(++SpawnSerial)*2.39996323;
            const FVector Radial(FMath::Cos(Angle), FMath::Sin(Angle), 0);
            const double Range=I<16 ? Spread*(.72+.08*(I%5)) : (I<23 ? 185. : 0.);
            FVector Center;
            if (!CanArrive(*World,Focus,Focus+Radial*Range,Ignore,Center)) continue;
            Out=FTransform((-Radial).Rotation(),Center);
            return true;
        }
        return false;
    };
    if (Search(NearLocation, 720.)) return true;
    // Exceptional e.g. the previous location was airborne or outside the
    // survey. Try measured clearings in actual distance order.
    TArray<int32, TInlineAllocator<16>> Order;
    for (int32 I=0; I<Landmarks.Num(); ++I) Order.Add(I);
    Order.Sort([&](int32 A,int32 B) {
        return FVector::DistSquared2D(NearLocation,Landmarks[A].Center)<FVector::DistSquared2D(NearLocation,Landmarks[B].Center);
    });
    for (int32 I : Order) if (Search(Landmarks[I].Center, Landmarks[I].Radius*.65)) return true;
    return false;
}

bool ABWGameMode::PlaceOnCampus(ABWCharacter* Book)
{
    if (!IsValid(Book)) return false;
    FTransform Start;
    if (!FindCampusArrival(ArrivalFocus(Book->GetController()),Book,Start)) return false;
    if (!Book->TeleportTo(Start.GetLocation(),Start.Rotator(),false,true)) return false;
    Book->GetCharacterMovement()->StopMovementImmediately();
    if (AController* C = Book->GetController())
    {
        C->SetControlRotation(Start.Rotator());
        if (APlayerController* PC=Cast<APlayerController>(C)) PC->ClientSetRotation(Start.Rotator());
    }
    Book->ForceNetUpdate();
    return true;
}

bool ABWGameMode::RegroupMascot(ABWCharacter* Book, const FVector& NearLocation)
{
    if (!IsPlayActive() || !IsValid(Book) || !Book->GetController() ||
        !Book->GetController()->IsA<ABWBotController>() || !Book->IsInPlay()) return false;
    // A scooter can leave the books far behind. Shelve a lagging bot only
    // when no reader is nearby or watching it, and resume along the reader's route.
    bool bHuman = false;
    const FCollisionObjectQueryParams Static(ECC_WorldStatic);
    const FCollisionQueryParams Query(SCENE_QUERY_STAT(CampusRegroup),false,Book);
    for (FConstPlayerControllerIterator It=GetWorld()->GetPlayerControllerIterator(); It; ++It)
    {
        const APlayerController* PC=It->Get();
        const APawn* Viewer=PC ? PC->GetPawn() : nullptr;
        if (!Viewer) continue;
        bHuman = true;
        const FVector Eye=Viewer->GetPawnViewLocation();
        const FVector Toward=Book->GetActorLocation()-Eye;
        if (Toward.SizeSquared2D()<FMath::Square(6500.)) return false;
        if (Toward.SizeSquared2D()<FMath::Square(20000.) &&
            FVector::DotProduct(PC->GetControlRotation().Vector(),Toward.GetSafeNormal())>.28 &&
            !GetWorld()->LineTraceTestByObjectType(Eye,Book->GetAimPoint(),Static,Query)) return false;
    }
    FTransform Start;
    if (!bHuman || !FindCampusArrival(NearLocation,Book,Start) ||
        !Book->TeleportTo(Start.GetLocation(),Start.Rotator(),false,true)) return false;
    Book->GetCharacterMovement()->StopMovementImmediately();
    if (auto* PS=Book->GetPlayerState<ABWPlayerState>())
    {
        PS->ShieldUntil=GetWorld()->GetTimeSeconds()+BWContest::ProtectionSeconds;
        Book->SetDuelState(true,true);
        PS->ForceNetUpdate();
    }
    Book->ForceNetUpdate();
    return true;
}
