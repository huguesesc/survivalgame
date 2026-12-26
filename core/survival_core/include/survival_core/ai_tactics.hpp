#pragma once

#include "ballistics.hpp"

namespace survival_core {

// Tactical layer over nearby infected and the solo human hostiles (D-012, Q158). All values are
// experiments (R). The host owns walls, navigation and bodies. Movement here is a straight line.

// Dormant covers every infected that has noticed nothing, whether it stands or wanders.
enum class InfectedTactic { Dormant, Investigate, Stalk, PackAlert, Lunge, Stagger, Crawl };
enum class HumanTactic {
    Patrol, Alert, TakeCover, SuppressiveFire, FlankLeft, FlankRight, ReloadInCover, Retreat, SelfBandage
};

// What an infected remembers beyond the few seconds Simulation keeps.
struct InfectedMind {
    InfectedTactic tactic{};
    unsigned timer{}, cooldown{}; // Simulation steps.
    double base_speed{};          // Speed before the tactic scales it.
    double trauma{};              // Total at the last step. A jump causes a stagger.
    double confidence{};          // 1 while sensing, then fades to 0.
    std::optional<Vec2> memory{};
    bool called{};                // Has given or answered a pack alert this hunt.
};

struct CoverPoint {
    Vec2 position{};
    double facing{}; // Direction it protects against, radians from +X.
};
struct Wall { Vec2 a{}, b{}; }; // Blocks human sight and fire.

struct Hostile {
    // Chosen by the host.
    Vec2 position{};
    unsigned squad{};
    Caliber caliber{};
    std::vector<Vec2> route{}; // Patrol loop. Empty stands guard.
    unsigned magazines{3}, bandages{2};
    double heading{};
    // Runtime. add_hostile fills these in.
    HumanTactic tactic{};
    unsigned rounds{}, waypoint{}, timer{}, shot_delay{};
    double suppression{};      // 0 calm to 1 pinned.
    double shaken{};           // Fallen allies. Breaks at 1.
    double confidence{};       // In last_known. 1 in sight, 0 forgotten.
    std::optional<Vec2> last_known{}, goal{};
    bool visible{}, pinned{}, flanked{};
};

// Engine-neutral pose cue. States an animation needs, never health or a shot's outcome (D-008).
struct ThreatCue {
    AgentId id{};
    bool human{};
    Vec2 position{};
    double heading{};
    InfectedTactic infected{};
    HumanTactic tactic{};
};

// What passing rounds do to the player's senses. Incoming fire only (D-008).
struct SuppressionFeel {
    double tremor{};             // 0..1, joins BodycamStrain.
    double low_pass_hz{20000};   // Muffled hearing.
    double vignette{};           // 0..1
};
SuppressionFeel suppression_feel(double suppression);

// Idle until started, so hosts without tactics keep the plain infected behaviour.
class TacticsWorld {
public:
    static constexpr std::uint64_t first_hostile = 1ULL << 33; // Clear of director agents.
    static constexpr std::size_t max_hostiles = 32;
    static constexpr double hearing_db = 28, pinned_at = 0.6, steady_at = 0.3, pack_radius_m = 25;

    Result start(std::uint64_t seed);
    Result add_cover(CoverPoint cover);
    Result add_wall(Wall wall);
    Result add_hostile(Hostile hostile, CombatWorld& combat, AgentId& id);

    // A round fired by the player along a heading. Suppresses and warns anyone it passes.
    void overflight(Vec2 from, double heading, double reach_m, Caliber caliber, double velocity_scale = 1);

    bool active() const { return active_; }
    bool threatened() const; // Some hostile is still looking for the player.
    bool clear_line(Vec2 a, Vec2 b) const;
    const auto& hostiles() const { return hostiles_; }
    const auto& minds() const { return minds_; }
    const auto& covers() const { return covers_; }
    double player_suppression() const { return player_suppression_; }

private:
    friend struct TacticsSave;
    friend struct Session;
    void tick(Simulation& simulation, CombatWorld& combat, InventoryWorld& inventory); // Before Simulation::tick.
    void infected(Simulation& simulation, const CombatWorld& combat);
    void bury(CombatWorld& combat);
    void perceive(const Simulation& simulation);
    void decide(AgentId id, Hostile& h, const MedicalState& body);
    void act(Hostile& h, MedicalState& body, Simulation& simulation, CombatWorld& combat, InventoryWorld& inventory);
    void shoot(Hostile& h, Simulation& simulation, CombatWorld& combat, InventoryWorld& inventory);
    unsigned rank(AgentId id, const Hostile& h) const;
    std::optional<Vec2> cover_near(AgentId id, Vec2 from, Vec2 threat, double radius, double min_gap = 0) const;

    bool active_{};
    std::map<AgentId, InfectedMind> minds_;
    std::map<AgentId, Hostile> hostiles_;
    std::vector<CoverPoint> covers_;
    std::vector<Wall> walls_;
    std::uint64_t next_hostile_{first_hostile};
    unsigned substep_{};
    double player_suppression_{};
    SplitMix64 random_{0};
};

struct TacticsSave {
    // Minds of infected that left the simulation this step are dropped.
    static std::string save(const TacticsWorld& world, const Simulation& simulation);
    static Result load(std::string_view bytes, TacticsWorld& destination,
                       const Simulation& simulation, const CombatWorld& combat);
};

} // namespace survival_core
