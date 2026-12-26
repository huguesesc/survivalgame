#include "survival_core/loot.hpp"

#include <algorithm>
#include <cmath>
#include <limits>
#include <span>

namespace survival_core {
namespace {
using enum ErrorCode;
using enum LootCategory;

struct Entry {
    std::string_view definition;
    LootCategory category;
    double chance; // In an untouched region.
    Quantity least, most;
    double worst{1}, best{1}; // Condition range for unstackable items.
};
constexpr Entry residential[]{
    {"cooked_food", Food, 0.55, 1, 2}, {"water", Food, 0.45, 1, 2}, {"dirty_water", Food, 0.35, 1, 2},
    {"cloth", Material, 0.7, 1, 4}, {"bandage", Medical, 0.3, 1, 2}, {"painkiller", Medical, 0.25, 1, 3},
    {"multitool", Tool, 0.12, 1, 1, 0.4, 0.9}, {"duct_tape", Material, 0.25, 1, 1}};
constexpr Entry rural[]{
    {"plank", Material, 0.7, 2, 5}, {"nails", Material, 0.65, 4, 12}, {"fuel", Fuel, 0.5, 1, 3},
    {"scrap_metal", Material, 0.5, 1, 3}, {"rubber_patch", Tool, 0.35, 1, 2},
    {"multitool", Tool, 0.2, 1, 1, 0.3, 0.8}, {"dirty_water", Food, 0.4, 1, 3}};
constexpr Entry commercial[]{
    {"cooked_food", Food, 0.6, 1, 4}, {"water", Food, 0.6, 1, 4}, {"bandage", Medical, 0.4, 1, 3},
    {"tourniquet", Medical, 0.25, 1, 1}, {"saline", Medical, 0.2, 1, 1}, {"painkiller", Medical, 0.4, 1, 4},
    {"purification_tablet", Medical, 0.45, 1, 4}, {"duct_tape", Material, 0.4, 1, 2}};
constexpr Entry civic[]{
    {"fuel", Fuel, 0.4, 1, 2}, {"scrap_metal", Material, 0.55, 1, 4}, {"ammo", Ammunition, 0.25, 4, 12},
    {"cleaning_kit", Tool, 0.3, 1, 1, 0.5, 1}, {"multitool", Tool, 0.3, 1, 1, 0.5, 1},
    {"saline", Medical, 0.2, 1, 1}, {"purification_tablet", Medical, 0.25, 1, 2}};
constexpr Entry ruin[]{
    {"cloth", Material, 0.4, 1, 2}, {"scrap_metal", Material, 0.45, 1, 2}, {"plank", Material, 0.4, 1, 3},
    {"nails", Material, 0.35, 2, 8}, {"ammo", Ammunition, 0.08, 1, 6}, {"dirty_water", Food, 0.25, 1, 1}};

std::span<const Entry> table(Archetype archetype) {
    switch (archetype) {
    case Archetype::Residential: return residential;
    case Archetype::RuralAgricultural: return rural;
    case Archetype::Commercial: return commercial;
    case Archetype::CivicIndustrial: return civic;
    case Archetype::RuinShed: return ruin;
    }
    return {};
}

bool within_reach(const LootCache& cache, const Simulation& simulation) {
    const auto& actor = simulation.actor();
    return actor && std::hypot(actor->position.x - cache.position.x,
                               actor->position.y - cache.position.y) <= LootWorld::reach_m;
}
} // namespace

std::map<std::string, ItemDefinition> world_items() {
    return {{"plank", {1500, 3000, true, 10}}, {"fuel", {800, 1000, true, 5}},
        {"water", {500, 500, true, 6}}, {"cooked_food", {350, 400, true, 6}},
        {"raw_food", {350, 400, true, 6}}, {"bandage", {40, 100, true, 10}},
        {"tourniquet", {90, 150, true, 5}}, {"splint", {200, 500, true, 5}},
        {"saline", {550, 600, true, 4}}, {"painkiller", {20, 40, true, 10}},
        {"ammo", {12, 5, true, 50}}, {"sidearm", {900, 600}}, {"backpack", {900, 1500}},
        {"cloth", {80, 200, true, 20}}, {"nails", {5, 2, true, 100}}, {"scrap_metal", {600, 400, true, 10}},
        {"duct_tape", {150, 250, true, 5}}, {"dirty_water", {500, 500, true, 6}},
        {"purification_tablet", {2, 2, true, 50}}, {"rubber_patch", {60, 80, true, 10}},
        {"multitool", {450, 300}}, {"cleaning_kit", {300, 500}},
        // Test content. No loot table hands these out while Q070 and Q235 are open.
        {"carbine", {3000, 5000}}, {"battle_rifle", {3600, 5500}}, {"shotgun", {3300, 5500}},
        {"hunting_rifle", {3500, 6000}}, {"ammo_556x45", {12, 6, true, 60}}, {"ammo_762x39", {16, 8, true, 60}},
        {"ammo_12ga_buck", {45, 25, true, 25}}, {"ammo_12ga_slug", {45, 25, true, 25}}, {"ammo_308", {25, 12, true, 40}},
        {"red_dot", {120, 150}}, {"scope_4x", {450, 500}}, {"suppressor", {400, 300}}, {"compensator", {100, 80}},
        {"extended_magazine", {150, 200}}, {"foregrip", {100, 120}}, {"weapon_light", {130, 120}},
        {"antiseptic", {150, 150, true, 5}}, {"antibiotics", {30, 50, true, 10}},
        {"soft_vest", {2500, 6000}}, {"plate_carrier", {8000, 9000}}, {"helmet", {1400, 3500}}};
}

std::optional<Archetype> archetype_for_template(std::string_view id) {
    if (id == "village_house_small" || id == "village_house_medium" || id == "townhouse_row")
        return Archetype::Residential;
    if (id == "barn_or_warehouse") return Archetype::RuralAgricultural;
    if (id == "civic_or_abbey") return Archetype::CivicIndustrial;
    if (id == "shed_outbuilding") return Archetype::RuinShed;
    return std::nullopt;
}

double LootZone::abundance(LootCategory category) const {
    const auto i = static_cast<std::size_t>(category);
    return initial[i] ? static_cast<double>(remaining[i]) / static_cast<double>(initial[i]) : 0;
}

Result LootWorld::start(std::uint64_t seed) {
    if (!caches_.empty()) return {Conflict}; // The seed fixes what every cache holds.
    seed_ = seed;
    return {};
}

Result LootWorld::add_zone(EntityId id, LootStock stock) {
    if (!id || std::ranges::any_of(stock, [](Quantity n) { return n > 1000000; })) return {InvalidArgument};
    return zones_.try_emplace(id, LootZone{stock, stock}).second ? Result{} : Result{Conflict};
}

Result LootWorld::add_cache(EntityId id, LootCache cache) {
    const auto storage = inventory_.container(cache.storage);
    if (!id || cache.archetype < Archetype::Residential || cache.archetype > Archetype::RuinShed ||
        !storage || storage->kind != ContainerKind::WorldContainer ||
        !(std::abs(cache.position.x) <= 1e9 && std::abs(cache.position.y) <= 1e9) ||
        !(cache.base_seconds > 0 && cache.base_seconds <= 600)) return {InvalidArgument};
    if (!zones_.contains(cache.zone)) return {NotFound};
    for (const auto& entry : table(cache.archetype))
        if (!inventory_.physical().definitions.contains(std::string(entry.definition))) return {NotFound};
    for (const auto& [key, other] : caches_) if (other.storage == cache.storage) return {Conflict};
    return caches_.emplace(id, cache).second ? Result{} : Result{Conflict};
}

Result LootWorld::search(EntityId id, const Simulation& simulation) {
    const auto it = caches_.find(id);
    if (it == caches_.end()) return {NotFound};
    if (it->second.searched) return {Exhausted};
    if (active_ || !within_reach(it->second, simulation)) return {Conflict};
    active_ = LootSearch{id, 0};
    return {};
}

Result LootWorld::restock(EntityId id, unsigned percent) {
    if (!percent || percent > 100) return {InvalidArgument};
    const auto it = caches_.find(id);
    if (it == caches_.end()) return {NotFound};
    auto& cache = it->second;
    if (!cache.searched || inventory_.load(cache.storage)->slots) return {Conflict};
    if (cache.restocks == std::numeric_limits<unsigned>::max()) return {Exhausted};
    auto& zone = zones_.at(cache.zone);
    for (std::size_t i = 0; i < loot_categories; ++i)
        zone.remaining[i] = std::min(zone.initial[i], zone.remaining[i] + (zone.initial[i] * percent + 99) / 100);
    cache.searched = false;
    ++cache.restocks;
    return {};
}

double LootWorld::search_seconds(const LootCache& cache, const Simulation& simulation, const Vitals& vitals) {
    const auto& actor = simulation.actor();
    const double lamp = !actor ? 0 : actor->flashlight ? 0.8 : actor->tablet_glow ? 0.3 : 0;
    const double light = std::max(0.5 * simulation.ambient_light(), lamp); // Interiors get half the daylight.
    return cache.base_seconds * (1 + 1.2 * (1 - light)) * (1 + 0.5 * vitals.fatigue);
}

Result LootWorld::finish(EntityId id) {
    auto& cache = caches_.at(id);
    auto& zone = zones_.at(cache.zone);
    auto remaining = zone.remaining;
    // Seeded per cache, so search order matters only through what the region has left.
    SplitMix64 random(seed_ ^ (id.value * 0x9e3779b97f4a7c15ULL) ^ (cache.restocks * 0xd6e8feb86659fd93ULL));
    Exchange finds{cache.storage};
    for (const auto& e : table(cache.archetype)) {
        const double chance = random.unit(), quality = random.unit();
        const auto rolled = e.least + random.next() % (e.most - e.least + 1);
        auto& left = remaining[static_cast<std::size_t>(e.category)];
        const auto count = std::min<Quantity>(rolled, left);
        if (!count || chance >= e.chance * (0.3 + 0.7 * zone.abundance(e.category))) continue;
        left -= count;
        finds.give.push_back({std::string(e.definition), count, e.worst + (e.best - e.worst) * quality});
    }
    if (!finds.give.empty())
        if (auto r = inventory_.submit(std::move(finds), inventory_.revision()); !r) return r;
    zone.remaining = remaining;
    cache.searched = true;
    return {};
}

void LootWorld::tick(const Simulation& simulation, const PhysiologyWorld& physiology) {
    if (!active_) return;
    const auto id = active_->cache;
    const auto& cache = caches_.at(id);
    if (!within_reach(cache, simulation)) {
        last_ = {Conflict};
        active_.reset();
        return;
    }
    active_->progress += Simulation::step_sec / search_seconds(cache, simulation, physiology.inspect());
    if (active_->progress < 1) return;
    active_.reset();
    last_ = finish(id);
}

} // namespace survival_core
