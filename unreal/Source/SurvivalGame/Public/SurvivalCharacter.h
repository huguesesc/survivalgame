#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "survival_core/input.hpp"
#include "SurvivalCharacter.generated.h"

class UStaticMeshComponent;
class USurvivalFigure;
class USpotLightComponent;
class UPointLightComponent;
class USurvivalBodycamComponent;
class USurvivalCombatComponent;
class USurvivalSpringArm;
class USurvivalSimulationSubsystem;
namespace survival_core { class SliceCoordinator; }

/** Resolves movement and collision, then reports observations to the core. Owns no gameplay state. */
UCLASS(Blueprintable)
class SURVIVALGAME_API ASurvivalCharacter : public ACharacter
{
    GENERATED_BODY()

public:
    ASurvivalCharacter();
    virtual void Tick(float DeltaSeconds) override;

    virtual void Jump() override;
    void Fire(survival_core::InputDevice Device);
    FVector SpawnPoint() const { return InitialPosition; }

    /** Core axes after focus gating. X is right, Y is forward. */
    void ApplyMove(const FVector2D& Axes);

    UFUNCTION(BlueprintPure, Category="Survival|Camera")
    USurvivalBodycamComponent* GetBodycam() const { return Bodycam; }

    UFUNCTION(BlueprintPure, Category="Survival|Combat")
    USurvivalCombatComponent* GetCombat() const { return Combat; }

protected:
    virtual void BeginPlay() override;
    virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Survival|Camera")
    TObjectPtr<USurvivalSpringArm> CameraArm;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Survival|Camera")
    TObjectPtr<USurvivalBodycamComponent> Bodycam;

    /** Weapon and threat state for animation Blueprints. */
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Survival|Combat")
    TObjectPtr<USurvivalCombatComponent> Combat;

    UPROPERTY(VisibleAnywhere) TObjectPtr<USurvivalFigure> Body;
    UPROPERTY(VisibleAnywhere) TObjectPtr<USceneComponent> Weapon;
    UPROPERTY(VisibleAnywhere) TObjectPtr<USpotLightComponent> Light;
    UPROPERTY(VisibleAnywhere) TObjectPtr<UPointLightComponent> Flash;

private:
    UPROPERTY() TArray<TObjectPtr<UStaticMeshComponent>> FirstPersonParts;
    void AssembleWeapon();
    void PresentWeapon(const survival_core::SliceCoordinator& Slice, float Seconds, bool FirstPerson);
    FVector InitialPosition = FVector::ZeroVector;
    float Kick = 0;
    float FlashTime = 0;
    float AimBlend = 0;
    float WalkPhase = 0;
    float FireDelay = 0;

    USurvivalSimulationSubsystem* Host() const;
    void SyncSeat(survival_core::SliceCoordinator& Slice);
    void LeaveSeat(const FVector& Feet);
    void ObserveTargets(survival_core::SliceCoordinator& Slice);
    FVector AimDirection(const FVector& Eye) const;
    void AdvanceCamera(const survival_core::SliceCoordinator& Slice, float DeltaSeconds);
    void HandleSessionRestored();

    uint64 SeatedVehicle = 0;
};
