#pragma once

#include "CoreMinimal.h"
#include "UObject/Object.h"
#include "survival_core/inventory.hpp"
#include "InventoryViewModel.generated.h"

// Decimal strings retain the full unsigned ID and quantity range in Blueprints.
USTRUCT(BlueprintType)
struct SURVIVALGAME_API FInventoryItemRow
{
    GENERATED_BODY()

    UPROPERTY(BlueprintReadOnly, Category="Inventory")
    FString ItemId;

    UPROPERTY(BlueprintReadOnly, Category="Inventory")
    FString Definition;

    UPROPERTY(BlueprintReadOnly, Category="Inventory")
    FString ContainerId;

    UPROPERTY(BlueprintReadOnly, Category="Inventory")
    FString ChildContainerId;

    UPROPERTY(BlueprintReadOnly, Category="Inventory")
    FString Count;
};

/** One detached projection per read, independent of tablet availability (D-021). */
UCLASS(BlueprintType)
class SURVIVALGAME_API UInventoryViewModel final : public UObject
{
    GENERATED_BODY()

public:
    const survival_core::InventoryViewSnapshot* Snapshot() const { return Data.Get(); }

    UFUNCTION(BlueprintPure, Category="Inventory")
    TArray<FInventoryItemRow> Items() const;

    UFUNCTION(BlueprintPure, Category="Inventory")
    FString Revision() const;

    UFUNCTION(BlueprintPure, Category="Inventory")
    int32 TabletPowerPct() const;

private:
    friend class USurvivalCoreSubsystem;
    void Project(survival_core::InventoryViewSnapshot Value);
    TSharedPtr<const survival_core::InventoryViewSnapshot> Data;
};
