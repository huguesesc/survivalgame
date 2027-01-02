#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "InputAction.h"
#include "survival_core/input.hpp"
#include "SurvivalInputConfig.generated.h"

class UInputMappingContext;

UENUM(BlueprintType)
enum class ESurvivalButton : uint8
{
    Crouch, Sprint, Interact, ToggleInventory,
    QuickSlot1, QuickSlot2, QuickSlot3, QuickSlot4,
    ToggleFlashlight, ToggleTablet, PrimaryAction, SecondaryAction,
    LeanLeft, LeanRight, Freelook, Reload,
    EnterExitVehicle, QuickHeal, SaveSnapshot, TogglePerspective
};

// Host-only actions have no entry in the core Action enum.
UENUM(BlueprintType)
enum class EPilotCommand : uint8 { Jump, LoadSnapshot, Respawn, CycleWeapon };

// Same semantic action for both devices (D-003).
survival_core::Action ToCoreAction(ESurvivalButton Button);

USTRUCT(BlueprintType)
struct SURVIVALGAME_API FSurvivalInputSet
{
    GENERATED_BODY()

    UPROPERTY(EditAnywhere, Category="Context")
    TObjectPtr<UInputMappingContext> Context;

    UPROPERTY(EditAnywhere, Category="Axes")
    TObjectPtr<UInputAction> Move;

    UPROPERTY(EditAnywhere, Category="Axes")
    TObjectPtr<UInputAction> Look;

    UPROPERTY(EditAnywhere, Category="Actions")
    TMap<ESurvivalButton, TObjectPtr<UInputAction>> Buttons;

    UPROPERTY(EditAnywhere, Category="Actions")
    TMap<EPilotCommand, TObjectPtr<UInputAction>> Pilot;
};

/** Distinct action assets identify the source. Mapping contexts own physical keys. */
UCLASS(BlueprintType)
class SURVIVALGAME_API USurvivalInputConfig final : public UDataAsset
{
    GENERATED_BODY()

public:
    UPROPERTY(EditAnywhere, Category="Input")
    FSurvivalInputSet KeyboardMouse;

    UPROPERTY(EditAnywhere, Category="Input")
    FSurvivalInputSet Gamepad;

    /** Trial layout for smoke tests before input assets exist. Final layouts stay open under D-024. */
    static USurvivalInputConfig* CreatePrototype(UObject* Outer);
};
