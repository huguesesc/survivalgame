#pragma once

#include "CoreMinimal.h"
#include "Camera/CameraComponent.h"
#include "survival_core/bodycam.hpp"
#include "SurvivalBodycamComponent.generated.h"

/** Bodycam or chase view driven by the core solver (D-025). Receives no combat outcome in either (D-008). */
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

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Survival|Chase", meta=(ClampMin="1.5", ClampMax="4"))
    double ChaseArmMetres = 2.4;

    /** Positive is over the right shoulder. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Survival|Chase", meta=(ClampMin="-0.8", ClampMax="0.8"))
    double ChaseShoulderMetres = 0.45;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Survival|Chase", meta=(ClampMin="70", ClampMax="110"))
    double ChaseFieldOfView = 80;

    /** Radial coefficient for a future lens post-process material. */
    UFUNCTION(BlueprintPure, Category="Survival|Camera")
    double LensDistortion() const { return Solver.pose().distortion; }

    /** Eye relative to the capsule. The camera itself sits behind it in chase view. */
    FVector GetEyeOffset() const { return EyeOffset; }
    FVector GetEyeLocation() const;
    double BoomLengthCm() const;
    double BoomShoulderCm() const;

    void AddFreelook(double YawDegrees, double PitchDegrees);
    void Advance(double Seconds, survival_core::BodycamFrame Frame, const FRotator& Control, double CapsuleHalfHeight);

private:
    survival_core::BodycamSolver Solver;
    FVector EyeOffset = FVector::ZeroVector;
    FVector2D PendingFreelook = FVector2D::ZeroVector;
    FRotator PreviousControl = FRotator::ZeroRotator;
    bool bHasPrevious = false;
};
