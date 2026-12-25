#pragma once

#include "CoreMinimal.h"
#include "Camera/CameraComponent.h"
#include "survival_core/bodycam.hpp"
#include "SurvivalBodycamComponent.generated.h"

/** First-person camera driven by the core solver. Receives no combat outcome (D-008). */
UCLASS(ClassGroup=(Survival), meta=(BlueprintSpawnableComponent))
class SURVIVALGAME_API USurvivalBodycamComponent final : public UCameraComponent
{
    GENERATED_BODY()

public:
    USurvivalBodycamComponent();

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Survival|Comfort", meta=(ClampMin="70", ClampMax="110"))
    double BaseFieldOfView = 90;

    /** Scales head bob, inertia, breathing, tremor, lean roll, sprint FOV and distortion. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Survival|Comfort", meta=(ClampMin="0", ClampMax="1"))
    double MotionScale = 1;

    /** Radial coefficient for a future lens post-process material. */
    UFUNCTION(BlueprintPure, Category="Survival|Camera")
    double LensDistortion() const { return Solver.pose().distortion; }

    void AddFreelook(double YawDegrees, double PitchDegrees);
    void Advance(double Seconds, survival_core::BodycamFrame Frame, const FRotator& Control, double CapsuleHalfHeight);

private:
    survival_core::BodycamSolver Solver;
    FVector2D PendingFreelook = FVector2D::ZeroVector;
    FRotator PreviousControl = FRotator::ZeroRotator;
    bool bHasPrevious = false;
};
