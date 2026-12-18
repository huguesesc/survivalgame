#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "survival_core/combat.hpp"
#include "survival_core/input.hpp"
#include "survival_core/vehicles.hpp"
#include "SurvivalCoreSubsystem.generated.h"

class UInventoryViewModel;
struct FSurvivalSession;

// Four UTF-8 documents captured together. The persistence adapter owns disk I/O.
struct FSurvivalSave
{
    std::string Inventory;
    std::string Simulation;
    std::string Combat;
    std::string Vehicles;
};

/** Local solo authority. No mutable world references cross this boundary. */
UCLASS()
class SURVIVALGAME_API USurvivalCoreSubsystem final : public UGameInstanceSubsystem
{
    GENERATED_BODY()

public:
    virtual void Initialize(FSubsystemCollectionBase& Collection) override;
    virtual void Deinitialize() override;

    // Trusted host setup. Add fleet cargo through AddVehicle after starting.
    survival_core::Result StartSession(survival_core::PhysicalInventory Initial);
    survival_core::Result Submit(survival_core::InventoryCommand Command, uint64 ObservedRevision);
    survival_core::Result Advance(double Seconds);
    survival_core::Result SetActor(survival_core::Actor Actor);
    survival_core::Result AddPatient(survival_core::EntityId Patient);
    survival_core::Result Wound(survival_core::EntityId Patient, survival_core::BodyZone Zone,
                                survival_core::Projectile Shot);
    survival_core::Result Treat(survival_core::Treat Command);
    survival_core::Result AddVehicle(survival_core::EntityId Id, survival_core::Vehicle Vehicle);
    survival_core::Result DriveStep(survival_core::EntityId Id, double SpeedMps, double HeadingRadians);
    survival_core::Result Refuel(survival_core::EntityId Id, survival_core::ItemId Fuel, uint64 ObservedRevision);

    UFUNCTION(BlueprintCallable, Category="Survival|Inventory")
    UInventoryViewModel* InventoryView(int32 TabletPowerPct);

    double MovementMultiplier(survival_core::ContainerId Rig, uint64 ComfortableGrams) const;
    survival_core::ActionEvent RouteButton(survival_core::InputDevice Device,
                                          survival_core::Action Action, bool bPressed);
    FVector2D RouteAxes(survival_core::InputDevice Device, bool bLook, FVector2D Value);
    std::optional<survival_core::ContextHint> Prompt(
        std::optional<survival_core::ActionEvent> Explicit,
        std::optional<survival_core::Action> Suggestion) const;

    bool Capture(FSurvivalSave& OutSave) const;
    survival_core::Result Restore(const FSurvivalSave& Save);

private:
    // Only this subsystem holds the session. Pointer replacement preserves fleet references.
    TSharedPtr<FSurvivalSession> Session;
    bool IsReady() const;
};
