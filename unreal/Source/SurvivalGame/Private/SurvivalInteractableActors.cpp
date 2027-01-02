#include "SurvivalInteractableActors.h"
#include "Components/BoxComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "SurvivalSimulationSubsystem.h"
#include "SurvivalFigure.h"
#include "UObject/ConstructorHelpers.h"

namespace sc = survival_core;

ASurvivalInteractableActor::ASurvivalInteractableActor()
{
    static ConstructorHelpers::FObjectFinder<UStaticMesh> Cube(TEXT("/Engine/BasicShapes/Cube.Cube"));
    Pivot = CreateDefaultSubobject<USceneComponent>(TEXT("Pivot"));
    SetRootComponent(Pivot);
    Mesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Mesh"));
    Mesh->SetupAttachment(Pivot);
    Mesh->SetStaticMesh(Cube.Object);
    Mesh->SetRelativeLocation(FVector(0, 0, 50));
    Interactable = CreateDefaultSubobject<USurvivalInteractableComponent>(TEXT("Interactable"));
}

void ASurvivalInteractableActor::BeginPlay()
{
    Super::BeginPlay();
    using namespace SurvivalVisual;
    const FLinearColor Iron(.055f,.064f,.067f);
    if (Interactable->Kind == ESurvivalInteractableKind::WaterStation)
    {
        Mesh->SetRelativeLocation({0,0,60});
        Mesh->SetRelativeScale3D({.44,.44,1.2});
        Paint(Mesh,{.028f,.19f,.32f});
        Part(Pivot,{0,0,125},{56,56,10},Iron);
        Part(Pivot,{0,0,7},{62,62,14},Iron);
        Part(Pivot,{31,0,90},{7,7,24},Iron,TEXT("Cylinder"),FRotator(90,0,0));
        Part(Pivot,{41,0,86},{8,8,14},Iron,TEXT("Cylinder"));
        Part(Pivot,{31,0,100},{16,16,5},{.07f,.63f,.85f},TEXT("Cylinder"));
        Part(Pivot,{22,0,56},{2,5,40},{.09f,.69f,.88f});
    }
    else if (Interactable->Kind == ESurvivalInteractableKind::Workbench)
    {
        const FLinearColor Timber(.35f,.19f,.09f);
        Mesh->SetRelativeLocation({0,0,91});
        Mesh->SetRelativeScale3D({1.45,.76,.10});
        Paint(Mesh,Timber);
        for (double X : {-62.,62.})
            for (double Y : {-30.,30.})
                Part(Pivot,{X,Y,43},{8,8,86},Iron);
        Part(Pivot,{0,0,26},{128,65,6},Timber);
        Part(Pivot,{-39,13,106},{44,24,20},{.39f,.045f,.021f});
        Part(Pivot,{-39,13,119},{19,6,6},Iron);
        Part(Pivot,{28,-3,98},{55,39,4},{.066f,.135f,.108f});
        Part(Pivot,{28,-3,102},{38,5,4},Iron,TEXT("Cube"),FRotator(0,28,0));
    }
    else if (Interactable->Kind == ESurvivalInteractableKind::ShelterPower)
    {
        Mesh->SetRelativeLocation({0,0,38});
        Mesh->SetRelativeScale3D({1.06,.68,.76});
        Paint(Mesh,{.52f,.29f,.043f});
        for (double Side : {-1.,1.})
        {
            for (int32 I=0; I<8; ++I)
                Part(Pivot,{-36.+I*7,Side*34,38},{4,3,44},Iron);
            Part(Pivot,{34,Side*34,50},{22,4,19},Iron);
        }
        Part(Pivot,{0,0,79},{112,71,7},Iron);
    }
}

sc::SliceCoordinator* ASurvivalInteractableActor::Slice() const
{
    const UWorld* World = GetWorld();
    const auto* Host = World ? World->GetSubsystem<USurvivalSimulationSubsystem>() : nullptr;
    return Host ? Host->Slice() : nullptr;
}

ASurvivalLootContainerActor::ASurvivalLootContainerActor()
{
    Interactable->Kind = ESurvivalInteractableKind::LootContainer;
}

ASurvivalDoorActor::ASurvivalDoorActor()
{
    PrimaryActorTick.bCanEverTick = true;
    Interactable->Kind = ESurvivalInteractableKind::Door;
    Hinge = CreateDefaultSubobject<USceneComponent>(TEXT("Hinge"));
    Hinge->SetupAttachment(Pivot);
    Mesh->SetupAttachment(Hinge);
    Mesh->SetMobility(EComponentMobility::Movable);
    Mesh->SetRelativeLocation(FVector(50, 0, 105));
    Mesh->SetRelativeScale3D(FVector(1, 0.06, 2.1));
}

void ASurvivalDoorActor::Tick(float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);
    const auto* Live = Slice();
    if (!Live) return;
    const auto Id = Interactable->CoreId();
    const float Target = Live->interactions().door_open(Id) ? OpenYaw : 0;
    Hinge->SetRelativeRotation(FRotator(0, FMath::FInterpTo(Hinge->GetRelativeRotation().Yaw, Target, DeltaSeconds, 6.f), 0));
    const auto& Parts = Live->session().combat.components();
    const auto Part = Parts.find(Id);
    const bool bIntact = Part == Parts.end() || Part->second.state() != sc::ComponentState::Breached;
    Mesh->SetVisibility(bIntact);
    Mesh->SetCollisionEnabled(bIntact ? ECollisionEnabled::QueryAndPhysics : ECollisionEnabled::NoCollision);
}

ASurvivalBarricadeActor::ASurvivalBarricadeActor()
{
    PrimaryActorTick.bCanEverTick = true;
    Interactable->Kind = ESurvivalInteractableKind::Barricade;
    Mesh->SetRelativeLocation(FVector(0, 0, 105));
    Mesh->SetRelativeScale3D(FVector(1.1, 0.05, 1.6));
}

void ASurvivalBarricadeActor::Tick(float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);
    const auto* Live = Slice();
    if (!Live) return;
    const auto& Sites = Live->session().shelters.sites();
    const auto Site = Sites.find({static_cast<uint64>(Interactable->ShelterId)});
    if (Site == Sites.end()) return;
    const auto Boards = Site->second.openings.find(Interactable->CoreId());
    const bool bBuilt = Boards != Site->second.openings.end() && Boards->second.durability > 0;
    // Unbuilt boards stay traceable so the player can aim at the empty frame.
    Mesh->SetVisibility(bBuilt);
    Mesh->SetCollisionEnabled(bBuilt ? ECollisionEnabled::QueryAndPhysics : ECollisionEnabled::QueryOnly);
    Mesh->SetCollisionResponseToChannel(ECC_Pawn, bBuilt ? ECR_Block : ECR_Ignore);
    Mesh->SetCollisionResponseToChannel(ECC_Camera, bBuilt ? ECR_Block : ECR_Ignore);
}

ASurvivalShelterPowerActor::ASurvivalShelterPowerActor()
{
    PrimaryActorTick.bCanEverTick = true;
    Interactable->Kind = ESurvivalInteractableKind::ShelterPower;
    Interior = CreateDefaultSubobject<UBoxComponent>(TEXT("Interior"));
    Interior->SetupAttachment(Pivot);
    Interior->SetRelativeLocation(FVector(0, 0, 150));
    Interior->SetBoxExtent(FVector(350, 350, 150));
    Interior->SetCollisionProfileName(TEXT("Trigger"));
}

void ASurvivalShelterPowerActor::Tick(float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);
    auto* Live = Slice();
    const auto* Player = GetWorld()->GetFirstPlayerController();
    if (!Live || !Player) return;
    const APawn* Survivor = Player->GetPawn();
    const bool bInside = Survivor && Interior->IsOverlappingActor(Survivor);
    if (bInside) Live->set_site(Interactable->CoreId());
    else if (bPlayerInside) Live->set_site({});
    bPlayerInside = bInside;
}

ASurvivalWorkbenchActor::ASurvivalWorkbenchActor()
{
    Interactable->Kind = ESurvivalInteractableKind::Workbench;
}

ASurvivalVehicleActor::ASurvivalVehicleActor()
{
    PrimaryActorTick.bCanEverTick = true;
    Interactable->Kind = ESurvivalInteractableKind::Vehicle;
    Interactable->ReachMetres = 3.5;
    Mesh->SetMobility(EComponentMobility::Movable);
    Mesh->SetCollisionObjectType(ECC_Vehicle); // GroundAt traces static geometry only.
    Mesh->SetRelativeLocation(FVector(0, 0, 60));
    Mesh->SetRelativeScale3D(FVector(3.5, 1.6, 1.2));
}

void ASurvivalVehicleActor::Tick(float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);
    const auto* Live = Slice();
    if (!Live) return;
    const auto& Fleet = Live->session().vehicles.vehicles();
    const auto Vehicle = Fleet.find(Interactable->CoreId());
    if (Vehicle == Fleet.end()) return;
    const auto* Host = GetWorld()->GetSubsystem<USurvivalSimulationSubsystem>();
    const FVector Goal = Host->GroundAt(Vehicle->second.position, GetActorLocation().Z);
    // Smooth 20 Hz poses. Snap after a restore moves the vehicle far away.
    const bool bNear = FVector::DistSquared(Goal, GetActorLocation()) < FMath::Square(500.0);
    const FRotator Heading(0, FMath::RadiansToDegrees(Vehicle->second.heading), 0);
    SetActorLocationAndRotation(
        bNear ? FMath::VInterpTo(GetActorLocation(), Goal, DeltaSeconds, 15.f) : Goal,
        bNear ? FMath::RInterpTo(GetActorRotation(), Heading, DeltaSeconds, 15.f) : Heading);
}

ASurvivalWaterStationActor::ASurvivalWaterStationActor()
{
    Interactable->Kind = ESurvivalInteractableKind::WaterStation;
}

ASurvivalMedicalStationActor::ASurvivalMedicalStationActor()
{
    Interactable->Kind = ESurvivalInteractableKind::MedicalStation;
}

FString ASurvivalLootContainerActor::KindName() const
{
    for (FName Tag : Tags)
    {
        FString Name = Tag.ToString().ToLower();
        if (Name.RemoveFromStart(TEXT("loot_kind="))) return Name;
    }
    return TEXT("food");
}

FString ASurvivalLootContainerActor::Label() const
{
    const FString Kind = KindName();
    if (Kind == TEXT("weapon")) return TEXT("Weapon Case");
    if (Kind == TEXT("medical")) return TEXT("Medical Kit");
    if (Kind == TEXT("water")) return TEXT("Water Can");
    if (Kind == TEXT("ammo")) return TEXT("Ammo Tin");
    return TEXT("Ration Crate");
}

void ASurvivalLootContainerActor::BeginPlay()
{
    Super::BeginPlay();
    using namespace SurvivalVisual;
    const auto Kind = KindName();
    FVector Size(66,46,42);
    Tint = FromHexSRGB(TEXT("9E7B42"));
    if (Kind == TEXT("weapon")) { Size = {108,42,24}; Tint = FromHexSRGB(TEXT("2B3B24")); }
    if (Kind == TEXT("ammo")) { Size = {42,29,32}; Tint = FromHexSRGB(TEXT("25402A")); }
    if (Kind == TEXT("medical")) { Size = {48,36,32}; Tint = FromHexSRGB(TEXT("DDDCD6")); }
    if (Kind == TEXT("water")) { Size = {33,25,48}; Tint = FromHexSRGB(TEXT("235A8C")); }
    LidTint = Kind == TEXT("medical") ? FromHexSRGB(TEXT("9E2622")) : Tint*1.35f;
    Height = Size.Z;
    Mesh->SetRelativeLocation({0,0,Height/2});
    Mesh->SetRelativeScale3D(Size/100.);
    Mesh->SetCollisionProfileName(TEXT("BlockAllDynamic"));
    if (const auto* WorldHost = GetWorld()->GetSubsystem<USurvivalSimulationSubsystem>())
    {
        const FVector Origin = GetActorLocation();
        const FVector Ground = WorldHost->GroundAt(SurvivalUnits::ToCore(Origin),Origin.Z);
        if (FMath::Abs(Origin.Z-Ground.Z) < 120) SetActorLocation(Ground);
    }
    Paint(Mesh,Tint);
    Lid = Part(Pivot,{0,0,Height+3},{Size.X+2,Size.Y+2,6},LidTint);
    const FLinearColor Trim(.045f,.055f,.05f);
    for (double Sign : {-1.,1.})
    {
        if (Kind == TEXT("medical"))
        {
            const FLinearColor Red = LidTint;
            Part(Pivot,{0,Sign*18.5,17},{6,2,21},Red);
            Part(Pivot,{0,Sign*18.5,17},{21,2,6},Red);
            Part(Pivot,{Sign*24.5,0,17},{2,6,21},Red);
            Part(Pivot,{Sign*24.5,0,17},{2,21,6},Red);
        }
        else if (Kind == TEXT("water"))
        {
            Part(Pivot,{Sign*9,0,57},{4,6,9},Trim);
        }
        else
        {
            Part(Pivot,{Sign*Size.X*.34,0,Height*.5},{5,Size.Y+1,Height},Trim);
            Part(Pivot,{0,Sign*Size.Y*.5,Height*.8},{10,3,7},{.64f,.48f,.21f});
        }
    }
    if (Kind == TEXT("water")) Part(Pivot,{0,0,62},{22,6,4},Trim);
    if (auto* Simulation = GetWorld()->GetSubsystem<USurvivalSimulationSubsystem>())
        Simulation->OnSessionRestored.AddUObject(this,&ASurvivalLootContainerActor::RefreshLid);
    RefreshLid();
}

void ASurvivalLootContainerActor::RefreshLid()
{
    const auto* Live = Slice();
    if (!Live || !Lid || Interactable->ShelterId) return;
    const auto Load = Live->session().inventory.load(sc::container_for(Interactable->CoreId()));
    const bool Empty = Load && !Load->slots;
    const double Depth = Lid->GetRelativeScale3D().Y * 50;
    Lid->SetRelativeLocationAndRotation(Empty ? FVector(0,Depth,Height+Depth) : FVector(0,0,Height+3),
                                        FRotator(0,0,Empty ? 85 : 0));
    SurvivalVisual::Paint(Mesh,Tint * (Empty ? .25f : 1.f));
    SurvivalVisual::Paint(Lid,LidTint * (Empty ? .25f : 1.f));
}
