#pragma once

#include "CoreMinimal.h"
#include "Components/SceneComponent.h"
#include "SurvivalShotEffects.generated.h"

class UStaticMeshComponent;

/** Fixed pool of tracers, brass, dust and bullet holes. The oldest piece is reused, so nothing accumulates. */
UCLASS()
class SURVIVALGAME_API USurvivalShotEffects final : public USceneComponent
{
    GENERATED_BODY()

public:
    void Assemble();
    void Tracer(const FVector& From, const FVector& To);
    void Casing(const FVector& From, const FRotator& Facing, const FVector& Carried, bool bRifle);
    /** Dust in the direction of the surface normal. bMark leaves a hole, for world geometry only. */
    void Strike(const FVector& Point, const FVector& Normal, FLinearColor Dust, bool bMark);
    /** Ambient light from 0 to 1. Unlit dust would otherwise glow at night. */
    void Advance(float Seconds, const FVector& Camera, float Ambient);

private:
    enum class EKind { Tracer, Casing, Dust, Hole };
    struct FPiece
    {
        EKind Kind = EKind::Dust;
        float Age = 0, Life = 0; // Inactive when Life is 0.
        FVector Position = FVector::ZeroVector, Velocity = FVector::ZeroVector, Axis = FVector::ForwardVector;
        FLinearColor Color = FLinearColor::White;
        double Size = 1, Floor = 0;
        bool bLanded = false;
    };
    int32 Claim(EKind Kind, float Life);

    UPROPERTY() TArray<TObjectPtr<UStaticMeshComponent>> Meshes;
    TArray<FPiece> Pieces;
};
