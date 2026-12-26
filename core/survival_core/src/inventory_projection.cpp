#include "survival_core/inventory_projection.hpp"

#include <algorithm>

namespace survival_core {
namespace {
void append_tree(const InventoryWorld& world, ContainerId root, std::vector<ContainerPanel>& panels) {
    const auto& state = world.physical();
    if (!state.containers.contains(root)) return;
    std::vector<ContainerId> pending{root};
    for (std::size_t i = 0; i < pending.size(); ++i) {
        const auto id = pending[i];
        ContainerPanel panel{id, state.containers.at(id), *world.load(id), {}};
        for (const auto& [key, item] : state.items) {
            if (item.location != id) continue;
            const auto& def = state.definitions.at(item.definition);
            unsigned slot = 0;
            for (const auto& [assignment, assigned] : state.quick_slots)
                if (assigned == key) slot = assignment.second;
            panel.rows.push_back({key, item.definition, item.count, def.weight_grams * item.count,
                                  def.volume_ml * item.count, item.perishable() ? 1 - item.spoilage : item.condition, item.container_id, slot});
            if (item.container_id) pending.push_back(*item.container_id);
        }
        panels.push_back(std::move(panel));
    }
}
} // namespace

bool contains(const PhysicalInventory& state, ContainerId root, ContainerId node) {
    // M2 validation guarantees an acyclic tree, so this walk terminates.
    while (node && node != root) {
        const auto bag = std::find_if(state.items.begin(), state.items.end(),
            [node](const auto& entry) { return entry.second.container_id == node; });
        node = bag == state.items.end() ? ContainerId{} : bag->second.location;
    }
    return bool(root) && node == root;
}

ItemId find_supply(const PhysicalInventory& state, ContainerId root, std::string_view definition) {
    for (const auto& [id, item] : state.items)
        if (item.definition == definition && !item.container_id && contains(state, root, item.location))
            return id;
    return {};
}

HealthReadout health_readout(const Session& s, EntityId player) {
    const auto needs = s.physiology.status();
    HealthReadout out{needs.hunger, needs.thirst, needs.fatigue, needs.wetness, needs.temperature};
    if (const auto it = s.combat.patients().find(player); it != s.combat.patients().end()) {
        out.blood_volume = it->second.blood_volume;
        out.shock = it->second.shock;
        for (const auto& wound : it->second.zones) {
            out.bleeding |= wound.bleeding_per_second > 0;
            out.fractured |= wound.fractured && !wound.splinted;
            out.sprained |= wound.sprained && !wound.splinted;
        }
        out.infected = worst_infection(it->second) >= infected_at;
    }
    return out;
}

InventoryProjection project_inventory(const Session& s, const ViewContext& context) {
    InventoryProjection out{};
    auto& view = out.physical;
    view.revision = s.inventory.revision();
    append_tree(s.inventory, context.rig, view.panels);
    if (!contains(s.inventory.physical(), context.rig, context.opened))
        append_tree(s.inventory, context.opened, view.panels);
    for (const auto& [slot, item] : s.inventory.physical().quick_slots)
        if (slot.first == context.rig) view.quick_slots[slot.second - 1] = item;
    view.health = health_readout(s, context.player);

    std::array<std::optional<double>, 6> values{};
    if (context.tablet_power_pct) {
        values[0] = std::min(context.tablet_power_pct, 100u);
        if (const auto& actor = s.simulation.actor()) {
            values[1] = actor->position.x;
            values[2] = actor->position.y;
        }
        values[3] = s.simulation.clock().hour();
        if (const auto it = s.shelters.sites().find(context.site); it != s.shelters.sites().end())
            values[4] = it->second.grid.charge_wh;
        if (const auto it = s.vehicles.vehicles().find(context.vehicle); it != s.vehicles.vehicles().end())
            values[5] = it->second.energy;
    }
    for (std::size_t i = 0; i < values.size(); ++i) out.telemetry[i] = {static_cast<Telemetry>(i), values[i]};
    return out;
}

} // namespace survival_core
