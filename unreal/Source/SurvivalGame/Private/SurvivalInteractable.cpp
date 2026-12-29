#include "SurvivalInteractable.h"
#include "GameFramework/Actor.h"
#include "SurvivalSimulationSubsystem.h"

namespace sc = survival_core;

static_assert(static_cast<int>(ESurvivalInteractableKind::MedicalStation) ==
              static_cast<int>(sc::InteractableKind::MedicalStation));
static_assert(static_cast<int>(ESurvivalInteractionVerb::TreatWounds) ==
              static_cast<int>(sc::InteractionVerb::TreatWounds));
static_assert(static_cast<int>(ESurvivalOpening::Window) == static_cast<int>(sc::Opening::Window));
static_assert(static_cast<int>(ESurvivalVehicleKind::CombustionUtility) ==
              static_cast<int>(sc::VehicleKind::CombustionUtility));

sc::Placement USurvivalInteractableComponent::ToPlacement() const
{
    const FVector Location = GetOwner()->GetActorLocation();
    sc::Placement Out;
    Out.id = CoreId();
    Out.kind = static_cast<sc::InteractableKind>(Kind);
    Out.position = SurvivalUnits::ToCore(Location);
    Out.reach_m = ReachMetres;
    Out.site = {static_cast<uint64>(ShelterId)};
    if (Kind == ESurvivalInteractableKind::Door) Out.blocked_by = {static_cast<uint64>(BlockingBarricadeId)};
    Out.opening = static_cast<sc::Opening>(Opening);
    Out.vehicle = static_cast<sc::VehicleKind>(VehicleKind);
    Out.vehicle_energy = VehicleEnergy;
    Out.shelter.kind = Shelter.bOccupiedBuilding ? sc::ShelterKind::OccupiedBuilding : sc::ShelterKind::Camp;
    Out.shelter.warmth_c = Shelter.WarmthC;
    Out.shelter.rain_protection = Shelter.RainProtection;
    Out.shelter.support = static_cast<unsigned>(FMath::Max(0, Shelter.Support));
    Out.shelter.grid.solar_w = Shelter.SolarWatts;
    Out.shelter.grid.capacity_wh = Shelter.BatteryWh;
    Out.shelter.grid.refrigerator = Shelter.bRefrigerator;
    Out.shelter.grid.workshop = Shelter.bWorkshop;
    for (const auto& Entry : InitialStock)
    {
        // FName keeps whichever casing was registered first. Core keys are lowercase.
        if (Entry.Value > 0)
            Out.stock[TCHAR_TO_UTF8(*Entry.Key.ToString().ToLower())] = static_cast<uint64>(Entry.Value);
    }
    return Out;
}
