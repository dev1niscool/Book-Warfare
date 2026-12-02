#include "BWInkBolt.h"
#include "BWArt.h"
#include "BWCharacter.h"
#include "BWGameMode.h"
#include "BWPlayerState.h"
#include "CollisionQueryParams.h"
#include "CollisionShape.h"
#include "Components/SceneComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/HitResult.h"
#include "Engine/World.h"
#include "GameFramework/GameStateBase.h"
#include "Net/UnrealNetwork.h"

ABWInkBolt::ABWInkBolt()
{
    bReplicates = true;
    bAlwaysRelevant = true;
    SetReplicateMovement(false);
    PrimaryActorTick.bCanEverTick = true;
    RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Ink trajectory"));
    Swirl = CreateDefaultSubobject<USceneComponent>(TEXT("Flying punctuation"));
    Swirl->SetupAttachment(RootComponent);
    using BWArt::EShape;
    auto Add = [this](const TCHAR* Name,EShape Shape,FVector Offset,FVector Size,FRotator Rotation=FRotator::ZeroRotator)
    {
        auto* Part = BWArt::Shape(this,Name,Shape,Swirl,Offset,Size,Rotation);
        Part->SetCastShadow(false);
        return Part;
    };
    Droplets.Add(Add(TEXT("Blot"),EShape::Sphere,FVector::ZeroVector,FVector(26,22,23)));
    Droplets.Add(Add(TEXT("Trailing ink"),EShape::Sphere,FVector(-19,2,2),FVector(14,11,11)));
    Droplets.Add(Add(TEXT("Trailing dot"),EShape::Sphere,FVector(-33,-2,1),FVector(8,7,7)));
    Flecks.Add(Add(TEXT("Ink glint"),EShape::Sphere,FVector(5,-6,8),FVector(9,5,4)));
    Flecks.Add(Add(TEXT("Comma stroke"),EShape::Sphere,FVector(-9,10,2),FVector(15,3,4),FRotator(10,-30,0)));
    Flecks.Add(Add(TEXT("Comma point"),EShape::Sphere,FVector(-15,12,0),FVector(4,4,4)));
    Swirl->SetVisibility(false,true);
}

void ABWInkBolt::Launch(const FVector& Origin,const FVector& Direction,int32 House)
{
    if (!HasAuthority() || Flight.StartTime >= 0.f || Direction.IsNearlyZero() || Direction.ContainsNaN()) return;
    Flight.Origin = Origin;
    Flight.Heading = Direction.GetSafeNormal();
    Flight.House = uint8(House);
    Flight.StartTime = GetWorld()->GetTimeSeconds();
    OnRep_Flight();
    SetLifeSpan(ABWCharacter::BoltLifetime+.25f);
    ForceNetUpdate();
}

float ABWInkBolt::CurrentAge() const
{
    const AGameStateBase* State = GetWorld()->GetGameState();
    const double Now = !HasAuthority() && State ? State->GetServerWorldTimeSeconds() : GetWorld()->GetTimeSeconds();
    return FMath::Clamp(float(Now-Flight.StartTime),0.f,ABWCharacter::BoltLifetime);
}

void ABWInkBolt::OnRep_Flight()
{
    if (Flight.StartTime < 0.f) return;
    const FVector Offset = Flight.Heading * (HasAuthority() ? 0.f : CurrentAge()*ABWCharacter::BoltSpeed);
    SetActorLocationAndRotation(Flight.Origin+Offset,Flight.Heading.Rotation());
    if (GetNetMode() == NM_DedicatedServer) return;
    for (UStaticMeshComponent* Part : Droplets) BWArt::Tint(Part,BWArt::HouseColor(Flight.House));
    for (UStaticMeshComponent* Part : Flecks) BWArt::Tint(Part,FColor(255,219,98));
    Swirl->SetVisibility(true,true);
}

bool ABWInkBolt::SweepTo(const FVector& Destination)
{
    auto* Caster = Cast<ABWCharacter>(GetInstigator());
    auto* Match = GetWorld()->GetAuthGameMode<ABWGameMode>();
    if (!Caster || !Match || !Match->IsPlayActive()) return true;
    // A cast that has already left a binding finishes its flight if the caster is reshelved.
    FCollisionQueryParams Query(SCENE_QUERY_STAT(EnchantedInk),true,Caster);
    const FCollisionShape Shape = FCollisionShape::MakeSphere(11.f);
    FHitResult Hit;
    while (GetWorld()->SweepSingleByChannel(Hit,GetActorLocation(),Destination,FQuat::Identity,ECC_Visibility,Shape,Query))
    {
        ABWCharacter* Other = Cast<ABWCharacter>(Hit.GetActor());
        if (!Other)
        {
            Caster->PlayInkCue(Hit.Location,EBWInkCue::Surface);
            return true;
        }
        const ABWPlayerState* OtherState = Other->GetPlayerState<ABWPlayerState>();
        if (!OtherState || !Other->IsInPlay() || Other->IsProtected() || OtherState->House == Flight.House)
        {
            // Repeat the full segment: a friend or a ward can overlap another book or a wall.
            Query.AddIgnoredActor(Other);
            continue;
        }
        if (Match->HitBook(Caster,Other))
        {
            const EBWInkCue Cue = IsValid(Other) && Other->IsInPlay() ? EBWInkCue::Page : EBWInkCue::Rebind;
            Caster->PlayInkCue(Hit.Location,Cue);
        }
        return true;
    }
    return false;
}

void ABWInkBolt::Tick(float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);
    if (Flight.StartTime < 0.f) return;
    const float Age = CurrentAge();
    const FVector Destination = Flight.Origin+Flight.Heading*(Age*ABWCharacter::BoltSpeed);
    if (HasAuthority() && !GetActorLocation().Equals(Destination,.001) && SweepTo(Destination))
    {
        Destroy();
        return;
    }
    SetActorLocation(Destination);
    if (Age >= ABWCharacter::BoltLifetime)
    {
        if (HasAuthority()) Destroy();
        else Swirl->SetVisibility(false,true);
        return;
    }
    if (GetNetMode() != NM_DedicatedServer) Swirl->SetRelativeRotation(FRotator(0,0,Age*400.f));
}

void ABWInkBolt::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
    Super::GetLifetimeReplicatedProps(OutLifetimeProps);
    DOREPLIFETIME_CONDITION(ABWInkBolt,Flight,COND_InitialOnly);
}
