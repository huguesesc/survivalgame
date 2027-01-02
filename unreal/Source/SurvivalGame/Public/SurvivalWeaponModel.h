#pragma once

#include "CoreMinimal.h"
#include "Components/SceneComponent.h"
#include "SurvivalWeaponModel.generated.h"

class UStaticMeshComponent;

/** What the model should look like this frame. */
struct FSurvivalWeaponLook
{
    bool bVisible = true;
    bool bRifle = false;
    bool bLight = false;
    bool bLockedOpen = false;
    /** 0 in place, 1 out of the weapon. */
    float MagazineOut = 0;
    float BoltBack = 0;
    float Aim = 0;
};

/** Sidearm and carbine built from original parts. +X is the muzzle, units are centimetres at real scale. */
UCLASS()
class SURVIVALGAME_API USurvivalWeaponModel final : public USceneComponent
{
    GENERATED_BODY()

public:
    void Assemble();
    void Present(const FSurvivalWeaponLook& Look, float Seconds);
    /** Starts the muzzle flash and cycles the action. */
    void Discharge();

    FVector Muzzle() const;
    FVector Ejector() const;
    /** World wrist frame, see FSurvivalPose. The left hand follows the magazine while it is out. */
    FTransform Grip(bool bRight) const;
    /** Height of the line of sight above the origin. */
    static double SightHeight(bool bRifle) { return bRifle ? 9.5 : 4.9; }

private:
    void AssembleSidearm();
    void AssembleCarbine();
    USceneComponent* Group(USceneComponent* Parent);

    // Sidearm then carbine.
    UPROPERTY() TArray<TObjectPtr<USceneComponent>> Models;
    UPROPERTY() TArray<TObjectPtr<USceneComponent>> Actions;
    UPROPERTY() TArray<TObjectPtr<USceneComponent>> Magazines;
    UPROPERTY() TArray<TObjectPtr<UStaticMeshComponent>> Lenses;
    UPROPERTY() TArray<TObjectPtr<UStaticMeshComponent>> FlashPlanes;
    UPROPERTY() TObjectPtr<UStaticMeshComponent> Reticle;
    UPROPERTY() TObjectPtr<UStaticMeshComponent> Glass;
    FSurvivalWeaponLook Shown;
    float FlashAge = 1;
    float Recoil = 0;
};
