#include "BWCharacter.h"
#include "BWArt.h"
#include "BWBook.h"
#include "BWGameMode.h"
#include "BWGameState.h"
#include "BWPlayerState.h"
#include "Camera/CameraComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/InputComponent.h"
#include "Components/SceneComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/TextRenderComponent.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/Controller.h"

namespace
{
    constexpr float WalkSpeed = 625.f;
    constexpr float RunSpeed = 965.f;
    constexpr double StampInterval = .42;
    const FVector HandRest(47,21,-23);
}

ABWCharacter::ABWCharacter()
{
    bReplicates = true;
    PrimaryActorTick.bCanEverTick = true;
    bUseControllerRotationYaw = true;
    GetCapsuleComponent()->InitCapsuleSize(36.f, 92.f);
    BaseEyeHeight = 64.f;
    UCharacterMovementComponent* Movement = GetCharacterMovement();
    Movement->bOrientRotationToMovement = false;
    Movement->MaxWalkSpeed = WalkSpeed;
    Movement->JumpZVelocity = 500.f;
    Movement->AirControl = .35f;
    Movement->MaxStepHeight = 50.f;
    Movement->SetWalkableFloorAngle(62.f);
    Camera = CreateDefaultSubobject<UCameraComponent>(TEXT("Courier eyes"));
    Camera->SetupAttachment(RootComponent);
    Camera->SetRelativeLocation(FVector(0,0,BaseEyeHeight));
    Camera->bUsePawnControlRotation = true;
    Camera->FieldOfView = 91.f;

    Hand = CreateDefaultSubobject<USceneComponent>(TEXT("Stamp hand"));
    Hand->SetupAttachment(Camera);
    Hand->SetRelativeLocation(HandRest);
    Uniform = CreateDefaultSubobject<USceneComponent>(TEXT("Book courier"));
    Uniform->SetupAttachment(RootComponent);
    using BWArt::EShape;
    auto Add = [this](USceneComponent* Parent,TArray<TObjectPtr<UStaticMeshComponent>>& Finish,
        const TCHAR* Name, EShape Shape, FVector At, FVector Size, FRotator Rotation=FRotator::ZeroRotator)
    {
        UStaticMeshComponent* Part = BWArt::Shape(this,Name,Shape,Parent,At,Size,Rotation);
        if (Parent == Hand.Get())
        {
            Part->SetOnlyOwnerSee(true);
            Part->SetCastShadow(false);
        }
        else
        {
            Part->SetOwnerNoSee(true);
        }
        Finish.Add(Part);
    };

    // An oversized brass library date stamp, with a knurled band and a turned wooden handle.
    Add(Hand,Lacquer,TEXT("Vulcanised stamp face"),EShape::Block,FVector(0,0,-2),FVector(20,14,3));
    Add(Hand,Wood,TEXT("Mahogany stamp base"),EShape::Block,FVector(0,0,.4),FVector(21,15,3));
    Add(Hand,Brass,TEXT("Brass upper plate"),EShape::Block,FVector(0,0,2.3),FVector(18,13,.9));
    Add(Hand,Brass,TEXT("Flared ferrule"),EShape::Cylinder,FVector(0,0,4),FVector(8,8,3.5));
    Add(Hand,Wood,TEXT("Handle neck"),EShape::Cylinder,FVector(0,0,7.2),FVector(5,5,6));
    Add(Hand,HouseTrim,TEXT("Oxblood grip"),EShape::Sphere,FVector(0,0,12),FVector(12,10,8));
    Add(Hand,Brass,TEXT("Brass handle button"),EShape::Cylinder,FVector(0,0,15.7),FVector(4,4,.8));
    Add(Hand,Brass,TEXT("Drawer nameplate"),EShape::Block,FVector(-10.6,0,.5),FVector(.5,11,2.4));
    UTextRenderComponent* Label = CreateDefaultSubobject<UTextRenderComponent>(TEXT("Library stamp engraving"));
    Label->SetupAttachment(Hand);
    Label->SetRelativeLocationAndRotation(FVector(-10.88,0,.5),FRotator(0,180,0));
    Label->SetHorizontalAlignment(EHTA_Center);
    Label->SetVerticalAlignment(EVRTA_TextCenter);
    Label->SetWorldSize(2.25f);
    Label->SetText(FText::FromString(TEXT("OVERDUE")));
    Label->SetTextRenderColor(FColor(49,35,41));
    Label->SetOnlyOwnerSee(true);
    Label->SetCastShadow(false);
    Label->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Add(Hand,Leather,TEXT("Gloved palm"),EShape::Sphere,FVector(-5,6.5,6),FVector(13,10,11));
    Add(Hand,HouseTrim,TEXT("Jacket cuff"),EShape::Cylinder,FVector(-8,10,1),FVector(11,11,10),FRotator(0,0,-31));

    // Other couriers are walking library volumes in mortarboards, with a canvas dispatch bag.
    Add(Uniform,HouseTrim,TEXT("Clothbound coat"),EShape::Block,FVector(0,0,-18),FVector(35,50,62));
    Add(Uniform,Brass,TEXT("Gilt jacket border"),EShape::Block,FVector(17.7,0,-40),FVector(1,46,2));
    Add(Uniform,Parchment,TEXT("Book block"),EShape::Block,FVector(1,0,37),FVector(39,49,43));
    Add(Uniform,HouseTrim,TEXT("Back book board"),EShape::Block,FVector(-18,0,37),FVector(5,53,48));
    Add(Uniform,Lacquer,TEXT("Cloth spine"),EShape::Block,FVector(0,-24,37),FVector(43,5,47));
    Add(Uniform,Lacquer,TEXT("Mortarboard cap"),EShape::Cylinder,FVector(0,0,62),FVector(45,45,8));
    Add(Uniform,Lacquer,TEXT("Mortarboard square"),EShape::Block,FVector(0,0,68),FVector(51,51,3),FRotator(0,35,0));
    Add(Uniform,Brass,TEXT("Tassel cord"),EShape::Cylinder,FVector(0,31,60),FVector(2.8,2.8,18));
    Add(Uniform,Brass,TEXT("Silk tassel"),EShape::Cone,FVector(0,31,48),FVector(7,7,10));
    Add(Uniform,Leather,TEXT("Dispatch bag"),EShape::Block,FVector(-3,26,-21),FVector(28,11,27),FRotator(-8,0,0));
    Add(Uniform,Leather,TEXT("Dispatch strap"),EShape::Block,FVector(18.5,0,-13),FVector(2.5,6,63),FRotator(0,0,35));
    Add(Uniform,Brass,TEXT("Bag clasp"),EShape::Block,FVector(-1,32,-18),FVector(8,2,5));
    for (int32 Side : {-1,1})
    {
        const FString Prefix = Side < 0 ? TEXT("Left ") : TEXT("Right ");
        Add(Uniform,Lacquer,*(Prefix+TEXT("ink eye")),EShape::Sphere,FVector(21,Side*10,40),FVector(3,5,8));
        Add(Uniform,HouseTrim,*(Prefix+TEXT("sleeve")),EShape::Sphere,FVector(0,Side*29,-13),FVector(17,17,40));
        Add(Uniform,Leather,*(Prefix+TEXT("mitten")),EShape::Sphere,FVector(4,Side*29,-35),FVector(16,15,14));
        Add(Uniform,Lacquer,*(Prefix+TEXT("trouser")),EShape::Cylinder,FVector(0,Side*14,-62),FVector(17,17,28));
        Add(Uniform,Leather,*(Prefix+TEXT("loafer")),EShape::Sphere,FVector(5,Side*14,-80),FVector(31,18,17));
    }
}

void ABWCharacter::BeginPlay()
{
    Super::BeginPlay();
    if (GetNetMode() == NM_DedicatedServer) return;
    auto Paint = [](const TArray<TObjectPtr<UStaticMeshComponent>>& Parts, FColor Color)
    {
        for (UStaticMeshComponent* Part : Parts) BWArt::Tint(Part,Color);
    };
    Paint(Parchment,FColor(249,227,181));
    Paint(Lacquer,FColor(40,43,59));
    Paint(Wood,FColor(136,64,44));
    Paint(Brass,FColor(235,186,91));
    Paint(Leather,FColor(80,54,59));
    UpdateLivery();
}

void ABWCharacter::UpdateLivery()
{
    const ABWPlayerState* State = GetPlayerState<ABWPlayerState>();
    const int32 House = State && State->House == 1 ? 1 : 0;
    if (House == PaintedHouse) return;
    for (UStaticMeshComponent* Part : HouseTrim) BWArt::Tint(Part,BWArt::HouseColor(House));
    PaintedHouse = House;
}

void ABWCharacter::SetupPlayerInputComponent(UInputComponent* Input)
{
    Super::SetupPlayerInputComponent(Input);
    Input->BindAxis(TEXT("MoveForward"),this,&ABWCharacter::MoveForward);
    Input->BindAxis(TEXT("MoveRight"),this,&ABWCharacter::MoveRight);
    Input->BindAxis(TEXT("Turn"),this,&APawn::AddControllerYawInput);
    Input->BindAxis(TEXT("LookUp"),this,&APawn::AddControllerPitchInput);
    Input->BindAction(TEXT("Jump"),IE_Pressed,this,&ACharacter::Jump);
    Input->BindAction(TEXT("Jump"),IE_Released,this,&ACharacter::StopJumping);
    Input->BindAction(TEXT("Sprint"),IE_Pressed,this,&ABWCharacter::BeginSprint);
    Input->BindAction(TEXT("Sprint"),IE_Released,this,&ABWCharacter::EndSprint);
    Input->BindAction(TEXT("Stamp"),IE_Pressed,this,&ABWCharacter::TryStamp);
}

void ABWCharacter::MoveForward(float Axis)
{
    if (Controller && Axis != 0.f) AddMovementInput(FRotator(0,GetControlRotation().Yaw,0).Vector(),Axis);
}

void ABWCharacter::MoveRight(float Axis)
{
    if (Controller && Axis != 0.f)
        AddMovementInput(FRotationMatrix(FRotator(0,GetControlRotation().Yaw,0)).GetUnitAxis(EAxis::Y),Axis);
}

void ABWCharacter::BeginSprint() { SetSprint(true); }
void ABWCharacter::EndSprint() { SetSprint(false); }

void ABWCharacter::SetSprint(bool bSprint)
{
    GetCharacterMovement()->MaxWalkSpeed = bSprint ? RunSpeed : WalkSpeed;
    if (!HasAuthority()) ServerSetSprint(bSprint);
}

void ABWCharacter::ServerSetSprint_Implementation(bool bSprint)
{
    if (Controller) SetSprint(bSprint);
}

FVector ABWCharacter::GetPawnViewLocation() const
{
    return GetActorLocation() + FVector(0,0,BaseEyeHeight);
}

void ABWCharacter::TryStamp()
{
    if (!Controller || (!HasAuthority() && !IsLocallyControlled())) return;
    const double Now = GetWorld()->GetTimeSeconds();
    if (Now - LastLocalStamp < StampInterval) return;
    LastLocalStamp = Now;
    const FVector Direction = GetControlRotation().Vector();
    if (IsLocallyControlled() && IsPlayerControlled()) HandPress = 1.f;
    if (HasAuthority()) ResolveStamp(Direction);
    else ServerTryStamp(Direction);
}

void ABWCharacter::ServerTryStamp_Implementation(FVector_NetQuantizeNormal Direction)
{
    // Unreal routes this RPC through the owning player's pawn. Eye position and
    // book identity are never supplied by a client. Allow for delayed view rotation.
    if (!Controller || Direction.ContainsNaN()) return;
    const FVector UnitDirection = Direction.GetSafeNormal();
    if (FVector::DotProduct(UnitDirection,GetControlRotation().Vector()) < .5) return;
    ResolveStamp(UnitDirection);
}

void ABWCharacter::ResolveStamp(const FVector& Direction)
{
    ABWGameMode* Match = GetWorld()->GetAuthGameMode<ABWGameMode>();
    const double Now = GetWorld()->GetTimeSeconds();
    if (!Match || !Match->IsPlayActive() || Now - LastAuthorityStamp < StampInterval) return;
    LastAuthorityStamp = Now;
    const FVector Eyes = GetPawnViewLocation();
    FCollisionQueryParams Query(SCENE_QUERY_STAT(LibraryStamp),true,this);
    FHitResult Hit;
    uint8 Result = 0;
    FVector End = Eyes+Direction*115.f;
    if (GetWorld()->LineTraceSingleByChannel(Hit,Eyes,Eyes+Direction*StampRange,ECC_Visibility,Query))
    {
        if (ABWBook* Book = Cast<ABWBook>(Hit.GetActor()); Book && Book->IsAvailable())
        {
            const FVector OldCenter = Book->GetAimPoint();
            const uint8 AcceptedResult = Book->IsSpecial() ? 2 : 1;
            if (Match->ClaimBook(this,Book))
            {
                End = OldCenter;
                Result = AcceptedResult;
            }
        }
    }
    MulticastStamp(End,Result);
}

void ABWCharacter::MulticastStamp_Implementation(FVector_NetQuantize End, uint8 Result)
{
    if (GetNetMode() == NM_DedicatedServer) return;
    const bool bOurView = IsLocallyControlled() && IsPlayerControlled();
    const FVector Eyes = GetPawnViewLocation();
    const FRotator Aim = (FVector(End)-Eyes).Rotation();
    const FVector From = bOurView ? Hand->GetComponentLocation() : Eyes + Aim.RotateVector(FVector(35,22,-20));
    FActorSpawnParameters Spawn;
    Spawn.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
    if (ABWStampEffect* Effect = GetWorld()->SpawnActor<ABWStampEffect>(ABWStampEffect::StaticClass(),End,FRotator::ZeroRotator,Spawn))
    {
        const ABWPlayerState* State = GetPlayerState<ABWPlayerState>();
        Effect->Start(From,End,Result,State ? State->House : 0,bOurView);
    }
}

void ABWCharacter::Tick(float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);
    if (GetNetMode() == NM_DedicatedServer) return;
    UpdateLivery();
    const float Motion = FMath::Min(1.f,float(GetVelocity().Size2D())/RunSpeed);
    StepPhase += DeltaSeconds * (4.f+8.f*Motion);
    if (IsLocallyControlled() && IsPlayerControlled())
    {
        HandPress = FMath::Max(0.f,HandPress-DeltaSeconds*4.8f);
        const float Down = FMath::Sin(PI*HandPress);
        const FVector Offset(-1.6*Down,.8*Motion*FMath::Sin(StepPhase),.8*Motion*FMath::Cos(2*StepPhase)-4.*Down);
        Hand->SetRelativeLocationAndRotation(HandRest+Offset,FRotator(-6-16*Down,-11,-6));
    }
    else
    {
        Uniform->SetRelativeLocationAndRotation(FVector(0,0,Motion*1.8*FMath::Sin(2*StepPhase)),
            FRotator(0,0,Motion*3*FMath::Sin(StepPhase)));
    }
}
