#include "survival_core/interaction.hpp"
#include "survival_core/audio_events.hpp"

#include <algorithm>
#include <cmath>
#include <numeric>
#include <type_traits>

namespace survival_core {
namespace {
using enum ErrorCode;

const Barricade* barricade(const Session& s, EntityId site, EntityId opening) {
    const auto it = s.shelters.sites().find(site);
    if (it == s.shelters.sites().end()) return nullptr;
    const auto found = it->second.openings.find(opening);
    return found == it->second.openings.end() ? nullptr : &found->second;
}
} // namespace

ContainerId storage_of(const Placement& p) {
    switch (p.kind) {
    case InteractableKind::LootContainer: return container_for(p.site ? p.site : p.id);
    case InteractableKind::Vehicle:
    case InteractableKind::WaterStation:
    case InteractableKind::MedicalStation: return container_for(p.id);
    default: return {};
    }
}

std::optional<Treat> choose_treatment(const Session& s, EntityId patient, ContainerId root, ItemId only) {
    const auto it = s.combat.patients().find(patient);
    if (it == s.combat.patients().end()) return std::nullopt;
    const auto& state = it->second;
    std::array<unsigned, 6> order{};
    std::iota(order.begin(), order.end(), 0u);
    std::stable_sort(order.begin(), order.end(), [&](unsigned a, unsigned b) {
        return state.zones[a].bleeding_per_second > state.zones[b].bleeding_per_second;
    });
    const auto pick = [&](Treatment treatment, std::string_view definition, auto applies) -> std::optional<Treat> {
        const auto* item = s.inventory.find_item(only);
        const auto supply = !only ? find_supply(s.inventory.physical(), root, definition)
            : item && item->definition == definition &&
              contains(s.inventory.physical(), root, item->location) ? only : ItemId{};
        if (!supply) return std::nullopt;
        for (auto zone : order)
            if (applies(zone, state.zones[zone]))
                return Treat{patient, static_cast<BodyZone>(zone), treatment, supply, s.inventory.revision()};
        return std::nullopt;
    };
    const auto limb = [](unsigned zone) { return zone >= static_cast<unsigned>(BodyZone::LeftArm); };
    // Thresholds avoid spending a scarce unit on a trivial loss.
    if (auto t = pick(Treatment::Tourniquet, "tourniquet", [&](unsigned z, const Wound& w) {
            return limb(z) && w.bleeding_per_second >= 0.5; })) return t;
    if (auto t = pick(Treatment::Bandage, "bandage", [](unsigned, const Wound& w) {
            return w.bleeding_per_second > 0; })) return t;
    if (auto t = pick(Treatment::Tourniquet, "tourniquet", [&](unsigned z, const Wound& w) {
            return limb(z) && w.bleeding_per_second > 0; })) return t;
    if (auto t = pick(Treatment::Splint, "splint", [&](unsigned z, const Wound& w) {
            return limb(z) && (w.fractured || w.sprained) && !w.splinted; })) return t;
    if (auto t = pick(Treatment::Antiseptic, "antiseptic", [](unsigned, const Wound& w) { return w.dirt > 0.1; })) return t;
    if (auto t = pick(Treatment::Antibiotics, "antibiotics", [&](unsigned, const Wound&) {
            return state.antibiotic_days == 0 && worst_infection(state) >= infected_at; })) return t;
    if (auto t = pick(Treatment::Saline, "saline", [&](unsigned, const Wound&) {
            return state.blood_volume <= 80; })) return t;
    return pick(Treatment::Painkiller, "painkiller", [&](unsigned, const Wound&) { return state.shock >= 15; });
}

double foot_speed_mps(const Session& s, EntityId player, ContainerId rig, bool crouched, bool sprinting) {
    constexpr double leg_splinted = 0.85, leg_fractured = 0.6, leg_sprained = 0.85;
    double speed = crouched ? 0.9 : sprinting ? 4.5 : 1.8;
    if (const auto load = s.inventory.load(rig)) speed *= load->movement_multiplier(10000);
    if (const auto it = s.combat.patients().find(player); it != s.combat.patients().end())
        for (auto leg : {BodyZone::LeftLeg, BodyZone::RightLeg}) {
            const auto& wound = it->second.zones[static_cast<unsigned>(leg)];
            if (wound.fractured) speed *= wound.splinted ? leg_splinted : leg_fractured;
            else if (wound.sprained && !wound.splinted) speed *= leg_sprained;
        }
    return speed;
}

bool player_may(const InventoryWorld& inventory, const InventoryCommand& command, ContainerId rig,
                const std::function<bool(ContainerId)>& accessible) {
    const auto held = [&](ItemId id) {
        const auto* item = inventory.find_item(id);
        return item && accessible(item->location);
    };
    return weapon_permits(inventory.physical(), command) && std::visit([&](const auto& c) {
        using T = std::decay_t<decltype(c)>;
        if constexpr (std::is_same_v<T, Transfer>) return accessible(c.from) && accessible(c.to);
        else if constexpr (std::is_same_v<T, Split>) return held(c.item);
        else if constexpr (std::is_same_v<T, Merge>) return held(c.source) && held(c.target);
        else if constexpr (std::is_same_v<T, Equip>) return c.rig == rig && held(c.item);
        else if constexpr (std::is_same_v<T, Unequip>) return c.rig == rig;
        else if constexpr (std::is_same_v<T, Drop>) return accessible(c.from) && accessible(c.world);
        else return false;
    }, command);
}

Result InteractionRouter::add(Placement p) {
    if (p.id.value < first_placement_id || p.id.value >= (1ULL << 62) ||
        p.kind < InteractableKind::LootContainer || p.kind > InteractableKind::MedicalStation ||
        !(p.reach_m > 0 && p.reach_m <= 5) ||
        !(std::abs(p.position.x) <= 1e9 && std::abs(p.position.y) <= 1e9)) return {InvalidArgument};
    const auto id = p.id;
    if (!placements_.emplace(id, std::move(p)).second) return {Conflict};
    return {};
}

bool InteractionRouter::in_reach(const Session& s, EntityId target) const {
    const auto it = placements_.find(target);
    const auto& actor = s.simulation.actor();
    if (it == placements_.end() || !actor) return false;
    auto position = it->second.position;
    if (it->second.kind == InteractableKind::Vehicle) {
        const auto vehicle = s.vehicles.vehicles().find(target);
        if (vehicle == s.vehicles.vehicles().end()) return false;
        position = vehicle->second.position;
    }
    return std::hypot(actor->position.x - position.x, actor->position.y - position.y) <= it->second.reach_m;
}

bool InteractionRouter::door_open(EntityId target) const {
    const auto it = open_.find(target);
    return it != open_.end() && it->second;
}

void InteractionRouter::close_doors() { open_.clear(); }

InteractionOffer InteractionRouter::offer(const Session& s, Interactor who, EntityId target) const {
    InteractionOffer out{target};
    const auto it = placements_.find(target);
    if (it == placements_.end()) return out;
    const auto& p = it->second;
    const auto& inventory = s.inventory.physical();
    const auto& actor = s.simulation.actor();
    if (!actor || actor->id != who.player || !in_reach(s, target)) {
        out.availability = {Conflict};
        return out;
    }
    const auto require = [&](ContainerId root, std::string_view definition) {
        out.supply = find_supply(inventory, root, definition);
        return Result{out.supply ? Ok : NotFound};
    };
    switch (p.kind) {
    case InteractableKind::LootContainer:
    case InteractableKind::Vehicle:
        out.verb = p.kind == InteractableKind::Vehicle ? InteractionVerb::OpenCargo : InteractionVerb::OpenContainer;
        out.availability = {inventory.containers.contains(storage_of(p)) ? Ok : NotFound};
        break;
    case InteractableKind::Door: {
        out.verb = door_open(target) ? InteractionVerb::CloseDoor : InteractionVerb::OpenDoor;
        const auto part = s.combat.components().find(target);
        const auto blocker = placements_.find(p.blocked_by);
        const auto* boards = blocker == placements_.end() ? nullptr
            : barricade(s, blocker->second.site, p.blocked_by);
        const bool blocked = !door_open(target) && boards && boards->durability;
        const bool breached = part != s.combat.components().end() &&
                              part->second.state() == ComponentState::Breached;
        out.availability = {part == s.combat.components().end() ? NotFound : blocked || breached ? Conflict : Ok};
        break;
    }
    case InteractableKind::Barricade: {
        out.verb = InteractionVerb::Fortify;
        const auto* boards = barricade(s, p.site, target);
        if (!boards) break;
        out.availability = boards->work_steps || boards->durability == 100 ? Result{Conflict}
                                                                            : require(who.rig, "plank");
        break;
    }
    case InteractableKind::ShelterPower: {
        out.verb = InteractionVerb::RefuelGenerator;
        const auto site = s.shelters.sites().find(target);
        if (site == s.shelters.sites().end()) break;
        out.availability = site->second.grid.fuel_steps ? Result{Capacity} : require(who.rig, "fuel");
        break;
    }
    case InteractableKind::Workbench: {
        out.verb = InteractionVerb::UseWorkbench;
        const auto site = s.shelters.sites().find(p.site);
        if (site == s.shelters.sites().end()) break;
        out.availability = {site->second.grid.bench_powered ? Ok : Exhausted};
        break;
    }
    case InteractableKind::WaterStation:
        out.verb = InteractionVerb::Drink;
        out.availability = s.physiology.inspect().thirst == 0 ? Result{Conflict}
                                                              : require(storage_of(p), "water");
        break;
    case InteractableKind::MedicalStation: {
        out.verb = InteractionVerb::TreatWounds;
        const auto treatment = choose_treatment(s, who.player, storage_of(p));
        out.availability = {treatment ? Ok : Conflict};
        if (treatment) out.supply = treatment->item;
        break;
    }
    }
    return out;
}

InteractionOffer InteractionRouter::interact(Session& s, Interactor who, EntityId target, bool quiet) {
    auto out = offer(s, who, target);
    if (!out.availability) return out;
    const auto& p = placements_.at(target);
    const auto revision = s.inventory.revision();
    switch (out.verb) {
    case InteractionVerb::OpenDoor:
    case InteractionVerb::CloseDoor:
        // Q063: a slow door trades time for a much smaller sound.
        out.availability = s.simulation.emit_sound({p.position, quiet ? 35. : audio_profile(AudioEventKind::DoorWood).source_db, NoiseKind::Door});
        if (out.availability) open_[target] = out.verb == InteractionVerb::OpenDoor;
        break;
    case InteractionVerb::Fortify:
        out.availability = s.shelters.fortify(p.site, target, out.supply, revision);
        break;
    case InteractionVerb::RefuelGenerator:
        out.availability = s.shelters.refuel(target, out.supply, revision);
        break;
    case InteractionVerb::Drink:
        out.availability = s.physiology.consume(out.supply, revision);
        break;
    case InteractionVerb::TreatWounds:
        out.availability = s.combat.treat(*choose_treatment(s, who.player, storage_of(p)), s.inventory);
        break;
    default: break;
    }
    return out;
}

} // namespace survival_core
