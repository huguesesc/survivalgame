#include "SurvivalSpringArm.h"

USurvivalSpringArm::USurvivalSpringArm()
{
    PrimaryComponentTick.bCanEverTick = false;
    bUsePawnControlRotation = false;
    bDoCollisionTest = false;
    TargetArmLength = 0;
}

void USurvivalSpringArm::ApplyPose(const FVector& Eye, const FQuat& View, double LengthCm, double ShoulderCm)
{
    SetWorldLocationAndRotation(Eye, View);
    TargetArmLength = static_cast<float>(LengthCm);
    SocketOffset = FVector(0, ShoulderCm, 0);
    UpdateDesiredArmLocation(false, false, false, 0.f);
}
