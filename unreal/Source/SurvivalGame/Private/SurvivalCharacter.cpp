#include "SurvivalCharacter.h"
#include "Camera/PlayerCameraManager.h"
#include "CollisionQueryParams.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Materials/MaterialInterface.h"
#include "Engine/HitResult.h"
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
#include "GameFramework/Controller.h"
#include "SurvivalFigure.h"
#include "SurvivalInfectedEnemy.h"
#include "SurvivalAudio.h"
#include "SurvivalMannequin.h"
#include "SurvivalShotEffects.h"
#include "SurvivalWeaponModel.h"

namespace sc = survival_core;

namespace
{

constexpr double AimRangeCm = 30000;
constexpr double LeanProbeCm = 28;
constexpr double BodyVisibleCm = 85;
constexpr float StandingHalfHeight = 92;
constexpr float FlashSpan = .06f;

enum class EGround { Hard, Soft, Rock };

// Road and terrain actors carry a surface tag. Material names cover everything else.
EGround GroundKind(const FHitResult& Hit)
{
    FString Text;
    if (const auto* Touched = Hit.GetComponent())
        if (const auto* Material = Touched->GetMaterial(0)) Text = Material->GetName();
    if (const AActor* Owner = Hit.GetActor())
        for (const FName& Tag : Owner->Tags)
            if (Tag.ToString().StartsWith(TEXT("surface="))) Text += Tag.ToString();
    for (const TCHAR* Word : {TEXT("gravel"), TEXT("rock"), TEXT("cliff"), TEXT("boulder")})
        if (Text.Contains(Word)) return EGround::Rock;
    for (const TCHAR* Word : {TEXT("asphalt"), TEXT("road"), TEXT("concrete"), TEXT("pav"), TEXT("wall"),
                              TEXT("roof"), TEXT("stone"), TEXT("interior")})
        if (Text.Contains(Word)) return EGround::Hard;
    return EGround::Soft;
}
}

ASurvivalCharacter::ASurvivalCharacter(const FObjectInitializer& ObjectInitializer)
    : Super(ObjectInitializer.SetDefaultSubobjectClass<USurvivalMannequin>(ACharacter::MeshComponentName))
{
    PrimaryActorTick.bCanEverTick = true;
    bUseControllerRotationYaw = true;
    CameraArm = CreateDefaultSubobject<USurvivalSpringArm>(TEXT("CameraArm"));
    CameraArm->SetupAttachment(GetCapsuleComponent());
    Bodycam = CreateDefaultSubobject<USurvivalBodycamComponent>(TEXT("Bodycam"));
    Bodycam->SetupAttachment(CameraArm, USpringArmComponent::SocketName);
    Combat = CreateDefaultSubobject<USurvivalCombatComponent>(TEXT("Combat"));
    GetCapsuleComponent()->InitCapsuleSize(34.f,StandingHalfHeight);
    GetMesh()->SetRelativeLocationAndRotation(FVector(0,0,-StandingHalfHeight),FRotator(0,-90,0));
    GetMesh()->SetCastHiddenShadow(true); // First person keeps the survivor's shadow on the ground.
    Body = CreateDefaultSubobject<USurvivalFigure>(TEXT("Body"));
    Body->SetupAttachment(GetCapsuleComponent());
    Weapon = CreateDefaultSubobject<USurvivalWeaponModel>(TEXT("WeaponModel"));
    Weapon->SetupAttachment(Bodycam);
    Arms = CreateDefaultSubobject<USurvivalMannequin>(TEXT("FirstPersonArms"));
    Arms->SetupAttachment(Bodycam);
    Arms->SetOnlyOwnerSee(true);
    Arms->SetCastShadow(false);
    Arms->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Arms->SetVisibility(false);
    Effects = CreateDefaultSubobject<USurvivalShotEffects>(TEXT("ShotEffects"));
    Effects->SetupAttachment(GetCapsuleComponent());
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
    Flash->SetLightColor({1.f,.46f,.11f});
    Flash->SetIntensity(35000.f);
    Flash->SetAttenuationRadius(700.f);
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
    Body->Build(this,false);
    Body->SetOwnerNoSee(true);
    GetMesh()->SetOwnerNoSee(true);
    Weapon->Assemble();
    FSurvivalWeaponLook Stowed;
    Stowed.bVisible = false;
    Weapon->Present(Stowed,0);
    Effects->Assemble();
    AssembleArms();
    PreviousLook = GetControlRotation();
    // Hands are solved against this frame's weapon pose, so both meshes evaluate after the character.
    GetMesh()->AddTickPrerequisiteActor(this);
    Arms->AddTickPrerequisiteActor(this);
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
    SinceShot += DeltaSeconds;
    if (Simulation->IsDead())
    {
        GetCharacterMovement()->StopMovementImmediately();
        return;
    }
    SettleRecoil(DeltaSeconds);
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
    Body->SetRelativeScale3D(FVector(1,1,HalfHeight / StandingHalfHeight));
    GetMesh()->SetRelativeLocation(FVector(0,0,-HalfHeight));
    Body->Pose(DeltaSeconds,GetVelocity().Size2D());
    Body->SetOwnerNoSee(bHideBody);
    GetMesh()->SetOwnerNoSee(bHideBody);
    // Hide the world weapon too if a wall pushes chase view into the body.
    bWeaponShown = (FirstPerson || !bHideBody) && !SeatedVehicle;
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

void ASurvivalCharacter::AssembleArms()
{
    using namespace SurvivalVisual;
    if (Arms->Load(false,true))
    {
        // The real body, hung from the camera at its natural height. Only the arms reach into view.
        Arms->SetRelativeLocation({-12,0,-163});
        for (const TCHAR* Hidden : {TEXT("neck_01"),TEXT("thigh_l"),TEXT("thigh_r")})
            Arms->HideBoneByName(FName(Hidden),PBO_None);
        Paint(Arms,FromHexSRGB(TEXT("6B7156")),.72f,0.f);
        Arms->BoundsScale = 4; // The solved hands leave the idle clip's bounds.
        FirstPersonParts.Add(Arms);
        return;
    }
    const FLinearColor Glove = FromHexSRGB(TEXT("474B50")), Sleeve = FromHexSRGB(TEXT("6B7156"));
    FirstPersonParts = {Part(Weapon,{21,-3,-3},{13,9,8},Glove,TEXT("Sphere")),
        Part(Weapon,{11,-9,-9},{11,11,20},Sleeve,TEXT("Cylinder"),FRotator(-53,30,0)),
        Part(Weapon,{-2,-16,-18},{13,13,24},Sleeve,TEXT("Cylinder"),FRotator(-53,30,0)),
        Part(Weapon,{-9,1.5,-7},{9,7,10},Glove,TEXT("Sphere")),
        Part(Weapon,{-24,6,-14},{11,11,28},Sleeve,TEXT("Cylinder"),FRotator(-62,-16,0))};
    for (UMeshComponent* Piece : FirstPersonParts)
    {
        Piece->SetOnlyOwnerSee(true);
        Piece->SetCastShadow(false);
    }
}

float ASurvivalCharacter::Unsteadiness() const
{
    const float Pace = static_cast<float>(FMath::Min(1.,GetVelocity().Size2D()/450.));
    return FMath::Min(1.f,.6f*Pace + .55f*Kick + (GetCharacterMovement()->IsFalling() ? .4f : 0.f));
}

void ASurvivalCharacter::SettleRecoil(float Seconds)
{
    auto* Control = GetController();
    if (!Control) return;
    const float Rise = RecoilPending * (1-FMath::Exp(-30*Seconds));
    RecoilPending -= Rise;
    RecoilClimb += Rise;
    // Return most of the climb once the trigger rests. The remainder is the player's to pull down.
    const float Settle = SinceShot > .1f ? RecoilClimb * (1-FMath::Exp(-7*Seconds)) : 0;
    RecoilClimb -= Settle;
    if (FMath::Abs(Rise)+Settle > UE_KINDA_SMALL_NUMBER)
        Control->SetControlRotation(Control->GetControlRotation() + FRotator(Rise - .65f*Settle,0,0));
}

void ASurvivalCharacter::PresentWeapon(const sc::SliceCoordinator& Slice, float Seconds, bool FirstPerson)
{
    const auto Gun = Slice.weapon();
    const bool Rifle = Gun.definition == "carbine";
    const bool Handling = Gun.step != sc::HandlingStep::None;
    const bool Aiming = Slice.input().held(sc::Action::SecondaryAction) && !SeatedVehicle;
    const double Speed = GetVelocity().Size2D();
    const auto Ease = [Seconds](float& Value, bool bOn, float Rate) { Value = FMath::FInterpTo(Value,bOn ? 1.f : 0.f,Seconds,Rate); };
    Ease(AimBlend,Aiming && !Handling,11);
    Ease(RaiseBlend,(Aiming || SinceShot < 1.1f) && !Handling,10);
    Ease(HandlingBlend,Handling,9);
    Ease(SprintBlend,Slice.sprinting() && Speed > 300 && !Aiming && SinceShot > .4f && !Handling,8);
    Ease(CrouchBlend,bIsCrouched,10);
    Kick = FMath::FInterpTo(Kick,0.f,Seconds,13.f);
    const double Aim = AimBlend, Away = 1-Aim;

    // Chase view moves in over the shoulder. First person narrows to the sight picture.
    Bodycam->SetFieldOfView(FMath::Lerp(Bodycam->FieldOfView,FirstPerson && Rifle ? 55.f : 62.f,AimBlend));
    Bodycam->ChaseArmMetres = FMath::Lerp(2.3,1.5,Aim);
    Bodycam->ChaseShoulderMetres = FMath::Lerp(.5,.58,Aim);

    const FRotator Look = GetControlRotation();
    const FRotator Turned = (Look - PreviousLook).GetNormalized();
    PreviousLook = Look;
    const double Inverse = Seconds > UE_SMALL_NUMBER ? .02/Seconds : 0;
    Sway = FMath::Vector2DInterpTo(Sway,FVector2D(FMath::Clamp(Turned.Yaw*Inverse,-4.,4.),
                                                  FMath::Clamp(Turned.Pitch*Inverse,-3.,3.)),Seconds,9.f);
    WalkPhase = FMath::Fmod(WalkPhase + static_cast<float>(Speed)*Seconds*.042f,2*UE_PI); // One cycle per 1.5 m stride.
    const double Pace = GetCharacterMovement()->IsFalling() ? 0 : FMath::Min(1.5,Speed/300.);

    USceneComponent* Parent = FirstPerson ? static_cast<USceneComponent*>(Bodycam.Get()) : GetRootComponent();
    if (Weapon->GetAttachParent() != Parent)
        Weapon->AttachToComponent(Parent,FAttachmentTransformRules::SnapToTargetNotIncludingScale);
    FVector Offset;
    FRotator Turn;
    if (FirstPerson)
    {
        const double Sight = USurvivalWeaponModel::SightHeight(Rifle);
        Offset = FMath::Lerp(Rifle ? FVector(29,10.5,-15) : FVector(41,9,-12.5),FVector(Rifle ? 27 : 42,0,-Sight),Aim);
        const double Bob = Pace*(.12+.88*Away), Breath = FMath::Sin(GetWorld()->GetTimeSeconds()*1.4)*(.05+.2*Away);
        Offset += FVector(-4.5*Kick*(.5+.5*Away),.95*Bob*FMath::Sin(WalkPhase)-.28*Sway.X*Away,
                          Breath-.55*Bob*FMath::Abs(FMath::Cos(WalkPhase))-.2*Sway.Y*Away+.35*Kick*Away);
        Offset += FVector(-5,-4,-5)*SprintBlend + FVector(-3,-2,1.5)*HandlingBlend;
        const double Steady = .2+.8*Away;
        Turn = FRotator(Kick*(Rifle ? 2.6 : 6)*(.25+.75*Away)-Sway.Y*Steady,-Sway.X*Steady-1.5*Away,
                        .9*Bob*FMath::Sin(WalkPhase)-.8*Sway.X*Steady)
             + FRotator(-16,-34,-8)*SprintBlend + FRotator(13,7,-24)*HandlingBlend;
    }
    else
    {
        // No armed clips exist in the template. Carry low, shoulder when aiming, and let the hands follow.
        const double Lift = StandingHalfHeight - GetCapsuleComponent()->GetScaledCapsuleHalfHeight() - 42*CrouchBlend;
        const double Raise = RaiseBlend, Pitch = Look.GetNormalized().Pitch*Raise;
        Offset = FMath::Lerp(Rifle ? FVector(19,7,25) : FVector(27,7,17),Rifle ? FVector(33,12,45) : FVector(47,5,50),Raise);
        const FVector Shoulder(3,10,48);
        Offset = Shoulder + FRotator(Pitch,0,0).RotateVector(Offset-Shoulder);
        Offset += FVector(-5*Kick,.8*Pace*FMath::Sin(WalkPhase),Lift+.9*Pace*FMath::Cos(2*WalkPhase));
        Turn = FRotator(Pitch-33*(1-Raise)+Kick*5,-27*(1-Raise),0) + FRotator(24,10,-20)*HandlingBlend;
    }
    Weapon->SetRelativeLocationAndRotation(Offset,Turn);

    FSurvivalWeaponLook Model;
    Model.bVisible = bWeaponShown && Gun.weapon;
    Model.bRifle = Rifle;
    Model.bLight = Slice.session().simulation.actor()->flashlight;
    Model.bLockedOpen = !Gun.rounds && !Gun.state.chambered && !Handling;
    Model.Aim = AimBlend;
    const float Progress = static_cast<float>(FMath::Clamp(Gun.progress,0.,1.));
    using enum sc::HandlingStep;
    const auto Racks = [](sc::HandlingStep Step) { return Step == CycleAction || Step == ChargeBolt || Step == TapRack || Step == StripAndClear; };
    if (Gun.step == RemoveMagazine) Model.MagazineOut = Progress;
    if (Gun.step == InsertMagazine) Model.MagazineOut = 1-Progress;
    if (Racks(Gun.step)) Model.BoltBack = FMath::Sin(UE_PI*Progress);
    if (Gun.step != LastStep)
    {
        using SurvivalAudio::ECue;
        const FVector At = Weapon->GetComponentLocation();
        if (LastStep == InsertMagazine) SurvivalAudio::Play(this,ECue::MagazineIn,At,.5f);
        if (Gun.step == RemoveMagazine) SurvivalAudio::Play(this,ECue::MagazineOut,At,.45f);
        if (Racks(Gun.step)) SurvivalAudio::Play(this,ECue::Bolt,At,.5f);
        LastStep = Gun.step;
    }
    Weapon->Present(Model,Seconds);
    for (UMeshComponent* Piece : FirstPersonParts) Piece->SetVisibility(FirstPerson);

    for (USurvivalMannequin* Person : {Body->Mannequin(),Arms.Get()})
    {
        if (!Person) continue;
        Person->Pose.bHold = Model.bVisible;
        for (int32 Side=0; Side<2; ++Side) Person->Pose.Grips[Side] = Weapon->Grip(Side == 1);
    }
    if (auto* Person = Body->Mannequin())
    {
        Person->Pose.CrouchCm = 42*CrouchBlend;
        Person->Pose.StoopDegrees = 16*CrouchBlend + 5*RaiseBlend;
        Person->Locomote(Speed,GetCharacterMovement()->IsFalling());
    }

    Flash->SetWorldLocation(Weapon->Muzzle());
    Flash->SetIntensity(42000.f*FMath::Max(0.f,FlashTime/FlashSpan));
    Flash->SetVisibility(Model.bVisible && FlashTime > 0);
    Light->SetVisibility(Model.bLight);
    if (Model.bLight)
    {
        // Shine from the weapon unless a wall is closer than the muzzle.
        const FVector Eye = Bodycam->GetEyeLocation(), Front = Weapon->Muzzle()+Bodycam->GetForwardVector()*4;
        const FCollisionQueryParams Query(SCENE_QUERY_STAT(SurvivalLight),false,this);
        const bool bClear = Model.bVisible && !GetWorld()->LineTraceTestByChannel(Eye,Front,ECC_Visibility,Query);
        Light->SetWorldLocation(bClear ? Front : Eye+Bodycam->GetForwardVector()*25);
    }
    const float Ambient = static_cast<float>(Slice.session().simulation.ambient_light());
    Effects->Advance(Seconds,Bodycam->GetComponentTransform().GetLocation(),Ambient);
}

void ASurvivalCharacter::PlayStep(bool bRunning)
{
    FHitResult Ground;
    const FVector Here = GetActorLocation();
    const FCollisionQueryParams Query(SCENE_QUERY_STAT(SurvivalStep),false,this);
    if (!GetWorld()->LineTraceSingleByChannel(Ground,Here,Here-FVector(0,0,GetCapsuleComponent()->GetScaledCapsuleHalfHeight()+60),
                                              ECC_Visibility,Query)) return;
    using SurvivalAudio::ECue;
    const EGround Kind = GroundKind(Ground);
    const ECue Cue = Kind == EGround::Hard ? ECue::StepHard : Kind == EGround::Rock ? ECue::StepRock : ECue::StepSoft;
    bLeftStep = !bLeftStep;
    SurvivalAudio::Play(this,Cue,Ground.ImpactPoint,bRunning ? .42f : bIsCrouched ? .1f : .23f,
                        (bLeftStep ? .96f : 1.04f)*(bRunning ? 1.08f : 1.f));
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
        FireDelay = .2f;
        SurvivalAudio::Play(this,SurvivalAudio::ECue::DryFire,Weapon->GetComponentLocation(),.5f);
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

    const bool Rifle = Gun.definition == "carbine";
    FireDelay = .12f;
    Kick = 1;
    SinceShot = 0;
    FlashTime = FlashSpan + GetWorld()->GetDeltaSeconds();
    Weapon->Discharge();
    const FVector Muzzle = Weapon->Muzzle();
    SurvivalAudio::Play(this,Rifle ? SurvivalAudio::ECue::Rifle : SurvivalAudio::ECue::Pistol,Muzzle,Rifle ? 1.f : .85f);
    Effects->Tracer(Muzzle,Blocked ? FVector(Contact.ImpactPoint) : End);
    Effects->Casing(Weapon->Ejector(),Weapon->GetComponentRotation(),GetVelocity(),Rifle);
    if (Enemy)
    {
        // Neutral cloth dust. Nothing here tells a wound from a graze (D-008).
        Effects->Strike(Contact.ImpactPoint,Contact.ImpactNormal,{.24f,.22f,.18f},false);
        Enemy->React(Direction * (Rifle ? 9000. : 5500.),Contact.ImpactPoint);
    }
    else if (Blocked)
    {
        const EGround Kind = GroundKind(Contact);
        const FLinearColor Dust = Kind == EGround::Hard ? FLinearColor(.46f,.42f,.36f)
            : Kind == EGround::Rock ? FLinearColor(.55f,.52f,.45f) : FLinearColor(.34f,.25f,.15f);
        Effects->Strike(Contact.ImpactPoint,Contact.ImpactNormal,Dust,true);
    }
    RecoilPending += static_cast<float>(Gun.stats.recoil_degrees*.9);
    if (auto* Control = GetController())
        Control->SetControlRotation(GetControlRotation() + FRotator(0,FMath::FRandRange(-.35f,.35f),0));
}
