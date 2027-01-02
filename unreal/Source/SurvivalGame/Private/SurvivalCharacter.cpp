#include "SurvivalCharacter.h"
#include "Camera/PlayerCameraManager.h"
#include "CollisionQueryParams.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/HitResult.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "SurvivalBodycamComponent.h"
#include "SurvivalCombatComponent.h"
#include "SurvivalInteractable.h"
#include "SurvivalSimulationSubsystem.h"
#include "SurvivalSpringArm.h"
#include "Components/PointLightComponent.h"
#include "Components/SpotLightComponent.h"
#include "DrawDebugHelpers.h"
#include "GameFramework/Controller.h"
#include "SurvivalFigure.h"
#include "SurvivalInfectedEnemy.h"

namespace sc = survival_core;

namespace
{

constexpr double AimRangeCm = 30000;
constexpr double LeanProbeCm = 28;
constexpr double BodyVisibleCm = 85;
}

ASurvivalCharacter::ASurvivalCharacter()
{
    PrimaryActorTick.bCanEverTick = true;
    bUseControllerRotationYaw = true;
    CameraArm = CreateDefaultSubobject<USurvivalSpringArm>(TEXT("CameraArm"));
    CameraArm->SetupAttachment(GetCapsuleComponent());
    Bodycam = CreateDefaultSubobject<USurvivalBodycamComponent>(TEXT("Bodycam"));
    Bodycam->SetupAttachment(CameraArm, USpringArmComponent::SocketName);
    Combat = CreateDefaultSubobject<USurvivalCombatComponent>(TEXT("Combat"));
    GetCapsuleComponent()->InitCapsuleSize(34.f,92.f);
    Body = CreateDefaultSubobject<USurvivalFigure>(TEXT("Body"));
    Body->SetupAttachment(GetCapsuleComponent());
    Weapon = CreateDefaultSubobject<USceneComponent>(TEXT("Carbine"));
    Weapon->SetupAttachment(Bodycam);
    Light = CreateDefaultSubobject<USpotLightComponent>(TEXT("Flashlight"));
    Light->SetupAttachment(Bodycam);
    Light->SetMobility(EComponentMobility::Movable);
    Light->SetRelativeLocation({20,6,-5});
    Light->SetIntensity(34000.f);
    Light->SetAttenuationRadius(3200.f);
    Light->SetInnerConeAngle(12.f);
    Light->SetOuterConeAngle(26.f);
    Light->SetVisibility(false);
    Flash = CreateDefaultSubobject<UPointLightComponent>(TEXT("MuzzleFlash"));
    Flash->SetupAttachment(Weapon);
    Flash->SetMobility(EComponentMobility::Movable);
    Flash->SetRelativeLocation({63,0,0});
    Flash->SetLightColor({1.f,.46f,.11f});
    Flash->SetIntensity(35000.f);
    Flash->SetAttenuationRadius(450.f);
    Flash->SetCastShadows(false);
    Flash->SetVisibility(false);
    GetCharacterMovement()->JumpZVelocity = 455.f;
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
    InitialPosition = GetActorLocation();
    Body->SetRelativeLocation({0,0,-GetCapsuleComponent()->GetScaledCapsuleHalfHeight()});
    GetMesh()->AttachToComponent(Body,FAttachmentTransformRules::SnapToTargetNotIncludingScale);
    Body->Build(this,false);
    Body->SetOwnerNoSee(true);
    GetMesh()->SetOwnerNoSee(true);
    AssembleWeapon();
    Weapon->SetVisibility(false, true);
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

    FireDelay -= DeltaSeconds;
    FlashTime -= DeltaSeconds;
    Flash->SetVisibility(Weapon->IsVisible() && FlashTime > 0);
    if (Simulation->IsDead())
    {
        GetCharacterMovement()->StopMovementImmediately();
        return;
    }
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
                if (Text == TEXT("gravel") || Text == TEXT("rock")) Surface = sc::Surface::Gravel;
                else if (Text == TEXT("dirt")) Surface = sc::Surface::ForestFloor;
                else Surface = sc::pilot_surface(TCHAR_TO_UTF8(*Text));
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
        const bool Sprint = Slice->sprinting() && Simulation->CanSprint();
        const float Limit = static_cast<float>(sc::foot_speed_mps(Slice->session(),sc::slice_player,sc::slice_rig,
            bIsCrouched,Sprint) * SurvivalUnits::CmPerMetre);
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
    GetCharacterMovement()->StopMovementImmediately();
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
            if (Component && Slice.interactions().in_reach(Slice.session(),Struck)) Near = Struck;
        }
    }
    if (!Near && !SeatedVehicle)
    {
        const FVector Eye = Bodycam->GetEyeLocation();
        Near = Host()->Nearby(Eye,AimDirection(Eye),this);
    }
    Slice.set_target(Near);
    (void)Slice.set_aim(Struck, DistanceCm / SurvivalUnits::CmPerMetre);
}

FVector ASurvivalCharacter::AimDirection(const FVector& Eye) const
{
    // Centre the actual rendered view, then enforce cover with the independent eye trace.
    const FVector Forward = Bodycam->GetForwardVector();
    if (Bodycam->BoomLengthCm() <= 0) return Forward;
    // Find what the screen centre covers, starting level with the player to skip objects behind them.
    const FVector Start = Eye + Bodycam->GetRightVector() * Bodycam->BoomShoulderCm();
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
    Frame.sprinting = Slice.sprinting() && Host()->CanSprint();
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
    const bool FirstPerson = Frame.mode == sc::CameraMode::FirstPersonBodycam;
    if (FirstPerson && Bodycam->BoomLengthCm() > 0)
    {
        // Drop the previous view's temporal history when snapping to the eye.
        if (auto* Player = Cast<APlayerController>(GetController()); Player && Player->PlayerCameraManager)
            Player->PlayerCameraManager->SetGameCameraCutThisFrame();
    }
    Bodycam->Advance(DeltaSeconds, Frame, GetControlRotation(), HalfHeight);
    const bool bHideBody = FirstPerson || Bodycam->BoomLengthCm() < BodyVisibleCm;
    Body->SetRelativeLocation({0,0,-HalfHeight});
    Body->SetRelativeScale3D(FVector(1,1,HalfHeight / 92.));
    GetMesh()->SetRelativeLocation(FVector::ZeroVector);
    Body->Pose(DeltaSeconds,GetVelocity().Size2D());
    Body->SetOwnerNoSee(bHideBody);
    GetMesh()->SetOwnerNoSee(bHideBody);
    // Hide the world weapon too if a wall pushes chase view into the body.
    const bool ShowWeapon = FirstPerson || !bHideBody;
    if (Weapon->IsVisible() != ShowWeapon)
    {
        Weapon->SetVisibility(ShowWeapon, true);
        Flash->SetVisibility(ShowWeapon && FlashTime > 0);
    }
    PresentWeapon(Slice,DeltaSeconds,FirstPerson);
}

void ASurvivalCharacter::Jump()
{
    auto* Simulation = Host();
    if (CanJump() && Simulation && Simulation->SpendJump())
    {
        Super::Jump();
    }
}

void ASurvivalCharacter::AssembleWeapon()
{
    using namespace SurvivalVisual;
    const FLinearColor Black(.008f,.009f,.011f), Grip(.045f,.048f,.035f);
    const auto Gunmetal = [this](FVector Offset, FVector Size, const TCHAR* Shape = TEXT("Cube"),
                                 FRotator Rotation = FRotator::ZeroRotator)
    {
        Part(Weapon,Offset,Size,FromHexSRGB(TEXT("1E2126")),Shape,Rotation,.35f,.65f);
    };
    Gunmetal({0,0,0},{25,6,8});
    Part(Weapon,{-19,0,-1},{15,5,6},Black);
    Part(Weapon,{-27,0,-2},{4,6,12},Grip);
    Part(Weapon,{-5,0,-8},{5,4,12},Grip,TEXT("Cube"),FRotator(-16,0,0));
    Part(Weapon,{8,0,-9},{7,4,15},Black,TEXT("Cube"),FRotator(10,0,0));
    Part(Weapon,{25,0,0},{26,5,6},Grip);
    for (double X : {15.,20.,25.,30.,35.}) Gunmetal({X,0,.1},{2,5.5,6.6});
    Gunmetal({49,0,0},{2.7,2.7,24},TEXT("Cylinder"),FRotator(90,0,0));
    Gunmetal({59,0,0},{3.6,3.6,6},TEXT("Cylinder"),FRotator(90,0,0));
    Part(Weapon,{0,0,4.6},{23,4,1.3},Black);
    Gunmetal({0,0,5.8},{8,5,2});
    for (double Y : {-2.6,2.6}) Part(Weapon,{0,Y,9.3},{5,.65,6},Black);
    Part(Weapon,{0,0,12.4},{5,5.8,.65},Black);
    Part(Weapon,{37,0,4.6},{1.4,1,3},Black);
    // Glove and cuff wrap the fore-end and keep the near plane clear at full aim.
    auto* Palm = Part(Weapon,{23,-2,-4},{13,10,9},Black,TEXT("Sphere"));
    auto* Cuff = Part(Weapon,{15,-8,-9},{18,11,11},Grip,TEXT("Cylinder"),FRotator(-48,33,0));
    auto* Sleeve = Part(Weapon,{3,-14,-18},{16,15,28},FromHexSRGB(TEXT("2F4028")),TEXT("Cylinder"),FRotator(-53,30,0));
    FirstPersonParts = {Palm,Cuff,Sleeve};
    for (double X : {19.,22.,25.,28.})
        FirstPersonParts.Add(Part(Weapon,{X,3.3,-1},{2.8,3,7},Black,TEXT("Sphere"),FRotator(0,0,-12)));
    for (UStaticMeshComponent* Piece : FirstPersonParts)
    {
        Piece->SetOnlyOwnerSee(true);
        Piece->SetCastShadow(false);
    }
}

void ASurvivalCharacter::PresentWeapon(const sc::SliceCoordinator& Slice, float Seconds, bool FirstPerson)
{
    const bool Aiming = Slice.input().held(sc::Action::SecondaryAction) && !SeatedVehicle;
    AimBlend = FMath::FInterpTo(AimBlend,Aiming ? 1.f : 0.f,Seconds,13.f);
    Bodycam->SetFieldOfView(FMath::Lerp(Bodycam->FieldOfView,62.f,AimBlend));
    Light->SetVisibility(Slice.session().simulation.actor()->flashlight);
    Light->SetWorldLocation(Bodycam->GetEyeLocation()+Bodycam->GetForwardVector()*25);
    USceneComponent* Parent = FirstPerson ? static_cast<USceneComponent*>(Bodycam.Get()) : GetRootComponent();
    if (Weapon->GetAttachParent() != Parent)
        Weapon->AttachToComponent(Parent,FAttachmentTransformRules::SnapToTargetNotIncludingScale);
    for (UStaticMeshComponent* Piece : FirstPersonParts) Piece->SetVisibility(FirstPerson);
    const bool Rifle = Slice.weapon().definition == "carbine";
    const double Scale = Rifle ? 1. : .78;
    Weapon->SetRelativeScale3D(FVector(Scale));
    const double Pace = FMath::Min(1.,GetVelocity().Size2D()/300.);
    WalkPhase += Seconds * static_cast<float>(6 + 6*Pace);
    Kick = FMath::FInterpTo(Kick,0.f,Seconds,15.f);
    const double Bob = Pace * (1.-AimBlend);
    const bool Handling = Slice.session().weapons.handling().has_value();
    FVector Offset = FirstPerson ? FMath::Lerp(FVector(41,15,-18),FVector(38,0,-9.4*Scale),double(AimBlend))
                           : FVector(34,14,GetCapsuleComponent()->GetScaledCapsuleHalfHeight()*.45);
    Offset += FVector(-6*Kick,1.4*Bob*FMath::Sin(WalkPhase),Bob*FMath::Cos(2*WalkPhase));
    const double Pitch = FirstPerson ? 0 : GetControlRotation().GetNormalized().Pitch;
    Weapon->SetRelativeLocationAndRotation(Offset,FRotator(Pitch + Kick*6 - (Handling ? 22 : 0),
        FirstPerson ? -5*(1-AimBlend) : 0,Handling ? -28 : 0));
}

void ASurvivalCharacter::Fire(sc::InputDevice Device)
{
    auto* Simulation = Host();
    auto* Live = Simulation ? Simulation->Slice() : nullptr;
    if (!Live || FireDelay > 0 || SeatedVehicle || Simulation->IsDead() ||
        Live->focus() != sc::UiFocus::Gameplay || Live->input().held(sc::Action::Freelook)) return;
    const auto Gun = Live->weapon();
    if (Gun.step != sc::HandlingStep::None) return;
    if (!Gun.rounds || !Gun.state.chambered || Gun.state.jam != sc::Jam::None)
    {
        SurvivalVisual::Sound(this,.072f,1280.f,.44f,.56f);
        Simulation->OnNotice.Broadcast(Gun.state.jam == sc::Jam::None ? TEXT("[R] Reload") : TEXT("[R] Clear jam"));
        return;
    }

    const FVector Eye = Bodycam->GetEyeLocation();
    const float Cone = static_cast<float>(Gun.stats.dispersion_mrad * .001 * (1. - .82 * AimBlend));
    const FVector Direction = FMath::VRandCone(AimDirection(Eye),Cone);
    const FCollisionQueryParams Query(SCENE_QUERY_STAT(PilotShot),false,this);
    FHitResult Contact;
    const FVector End = Eye + Direction * AimRangeCm;
    const bool Blocked = GetWorld()->LineTraceSingleByChannel(Contact,Eye,End,ECC_Visibility,Query);
    auto* Enemy = Cast<ASurvivalInfectedEnemy>(Contact.GetActor());
    sc::EntityId Struck{};
    auto Zone = sc::BodyZone::Torso;
    if (Enemy)
    {
        Struck = {Enemy->PatientId};
        if (Contact.ImpactPoint.Z-Enemy->GetActorLocation().Z > 60) Zone = sc::BodyZone::Head;
    }
    else if (const auto* Actor = Contact.GetActor())
    {
        if (const auto* Object = Actor->FindComponentByClass<USurvivalInteractableComponent>()) Struck = Object->CoreId();
    }
    if (!Live->set_aim(Struck,Blocked ? Contact.Distance/100. : 0.,Zone)) return;
    if (!Live->button(Device,sc::Action::PrimaryAction,true)) return;
    if (Live->weapon().rounds >= Gun.rounds) return;

    FireDelay = .12f;
    Kick = 1;
    FlashTime = .075f + GetWorld()->GetDeltaSeconds();
    Flash->SetVisibility(Weapon->IsVisible());
    SurvivalVisual::Sound(this,.36f,152.f,.91f,.74f);
    const FVector Finish = Blocked ? FVector(Contact.ImpactPoint) : End;
    DrawDebugLine(GetWorld(),Flash->GetComponentLocation(),Finish,FColor(255,188,82),false,.06f,0,1.3f);
    if (Blocked)
    {
        const FColor Color = Enemy ? FColor(151,21,17) : FColor(230,194,137);
        for (int32 I=0; I<10; ++I)
        {
            const FVector Spray = FVector(Contact.ImpactNormal) + FMath::VRand();
            DrawDebugLine(GetWorld(),Finish,Finish + Spray*FMath::FRandRange(4.f,20.f),Color,false,.105f,0,1.6f);
        }
        if (Enemy) Enemy->React();
    }
    if (auto* Control = GetController())
        Control->SetControlRotation(GetControlRotation() + FRotator(Gun.stats.recoil_degrees*.6,FMath::FRandRange(-.35f,.35f),0));
}
