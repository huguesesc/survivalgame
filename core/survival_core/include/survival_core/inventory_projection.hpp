#pragma once

#include "session_snapshot.hpp"

#include <array>

namespace survival_core {

// True when node is root or sits in a bag nested below it.
bool contains(const PhysicalInventory& state, ContainerId root, ContainerId node);
// Lowest matching item ID below root. Bags never match.
ItemId find_supply(const PhysicalInventory& state, ContainerId root, std::string_view definition);

struct ViewContext {
    EntityId player;
    ContainerId rig, opened{}; // At most one external container (Q026).
    EntityId site{}, vehicle{};
    unsigned tablet_power_pct{};
};

struct InventoryRow {
    ItemId item;
    std::string definition;
    Quantity count, weight_grams, volume_ml; // Totals for this stack, excluding bag contents.
    double condition; // 1 fresh or sound, 0 spoiled or broken.
    std::optional<ContainerId> child;
    unsigned quick_slot; // 0 when unassigned.
    bool operator==(const InventoryRow&) const = default;
};
struct ContainerPanel {
    ContainerId id;
    Container limits;
    Load used;
    std::vector<InventoryRow> rows;
    bool operator==(const ContainerPanel&) const = default;
};
struct HealthReadout {
    NeedBand hunger{}, thirst{}, fatigue{}, wetness{};
    ThermalBand temperature{ThermalBand::Normal};
    double blood_volume{}, shock{};
    bool bleeding{}, fractured{};
    bool sprained{}, infected{}; // Only under the opt-in medical rules.
    bool operator==(const HealthReadout&) const = default;
};
HealthReadout health_readout(const Session& session, EntityId player);

// Independent of tablet power by construction (D-021).
struct PhysicalView {
    std::uint64_t revision{};
    std::vector<ContainerPanel> panels; // Rig tree first, then the opened tree.
    std::array<ItemId, 4> quick_slots{};
    HealthReadout health{};
    bool operator==(const PhysicalView&) const = default;
};

enum class Telemetry { Battery, PositionX, PositionY, ClockHour, ShelterCharge, VehicleEnergy };
struct TelemetryField {
    Telemetry kind;
    std::optional<double> value; // Empty when unpowered or not applicable.
};
struct InventoryProjection {
    PhysicalView physical;
    std::array<TelemetryField, 6> telemetry; // Fixed rows. Power changes values, never layout.
};
InventoryProjection project_inventory(const Session& session, const ViewContext& context);

} // namespace survival_core
