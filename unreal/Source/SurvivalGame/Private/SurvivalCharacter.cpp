#include "SurvivalCharacter.h"
#include "CollisionQueryParams.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/HitResult.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "SurvivalBodycamComponent.h"
#include "SurvivalCombatComponent.h"
#include "SurvivalInteractable.h"
#include "SurvivalSimulationSubsystem.h"
#include "SurvivalSpringArm.h"
#include "UObject/ConstructorHelpers.h"

namespace sc = survival_core;

namespace
{
constexpr double InteractRangeCm = 350;
constexpr double AimRangeCm = 10000;
constexpr double LeanProbeCm = 28;
constexpr double BodyVisibleCm = 80;
}

ASurvivalCharacter::ASurvivalCharacter()
{
    PrimaryActorTick.bCanEverTick = true;
    CameraArm = CreateDefaultSubobject<USurvivalSpringArm>(TEXT("CameraArm"));
    CameraArm->SetupAttachment(GetCapsuleComponent());
    Bodycam = CreateDefaultSubobject<USurvivalBodycamComponent>(TEXT("Bodycam"));
    Bodycam->SetupAttachment(CameraArm, USpringArmComponent::SocketName);
    Combat = CreateDefaultSubobject<USurvivalCombatComponent>(TEXT("Combat"));
    static ConstructorHelpers::FObjectFinder<UStaticMesh> Cylinder(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
    Body = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Body"));
    Body->SetupAttachment(GetCapsuleComponent());
    Body->SetStaticMesh(Cylinder.Object);
    Body->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Body->SetOwnerNoSee(true);
    GetCharacterMovement()->GetNavAgentPropertiesRef().bCanCrouch = true;
    GetCharacterMovement()->SetCrouchedHalfHeight(60.f);
}

USurvivalSimulationSubsystem* ASurvivalCharacter::Host() const
{
    const UWorld* World = GetWorld();
    return World ? World->GetSubsystem<USurvivalSimulationSubsystem>() : nullptr;
}

void ASurvivalCharacter::BeginPlay()
{
    Super::BeginPlay();
    if (auto* Simulation = Host())
        Simulation->OnSessionRestored.AddUObject(this, &ASurvivalCharacter::HandleSessionRestored);
}

void ASurvivalCharacter::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
    if (auto* Simulation = Host()) Simulation->OnSessionRestored.RemoveAll(this);
    Super::EndPlay(EndPlayReason);
}

void ASurvivalCharacter::ApplyMove(const FVector2D& Axes)
{
    if (SeatedVehicle) return; // The coordinator already routed these axes to the vehicle.
    AddMovementInput(GetActorRightVector(), static_cast<float>(Axes.X));
    AddMovementInput(GetActorForwardVector(), static_cast<float>(Axes.Y));
}

void ASurvivalCharacter::Tick(float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);
    auto* Simulation = Host();
    auto* Slice = Simulation ? Simulation->Slice() : nullptr;
    if (!Slice || !IsLocallyControlled()) return;

    SyncSeat(*Slice);
    if (!SeatedVehicle)
    {
        // Report the stance the engine achieved. A low ceiling can refuse to uncrouch.
        const double Speed = FMath::Min(GetVelocity().Size2D() / SurvivalUnits::CmPerMetre, 100.0);
        sc::Surface Surface = sc::Surface::Asphalt;
        const FHitResult& Floor = GetCharacterMovement()->CurrentFloor.HitResult;
        if (const AActor* Ground = Floor.GetActor())
        {
            for (const FName& Tag : Ground->Tags)
            {
                FString Text = Tag.ToString().ToLower();
                if (!Text.RemoveFromStart(TEXT("surface="))) continue;
                Surface = sc::pilot_surface(TCHAR_TO_UTF8(*Text));
                break;
            }
        }
        sc::PlayerSample Sample{SurvivalUnits::ToCore(GetActorLocation()), Speed, bIsCrouched, Surface};
        // Rounds follow the aim, not the camera, so both views suppress alike (D-025).
        const FVector Aim = AimDirection(Bodycam->GetEyeLocation());
        Sample.aim_heading = FMath::Atan2(Aim.Y, Aim.X);
        (void)Slice->observe(Sample);
        if (Slice->wants_crouch() && !bIsCrouched) Crouch();
        else if (!Slice->wants_crouch() && bIsCrouched) UnCrouch();
        const float Limit = static_cast<float>(Slice->move_speed_mps() * SurvivalUnits::CmPerMetre);
        GetCharacterMovement()->MaxWalkSpeed = Limit;
        GetCharacterMovement()->MaxWalkSpeedCrouched = Limit;
    }
    AdvanceCamera(*Slice, DeltaSeconds);
    ObserveTargets(*Slice);
}

void ASurvivalCharacter::SyncSeat(sc::SliceCoordinator& Slice)
{
    const uint64 Current = Slice.driving().value;
    if (Current == SeatedVehicle) return;
    if (!Current)
    {
        LeaveSeat(Host()->GroundAt(Slice.session().simulation.actor()->position, GetActorLocation().Z));
        return;
    }
    SeatedVehicle = Current;
    GetCharacterMovement()->StopMovementImmediately();
    GetCharacterMovement()->DisableMovement();
    SetActorEnableCollision(false);
    if (AActor* Vehicle = Host()->FindInteractable({Current}))
    {
        AttachToActor(Vehicle, FAttachmentTransformRules::KeepWorldTransform);
        SetActorLocation(Vehicle->GetActorLocation() + FVector(0, 0, GetCapsuleComponent()->GetScaledCapsuleHalfHeight()));
    }
}

void ASurvivalCharacter::LeaveSeat(const FVector& Feet)
{
    SeatedVehicle = 0;
    DetachFromActor(FDetachmentTransformRules::KeepWorldTransform);
    SetActorEnableCollision(true);
    GetCharacterMovement()->SetMovementMode(MOVE_Walking);
    // TeleportTo nudges out of walls. The next observation reports wherever it ended up.
    TeleportTo(Feet + FVector(0, 0, GetCapsuleComponent()->GetScaledCapsuleHalfHeight() + 2), GetActorRotation());
}

void ASurvivalCharacter::HandleSessionRestored()
{
    if (!IsLocallyControlled()) return;
    auto* Slice = Host()->Slice();
    LeaveSeat(Host()->GroundAt(Slice->session().simulation.actor()->position, GetActorLocation().Z));
}

void ASurvivalCharacter::ObserveTargets(sc::SliceCoordinator& Slice)
{
    sc::EntityId Struck{}, Near{};
    double DistanceCm = 0;
    if (!SeatedVehicle)
    {
        // Both views trace from the eye, so chase view adds no reach and cannot shoot around cover.
        const FVector Eye = Bodycam->GetEyeLocation();
        FHitResult Hit;
        const FCollisionQueryParams Query(SCENE_QUERY_STAT(SurvivalAim), false, this);
        if (GetWorld()->LineTraceSingleByChannel(Hit, Eye, Eye + AimDirection(Eye) * AimRangeCm,
                                                 ECC_Visibility, Query))
        {
            const AActor* Target = Hit.GetActor();
            const auto* Component = Target && Target->Implements<USurvivalInteractable>()
                ? ISurvivalInteractable::Execute_GetInteractableComponent(Target) : nullptr;
            DistanceCm = Hit.Distance;
            if (Component) Struck = Component->CoreId();
            if (DistanceCm <= InteractRangeCm) Near = Struck;
        }
    }
    Slice.set_target(Near);
    (void)Slice.set_aim(Struck, DistanceCm / SurvivalUnits::CmPerMetre);
}

FVector ASurvivalCharacter::AimDirection(const FVector& Eye) const
{
    // Control rotation excludes shake and freelook, so the camera never moves the aim.
    const FVector Forward = GetControlRotation().Vector();
    if (Bodycam->BoomLengthCm() <= 0) return Forward;
    // Find what the screen centre covers, starting level with the player to skip objects behind them.
    const FVector Start = Eye + GetControlRotation().RotateVector(FVector(0, Bodycam->BoomShoulderCm(), 0));
    const FVector End = Start + Forward * AimRangeCm;
    FHitResult Hit;
    const FCollisionQueryParams Query(SCENE_QUERY_STAT(SurvivalScreenCentre), false, this);
    const bool bHit = GetWorld()->LineTraceSingleByChannel(Hit, Start, End, ECC_Visibility, Query);
    return ((bHit ? FVector(Hit.ImpactPoint) : End) - Eye).GetSafeNormal();
}

void ASurvivalCharacter::AdvanceCamera(const sc::SliceCoordinator& Slice, float DeltaSeconds)
{
    sc::BodycamFrame Frame;
    Frame.speed_mps = SeatedVehicle ? 0 : GetVelocity().Size2D() / SurvivalUnits::CmPerMetre;
    Frame.lean = SeatedVehicle ? 0 : Slice.input().lean();
    Frame.freelook = Slice.input().held(sc::Action::Freelook);
    Frame.sprinting = Slice.sprinting();
    Frame.stance = bIsCrouched ? sc::Stance::Crouching : sc::Stance::Standing;
    Frame.strain = Slice.strain();
    Frame.mode = Slice.perspective();
    if (Frame.lean != 0)
    {
        // Probe from the centred eye position so a completed lean cannot shorten its own path.
        FVector Eye = Bodycam->GetEyeOffset();
        Eye.Y = 0;
        const FVector Start = GetActorTransform().TransformPosition(Eye);
        FHitResult Wall;
        const FCollisionQueryParams Query(SCENE_QUERY_STAT(SurvivalLean), false, this);
        if (GetWorld()->SweepSingleByChannel(Wall, Start, Start + GetActorRightVector() * (LeanProbeCm * Frame.lean),
                                             FQuat::Identity, ECC_Camera, FCollisionShape::MakeSphere(12.f), Query))
            Frame.lean_clearance = Wall.Time;
    }
    const float HalfHeight = GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
    Bodycam->Advance(DeltaSeconds, Frame, GetControlRotation(), HalfHeight);
    const bool bHideBody = Bodycam->BoomLengthCm() < BodyVisibleCm;
    Body->SetRelativeScale3D(FVector(0.5, 0.5, HalfHeight / 50)); // The engine cylinder is 100 cm tall.
    Body->SetOwnerNoSee(bHideBody);
    GetMesh()->SetOwnerNoSee(bHideBody);
}
