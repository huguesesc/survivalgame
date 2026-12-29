#include "SurvivalBodycamComponent.h"
#include "CollisionQueryParams.h"
#include "Engine/HitResult.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "SurvivalSimulationSubsystem.h"
#include "SurvivalSpringArm.h"

using SurvivalUnits::CmPerMetre;

namespace
{
constexpr float BoomProbeCm = 12;
}

USurvivalBodycamComponent::USurvivalBodycamComponent()
{
    PrimaryComponentTick.bCanEverTick = false; // The character advances it once per frame.
    bUsePawnControlRotation = false;
    PostProcessSettings.bOverride_VignetteIntensity = true;
}

FVector USurvivalBodycamComponent::GetEyeLocation() const
{
    const USceneComponent* Parent = GetAttachParent();
    if (const auto* Arm = Cast<USurvivalSpringArm>(Parent)) Parent = Arm->GetAttachParent();
    return Parent ? Parent->GetComponentTransform().TransformPosition(EyeOffset) : GetComponentLocation();
}

double USurvivalBodycamComponent::BoomLengthCm() const { return Solver.pose().arm_m * CmPerMetre; }
double USurvivalBodycamComponent::BoomShoulderCm() const { return Solver.pose().shoulder_m * CmPerMetre; }

void USurvivalBodycamComponent::AddFreelook(double YawDegrees, double PitchDegrees)
{
    PendingFreelook += FVector2D(YawDegrees, PitchDegrees);
}

void USurvivalBodycamComponent::Advance(double Seconds, survival_core::BodycamFrame Frame,
                                        const FRotator& Control, double CapsuleHalfHeight)
{
    if (bHasPrevious && Seconds > UE_SMALL_NUMBER)
    {
        const FRotator Delta = (Control - PreviousControl).GetNormalized();
        Frame.yaw_rate = Delta.Yaw / Seconds;
        Frame.pitch_rate = Delta.Pitch / Seconds;
    }
    PreviousControl = Control;
    bHasPrevious = true;
    Frame.freelook_yaw = PendingFreelook.X;
    Frame.freelook_pitch = PendingFreelook.Y;
    PendingFreelook = FVector2D::ZeroVector;

    const auto& Pose = Solver.step(Seconds, Frame, {BaseFieldOfView, MotionScale, ChaseArmMetres,
                                                    ChaseShoulderMetres, ChaseFieldOfView});
    EyeOffset = FVector(0, Pose.right_m * CmPerMetre, Pose.eye_height_m * CmPerMetre - CapsuleHalfHeight);
    const FVector Eye = GetEyeLocation();
    const FQuat View = Control.Quaternion() * FRotator(Pose.pitch, Pose.yaw, Pose.roll).Quaternion();
    // Pose is a live reference, so this reads the shortened boom after a collision.
    const auto Boom = [&] { return View.RotateVector(FVector(-Pose.arm_m, Pose.shoulder_m, 0) * CmPerMetre); };
    if (Pose.arm_m > 0)
    {
        FCollisionQueryParams Query(SCENE_QUERY_STAT(SurvivalBoom), false, GetOwner());
        if (const AActor* Vehicle = GetOwner()->GetAttachParentActor()) Query.AddIgnoredActor(Vehicle);
        FHitResult Wall;
        if (GetWorld()->SweepSingleByChannel(Wall, Eye, Eye + Boom(), FQuat::Identity, ECC_Camera,
                                             FCollisionShape::MakeSphere(BoomProbeCm), Query))
            Solver.collide(Wall.Time);
    }
    if (auto* Arm = Cast<USurvivalSpringArm>(GetAttachParent()))
        Arm->ApplyPose(Eye, View, BoomLengthCm(), BoomShoulderCm());
    else
        SetWorldLocationAndRotation(Eye + Boom(), View); // Standalone component.
    SetFieldOfView(static_cast<float>(Pose.fov_degrees));
    PostProcessSettings.VignetteIntensity = static_cast<float>(Pose.vignette);
}
