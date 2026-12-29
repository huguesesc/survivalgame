#pragma once

#include "inventory_projection.hpp"

#include <functional>

namespace survival_core {

enum class InteractableKind {
    LootContainer, Door, Barricade, ShelterPower, Workbench, Vehicle, WaterStation, MedicalStation
};
enum class InteractionVerb {
    None, OpenContainer, OpenDoor, CloseDoor, Fortify, RefuelGenerator, UseWorkbench, OpenCargo,
    Drink, TreatWounds
};

// Static level data under one stable entity ID. A ShelterPower ID is also its site ID.
struct Placement {
    EntityId id;
    InteractableKind kind{};
    Vec2 position{};
    double reach_m{2.5};
    EntityId site{};       // Loot opens the site storage. Barricades and benches require one.
    EntityId blocked_by{}; // Barricade that holds a door shut.
    std::map<std::string, Quantity> stock{}; // Initial contents for a new session only.
    Opening opening{};
    VehicleKind vehicle{};
    double vehicle_energy{};
    ShelterSite shelter{}; // Storage, position and openings are filled in by build_session.
};

// Two container IDs per placement. Low IDs stay free for the player's starting gear.
inline constexpr std::uint64_t first_placement_id = 1000;
constexpr ContainerId container_for(EntityId id, unsigned zone = 0) { return {id.value * 2 + zone}; }
// Zero for placements without their own accessible storage.
ContainerId storage_of(const Placement& placement);

struct InteractionOffer {
    EntityId target{};
    InteractionVerb verb{};
    Result availability{ErrorCode::NotFound};
    ItemId supply{}; // Unit consumed if the interaction proceeds.
};

struct Interactor {
    EntityId player;
    ContainerId rig;
};

// Best applicable treatment from supplies below root. Optionally limit it to one item.
std::optional<Treat> choose_treatment(const Session& session, EntityId patient, ContainerId root,
                                      ItemId only = {});

// Movement limit on foot from stance, load and leg wounds.
double foot_speed_mps(const Session& session, EntityId player, ContainerId rig, bool crouched, bool sprinting);
// Players only rearrange items they can reach. Creation, consumption and cargo registration have
// dedicated authority paths and are always refused here.
bool player_may(const InventoryWorld& inventory, const InventoryCommand& command, ContainerId rig,
                const std::function<bool(ContainerId)>& accessible);

// Checks reach and preconditions that the individual worlds leave to their host.
class InteractionRouter {
public:
    Result add(Placement placement);
    InteractionOffer offer(const Session& session, Interactor who, EntityId target) const;
    // Applies the current offer. Container and bench verbs only authorize the host UI.
    InteractionOffer interact(Session& session, Interactor who, EntityId target, bool quiet);
    // Distance check alone, against the live vehicle pose where relevant.
    bool in_reach(const Session& session, EntityId target) const;
    bool door_open(EntityId target) const;
    void close_doors();
    const auto& placements() const { return placements_; }

private:
    std::map<EntityId, Placement> placements_;
    std::map<EntityId, bool> open_;
};

} // namespace survival_core
