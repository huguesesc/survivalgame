#pragma once

#include "CoreMinimal.h"
#include "Components/SkeletalMeshComponent.h"
#include "SurvivalMannequin.generated.h"

class UAnimSequence;
class UStaticMeshComponent;

/** Adjustments layered over the animation Blueprint each frame. */
struct FSurvivalPose
{
    /** World wrist frames. X runs along the fingers, Z from the little finger to the index finger. */
    FTransform Grips[2]; // Left, right.
    bool bHold = false;
    float CrouchCm = 0;
    float StoopDegrees = 0;
    /** 0 to 1. Raises both arms to the front. */
    float Reach = 0;
};

/**
 * Epic's UE5 mannequin, loaded from local content that stays out of Git.
 * The template has no armed, crouched or infected clips, so those poses are solved on top of ABP_Manny.
 */
UCLASS()
class SURVIVALGAME_API USurvivalMannequin final : public USkeletalMeshComponent
{
    GENERATED_BODY()

public:
    /** False when neither mannequin is on disk. bStill plays the idle clip only, for the first-person arms. */
    bool Load(bool bQuinn, bool bStill = false);
    /** Repaints the slots and adds clothing. Returns the added pieces. */
    TArray<UStaticMeshComponent*> Dress(bool bInfected, uint32 Seed);
    /** Plays single clips when the animation Blueprint is missing. */
    void Locomote(double Speed, bool bFalling);
    virtual void FinalizeBoneTransform() override;

    FSurvivalPose Pose;
    /** Set while physics owns the bones. */
    bool bLimp = false;

private:
    void CacheBones();
    UStaticMeshComponent* Wear(const TCHAR* Bone, FVector Offset, FVector Size, FLinearColor Color,
                               const TCHAR* Shape, FRotator Rotation = FRotator::ZeroRotator);

    UPROPERTY() TArray<TObjectPtr<UAnimSequence>> Clips;
    int32 Playing = INDEX_NONE;
    // Left then right. INDEX_NONE anywhere in the required set disables the solver.
    int32 Arms[2][3];
    int32 Legs[2][3];
    int32 Fingers[2][4][3];
    int32 Pelvis = INDEX_NONE, Spine = INDEX_NONE, Neck = INDEX_NONE;
    bool bSolvable = false;
};
