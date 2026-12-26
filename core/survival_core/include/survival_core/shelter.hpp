#pragma once

#include "inventory.hpp"
#include "simulation.hpp"

namespace survival_core {

enum class ShelterKind { Camp, OccupiedBuilding };
enum class Opening { Door, Window };
enum class DamageSource { Infected, Environment };
enum class Supply { Blackout, Brownout, Online };

struct Barricade {
    Opening opening{};
    unsigned durability{}, work_steps{};
    unsigned reinforcement{}; // Extra layer over a finished barricade. Absorbs damage first.
    bool can_reinforce() const { return durability == 100 && !reinforcement; }
    double remaining_seconds() const { return work_steps * Simulation::step_sec; }
    bool operator==(const Barricade&) const = default;
};

struct PowerGrid {
    double solar_w{}, capacity_wh{}, charge_wh{};
    bool refrigerator{}, workshop{};
    unsigned fuel_steps{};
    bool cooling{}, bench_powered{};
    Supply supply{Supply::Blackout};
};

struct ShelterSite {
    ShelterKind kind{};
    ContainerId storage{};
    Vec2 position{};
    double warmth_c{}, rain_protection{};
    unsigned support{};
    PowerGrid grid{};
    std::map<EntityId, Barricade> openings{};
};

class ShelterWorld {
public:
    explicit ShelterWorld(InventoryWorld& inventory) : inventory_(inventory) {}
    ShelterWorld(const ShelterWorld&) = delete;
    ShelterWorld& operator=(const ShelterWorld&) = delete;

    static constexpr unsigned build_seconds = 30, repair_seconds = 10, reinforced = 50;
    static constexpr double generator_db = 75;
    static constexpr unsigned fuel_steps = 120000 / Simulation::step_ms;
    Result add_site(EntityId id, ShelterSite site);
    Result fortify(EntityId site, EntityId opening, ItemId plank, std::uint64_t revision);
    // Crafting spends the materials first.
    Result reinforce(EntityId site, EntityId opening);
    Result damage(EntityId site, EntityId opening, DamageSource source, unsigned amount);
    Result refuel(EntityId site, ItemId fuel, std::uint64_t revision);
    // Queue generator sound and update one interval before Simulation::tick.
    Result tick(Simulation& simulation);
    const auto& sites() const { return sites_; }

private:
    friend struct ShelterSave;
    InventoryWorld& inventory_;
    std::map<EntityId, ShelterSite> sites_;
};

struct ShelterSave {
    static std::string save(const ShelterWorld& world);
    static Result load(std::string_view bytes, ShelterWorld& destination);
};

} // namespace survival_core
