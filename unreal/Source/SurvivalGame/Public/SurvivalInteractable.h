#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "UObject/Interface.h"
#include "survival_core/interaction.hpp"
#include "SurvivalInteractable.generated.h"

class USurvivalInteractableComponent;

// Each enum mirrors the core order. SurvivalInteractable.cpp asserts the bounds.
UENUM(BlueprintType)
enum class ESurvivalInteractableKind : uint8
{
    LootContainer, Door, Barricade, ShelterPower, Workbench, Vehicle, WaterStation, MedicalStation
};

UENUM(BlueprintType)
enum class ESurvivalInteractionVerb : uint8
{
    None, OpenContainer, OpenDoor, CloseDoor, Fortify, RefuelGenerator, UseWorkbench, OpenCargo,
    Drink, TreatWounds
};

UENUM(BlueprintType)
enum class ESurvivalOpening : uint8 { Door, Window };

UENUM(BlueprintType)
enum class ESurvivalVehicleKind : uint8 { Bicycle, QuietEv, CombustionUtility };

UINTERFACE(MinimalAPI, Blueprintable)
class USurvivalInteractable : public UInterface
{
    GENERATED_BODY()
};

/** Presentation contract. The core has already accepted the action when this is called. */
class SURVIVALGAME_API ISurvivalInteractable
{
    GENERATED_BODY()

public:
    UFUNCTION(BlueprintNativeEvent, BlueprintCallable, Category="Survival|Interaction")
    USurvivalInteractableComponent* GetInteractableComponent() const;

    UFUNCTION(BlueprintNativeEvent, BlueprintCallable, Category="Survival|Interaction")
    void PresentInteraction(ESurvivalInteractionVerb Verb);
};

USTRUCT(BlueprintType)
struct SURVIVALGAME_API FSurvivalShelterSetup
{
    GENERATED_BODY()

    UPROPERTY(EditAnywhere, Category="Shelter")
    bool bOccupiedBuilding = true;

    UPROPERTY(EditAnywhere, Category="Shelter", meta=(ClampMin="0", ClampMax="50"))
    double WarmthC = 12;

    UPROPERTY(EditAnywhere, Category="Shelter", meta=(ClampMin="0", ClampMax="1"))
    double RainProtection = 1;

    UPROPERTY(EditAnywhere, Category="Shelter", meta=(ClampMin="0", ClampMax="2"))
    int32 Support = 2;

    UPROPERTY(EditAnywhere, Category="Power", meta=(ClampMin="0"))
    double SolarWatts = 500;

    UPROPERTY(EditAnywhere, Category="Power", meta=(ClampMin="0"))
    double BatteryWh = 1000;

    UPROPERTY(EditAnywhere, Category="Power")
    bool bRefrigerator = true;

    UPROPERTY(EditAnywhere, Category="Power")
    bool bWorkshop = true;
};

/** Level data for one core placement. Holds no gameplay state. */
UCLASS(ClassGroup=(Survival), meta=(BlueprintSpawnableComponent))
class SURVIVALGAME_API USurvivalInteractableComponent final : public UActorComponent
{
    GENERATED_BODY()

public:
    /** Unique and permanent. Saves refer to it. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Survival", meta=(ClampMin="1000"))
    int64 StableId = 0;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Survival")
    ESurvivalInteractableKind Kind = ESurvivalInteractableKind::LootContainer;

    UPROPERTY(EditAnywhere, Category="Survival", meta=(ClampMin="0.5", ClampMax="5"))
    double ReachMetres = 2.5;

    /** StableId of the owning shelter power actor. Required for barricades and workbenches. */
    UPROPERTY(EditAnywhere, Category="Survival")
    int64 ShelterId = 0;

    UPROPERTY(EditAnywhere, Category="Survival", meta=(EditCondition="Kind==ESurvivalInteractableKind::Door"))
    int64 BlockingBarricadeId = 0;

    UPROPERTY(EditAnywhere, Category="Survival", meta=(EditCondition="Kind==ESurvivalInteractableKind::Barricade"))
    ESurvivalOpening Opening = ESurvivalOpening::Door;

    UPROPERTY(EditAnywhere, Category="Survival", meta=(EditCondition="Kind==ESurvivalInteractableKind::Vehicle"))
    ESurvivalVehicleKind VehicleKind = ESurvivalVehicleKind::Bicycle;

    UPROPERTY(EditAnywhere, Category="Survival", meta=(ClampMin="0", EditCondition="Kind==ESurvivalInteractableKind::Vehicle"))
    double VehicleEnergy = 0;

    UPROPERTY(EditAnywhere, Category="Survival", meta=(EditCondition="Kind==ESurvivalInteractableKind::ShelterPower"))
    FSurvivalShelterSetup Shelter;

    /** Item definition to quantity, for a new session only. */
    UPROPERTY(EditAnywhere, Category="Survival")
    TMap<FName, int32> InitialStock;

    survival_core::EntityId CoreId() const { return {static_cast<uint64>(StableId)}; }
    survival_core::Placement ToPlacement() const;
};
