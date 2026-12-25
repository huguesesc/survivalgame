#pragma once

#include "CoreMinimal.h"
#include "UObject/Object.h"
#include "survival_core/inventory_projection.hpp"
#include "SurvivalInventoryViewModel.generated.h"

class USurvivalSimulationSubsystem;

UENUM(BlueprintType)
enum class ESurvivalTelemetry : uint8
{
    Battery, PositionX, PositionY, ClockHour, ShelterCharge, VehicleEnergy
};

// Decimal strings keep the full unsigned ID and quantity range in Blueprints.
USTRUCT(BlueprintType)
struct SURVIVALGAME_API FSurvivalInventoryRow
{
    GENERATED_BODY()

    UPROPERTY(BlueprintReadOnly, Category="Inventory")
    FString ItemId;

    UPROPERTY(BlueprintReadOnly, Category="Inventory")
    FString Definition;

    UPROPERTY(BlueprintReadOnly, Category="Inventory")
    FString Count;

    UPROPERTY(BlueprintReadOnly, Category="Inventory")
    double WeightKg = 0;

    UPROPERTY(BlueprintReadOnly, Category="Inventory")
    double VolumeLitres = 0;

    UPROPERTY(BlueprintReadOnly, Category="Inventory")
    double Condition = 1;

    /** Empty unless the item is a bag or magazine with its own panel. */
    UPROPERTY(BlueprintReadOnly, Category="Inventory")
    FString ChildContainerId;

    /** 1 to 4, or 0 when unassigned. */
    UPROPERTY(BlueprintReadOnly, Category="Inventory")
    int32 QuickSlot = 0;
};

USTRUCT(BlueprintType)
struct SURVIVALGAME_API FSurvivalContainerPanel
{
    GENERATED_BODY()

    UPROPERTY(BlueprintReadOnly, Category="Inventory")
    FString ContainerId;

    UPROPERTY(BlueprintReadOnly, Category="Inventory")
    double UsedKg = 0;

    UPROPERTY(BlueprintReadOnly, Category="Inventory")
    double MaxKg = 0;

    UPROPERTY(BlueprintReadOnly, Category="Inventory")
    double UsedLitres = 0;

    UPROPERTY(BlueprintReadOnly, Category="Inventory")
    double MaxLitres = 0;

    UPROPERTY(BlueprintReadOnly, Category="Inventory")
    int32 UsedSlots = 0;

    UPROPERTY(BlueprintReadOnly, Category="Inventory")
    int32 MaxSlots = 0;

    UPROPERTY(BlueprintReadOnly, Category="Inventory")
    TArray<FSurvivalInventoryRow> Rows;
};

/** Needs run from 0 comfortable to 2 critical. Temperature runs from 0 cold to 2 hot. */
USTRUCT(BlueprintType)
struct SURVIVALGAME_API FSurvivalHealthView
{
    GENERATED_BODY()

    UPROPERTY(BlueprintReadOnly, Category="Health")
    int32 Hunger = 0;

    UPROPERTY(BlueprintReadOnly, Category="Health")
    int32 Thirst = 0;

    UPROPERTY(BlueprintReadOnly, Category="Health")
    int32 Fatigue = 0;

    UPROPERTY(BlueprintReadOnly, Category="Health")
    int32 Wetness = 0;

    UPROPERTY(BlueprintReadOnly, Category="Health")
    int32 Temperature = 1;

    UPROPERTY(BlueprintReadOnly, Category="Health")
    double BloodVolume = 0;

    UPROPERTY(BlueprintReadOnly, Category="Health")
    double Shock = 0;

    UPROPERTY(BlueprintReadOnly, Category="Health")
    bool bBleeding = false;

    UPROPERTY(BlueprintReadOnly, Category="Health")
    bool bFractured = false;
};

USTRUCT(BlueprintType)
struct SURVIVALGAME_API FSurvivalTelemetryField
{
    GENERATED_BODY()

    UPROPERTY(BlueprintReadOnly, Category="Tablet")
    ESurvivalTelemetry Kind = ESurvivalTelemetry::Battery;

    UPROPERTY(BlueprintReadOnly, Category="Tablet")
    bool bAvailable = false;

    UPROPERTY(BlueprintReadOnly, Category="Tablet")
    double Value = 0;
};

DECLARE_DYNAMIC_MULTICAST_DELEGATE(FSurvivalInventoryChanged);

/** The only inventory ViewModel. A dead tablet empties telemetry values and nothing else (D-021). */
UCLASS(BlueprintType)
class SURVIVALGAME_API USurvivalInventoryViewModel final : public UObject
{
    GENERATED_BODY()

public:
    void Bind(USurvivalSimulationSubsystem* InHost) { Host = InHost; }

    UPROPERTY(BlueprintAssignable, Category="Inventory")
    FSurvivalInventoryChanged OnChanged;

    UFUNCTION(BlueprintCallable, Category="Inventory")
    void Refresh();

    UFUNCTION(BlueprintPure, Category="Inventory")
    TArray<FSurvivalContainerPanel> Panels() const;

    /** Four item IDs, empty when unassigned. */
    UFUNCTION(BlueprintPure, Category="Inventory")
    TArray<FString> QuickSlots() const;

    UFUNCTION(BlueprintPure, Category="Health")
    FSurvivalHealthView Health() const;

    /** Always six fields in the same order. */
    UFUNCTION(BlueprintPure, Category="Tablet")
    TArray<FSurvivalTelemetryField> Telemetry() const;

    // Actions carry the revision on screen. A false result leaves the inventory unchanged.
    UFUNCTION(BlueprintCallable, Category="Inventory")
    bool TransferItem(const FString& ItemId, const FString& FromContainerId, const FString& ToContainerId);

    UFUNCTION(BlueprintCallable, Category="Inventory")
    bool SplitStack(const FString& ItemId, const FString& Count);

    UFUNCTION(BlueprintCallable, Category="Inventory")
    bool MergeStacks(const FString& SourceItemId, const FString& TargetItemId);

    UFUNCTION(BlueprintCallable, Category="Inventory")
    bool AssignQuickSlot(int32 Slot, const FString& ItemId);

    UFUNCTION(BlueprintCallable, Category="Inventory")
    bool ClearQuickSlot(int32 Slot);

    UFUNCTION(BlueprintCallable, Category="Inventory")
    bool UseItem(const FString& ItemId);

    /** Call when an editable text field gains or loses focus so typed keys stay text. */
    UFUNCTION(BlueprintCallable, Category="Inventory")
    void SetTextEntryFocused(bool bFocused);

private:
    bool Submit(survival_core::InventoryCommand Command);

    TWeakObjectPtr<USurvivalSimulationSubsystem> Host;
    survival_core::InventoryProjection Data{};
};
