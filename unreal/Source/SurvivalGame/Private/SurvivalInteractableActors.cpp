#include "SurvivalInteractableActors.h"
#include "Components/BoxComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "SurvivalSimulationSubsystem.h"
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
