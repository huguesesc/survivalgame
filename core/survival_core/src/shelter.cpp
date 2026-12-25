#include "survival_core/shelter.hpp"

#include <algorithm>
#include <cmath>

namespace survival_core {
namespace {
constexpr unsigned steps_per_second = 1000 / Simulation::step_ms;
constexpr double hours_per_step = Simulation::step_sec / 3600;

unsigned required_support(Opening kind) { return kind == Opening::Door ? 2 : 1; }

void distribute(PowerGrid& g, double sunlight) {
    const double watts = g.solar_w * sunlight + (g.fuel_steps ? 500 : 0);
    if (g.fuel_steps) --g.fuel_steps;
    const double available = watts + g.charge_wh / hours_per_step;
    const double demand = (g.refrigerator ? 100 : 0) + (g.workshop ? 300 : 0);
    g.supply = available == 0 ? Supply::Blackout :
               available < demand ? Supply::Brownout : Supply::Online;
    // Partial service drains the battery. Only a full step earns appliance benefits.
    g.cooling = g.refrigerator && available >= 100;
    g.bench_powered = g.workshop && available >= demand;
    g.charge_wh = std::clamp(g.charge_wh + (watts - demand) * hours_per_step, 0.0, g.capacity_wh);
}
} // namespace

Result ShelterWorld::add_site(EntityId id, ShelterSite s) {
    const auto storage = inventory_.container(s.storage);
    const auto& g = s.grid;
    if (!id || !storage || storage->kind != ContainerKind::WorldContainer ||
        s.kind < ShelterKind::Camp || s.kind > ShelterKind::OccupiedBuilding ||
        !(std::abs(s.position.x) <= 1e9 && std::abs(s.position.y) <= 1e9) ||
        !(s.warmth_c >= 0 && s.warmth_c <= 50 && s.rain_protection >= 0 && s.rain_protection <= 1) ||
        !(g.solar_w >= 0 && g.solar_w <= 1e6 && g.charge_wh >= 0 &&
          g.charge_wh <= g.capacity_wh && g.capacity_wh <= 1e6) ||
        g.fuel_steps > fuel_steps || g.supply < Supply::Blackout || g.supply > Supply::Online ||
        g.bench_powered != (g.workshop && g.supply == Supply::Online) ||
        (g.cooling && (!g.refrigerator || g.supply == Supply::Blackout)) ||
        (g.supply == Supply::Online && g.refrigerator && !g.cooling) ||
        (g.supply == Supply::Brownout && !g.workshop && g.cooling == g.refrigerator))
        return {ErrorCode::InvalidArgument};
    for (const auto& [key, b] : s.openings) {
        if (!key || b.opening < Opening::Door || b.opening > Opening::Window || b.durability > 100 ||
            (b.durability == 100 && b.work_steps) || b.work_steps > build_seconds * steps_per_second ||
            (b.durability && b.work_steps > repair_seconds * steps_per_second) ||
            b.reinforcement > reinforced || (b.reinforcement && b.durability != 100) ||
            ((b.durability || b.work_steps) && s.support < required_support(b.opening)))
            return {ErrorCode::InvalidArgument};
    }
    for (const auto& [key, site] : sites_)
        if (site.storage == s.storage) return {ErrorCode::Conflict};
    if (!sites_.emplace(id, std::move(s)).second) return {ErrorCode::Conflict};
    return {};
}

Result ShelterWorld::fortify(EntityId site, EntityId opening, ItemId plank, std::uint64_t revision) {
    auto it = sites_.find(site);
    if (it == sites_.end() || !it->second.openings.contains(opening)) return {ErrorCode::NotFound};
    auto& b = it->second.openings.at(opening);
    if (b.work_steps || b.durability == 100) return {ErrorCode::Conflict};
    if (it->second.support < required_support(b.opening)) return {ErrorCode::Capacity};
    if (auto r = inventory_.consume_one(plank, "plank", revision); !r) return r;
    b.work_steps = (b.durability ? repair_seconds : build_seconds) * steps_per_second;
    return {};
}

Result ShelterWorld::reinforce(EntityId site, EntityId opening) {
    auto it = sites_.find(site);
    if (it == sites_.end() || !it->second.openings.contains(opening)) return {ErrorCode::NotFound};
    auto& b = it->second.openings.at(opening);
    if (!b.can_reinforce()) return {ErrorCode::Conflict};
    b.reinforcement = reinforced;
    return {};
}

Result ShelterWorld::damage(EntityId site, EntityId opening, DamageSource source, unsigned amount) {
    auto it = sites_.find(site);
    if (it == sites_.end() || !it->second.openings.contains(opening)) return {ErrorCode::NotFound};
    if (!amount || source < DamageSource::Infected || source > DamageSource::Environment)
        return {ErrorCode::InvalidArgument};
    auto& b = it->second.openings.at(opening);
    if (!b.durability) return {ErrorCode::Conflict};
    const auto absorbed = std::min(amount, b.reinforcement);
    b.reinforcement -= absorbed;
    amount -= absorbed;
    b.durability -= std::min(amount, b.durability);
    if (!b.durability) b.work_steps = 0;
    return {};
}

Result ShelterWorld::refuel(EntityId site, ItemId fuel, std::uint64_t revision) {
    auto it = sites_.find(site);
    if (it == sites_.end()) return {ErrorCode::NotFound};
    if (it->second.grid.fuel_steps) return {ErrorCode::Capacity};
    if (auto r = inventory_.consume_one(fuel, "fuel", revision); !r) return r;
    it->second.grid.fuel_steps = fuel_steps;
    return {};
}

Result ShelterWorld::tick(Simulation& simulation) {
    std::size_t running = 0;
    for (const auto& [id, s] : sites_) if (s.grid.fuel_steps) ++running;
    if (running > simulation.noise_slots()) return {ErrorCode::Capacity};
    const auto sunlight = simulation.climate().sunlight;
    for (auto& [id, s] : sites_) {
        if (s.grid.fuel_steps) {
            if (auto r = simulation.emit_sound({s.position, generator_db, NoiseKind::Generator}); !r) return r;
        }
        distribute(s.grid, sunlight);
        for (auto& [key, b] : s.openings)
            if (b.work_steps && --b.work_steps == 0) b.durability = 100;
    }

    const double days = Simulation::step_sec / (60 * simulation.clock().day_minutes());
    for (auto& [id, item] : inventory_.state_.items) {
        if (!item.perishable()) continue;
        const bool cold = std::any_of(sites_.begin(), sites_.end(), [&](const auto& entry) {
            return entry.second.storage == item.location && entry.second.grid.cooling;
        });
        item.spoilage = std::min(1.0, item.spoilage + days * (cold ? 0.2 : 1.0));
    }
    return {};
}

} // namespace survival_core
