#include "BWCharacter.h"
#include "BWArt.h"
#include "BWGameMode.h"
#include "BWInkBolt.h"
#include "BWPlayerController.h"
#include "BWPlayerState.h"
#include "Camera/CameraComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/InputComponent.h"
#include "Components/SceneComponent.h"
#include "Components/SphereComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/Controller.h"
#include "Net/UnrealNetwork.h"

namespace
{
    constexpr float WalkSpeed = 625.f;
    constexpr float RunSpeed = 965.f;
    const FVector QuillRest(57,26,-8);
    const FVector BindingCentre(0,0,37);
}

ABWCharacter::ABWCharacter()
{
    bReplicates = true;
    // Hidden, non-colliding books still need to deliver their reshelving/return state.
    bAlwaysRelevant = true;
    PrimaryActorTick.bCanEverTick = true;
    bUseControllerRotationYaw = true;
    GetCapsuleComponent()->InitCapsuleSize(36.f,92.f);
    GetCapsuleComponent()->SetCollisionResponseToChannel(ECC_Visibility,ECR_Ignore);
    BaseEyeHeight = 64.f;
    auto* Movement = GetCharacterMovement();
    Movement->bOrientRotationToMovement = false;
    Movement->MaxWalkSpeed = WalkSpeed;
    Movement->JumpZVelocity = 500.f;
    Movement->AirControl = .35f;
    Movement->MaxStepHeight = 50.f;
    Movement->SetWalkableFloorAngle(62.f);
    Camera = CreateDefaultSubobject<UCameraComponent>(TEXT("Spellbook view"));
    Camera->SetupAttachment(RootComponent);
    Camera->SetRelativeLocation(FVector(0,0,BaseEyeHeight));
    Camera->bUsePawnControlRotation = true;
    Camera->FieldOfView = 91.f;

    BookTarget = CreateDefaultSubobject<USphereComponent>(TEXT("Binding"));
    BookTarget->SetupAttachment(RootComponent);
    BookTarget->SetRelativeLocation(BindingCentre);
    BookTarget->InitSphereRadius(46.f);
    BookTarget->SetCollisionObjectType(ECC_WorldDynamic);
    BookTarget->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
    BookTarget->SetCollisionResponseToAllChannels(ECR_Ignore);
    BookTarget->SetCollisionResponseToChannel(ECC_Visibility,ECR_Block);
    BookTarget->SetGenerateOverlapEvents(false);
    BookTarget->SetCanEverAffectNavigation(false);

    Book = CreateDefaultSubobject<USceneComponent>(TEXT("Enchanted open volume"));
    Book->SetupAttachment(BookTarget);
    LeftLeaf = CreateDefaultSubobject<USceneComponent>(TEXT("Left hinge"));
    RightLeaf = CreateDefaultSubobject<USceneComponent>(TEXT("Right hinge"));
    LeftLeaf->SetupAttachment(Book);
    RightLeaf->SetupAttachment(Book);
    Quill = CreateDefaultSubobject<USceneComponent>(TEXT("Floating quill"));
    Quill->SetupAttachment(Camera);
    Quill->SetRelativeLocation(QuillRest);

    using BWArt::EShape;
    auto Add = [this](USceneComponent* Parent,TArray<TObjectPtr<UStaticMeshComponent>>& Finish,
        const TCHAR* Name,EShape Shape,FVector At,FVector Size,FRotator Rotation=FRotator::ZeroRotator)
    {
        UStaticMeshComponent* Part = BWArt::Shape(this,Name,Shape,Parent,At,Size,Rotation);
        if (Parent == Quill.Get())
        {
            Part->SetOnlyOwnerSee(true);
            Part->SetCastShadow(false);
        }
        else Part->SetOwnerNoSee(true);
        Finish.Add(Part);
        return Part;
    };

    // Both book clubs use gold on a dark field. The shapes remain legible on a warded cover.
    auto AddClubSeal = [&](USceneComponent* Parent,const TCHAR* Label,FVector Centre,float Width,float Face)
    {
        const FString Prefix(Label);
        Add(Parent,Ink,*(Prefix+TEXT(" enamel")),EShape::Block,Centre,FVector(Width*.07,Width,Width*.76));
        const FVector Surface = Centre+FVector(Face*Width*.06,0,0);
        static constexpr float WaveZ[] = {0.f,.12f,.16f,.08f,-.08f,-.16f,-.12f,0.f};
        for (int32 I=0; I<UE_ARRAY_COUNT(WaveZ)-1; ++I)
        {
            const FVector A(0,Width*(-.39f+.11f*I),Width*WaveZ[I]);
            const FVector B(0,Width*(-.39f+.11f*(I+1)),Width*WaveZ[I+1]);
            const FVector Segment = B-A;
            const FRotator Tilt = FQuat::FindBetweenNormals(FVector::RightVector,Segment.GetSafeNormal()).Rotator();
            Add(Parent,RiverSeal,*FString::Printf(TEXT("%s wave %d"),Label,I),EShape::Block,
                Surface+(A+B)*.5,FVector(Width*.05,Segment.Size()+Width*.055,Width*.095),Tilt);
        }
        for (int32 Row : {-1,1}) for (int32 Column : {-1,1})
            Add(Parent,QuadSeal,*FString::Printf(TEXT("%s quad %d %d"),Label,Row,Column),EShape::Block,
                Surface+FVector(0,Column*Width*.155,Row*Width*.155),FVector(Width*.05,Width*.235,Width*.235));
    };

    Add(Book,Covers,TEXT("Rounded book spine"),EShape::Cylinder,FVector::ZeroVector,FVector(9,9,76));
    for (int32 Side : {-1,1})
    {
        USceneComponent* Leaf = Side < 0 ? LeftLeaf.Get() : RightLeaf.Get();
        const FString Prefix = Side < 0 ? TEXT("Left ") : TEXT("Right ");
        auto LeafPart = [&](TArray<TObjectPtr<UStaticMeshComponent>>& Finish,const TCHAR* Name,EShape Shape,
            FVector At,FVector Size,FRotator Rotation=FRotator::ZeroRotator)
        {
            return Add(Leaf,Finish,*(Prefix+Name),Shape,At,Size,Rotation);
        };
        LeafPart(Covers,TEXT("clothbound board"),EShape::Block,FVector(-3,Side*20,0),FVector(5,43,72));
        LeafPart(Paper,TEXT("cut fore-edge"),EShape::Block,FVector(1.5,Side*19.5,0),FVector(5,38,66));
        for (int32 End : {-1,1})
        {
            LeafPart(Gilt,End < 0 ? TEXT("lower fillet") : TEXT("upper fillet"),EShape::Block,
                FVector(4.2,Side*19.5,End*27.5),FVector(.9,30,1.3));
            LeafPart(Gilt,End < 0 ? TEXT("lower cover tooling") : TEXT("upper cover tooling"),EShape::Block,
                FVector(-5.7,Side*20,End*28),FVector(.9,29,1.1));
        }
        if (Side > 0)
        {
            AddClubSeal(Leaf,TEXT("Cover crest"),FVector(-6.1,20,0),21.f,-1.f);
            AddClubSeal(Leaf,TEXT("Bookplate crest"),FVector(4.75,23,19),10.f,1.f);
        }
        else LeafPart(Gilt,TEXT("back cover lozenge"),EShape::Block,FVector(-5.7,Side*20,0),
            FVector(.9,9,9),FRotator(0,0,45));
        LeafPart(Eyes,TEXT("eye"),EShape::Sphere,FVector(6,Side*13,8),FVector(9,15,20));
        LeafPart(Ink,TEXT("pupil"),EShape::Sphere,FVector(10,Side*13,8),FVector(5,7.5,11));
        LeafPart(Eyes,TEXT("glint"),EShape::Sphere,FVector(12,Side*13-1.4,11),FVector(2,2.5,3));
        for (int32 Row=0; Row<3; ++Row)
        {
            const float Width = 15.f+4.f*Row;
            LeafPart(Ink,*FString::Printf(TEXT("printed line %d"),Row),EShape::Block,
                FVector(4.3,Side*(7+Width*.5),-8-4*Row),FVector(.8,Width,1));
        }
        LeafPart(Covers,TEXT("silk bookmark"),EShape::Block,FVector(1,Side*29,-37),
            FVector(1.5,4,14),FRotator(0,0,Side*10));
    }
    for (int32 Index=0; Index<3; ++Index)
    {
        Add(Book,Tabs,*FString::Printf(TEXT("Enchanted page tab %d"),Index),EShape::Block,
            FVector(0,(Index-1)*12,37),FVector(3,7,9),FRotator(0,0,15));
    }

    // A floating two-tone feather, open ink vial and little brass nib, seen from the binding.
    Add(Quill,Gilt,TEXT("Self-writing nib"),EShape::Cone,FVector(1,0,-3),FVector(3,3,9),FRotator(163,0,-18));
    Add(Quill,Gilt,TEXT("Feather shaft"),EShape::Cylinder,FVector(-1,2,6),FVector(1.25,1.25,17),FRotator(-16,0,-13));
    for (int32 Index=0; Index<5; ++Index)
    {
        const float Height=5.f+Index*2.1f;
        const float Width=6.7f-Index*.7f;
        for (int32 Side : {-1,1})
        {
            Add(Quill,Side<0 ? Paper : Covers,*FString::Printf(TEXT("Feather vane %d %d"),Index,Side),
                EShape::Sphere,FVector(-1.2-.53*Index,1.9+Index*.6+Side*Width*.31,Height),
                FVector(2,Width,6),FRotator(-15,0,Side*-34));
        }
    }
    Add(Quill,Covers,TEXT("Enchanted ink vial"),EShape::Sphere,FVector(0,0,-12),FVector(9,9,8));
    Add(Quill,Gilt,TEXT("Floating vial rim"),EShape::Cylinder,FVector(0,0,-8.45),FVector(6,6,1.6));
    Add(Quill,Ink,TEXT("Pool of ink"),EShape::Cylinder,FVector(0,0,-7.55),FVector(4.4,4.4,.35));
    AddClubSeal(Quill,TEXT("Ink vial seal"),FVector(-4.2,0,-11.8),6.f,-1.f);
}

void ABWCharacter::BeginPlay()
{
    Super::BeginPlay();
    if (GetNetMode() != NM_DedicatedServer)
    {
        auto Paint = [](const TArray<TObjectPtr<UStaticMeshComponent>>& Parts,FColor Color)
        {
            for (UStaticMeshComponent* Part : Parts) BWArt::Tint(Part,Color);
        };
        Paint(Paper,FColor(250,229,182));
        Paint(Ink,FColor(40,39,62));
        Paint(Gilt,FColor(235,185,91));
        Paint(Eyes,FColor(255,253,230));
        Paint(Tabs,FColor(245,190,81));
        Paint(RiverSeal,FColor(255,216,121));
        Paint(QuadSeal,FColor(255,216,121));
        UpdateAppearance();
    }
    OnRep_DuelState();
}

void ABWCharacter::UpdateAppearance()
{
    const ABWPlayerState* State = GetPlayerState<ABWPlayerState>();
    const int32 House = State && State->House == 1 ? 1 : 0;
    if (House != PaintedHouse || IsProtected() != bPaintedWard)
    {
        const FColor CoverColor = IsProtected() ? FColor(246,211,140) : BWArt::HouseColor(House);
        for (UStaticMeshComponent* Cover : Covers) BWArt::Tint(Cover,CoverColor);
        for (UStaticMeshComponent* Mark : RiverSeal) Mark->SetVisibility(House == 0);
        for (UStaticMeshComponent* Mark : QuadSeal) Mark->SetVisibility(House == 1);
        PaintedHouse = House;
        bPaintedWard = IsProtected();
    }
    const int32 Pages = State ? State->Pages : 3;
    if (VisibleTabs != Pages)
    {
        for (int32 I=0; I<Tabs.Num(); ++I) Tabs[I]->SetVisibility(I < Pages);
        VisibleTabs = Pages;
    }
}

void ABWCharacter::SetDuelState(bool bActive,bool bProtected)
{
    if (!HasAuthority()) return;
    DuelFlags = bActive ? (bProtected ? 3 : 1) : 0;
    OnRep_DuelState();
    ForceNetUpdate();
}

void ABWCharacter::OnRep_DuelState()
{
    SetActorHiddenInGame(!IsInPlay());
    SetActorEnableCollision(IsInPlay());
    auto* Movement = GetCharacterMovement();
    if (!IsInPlay())
    {
        EndCasting();
        Movement->StopMovementImmediately();
        Movement->DisableMovement();
        Movement->MaxWalkSpeed = WalkSpeed;
    }
    else if (Movement->MovementMode == MOVE_None)
    {
        Movement->SetMovementMode(MOVE_Walking);
    }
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
    Input->BindAction(TEXT("Fire"),IE_Pressed,this,&ABWCharacter::BeginCasting);
    Input->BindAction(TEXT("Fire"),IE_Released,this,&ABWCharacter::EndCasting);
}

void ABWCharacter::MoveForward(float Axis)
{
    if (IsInPlay() && Controller && Axis != 0.f) AddMovementInput(FRotator(0,GetControlRotation().Yaw,0).Vector(),Axis);
}

void ABWCharacter::MoveRight(float Axis)
{
    if (IsInPlay() && Controller && Axis != 0.f)
        AddMovementInput(FRotationMatrix(FRotator(0,GetControlRotation().Yaw,0)).GetUnitAxis(EAxis::Y),Axis);
}

void ABWCharacter::BeginSprint() { SetSprint(true); }
void ABWCharacter::EndSprint() { SetSprint(false); }

void ABWCharacter::SetSprint(bool bSprint)
{
    GetCharacterMovement()->MaxWalkSpeed = bSprint && IsInPlay() ? RunSpeed : WalkSpeed;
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

FVector ABWCharacter::GetAimPoint() const { return BookTarget->GetComponentLocation(); }

void ABWCharacter::BeginCasting()
{
    bHoldingFire = true;
    TryFire();
}

void ABWCharacter::EndCasting() { bHoldingFire = false; }

void ABWCharacter::TryFire()
{
    if (!Controller || !IsInPlay() || IsProtected() || (!HasAuthority() && !IsLocallyControlled())) return;
    const double Now = GetWorld()->GetTimeSeconds();
    // A small input-side margin allows consecutive casts to arrive with ordinary network jitter.
    const double Interval = FireInterval + (HasAuthority() ? 0.0 : .025);
    if (Now - LastLocalCast < Interval) return;
    LastLocalCast = Now;
    const FVector Direction = GetControlRotation().Vector();
    if (HasAuthority()) CastInk(Direction);
    else ServerTryFire(Direction);
}

void ABWCharacter::ServerTryFire_Implementation(FVector_NetQuantizeNormal Direction)
{
    if (!Controller || Direction.ContainsNaN()) return;
    const FVector Unit = Direction.GetSafeNormal();
    if (FVector::DotProduct(Unit,GetControlRotation().Vector()) < .5) return;
    CastInk(Unit);
}

void ABWCharacter::CastInk(const FVector& Direction)
{
    ABWGameMode* Match = GetWorld()->GetAuthGameMode<ABWGameMode>();
    const ABWPlayerState* State = GetPlayerState<ABWPlayerState>();
    const double Now = GetWorld()->GetTimeSeconds();
    if (!Match || !Match->IsPlayActive() || !State || (State->House != 0 && State->House != 1) ||
        !IsInPlay() || IsProtected() || Now - LastAuthorityCast < FireInterval) return;
    LastAuthorityCast = Now;

    FActorSpawnParameters Spawn;
    Spawn.Instigator = this;
    Spawn.Owner = this;
    Spawn.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
    const FVector Origin = GetPawnViewLocation();
    if (ABWInkBolt* Bolt = GetWorld()->SpawnActor<ABWInkBolt>(ABWInkBolt::StaticClass(),Origin,Direction.Rotation(),Spawn))
    {
        Bolt->Launch(Origin,Direction,State->House);
        PlayInkCue(Origin+Direction*45.f,EBWInkCue::Cast);
    }
}

void ABWCharacter::PlayInkCue(FVector Where,EBWInkCue Cue)
{
    const ABWPlayerState* State = GetPlayerState<ABWPlayerState>();
    if (HasAuthority() && State) MulticastInkCue(Where,uint8(Cue),uint8(State->House));
}

void ABWCharacter::MulticastInkCue_Implementation(FVector_NetQuantize Where,uint8 Cue,uint8 House)
{
    if (GetNetMode() == NM_DedicatedServer) return;
    const bool bOurView = IsLocallyControlled() && IsPlayerControlled();
    const EBWInkCue Effect = EBWInkCue(Cue);
    FVector At = Where;
    if (Effect == EBWInkCue::Cast && bOurView)
    {
        At = Quill->GetComponentLocation();
        QuillDip = 1.f;
    }
    ABWInkFlourish::Play(GetWorld(),At,House,Effect,bOurView);
}

void ABWCharacter::Tick(float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);
    if (bHoldingFire)
    {
        const auto* PC = Cast<ABWPlayerController>(Controller);
        if (!PC || PC->IsFieldMenuOpen() || !IsInPlay()) EndCasting();
        else TryFire();
    }
    if (GetNetMode() == NM_DedicatedServer || !IsInPlay()) return;
    UpdateAppearance();
    const float Motion = FMath::Min(1.f,float(GetVelocity().Size2D())/RunSpeed);
    FloatPhase += DeltaSeconds * (2.7f+1.6f*Motion);
    Book->SetRelativeLocationAndRotation(FVector(0,0,4*FMath::Sin(FloatPhase)),
        FRotator(3*FMath::Sin(FloatPhase*.6f),0,3*FMath::Cos(FloatPhase*.79f)));
    const float OpenAngle = 17+8*FMath::Sin(FloatPhase*1.75f);
    LeftLeaf->SetRelativeRotation(FRotator(0,-OpenAngle,0));
    RightLeaf->SetRelativeRotation(FRotator(0,OpenAngle,0));
    if (IsLocallyControlled() && IsPlayerControlled())
    {
        QuillDip = FMath::Max(0.f,QuillDip-DeltaSeconds*3.8f);
        const float Dip = FMath::Sin(PI*QuillDip);
        Quill->SetRelativeLocationAndRotation(QuillRest+FVector(1.4*Dip,.9*FMath::Sin(FloatPhase),
            .7*FMath::Cos(FloatPhase)-2.8*Dip),FRotator(9*Dip,-10,-8+7*Dip));
    }
}

void ABWCharacter::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& Out) const
{
    Super::GetLifetimeReplicatedProps(Out);
    DOREPLIFETIME(ABWCharacter,DuelFlags);
}
