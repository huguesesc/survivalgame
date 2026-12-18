#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "InputAction.h"
#include "SurvivalInputConfig.generated.h"

UENUM(BlueprintType)
enum class ESurvivalButton : uint8
{
    Crouch, Sprint, Interact, ToggleInventory,
    QuickSlot1, QuickSlot2, QuickSlot3, QuickSlot4,
    ToggleFlashlight, ToggleTablet, PrimaryAction, SecondaryAction
};

USTRUCT(BlueprintType)
struct SURVIVALGAME_API FSurvivalInputSet
{
    GENERATED_BODY()

    UPROPERTY(EditAnywhere, Category="Axes")
    TObjectPtr<UInputAction> Move;

    UPROPERTY(EditAnywhere, Category="Axes")
    TObjectPtr<UInputAction> Look;

    UPROPERTY(EditAnywhere, Category="Actions")
    TMap<ESurvivalButton, TObjectPtr<UInputAction>> Buttons;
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
};
