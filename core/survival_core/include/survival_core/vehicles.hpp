#pragma once

#include "inventory.hpp"
#include "simulation.hpp"

namespace survival_core {

enum class VehicleKind { Bicycle, QuietEv, CombustionUtility };
enum class ChargeSource { Solar, Generator };

struct Vehicle {
    VehicleKind kind;
    ContainerId trunk, cab;
    double energy{}; // Abstract units. Bicycles have no tank or battery.
    Vec2 position{};
    double heading{};
};

double vehicle_noise_db(VehicleKind kind, double speed_mps); // Moving source at 1 m.

// The session owns one inventory for the lifetime of this fleet.
class VehicleWorld {
public:
    explicit VehicleWorld(InventoryWorld& inventory) : inventory_(inventory) {}
    VehicleWorld(const VehicleWorld&) = delete;
    VehicleWorld& operator=(const VehicleWorld&) = delete;

    Result add_vehicle(EntityId id, Vehicle vehicle);
    Result refuel(EntityId id, ItemId fuel, std::uint64_t inventory_revision);
    Result recharge(EntityId id, ChargeSource source, double seconds);
    // One 50 ms M3 interval. Queue all movers before advancing Simulation.
    Result drive_step(EntityId id, double speed_mps, double heading, Simulation& simulation);
    const auto& vehicles() const { return vehicles_; }

private:
    friend struct VehicleSave;
    bool cargo_matches(EntityId id, const Vehicle& vehicle) const;
    static bool valid(EntityId id, const Vehicle& vehicle);
    InventoryWorld& inventory_;
    std::map<EntityId, Vehicle> vehicles_;
};

struct VehicleSave {
    static std::string save(const VehicleWorld& world);
    static Result load(std::string_view bytes, VehicleWorld& destination);
};

} // namespace survival_core
