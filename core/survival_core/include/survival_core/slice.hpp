#pragma once

#include "ue_bridge.hpp"
#include "bodycam.hpp"
#include "input.hpp"
#include "interaction.hpp"

#include <functional>
#include <utility>
#include <type_traits>

namespace survival_core {

inline constexpr EntityId slice_player{1};
inline constexpr ContainerId slice_rig{1};

// Level data for the tactical layer. Without it the infected keep their plain behaviour.
struct TacticsSeed {
    std::uint64_t seed{};
    std::vector<CoverPoint> covers{};
    std::vector<Wall> walls{};
    std::vector<Hostile> hostiles{};
};
struct SliceSeed {
    PhysicalInventory inventory; // Must contain slice_rig. IDs below first_placement_id.
    std::vector<Placement> placements;
    std::vector<InfectedAgent> agents;
    Vec2 spawn{};
    std::optional<TacticsSeed> tactics{};
    MedicalRules medical{}; // Q227 and Q136 are open, so nothing heals or festers by default.
    std::optional<std::uint64_t> weather_seed;
};
// Experimental item table and starting gear. Tuning values, not owner decisions.
SliceSeed starter_seed();
// Builds every world from level data. Replaces destination only on success.
Result build_session(SliceSeed seed, std::unique_ptr<Session>& destination);

// Disk access stays outside the core (D-002). The host injects the persistence adapter.
struct PersistenceHooks {
    std::function<Result(Session&)> save;
    std::function<Result(std::unique_ptr<Session>&)> load;
};

// Engine movement resolves collisions, then reports the resulting pose.
struct PlayerSample {
    Vec2 position{};
    double speed_mps{};
    bool crouched{};
    Surface surface{}; // From the host's ground trace.
    std::optional<double> aim_heading{}; // Radians. Lets passing rounds suppress hostiles.
};

// What the host's aim trace met. The three-argument set_aim fills only the first part.
struct Graze { // A bare surface met at a shallow angle. No effect above its critical angle.
    Material material{};
    double degrees{90};  // From the surface.
    EntityId beyond{};   // Met by a round that skips off, from a second host trace. Zero for nobody.
    BodyZone zone{BodyZone::Torso};
};
struct AimTrace {
    EntityId struck{};
    double distance_m{}; // 0 when nothing was in the way.
    BodyZone zone{BodyZone::Torso};
    double radius_m{};   // Half-width of what was struck. 0 leaves out spread and drop.
    std::optional<Graze> graze{};
};

struct StepReport {
    unsigned steps{};
    double dropped_seconds{}; // Real time discarded after a long hitch.
    Result result{};
};

struct SliceHud {
    InputDevice glyphs{};
    std::optional<InteractionOffer> offer{}; // Contextual prompt. Never a combat outcome (D-008).
    HealthReadout health{};
};

// One writer for a solo session. All input, commands, ticks and saves pass through here.
class SliceCoordinator {
public:
    static constexpr unsigned max_steps_per_frame = 5;
    static Result create(SliceSeed seed, PersistenceHooks hooks, std::unique_ptr<SliceCoordinator>& destination);

    // Input. Hosts may repeat a held press every frame.
    Result button(InputDevice device, Action action, bool pressed);
    std::array<ActionEvent, 2> axes(InputDevice device, bool look, double x, double y);
    void set_text_entry(bool active);
    UiFocus focus() const { return focus_; }
    const InputState& input() const { return input_; }

    // Host observations from traces, movement and interior volumes.
    Result observe(PlayerSample sample);
    void set_target(EntityId interactable) { target_ = interactable; }
    // A component, or an infected or hostile by its agent ID. Distance 0 means nothing was in the way.
    Result set_aim(EntityId struck, double distance_m, BodyZone zone = BodyZone::Torso) {
        return set_aim({struck, distance_m, zone});
    }
    Result set_aim(const AimTrace& trace);
    void set_site(EntityId site) { site_ = site; }
    void set_tablet_power(unsigned percent);

    // Fixed 50 ms steps with bounded catch-up.
    StepReport advance(double frame_seconds);

    // Inventory UI commands at the revision it displayed. Limited to the rig and opened container.
    Result submit(InventoryCommand command, std::uint64_t observed_revision);
    Result use_item(ItemId item, std::uint64_t observed_revision);
    InventoryProjection inventory() const;

    CoopBridge& coop() { return coop_; }
    std::vector<AudioEvent> take_audio() { return std::exchange(audio_, {}); }

    Result save();
    Result load();

    SliceHud hud() const;
    BodycamStrain strain() const;
    WeaponView weapon() const; // The weapon in hand. Empty ID when there is none.
    std::vector<ThreatCue> threats(double radius_m = 150) const;
    SuppressionFeel suppression() const { return suppression_feel(session_->tactics.player_suppression()); }
    // View preference. Never saved and never read by the simulation (D-025).
    CameraMode perspective() const { return perspective_; }
    double move_speed_mps() const;
    bool wants_crouch() const { return crouch_; }
    bool sprinting() const;
    EntityId driving() const { return vehicle_; }
    const Session& session() const { return *session_; }
    const InteractionRouter& interactions() const { return router_; }

private:
    explicit SliceCoordinator(PersistenceHooks hooks) : hooks_(std::move(hooks)) {}
    Result step();
    Result activate(Action action);
    Result fire();
    Result reload();
    Result toggle_vehicle();
    void set_focus(UiFocus focus);
    void adopt_session();
    ContainerId opened() const;
    ItemId in_hand() const;
    Actor actor() const { return *session_->simulation.actor(); }
    bool accessible(ContainerId id) const;
    bool sound_room() const;

    PersistenceHooks hooks_;
    std::unique_ptr<Session> session_;
    CoopBridge coop_;
    std::vector<AudioEvent> audio_;
    void present(AudioEvent event);
    InteractionRouter router_;
    InputRouter devices_;
    InputState input_;
    UiFocus focus_{UiFocus::Gameplay};
    CameraMode perspective_{};
    PlayerSample sample_;
    EntityId target_{}, site_{}, vehicle_{}, opened_{}; // Zero when absent.
    AimTrace aim_;
    double throttle_{}, steer_{}, stride_{};
    unsigned tablet_power_{100};
    bool crouch_{}, flashlight_{}, tablet_{};
    std::uint64_t pending_ns_{};
};

} // namespace survival_core
