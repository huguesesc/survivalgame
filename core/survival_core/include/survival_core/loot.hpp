#pragma once

#include "physiology.hpp"

#include <array>

namespace survival_core {

// Experimental item table shared by loot, recipes and the starter seed. Not owner tuning.
std::map<std::string, ItemDefinition> world_items();

enum class Archetype { Residential, RuralAgricultural, Commercial, CivicIndustrial, RuinShed };
// D-022 template from the compiled map. Commercial premises have no template of their own,
// so level data assigns that archetype directly.
std::optional<Archetype> archetype_for_template(std::string_view template_id);

enum class LootCategory { Food, Medical, Material, Fuel, Ammunition, Tool };
inline constexpr std::size_t loot_categories = 6;
using LootStock = std::array<Quantity, loot_categories>;

// A region holds a finite stock. Only restock() adds to it, and nothing calls that unless the host
// starts the world ledger (Q086, Q101 and Q174 stay deferred).
struct LootZone {
    LootStock initial{}, remaining{};
    double abundance(LootCategory category) const; // 1 untouched, 0 stripped.
};

struct LootCache {
    EntityId zone;
    Archetype archetype{};
    ContainerId storage; // Existing M2 WorldContainer that receives the finds.
    Vec2 position{};
    double base_seconds{12};
    bool searched{};
    unsigned restocks{}; // Gives each reopening its own finds.
};

struct LootSearch {
    EntityId cache;
    double progress{}; // 0..1
};

class LootWorld {
public:
    explicit LootWorld(InventoryWorld& inventory) : inventory_(inventory) {}
    LootWorld(const LootWorld&) = delete;
    LootWorld& operator=(const LootWorld&) = delete;

    static constexpr double reach_m = 2.5;
    Result start(std::uint64_t seed);
    Result add_zone(EntityId id, LootStock stock);
    Result add_cache(EntityId id, LootCache cache);
    Result search(EntityId cache, const Simulation& simulation);
    void cancel() { active_.reset(); }
    // Reopens a searched, empty cache and returns part of the region's opening stock, never above it.
    Result restock(EntityId cache, unsigned percent);

    // Dark rooms and tired hands slow the search.
    static double search_seconds(const LootCache& cache, const Simulation& simulation, const Vitals& vitals);

    const auto& zones() const { return zones_; }
    const auto& caches() const { return caches_; }
    const auto& searching() const { return active_; }
    // Outcome of the last finished search. Conflict means the searcher walked away. Not saved.
    Result last_outcome() const { return last_; }

private:
    friend struct LootSave;
    friend struct Session;
    void tick(const Simulation& simulation, const PhysiologyWorld& physiology);
    Result finish(EntityId id);
    InventoryWorld& inventory_;
    std::uint64_t seed_{};
    std::map<EntityId, LootZone> zones_;
    std::map<EntityId, LootCache> caches_;
    std::optional<LootSearch> active_;
    Result last_{};
};

struct LootSave {
    static std::string save(const LootWorld& world);
    static Result load(std::string_view bytes, LootWorld& destination);
};

} // namespace survival_core
