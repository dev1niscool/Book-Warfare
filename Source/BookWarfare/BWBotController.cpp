#include "BWBotController.h"

#include "BWCampus.h"
#include "BWCharacter.h"
#include "BWGameMode.h"
#include "BWGameState.h"
#include "BWPlayerState.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"

namespace
{
    bool CanReceivePass(ABWCharacter* Book, int32 House, const FBWVenue& Field)
    {
        if (!IsValid(Book) || !Book->IsInPlay() || Book->IsProtected()) return false;
        const auto* Student = Book->GetPlayerState<ABWPlayerState>();
        return Student && Student->House != INDEX_NONE && Student->House != House &&
            FVector::DistSquared2D(Book->GetActorLocation(), Field.Center) <= FMath::Square(Field.Radius+60.0);
    }
}

ABWBotController::ABWBotController()
{
    bWantsPlayerState = true;
    PrimaryActorTick.bCanEverTick = true;
    bSetControlRotationFromPawnOrientation = false;
}

void ABWBotController::StartLap(ABWCharacter* Book, const FBWVenue& Field, double Now)
{
    Skater = Book;
    Partner.Reset();
    const FVector Offset = Book->GetActorLocation() - Field.Center;
    Angle = FMath::Atan2(Offset.Y, Offset.X);
    FRandomStream Pattern(GetUniqueID() ^ (RoundNumber * 701));
    TurnRate = Pattern.FRandRange(.25f,.39f) * (Pattern.RandRange(0,1) ? 1.0 : -1.0);
    Lane = Pattern.FRandRange(.38f,.65f);
    NextHop = Now + Pattern.FRandRange(5.f,8.f);
    NextPass = Now + Pattern.FRandRange(.3f,1.1f);
    NextPartnerCheck = Now;
    ChangePartnerAt = Now;
    NextCheck = Now + 1.25;
    LastPosition = Book->GetActorLocation();
    PartnerIndex = Pattern.RandRange(0,5);
}

void ABWBotController::SkateLap(ABWCharacter* Book, const FBWVenue& Field, float DeltaSeconds, double Now)
{
    Angle += TurnRate * DeltaSeconds;
    const FVector Here = Book->GetActorLocation();
    const double Radius = Lane * Field.Radius;
    const FVector Mark = Field.Center + FVector(Radius*FMath::Cos(Angle), Radius*FMath::Sin(Angle), 0);
    const FVector ToMark(Mark.X-Here.X, Mark.Y-Here.Y, 0);
    Book->AddMovementInput(ToMark.GetSafeNormal(), float(FMath::Clamp(ToMark.Size()/210.0, 0.0, .83)));

    if (Now >= NextCheck)
    {
        // A book bumping a neighbour skips a beat on its lap and changes lanes.
        if (ToMark.SizeSquared() > FMath::Square(115.0) &&
            FVector::DistSquared2D(Here, LastPosition) < FMath::Square(24.0))
        {
            Angle += FMath::Sign(TurnRate)*.72;
            Lane = Lane > .5 ? .38 : .64;
            NextHop = Now;
        }
        LastPosition = Here;
        NextCheck = Now + 1.25;
    }

    if (Now >= NextHop && Book->GetCharacterMovement()->IsMovingOnGround())
    {
        Book->Jump();
        NextHop = Now + 6.0 + Lane*3.0;
    }
    else
    {
        Book->StopJumping();
    }
}

ABWCharacter* ABWBotController::NextPartner(int32 House, const FBWVenue& Field)
{
    const auto* Scoreboard = GetWorld()->GetGameState<ABWGameState>();
    if (!Scoreboard || Scoreboard->PlayerArray.IsEmpty()) return nullptr;
    const int32 Count = Scoreboard->PlayerArray.Num();
    for (int32 I = 0; I < Count; ++I)
    {
        const int32 Slot = (PartnerIndex+I) % Count;
        const APlayerState* Student = Scoreboard->PlayerArray[Slot];
        auto* Book = Student ? Cast<ABWCharacter>(Student->GetPawn()) : nullptr;
        if (!CanReceivePass(Book,House,Field)) continue;
        PartnerIndex = (Slot+1) % Count;
        return Book;
    }
    return nullptr;
}

void ABWBotController::Tick(float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);
    auto* Book = Cast<ABWCharacter>(GetPawn());
    const auto* Match = GetWorld()->GetAuthGameMode<ABWGameMode>();
    const auto* State = GetWorld()->GetGameState<ABWGameState>();
    const auto* Student = GetPlayerState<ABWPlayerState>();
    if (!Book || !Match || !Student || Student->House == INDEX_NONE || !State ||
        !Match->IsPlayActive() || !Book->IsInPlay()) return;

    const TArray<FBWVenue>& Fields = ABWCampus::GetVenues();
    if (!Fields.IsValidIndex(State->VenueIndex)) return;
    const FBWVenue& Field = Fields[State->VenueIndex];
    const double Now = GetWorld()->GetTimeSeconds();
    if (Skater.Get() != Book || VenueIndex != State->VenueIndex || RoundNumber != State->RoundNumber)
    {
        VenueIndex = State->VenueIndex;
        RoundNumber = State->RoundNumber;
        StartLap(Book, Field, Now);
    }
    SkateLap(Book, Field, DeltaSeconds, Now);

    ABWCharacter* Other = Partner.Get();
    if (Now >= ChangePartnerAt || !CanReceivePass(Other,Student->House,Field))
    {
        Partner.Reset();
        if (Now < NextPartnerCheck) return;
        Other = NextPartner(Student->House, Field);
        Partner = Other;
        NextPartnerCheck = Now + .20;
        ChangePartnerAt = Now + 5.5;
    }
    if (!Other || Book->IsProtected()) return;

    // An ink pass takes time to cross the circle. Aim at the spot the receiving
    // cover will skate through; a small rhythmic wobble gives the passes character.
    const FVector Eye = Book->GetPawnViewLocation();
    const FVector Offset = Other->GetAimPoint()-Eye;
    FVector Pace = Other->GetVelocity();
    Pace.Z = 0;
    const double FirstEstimate = Offset.Size()/ABWCharacter::BoltSpeed;
    const double Travel = (Offset+Pace*FirstEstimate).Size()/ABWCharacter::BoltSpeed;
    const FVector Wobble(0, FMath::Sin(Angle*3.0)*6.0, FMath::Cos(Angle*2.0)*4.0);
    SetControlRotation((Offset + Pace*Travel + Wobble).Rotation());
    if (Now >= NextPass)
    {
        Book->TryFire();
        NextPass = Now + ABWCharacter::FireInterval + .19 + Lane*.19;
    }
}
