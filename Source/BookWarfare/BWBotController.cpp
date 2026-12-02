#include "BWBotController.h"
#include "BWBook.h"
#include "BWCharacter.h"
#include "BWGameMode.h"
#include "Engine/World.h"

ABWBotController::ABWBotController()
{
    bWantsPlayerState = true;
    PrimaryActorTick.bCanEverTick = true;
    // Character movement consumes input each frame; target decisions use separate timers.
    PrimaryActorTick.TickInterval = 0.f;
    bSetControlRotationFromPawnOrientation = false;
}

void ABWBotController::Tick(float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);
    ABWCharacter* Reader = Cast<ABWCharacter>(GetPawn());
    ABWGameMode* Match = GetWorld()->GetAuthGameMode<ABWGameMode>();
    if (!Reader || !Match || !Match->IsPlayActive()) return;

    const double Now = GetWorld()->GetTimeSeconds();
    if (Now >= PickAgain || (Target.IsValid() && !Target->IsAvailable()))
    {
        Target.Reset();
        double Best = TNumericLimits<double>::Max();
        FCollisionQueryParams Sight;
        Sight.bTraceComplex = true;
        Sight.AddIgnoredActor(Reader);
        for (ABWBook* Book : Match->GetBooks())
        {
            if (!IsValid(Book) || !Book->IsAvailable()) continue;
            FHitResult Hit;
            if (GetWorld()->LineTraceSingleByChannel(Hit, Reader->GetPawnViewLocation(), Book->GetActorLocation(), ECC_Visibility, Sight)
                    && Hit.GetActor() != Book) continue;
            const double Rank = FVector::Dist2D(Reader->GetActorLocation(), Book->GetActorLocation()) + FMath::FRandRange(0.f, 1400.f);
            if (Rank < Best) { Best = Rank; Target = Book; }
        }
        PickAgain = Now + (Target.IsValid() ? FMath::FRandRange(4.2f, 5.4f) : .45f);
        if (Target.IsValid()) NextAttempt = Now + FMath::FRandRange(1.7f, 3.8f);
        Side = FMath::RandBool() ? 1.f : -1.f;
    }
    if (!Target.IsValid()) return;
    const FVector Offset = Target->GetActorLocation() - Reader->GetPawnViewLocation();
    const FRotator Facing = Offset.Rotation();
    SetControlRotation(Facing);
    const FVector Forward = Offset.GetSafeNormal2D();
    const double Distance = Offset.Size2D();
    if (Distance > 450) Reader->AddMovementInput(Forward, .54f);
    else if (Distance > 240) Reader->AddMovementInput(FVector(-Forward.Y, Forward.X, 0), Side * .26f);
    if (Now >= NextAttempt)
    {
        Reader->TryStamp();
        NextAttempt = Now + FMath::FRandRange(2.f, 4.f);
        PickAgain = FMath::Max(PickAgain, NextAttempt + .4);
    }
}
