#include "BWBook.h"
#include "BWArt.h"
#include "Camera/PlayerCameraManager.h"
#include "Components/SceneComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/SphereComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "Net/UnrealNetwork.h"

namespace
{
    const FColor CoverColors[] = { FColor(45,145,161), FColor(183,54,77), FColor(91,115,186), FColor(59,144,93) };
    const TCHAR* const Titles[] = {TEXT("The Errant Erratum"), TEXT("The Footnote Fugitive"),
        TEXT("The Unabridged Excuse"), TEXT("Introduction to Naps")};
}

ABWBook::ABWBook()
{
    bReplicates = true;
    bAlwaysRelevant = true;
    SetReplicateMovement(false);
    PrimaryActorTick.bCanEverTick = true;
    Target = CreateDefaultSubobject<USphereComponent>(TEXT("Book stamp target"));
    RootComponent = Target;
    Target->InitSphereRadius(56.f);
    Target->SetCollisionObjectType(ECC_WorldDynamic);
    Target->SetCollisionResponseToAllChannels(ECR_Ignore);
    Target->SetCollisionResponseToChannel(ECC_Visibility,ECR_Block);
    Target->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Target->SetGenerateOverlapEvents(false);
    Target->SetCanEverAffectNavigation(false);
    Display = CreateDefaultSubobject<USceneComponent>(TEXT("Floating book"));
    Display->SetupAttachment(RootComponent);
    PaperGlow = CreateDefaultSubobject<UPointLightComponent>(TEXT("Gilt edge glow"));
    PaperGlow->SetupAttachment(Display);
    PaperGlow->SetRelativeLocation(FVector(24,0,8));
    PaperGlow->SetAttenuationRadius(160.f);
    PaperGlow->SetCastShadows(false);
    PaperGlow->SetIntensity(40.f);
    PaperGlow->SetVisibility(false);
    LeftLeaf = CreateDefaultSubobject<USceneComponent>(TEXT("Left leaf hinge"));
    RightLeaf = CreateDefaultSubobject<USceneComponent>(TEXT("Right leaf hinge"));
    LeftLeaf->SetupAttachment(Display);
    RightLeaf->SetupAttachment(Display);

    using BWArt::EShape;
    Covers.Add(BWArt::Shape(this,TEXT("Bound spine"),EShape::Cylinder,Display,FVector::ZeroVector,FVector(9,9,70)));
    for (int32 Side : {-1,1})
    {
        const bool bLeft = Side < 0;
        USceneComponent* Leaf = bLeft ? LeftLeaf.Get() : RightLeaf.Get();
        const FString Prefix = bLeft ? TEXT("Left") : TEXT("Right");
        auto Add = [this,Leaf,&Prefix](const TCHAR* Label, EShape Shape, FVector Pos, FVector Size, FRotator Rot=FRotator::ZeroRotator)
        {
            return BWArt::Shape(this,FName(*(Prefix+Label)),Shape,Leaf,Pos,Size,Rot);
        };
        Covers.Add(Add(TEXT(" cloth board"), EShape::Block, FVector(-3,Side*20,0),FVector(4,42,65)));
        Pages.Add(Add(TEXT(" cut fore-edge"),EShape::Block,FVector(1,Side*19.3,0),FVector(5,37,60)));
        Gilt.Add(Add(TEXT(" top endpaper"),EShape::Block,FVector(3.75,Side*19.5,24),FVector(.8,29,.9)));
        Gilt.Add(Add(TEXT(" tail rule"),EShape::Block,FVector(3.75,Side*19.5,-24),FVector(.8,29,.9)));
        Eyes.Add(Add(TEXT(" white eye"),EShape::Sphere,FVector(5,Side*13,8),FVector(8,14,20)));
        Ink.Add(Add(TEXT(" pupil"),EShape::Sphere,FVector(8.4,Side*13,8.3),FVector(5.5,7,11)));
        Eyes.Add(Add(TEXT(" glint"),EShape::Sphere,FVector(10.8, Side*13-1.2,11),FVector(1.7,2,2.5)));
        for (int32 Line=0;Line<3;++Line)
        {
            const float W = 16.f+4.f*Line;
            Ink.Add(Add(*FString::Printf(TEXT(" line %d"),Line),EShape::Block,
                FVector(3.75,Side*(8+W*.5),-7-4*Line),FVector(.75,W,1)));
        }
        Ribbons.Add(Add(TEXT(" bookmark"),EShape::Block,FVector(1,Side*28,-34),FVector(1.5,5,14),FRotator(0,0,Side*9)));
        Crown.Add(Add(TEXT(" gold nib"),EShape::Cone,FVector(0,Side*14,40),FVector(10,10,16)));
    }
}

void ABWBook::BeginPlay()
{
    Super::BeginPlay();
    if (GetNetMode() == NM_DedicatedServer) SetActorTickEnabled(false);
    else
    {
        auto Paint = [](const TArray<TObjectPtr<UStaticMeshComponent>>& Parts, FColor Color)
        {
            for (UStaticMeshComponent* Part : Parts) BWArt::Tint(Part,Color);
        };
        Paint(Pages,FColor(247,231,191));
        Paint(Eyes,FColor(255,254,234));
        Paint(Gilt,FColor(232,178,75));
        Paint(Ink,FColor(36,40,56));
        Paint(Ribbons,FColor(208,70,89));
        Paint(Crown,FColor(232,178,75));
        bAppearanceReady = true;
    }
    OnRep_Return();
}

void ABWBook::ResetBook(const FVector& NewPosition, bool bIsSpecial)
{
    if (!HasAuthority()) return;
    Return.Center = NewPosition;
    ++Return.Edition;
    const FIntPoint Shelf(FMath::FloorToInt(NewPosition.X/100.),FMath::FloorToInt(NewPosition.Y/100.));
    Return.Binding = (GetTypeHash(Shelf) + uint32(Return.Edition)) % UE_ARRAY_COUNT(CoverColors);
    Return.bFirstEdition = bIsSpecial;
    Return.bAvailable = true;
    OnRep_Return();
    ForceNetUpdate();
}

bool ABWBook::ClaimOnce()
{
    if (!HasAuthority() || !Return.bAvailable) return false;
    Return.bAvailable = false;
    OnRep_Return();
    ForceNetUpdate();
    return true;
}

void ABWBook::OnRep_Return()
{
    SetActorLocation(Return.Center,false,nullptr,ETeleportType::TeleportPhysics);
    Target->SetCollisionEnabled(IsAvailable() ? ECollisionEnabled::QueryOnly : ECollisionEnabled::NoCollision);
    SetActorHiddenInGame(!IsAvailable());
    if (bAppearanceReady)
    {
        const FColor Color = IsSpecial() ? FColor(241,176,39) : CoverColors[Return.Binding];
        for (UStaticMeshComponent* Part : Covers) BWArt::Tint(Part,Color);
        PaperGlow->SetLightColor(FLinearColor(FColor(255,219,143)));
        PaperGlow->SetVisibility(IsAvailable() && IsSpecial());
        for (UStaticMeshComponent* Part : Crown) Part->SetVisibility(IsSpecial());
        Display->SetRelativeScale3D(FVector(IsSpecial() ? 1.1 : 1.0));
        Age = 0.f;
    }
}

FString ABWBook::GetMascotName() const
{
    return IsSpecial() ? TEXT("The First Edition") : Titles[Return.Binding];
}

void ABWBook::Tick(float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);
    if (!IsAvailable()) return;
    Age += DeltaSeconds;
    const float Phase = GetWorld()->GetTimeSeconds()*2.8f + Return.Center.X*.003f + Return.Edition;
    float Yaw = 0.f;
    if (const APlayerController* PC = GetWorld()->GetFirstPlayerController())
        if (PC->PlayerCameraManager) Yaw = (PC->PlayerCameraManager->GetCameraLocation()-GetActorLocation()).Rotation().Yaw;
    Display->SetRelativeLocationAndRotation(FVector(0,0,5*FMath::Sin(Phase)),
        FRotator(3*FMath::Sin(Phase*.5),Yaw+5*FMath::Sin(Phase*.8),5*FMath::Cos(Phase*.7)));
    const float Spread = 17.f+9.f*FMath::Sin(Phase*1.8f);
    LeftLeaf->SetRelativeRotation(FRotator(0,-Spread,0));
    RightLeaf->SetRelativeRotation(FRotator(0, Spread,0));
    const float Grow = FMath::Clamp(Age*4.f,.05f,1.f);
    Display->SetRelativeScale3D(FVector(Grow*(IsSpecial()?1.1f:1.f)));
}

void ABWBook::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& Props) const
{
    Super::GetLifetimeReplicatedProps(Props);
    DOREPLIFETIME(ABWBook, Return);
}
