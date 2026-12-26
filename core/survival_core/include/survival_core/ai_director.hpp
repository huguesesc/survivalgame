#pragma once

#include "combat.hpp"
#include "physiology.hpp"

#include <array>

namespace survival_core {

// Distant hearing. Adds 0.03 dB/m of ground absorption to the near model in simulation.hpp.
double propagated_db(const NoiseEvent& event, Vec2 listener, double masking_db);
// 0..1 share of a scent that reaches the listener. Wind carries it, rain washes it out.
double scent_transfer(Vec2 origin, Vec2 listener, const Climate& climate, double wind_heading);
// How strongly the player smells. Blood triples it, walls hide most of it.
double scent_source(const Actor& actor, const CombatWorld& combat);
// Sound lost through the walls of an occupied building. A camp muffles nothing.
double indoor_damping_db(const ShelterSite& site);

// A cheap distant group. Members become InfectedAgents only near the player.
struct Cluster {
    Vec2 position{}, goal{};
    unsigned count{};
    double interest{}; // 0 roaming, 1 rushing towards goal.
};

enum class DirectorEventKind { Heard, Smelled, HordeFormed, Encounter, Attack, Down, Dispersed };
struct DirectorEvent {
    DirectorEventKind kind;
    Vec2 position;
    unsigned count;
};

// Finite infected population. Clusters roam, follow noise and scent, merge, and hand over to
// Simulation near the player. Nothing respawns (Q153 stays deferred). Idle until started.
class DirectorWorld {
public:
    static constexpr std::size_t max_active = 25; // K11 workload target.
    static constexpr unsigned horde_size = 12;
    static constexpr double cell_m = 100, handoff_m = 70, release_m = 120, forget_m = 300, hearing_db = 28;
    static constexpr double max_heat = 100, attack_reach_m = 1.5;
    static constexpr std::uint64_t first_agent = 1ULL << 32; // Clear of level and patient IDs.

    Result start(std::uint64_t seed, double half_extent_m);
    Result add_cluster(Vec2 position, unsigned count);

    bool active() const { return active_; }
    const auto& clusters() const { return clusters_; }
    const auto& agents() const { return agents_; } // Attack cooldown in steps by handed-over agent.
    const auto& heat() const { return heat_; }
    double heat_at(Vec2 position) const;
    double pressure(Vec2 position) const; // 0..1 nearby infected mass.
    unsigned initial() const { return initial_; }
    unsigned down() const { return down_; }
    unsigned alive() const;
    // Reports from the latest step for hosts and telemetry. Not saved, never a hit marker (D-008).
    const auto& events() const { return events_; }

private:
    friend struct DirectorSave;
    friend struct Session;
    using Cell = std::pair<int, int>;
    static Cell cell(Vec2 position);
    Vec2 inside(Vec2 position) const;
    void listen(Simulation& simulation, const ShelterWorld& shelters); // Before Simulation::tick.
    void tick(Simulation& simulation, CombatWorld& combat, PhysiologyWorld& physiology, InventoryWorld& inventory, bool walled);
    void second(const Simulation& simulation, const CombatWorld& combat);
    void roam(Cluster& cluster);
    void hand_over(Simulation& simulation, CombatWorld& combat);
    void settle(Simulation& simulation, CombatWorld& combat);
    void attack(const Simulation& simulation, CombatWorld& combat, PhysiologyWorld& physiology, InventoryWorld& inventory);

    bool active_{};
    double extent_{};
    std::map<std::uint64_t, Cluster> clusters_;
    std::map<AgentId, unsigned> agents_;
    std::map<Cell, double> heat_;
    std::uint64_t next_cluster_{1}, next_agent_{first_agent};
    unsigned initial_{}, down_{}, substep_{};
    SplitMix64 random_{0};
    std::vector<DirectorEvent> events_;
};

struct DirectorSave {
    static std::string save(const DirectorWorld& world);
    // Handed-over agents must exist in both restored worlds.
    static Result load(std::string_view bytes, DirectorWorld& destination,
                       const Simulation& simulation, const CombatWorld& combat);
};

} // namespace survival_core
