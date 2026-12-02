#include "BWBotController.h"

#include "BWCharacter.h"
#include "BWGameMode.h"
#include "BWGameState.h"
#include "BWPlayerState.h"
#include "CollisionQueryParams.h"
#include "CollisionShape.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"

namespace
{
    constexpr double CircleDistance=1550.;
    constexpr double PassDistance=3600.;
    bool ClearForPass(UWorld& World,const ABWCharacter& Book,const ABWCharacter& Other)
    {
        return !World.LineTraceTestByObjectType(Book.GetPawnViewLocation(),Other.GetAimPoint(),
            FCollisionObjectQueryParams(ECC_WorldStatic),FCollisionQueryParams(SCENE_QUERY_STAT(ReadingCircle),false,&Book));
    }
}

ABWBotController::ABWBotController()
{
    bWantsPlayerState = true;
    PrimaryActorTick.bCanEverTick = true;
    bSetControlRotationFromPawnOrientation = false;
}

ABWCharacter* ABWBotController::ChooseReader() const
{
    const auto* Match=GetWorld()->GetGameState<ABWGameState>();
    const auto* Self=GetPlayerState<ABWPlayerState>();
    if (!Match || !Self) return nullptr;
    // Share the bot roster across human readers. If two friends head to
    // different houses, the whole pack need not gather around just one.
    TArray<ABWCharacter*, TInlineAllocator<8>> Readers;
    int32 EarlierBots=0;
    for (const APlayerState* PS : Match->PlayerArray)
    {
        if (!PS) continue;
        if (PS->IsABot())
        {
            if (PS->GetPlayerId()<Self->GetPlayerId()) ++EarlierBots;
            continue;
        }
        auto* Reader=Cast<ABWCharacter>(PS->GetPawn());
        if (Reader && Reader->IsInPlay()) Readers.Add(Reader);
    }
    Readers.Sort([](const ABWCharacter& A,const ABWCharacter& B)
    {
        return A.GetPlayerState()->GetPlayerId()<B.GetPlayerState()->GetPlayerId();
    });
    return Readers.IsEmpty()?nullptr:Readers[EarlierBots%Readers.Num()];
}

ABWCharacter* ABWBotController::NearbyPartner(const ABWCharacter& Book,int32 House) const
{
    const auto* Match=GetWorld()->GetGameState<ABWGameState>();
    if (!Match) return nullptr;
    ABWCharacter* Nearest=nullptr;
    double Best=TNumericLimits<double>::Max();
    for (const APlayerState* Student : Match->PlayerArray)
    {
        const auto* PS=Cast<ABWPlayerState>(Student);
        auto* Other=PS ? Cast<ABWCharacter>(PS->GetPawn()) : nullptr;
        if (!Other || !Other->IsInPlay() || Other->IsProtected() || PS->House==INDEX_NONE || PS->House==House) continue;
        const double Distance=FVector::DistSquared(Book.GetPawnViewLocation(),Other->GetAimPoint());
        if (Distance>PassDistance*PassDistance || !ClearForPass(*GetWorld(),Book,*Other)) continue;
        const double Rank=Distance*(PS->IsABot()?1.:.70)*(Other==Partner.Get()?.65:1.);
        if (Rank<Best) { Best=Rank; Nearest=Other; }
    }
    return Nearest;
}

bool ABWBotController::HasOpenApproach(const ABWCharacter& Book,const FVector& Point) const
{
    // Probe above the walkable step allowance. CharacterMovement supplies the
    // capsule, gravity and actual stair climbing while following these markers.
    const FVector Lift(0,0,2);
    return !GetWorld()->SweepTestByObjectType(Book.GetActorLocation()+Lift,Point+Lift,FQuat::Identity,
        FCollisionObjectQueryParams(ECC_WorldStatic),FCollisionShape::MakeSphere(29.f),
        FCollisionQueryParams(SCENE_QUERY_STAT(CampusBookRoute),false,&Book));
}

void ABWBotController::RememberReader(const ABWCharacter& Book,ABWCharacter* Reader)
{
    if (Leader.Get()!=Reader) { Footsteps.Reset(); Leader=Reader; StartPlace=Book.GetActorLocation(); }
    if (!Reader) return;
    const FVector Here=Reader->GetActorLocation();
    if (!Footsteps.IsEmpty() && FVector::DistSquared2D(Footsteps.Last(),Here)>FMath::Square(3000.))
        Footsteps.Reset(); // New edition, not a traversable segment.
    if (!Reader->GetCharacterMovement()->IsMovingOnGround()) return;
    if (Footsteps.IsEmpty() || FVector::DistSquared(Here,Footsteps.Last())>FMath::Square(155.))
    {
        if (Footsteps.Num()>=384) Footsteps.RemoveAt(0,64,EAllowShrinking::No);
        Footsteps.Add(Here);
    }
}

FVector ABWBotController::NextFootstep(const ABWCharacter& Book,const FVector& Reader)
{
    const FVector Here=Book.GetActorLocation();
    if (HasOpenApproach(Book,Reader)) { Footsteps.Reset(); return Reader; }
    // These are the reader's own positions through gates, paths and stairs.
    // Skip points only when a book-width sweep confirms the shortcut.
    while (Footsteps.Num()>1 && FVector::DistSquared2D(Here,Footsteps[0])<FMath::Square(160.))
        Footsteps.RemoveAt(0,1,EAllowShrinking::No);
    for (int32 I=FMath::Min(Footsteps.Num()-1,18); I>0; --I)
    {
        if (!HasOpenApproach(Book,Footsteps[I])) continue;
        Footsteps.RemoveAt(0,I,EAllowShrinking::No);
        break;
    }
    return Footsteps.IsEmpty()?Reader:Footsteps[0];
}

void ABWBotController::PickTravelDirection(ABWCharacter& Book,const FVector& Goal)
{
    const FVector From=Book.GetActorLocation();
    const FVector Preferred=(Goal-From).GetSafeNormal2D();
    WalkDirection=FVector::ZeroVector;
    for (double Degrees : {0.,32.,-32.,65.,-65.,98.,-98.})
    {
        const FVector Candidate=Preferred.RotateAngleAxis(Degrees*DetourSide,FVector::UpVector);
        if (HasOpenApproach(Book,From+Candidate*160.)) { WalkDirection=Candidate; break; }
    }
}

void ABWBotController::Tick(float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);
    auto* Book=Cast<ABWCharacter>(GetPawn());
    auto* Match=GetWorld()->GetAuthGameMode<ABWGameMode>();
    const auto* Student=GetPlayerState<ABWPlayerState>();
    if (!Book || !Match || !Student || Student->House==INDEX_NONE || !Match->IsPlayActive() || !Book->IsInPlay()) return;
    const double Now=GetWorld()->GetTimeSeconds();
    const FVector Here=Book->GetActorLocation();
    if (Skater.Get()!=Book || FVector::DistSquared2D(Here,LastPosition)>FMath::Square(4000.))
    {
        Skater=Book; StartPlace=LastPosition=Here; Footsteps.Reset(); Leader.Reset(); Partner.Reset();
        FRandomStream Tune(GetUniqueID());
        Angle=Tune.FRandRange(0.f,6.28f); LapRadius=Tune.FRandRange(440.f,710.f);
        DetourSide=Tune.RandRange(0,1)?1:-1; TurnRate=DetourSide*Tune.FRandRange(.25f,.39f);
        NextLook=Now; NextMove=Now; NextCheck=Now+1.1; NextHop=Now+Tune.FRandRange(4.f,8.f);
        NextPass=Now+Tune.FRandRange(.1f,.5f); NextRegroup=Now+5.;
    }
    Angle+=TurnRate*DeltaSeconds;
    if (Now>=NextLook)
    {
        RememberReader(*Book,ChooseReader());
        Partner=NearbyPartner(*Book,Student->House);
        NextLook=Now+.27;
    }
    const ABWCharacter* Reader=Leader.Get();
    const FVector Center=Reader && Reader->IsInPlay()?Reader->GetActorLocation():StartPlace;
    const double Distance=FVector::Dist2D(Here,Center);
    if (Now>=NextMove)
    {
        const bool bNear=Distance<CircleDistance && HasOpenApproach(*Book,Center);
        const FVector Goal=bNear ? Center+FVector(FMath::Cos(Angle)*LapRadius,FMath::Sin(Angle)*LapRadius,0)
                                 : NextFootstep(*Book,Center);
        PickTravelDirection(*Book,Goal);
        NextMove=Now+.15;
    }
    Book->AddMovementInput(WalkDirection,Distance>CircleDistance?1.f:.68f);
    if (Now>=NextCheck)
    {
        if (FVector::DistSquared2D(Here,LastPosition)<FMath::Square(22.)) { DetourSide*=-1; Angle+=.8; NextHop=Now; }
        LastPosition=Here; NextCheck=Now+1.1;
    }
    if (Now>=NextHop && Book->GetCharacterMovement()->IsMovingOnGround())
    {
        Book->Jump(); NextHop=Now+6.+FMath::Abs(TurnRate)*4.;
    }
    else Book->StopJumping();

    if (Reader && Distance>7500. && Now>=NextRegroup)
    {
        // Use a recent footprint roughly 12m back when available. Other readers
        // and line of sight are checked again on the authoritative game mode.
        FVector Return=Center;
        for (int32 I=Footsteps.Num()-1; I>=0; --I)
        {
            const double Back=FVector::DistSquared2D(Footsteps[I],Center);
            if (Back>FMath::Square(1800.)) break;
            Return=Footsteps[I];
            if (Back>FMath::Square(1100.)) break;
        }
        NextRegroup=Now+4.;
        if (Match->RegroupMascot(Book,Return)) { Footsteps.Reset(); LastPosition=Book->GetActorLocation(); return; }
    }
    ABWCharacter* Other=Partner.Get();
    if (!Other || !Other->IsInPlay() || Other->IsProtected() || !Book->CanCastInk())
    {
        if (!WalkDirection.IsNearlyZero()) SetControlRotation(WalkDirection.Rotation());
        return;
    }
    const FVector Offset=Other->GetAimPoint()-Book->GetPawnViewLocation();
    if (Offset.SizeSquared()>PassDistance*PassDistance) return;
    FVector Pace=Other->GetVelocity(); Pace.Z=0;
    const double Travel=(Offset+Pace*(Offset.Size()/ABWCharacter::BoltSpeed)).Size()/ABWCharacter::BoltSpeed;
    const FVector Wobble(0,FMath::Sin(Angle*3.)*6.,FMath::Cos(Angle*2.)*4.);
    SetControlRotation((Offset+Pace*Travel+Wobble).Rotation());
    if (Now>=NextPass)
    {
        if (ClearForPass(*GetWorld(),*Book,*Other)) Book->TryFire();
        NextPass=Now+ABWCharacter::FireInterval+.20;
    }
}
