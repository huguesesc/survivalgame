#include "SurvivalInfectedEnemy.h"
#include "CollisionQueryParams.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/HitResult.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Kismet/GameplayStatics.h"
#include "SurvivalCharacter.h"
#include "SurvivalFigure.h"
#include "SurvivalSimulationSubsystem.h"

ASurvivalInfectedEnemy::ASurvivalInfectedEnemy()
{
    PrimaryActorTick.bCanEverTick = true;
    AutoPossessAI = EAutoPossessAI::Disabled;
    GetCapsuleComponent()->InitCapsuleSize(32.f,92.f);
    GetCapsuleComponent()->SetCollisionResponseToChannel(ECC_Visibility,ECR_Block);
    auto* Move = GetCharacterMovement();
    Move->bRunPhysicsWithNoController = true;
    Move->MaxWalkSpeed = 160.f;
    Move->bOrientRotationToMovement = true;
    Move->RotationRate = FRotator(0,480,0);
    Figure = CreateDefaultSubobject<USurvivalFigure>(TEXT("InfectedBody"));
    Figure->SetupAttachment(GetCapsuleComponent());
    Figure->SetRelativeLocation({0,0,-92});
}

void ASurvivalInfectedEnemy::BeginPlay()
{
    Super::BeginPlay();
    Host = GetWorld()->GetSubsystem<USurvivalSimulationSubsystem>();
    GetMesh()->AttachToComponent(Figure, FAttachmentTransformRules::SnapToTargetNotIncludingScale);
    Figure->Build(this,true);
    Home = GetActorLocation();
    if (Host)
    {
        Home = Host->GroundAt(SurvivalUnits::ToCore(Home),Home.Z) + FVector(0,0,94);
        TeleportTo(Home,GetActorRotation());
        Home = GetActorLocation();
        Host->OnSessionRestored.AddUObject(this,&ASurvivalInfectedEnemy::Restore);
    }
    Goal = Home;
    SenseDelay = FMath::FRandRange(0.f,.17f);
}

bool ASurvivalInfectedEnemy::IsDead() const
{
    return Mode == EMode::Dead;
}

void ASurvivalInfectedEnemy::Restore()
{
    Mode = EMode::Roam;
    Goal = Home;
    Memory = Flinch = Collapse = 0;
    Cooldown = 1.3f;
    bVisiblePlayer = false;
    SetActorTickEnabled(true);
    SetActorEnableCollision(true);
    GetCharacterMovement()->SetMovementMode(MOVE_Walking);
    GetCharacterMovement()->StopMovementImmediately();
    TeleportTo(Home,GetActorRotation());
    Figure->SetRelativeRotation(FRotator::ZeroRotator);
    Figure->SetRelativeLocation({0,0,-92});
}

void ASurvivalInfectedEnemy::Hear(const FVector& Origin, double RadiusCm)
{
    if (IsDead() || Mode == EMode::Chase || Mode == EMode::Attack ||
        FVector::DistSquared(Origin,GetActorLocation()) > RadiusCm*RadiusCm) return;
    Mode = EMode::Investigate;
    Goal = Origin;
    Memory = 24;
}

void ASurvivalInfectedEnemy::React()
{
    Flinch = .26f;
    GetCharacterMovement()->StopMovementImmediately();
    SurvivalVisual::Sound(this,.18f,96.f,.24f,.45f);
}

void ASurvivalInfectedEnemy::Tick(float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);
    if (!Host || !Host->IsReady() || !PatientId) return;
    const FVector Here = GetActorLocation();
    auto* Move = GetCharacterMovement();
    if (!IsDead() && Host->IsCleared(PatientId))
    {
        Mode = EMode::Dead;
        Move->StopMovementImmediately();
        Move->DisableMovement();
        SetActorEnableCollision(false);
    }
    if (IsDead())
    {
        Collapse = FMath::Min(1.f,Collapse + DeltaSeconds * 2.4f);
        const double Fall = Collapse * Collapse;
        Figure->Pose(DeltaSeconds,0);
        Figure->SetRelativeLocationAndRotation({0,0,-92 + 16 * Fall},FRotator(-88 * Fall,0,9 * Fall));
        if (Collapse >= 1) SetActorTickEnabled(false);
        return;
    }

    auto* Target = Cast<ASurvivalCharacter>(UGameplayStatics::GetPlayerPawn(this,0));
    if (!Target || Host->IsDead()) return;
    const FVector ToPlayer = Target->GetActorLocation() - Here;
    const double Range = ToPlayer.Size();
    const FCollisionQueryParams Query(SCENE_QUERY_STAT(InfectedSight),false,this);
    const FVector Eye = Here + FVector(0,0,62);
    Cooldown -= DeltaSeconds;
    Flinch = FMath::Max(0.f,Flinch - DeltaSeconds);
    SenseDelay -= DeltaSeconds;
    Memory -= DeltaSeconds;
    Dodge -= DeltaSeconds;
    if (SenseDelay <= 0 || Range < 200)
    {
        SenseDelay = .14f;
        const auto& Sim = Host->Slice()->session().simulation;
        const double Light = Sim.actor()->flashlight ? 1 : .55 + .45 * Sim.ambient_light();
        const double Sight = 3500 * Light * Sim.weather_effects().visibility_multiplier;
        const bool InCone = FVector::DotProduct(ToPlayer.GetSafeNormal2D(),GetActorForwardVector()) > .42;
        bVisiblePlayer = Range < 1500 || (Range < Sight && (InCone || Mode == EMode::Chase));
        if (bVisiblePlayer)
        {
            FHitResult Wall;
            bVisiblePlayer = !GetWorld()->LineTraceSingleByChannel(Wall,Eye,Target->GetActorLocation(),
                ECC_Visibility,Query) || Wall.GetActor() == Target;
        }
    }
    if (bVisiblePlayer)
    {
        Mode = Range <= 180 ? EMode::Attack : EMode::Chase;
        Goal = Target->GetActorLocation();
        Memory = 6;
    }
    else if (Mode == EMode::Chase || Mode == EMode::Attack) Mode = EMode::Investigate;
    if (Mode == EMode::Investigate && (Memory <= 0 || FVector::Dist2D(Goal,Here) < 80))
    {
        Mode = EMode::Roam;
        Memory = 0;
    }
    if (Mode == EMode::Roam && (Memory <= 0 || FVector::Dist2D(Goal,Here) < 100))
    {
        Goal = Home + FRotator(0,FMath::FRandRange(-180.f,180.f),0).Vector() * FMath::FRandRange(350.f,2500.f);
        Memory = 18;
    }
    const bool Attack = Mode == EMode::Attack;
    const float Lunge = Attack ? FMath::Clamp((Cooldown - .92f) / .38f,0.f,1.f) : 0.f;
    Figure->Pose(DeltaSeconds,GetVelocity().Size2D(),Flinch/.26,Lunge);
    Figure->SetRelativeRotation(FRotator(-4 - Lunge*14 + Flinch*60,0,0));
    if (Flinch > 0) return;
    if (Attack)
    {
        SetActorRotation(FRotator(0,ToPlayer.Rotation().Yaw,0));
        if (Cooldown <= 0)
        {
            Cooldown = 1.3f;
            Host->Melee();
            SurvivalVisual::Sound(this,.29f,79.f,.55f,.52f);
        }
        if (Range < 113) return;
    }

    Move->MaxWalkSpeed = Mode == EMode::Roam ? 160.f : Mode == EMode::Investigate ? 270.f : 420.f;
    FVector Direction = (Goal-Here).GetSafeNormal2D();
    // Local steering works on the pilot's collision proxy without a built navmesh.
    if (!Attack)
    {
        if (Dodge <= 0 && GetWorld()->LineTraceTestByChannel(Here,Here+Direction*115,ECC_Visibility,Query))
        {
            Side = GetWorld()->LineTraceTestByChannel(Here,Here+Direction.RotateAngleAxis(75,FVector::UpVector)*140,
                                                       ECC_Visibility,Query) ? -1 : 1;
            Dodge = .52f;
        }
        if (Dodge > 0) Direction = Direction.RotateAngleAxis(82*Side,FVector::UpVector);
    }
    AddMovementInput(Direction,1.f,true);
}
