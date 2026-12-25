#include "SurvivalBodycamComponent.h"
#include "SurvivalSimulationSubsystem.h"

USurvivalBodycamComponent::USurvivalBodycamComponent()
{
    PrimaryComponentTick.bCanEverTick = false; // The character advances it once per frame.
    bUsePawnControlRotation = false;
    PostProcessSettings.bOverride_VignetteIntensity = true;
}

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

    const auto& Pose = Solver.step(Seconds, Frame, {BaseFieldOfView, MotionScale});
    using SurvivalUnits::CmPerMetre;
    SetRelativeLocation(FVector(0, Pose.right_m * CmPerMetre, Pose.eye_height_m * CmPerMetre - CapsuleHalfHeight));
    SetWorldRotation(Control.Quaternion() * FRotator(Pose.pitch, Pose.yaw, Pose.roll).Quaternion());
    SetFieldOfView(static_cast<float>(Pose.fov_degrees));
    PostProcessSettings.VignetteIntensity = static_cast<float>(Pose.vignette);
}
