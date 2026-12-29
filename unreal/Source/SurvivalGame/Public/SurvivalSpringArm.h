#pragma once

#include "CoreMinimal.h"
#include "GameFramework/SpringArmComponent.h"
#include "SurvivalSpringArm.generated.h"

/** Socket carrier for the swept BodycamSolver pose. No second lag or collision pass. */
UCLASS()
class SURVIVALGAME_API USurvivalSpringArm final : public USpringArmComponent
{
    GENERATED_BODY()

public:
    USurvivalSpringArm();
    void ApplyPose(const FVector& Eye, const FQuat& View, double LengthCm, double ShoulderCm);
};
