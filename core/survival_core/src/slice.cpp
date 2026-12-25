#include "survival_core/slice.hpp"

#include <algorithm>
#include <cmath>

namespace survival_core {
namespace {
using enum ErrorCode;

// Fictional tuning for one semi-automatic sidearm.
constexpr Projectile sidearm_shot{100, 40};
constexpr double gunshot_db = 130, cruise_mps = 8, steer_rate = 1.2, leg_splinted = 0.85, leg_fractured = 0.6;
constexpr Quantity comfortable_grams = 10000;

bool stores_stock(InteractableKind kind) {
    return kind == InteractableKind::LootContainer || kind == InteractableKind::WaterStation ||
           kind == InteractableKind::MedicalStation;
}

const Placement* find(const std::map<EntityId, Placement>& all, EntityId id, InteractableKind kind) {
    const auto it = all.find(id);
    return it != all.end() && it->second.kind == kind ? &it->second : nullptr;
}

Result populate_containers(PhysicalInventory& inventory, const std::map<EntityId, Placement>& all) {
    for (const auto& [id, p] : all) {
        if (!p.stock.empty() && !stores_stock(p.kind)) return {InvalidArgument};
        const bool shared = p.kind == InteractableKind::LootContainer && p.site;
        if ((stores_stock(p.kind) && !shared) || p.kind == InteractableKind::ShelterPower)
            if (!inventory.containers.emplace(container_for(id),
                    Container{ContainerKind::WorldContainer, 200000, 300000, 60}).second) return {Conflict};
    }
    auto next = inventory.items.empty() ? 1 : inventory.items.rbegin()->first.value + 1;
    for (const auto& [id, p] : all) {
        for (const auto& [name, quantity] : p.stock) {
            const auto def = inventory.definitions.find(name);
            if (def == inventory.definitions.end() || !def->second.max_stack || quantity > 10000)
                return {InvalidArgument};
            for (auto left = quantity; left;) {
                const auto count = std::min(left, def->second.max_stack);
                inventory.items[{next++}] = {name, storage_of(p), count};
                left -= count;
            }
        }
    }
    return {};
}
} // namespace

SliceSeed starter_seed() {
    SliceSeed seed;
    auto& inv = seed.inventory;
    inv.definitions = {
        {"plank", {1500, 3000, true, 10}}, {"fuel", {800, 1000, true, 5}},
        {"water", {500, 500, true, 6}}, {"cooked_food", {350, 400, true, 6}},
        {"raw_food", {350, 400, true, 6}}, {"bandage", {40, 100, true, 10}},
        {"tourniquet", {90, 150, true, 5}}, {"splint", {200, 500, true, 5}},
        {"saline", {550, 600, true, 4}}, {"painkiller", {20, 40, true, 10}},
        {"ammo", {12, 5, true, 50}}, {"sidearm", {900, 600}}, {"backpack", {900, 1500}}};
    inv.containers = {{slice_rig, {ContainerKind::PlayerRig, 45000, 60000, 14}},
                      {{2}, {ContainerKind::Backpack, 25000, 35000, 24}},
                      {{3}, {ContainerKind::Pouch, 144, 60, 1}}}; // Twelve-round magazine.
    inv.items = {{{1}, {"backpack", slice_rig, 1, ContainerId{2}}},
                 {{2}, {"sidearm", slice_rig, 1, ContainerId{3}}},
                 {{3}, {"ammo", {2}, 24}}, {{4}, {"bandage", slice_rig, 2}},
                 {{5}, {"water", {2}, 1}}, {{6}, {"cooked_food", {2}, 1}}};
    inv.quick_slots = {{{slice_rig, 1}, {2}}, {{slice_rig, 2}, {4}},
                       {{slice_rig, 3}, {5}}, {{slice_rig, 4}, {6}}};
    return seed;
}

Result build_session(SliceSeed seed, std::unique_ptr<Session>& destination) {
    InteractionRouter router; // Reuses its ID, reach and position validation.
    for (const auto& p : seed.placements) if (auto r = router.add(p); !r) return r;
    const auto& all = router.placements();
    const auto rig = seed.inventory.containers.find(slice_rig);
    if (rig == seed.inventory.containers.end() || rig->second.kind != ContainerKind::PlayerRig)
        return {InvalidArgument};
    for (const auto& [id, p] : all) {
        const bool needs_site = p.kind == InteractableKind::Barricade || p.kind == InteractableKind::Workbench;
        if ((needs_site || p.site) && !find(all, p.site, InteractableKind::ShelterPower)) return {InvalidArgument};
        if (p.blocked_by && (p.kind != InteractableKind::Door ||
                             !find(all, p.blocked_by, InteractableKind::Barricade))) return {InvalidArgument};
    }
    if (auto r = populate_containers(seed.inventory, all); !r) return r;

    auto s = std::make_unique<Session>();
    if (auto r = InventoryWorld::create(std::move(seed.inventory), s->inventory); !r) return r;
    if (auto r = s->simulation.set_actor({slice_player, seed.spawn}); !r) return r;
    if (auto r = s->combat.add_patient(slice_player); !r) return r;
    for (const auto& [id, p] : all) {
        Result r;
        if (p.kind == InteractableKind::ShelterPower) {
            auto site = p.shelter;
            site.storage = container_for(id);
            site.position = p.position;
            site.openings.clear();
            for (const auto& [key, other] : all)
                if (other.kind == InteractableKind::Barricade && other.site == id)
                    site.openings[key].opening = other.opening;
            r = s->shelters.add_site(id, std::move(site));
        } else if (p.kind == InteractableKind::Door) {
            r = s->combat.add_component(id, ComponentKind::Door, Material::Wood, 2);
        } else if (p.kind == InteractableKind::Vehicle) {
            r = s->vehicles.add_vehicle(id, {p.vehicle, container_for(id), container_for(id, 1),
                                             p.vehicle_energy, p.position});
        }
        if (!r) return r;
    }
    for (auto& agent : seed.agents) if (auto r = s->simulation.add_agent(std::move(agent)); !r) return r;
    destination = std::move(s);
    return {};
}

Result SliceCoordinator::create(SliceSeed seed, PersistenceHooks hooks,
                                std::unique_ptr<SliceCoordinator>& destination) {
    std::unique_ptr<SliceCoordinator> candidate(new SliceCoordinator(std::move(hooks)));
    for (const auto& p : seed.placements) if (auto r = candidate->router_.add(p); !r) return r;
    if (auto r = build_session(std::move(seed), candidate->session_); !r) return r;
    candidate->adopt_session();
    destination = std::move(candidate);
    return {};
}

// Transient host state restarts. Door poses are not part of snapshot schema 1.
void SliceCoordinator::adopt_session() {
    const auto a = actor();
    sample_ = {a.position, 0, a.stance == Stance::Crouching};
    crouch_ = sample_.crouched;
    flashlight_ = a.flashlight;
    tablet_ = a.tablet_glow;
    target_ = aim_ = site_ = vehicle_ = {};
    aim_distance_ = stride_ = 0;
    pending_ns_ = 0;
    router_.close_doors();
    set_focus(UiFocus::Gameplay);
}

void SliceCoordinator::set_focus(UiFocus focus) {
    focus_ = focus;
    if (focus == UiFocus::Gameplay) opened_ = {};
    throttle_ = steer_ = 0;
    input_.suppress_held();
}

void SliceCoordinator::set_text_entry(bool active) {
    if (focus_ != UiFocus::Gameplay) set_focus(active ? UiFocus::TextEntry : UiFocus::Inventory);
}

void SliceCoordinator::set_tablet_power(unsigned percent) {
    tablet_power_ = std::min(percent, 100u);
    if (!tablet_power_) tablet_ = false;
}

Result SliceCoordinator::observe(PlayerSample sample) {
    if (vehicle_) return {Conflict}; // The fleet owns the pose while driving.
    if (!(sample.speed_mps >= 0 && sample.speed_mps <= 100)) return {InvalidArgument};
    auto a = actor();
    a.position = sample.position;
    a.stance = sample.crouched ? Stance::Crouching : Stance::Standing;
    if (auto r = session_->simulation.set_actor(a); !r) return r;
    sample_ = sample;
    return {};
}

Result SliceCoordinator::set_aim(EntityId component, double distance) {
    if (!(distance >= 0 && distance <= 1000)) return {InvalidArgument};
    aim_ = component;
    aim_distance_ = distance;
    return {};
}

std::array<ActionEvent, 2> SliceCoordinator::axes(InputDevice device, bool look, double x, double y) {
    auto events = devices_.axes(device, look, x, y);
    if (focus_ != UiFocus::Gameplay) for (auto& event : events) event.value = 0;
    if (!look && vehicle_) {
        steer_ = std::clamp(events[0].value, -1., 1.);
        throttle_ = std::clamp(events[1].value, 0., 1.); // The fleet has no reverse yet.
    }
    return events;
}

Result SliceCoordinator::button(InputDevice device, Action action, bool pressed) {
    devices_.button(device, action, pressed);
    return input_.apply(device, action, pressed, focus_) ? activate(action) : Result{};
}

Result SliceCoordinator::activate(Action action) {
    const auto quick_slot = [&](unsigned slot) -> Result {
        const auto& slots = session_->inventory.physical().quick_slots;
        const auto it = slots.find({slice_rig, slot});
        return it == slots.end() ? Result{NotFound} : use_item(it->second, session_->inventory.revision());
    };
    switch (action) {
    case Action::Crouch: crouch_ = !crouch_; return {};
    case Action::ToggleFlashlight: flashlight_ = !flashlight_; return {};
    case Action::ToggleTablet:
        if (!tablet_power_) return {Exhausted};
        tablet_ = !tablet_;
        return {};
    case Action::ToggleInventory:
        set_focus(focus_ == UiFocus::Gameplay ? UiFocus::Inventory : UiFocus::Gameplay);
        return {};
    case Action::Interact: {
        if (vehicle_) return {Conflict};
        if (!sound_room()) return {Capacity};
        const auto done = router_.interact(*session_, {slice_player, slice_rig}, target_, sample_.crouched);
        if (done.availability && (done.verb == InteractionVerb::OpenContainer ||
                                  done.verb == InteractionVerb::OpenCargo)) {
            set_focus(UiFocus::Inventory);
            opened_ = target_;
        }
        return done.availability;
    }
    case Action::QuickSlot1: return quick_slot(1);
    case Action::QuickSlot2: return quick_slot(2);
    case Action::QuickSlot3: return quick_slot(3);
    case Action::QuickSlot4: return quick_slot(4);
    case Action::PrimaryAction: return fire();
    case Action::Reload: return reload();
    case Action::EnterExitVehicle: return toggle_vehicle();
    case Action::QuickHeal: {
        const auto treatment = choose_treatment(*session_, slice_player, slice_rig);
        return treatment ? session_->combat.treat(*treatment, session_->inventory) : Result{NotFound};
    }
    case Action::SaveSnapshot: return save();
    default: return {}; // Holds and axes are read from InputState.
    }
}

Result SliceCoordinator::use_item(ItemId id, std::uint64_t revision) {
    if (revision != session_->inventory.revision()) return {Conflict};
    const auto* item = session_->inventory.find_item(id);
    if (!item) return {NotFound};
    if (!accessible(item->location)) return {Conflict};
    if (item->definition == "water" || item->definition == "cooked_food")
        return session_->physiology.consume(id, revision);
    const auto root = contains(session_->inventory.physical(), slice_rig, item->location) ? slice_rig : opened();
    const auto treatment = choose_treatment(*session_, slice_player, root, id);
    return treatment ? session_->combat.treat(*treatment, session_->inventory) : Result{Conflict};
}

// The lowest quick slot holding a sidearm is the weapon in hand. Its pouch is the magazine,
// so M2 conserves and saves loaded rounds.
ContainerId SliceCoordinator::magazine() const {
    for (const auto& [slot, id] : session_->inventory.physical().quick_slots) {
        const auto* item = session_->inventory.find_item(id);
        if (slot.first == slice_rig && item->definition == "sidearm" && item->container_id)
            return *item->container_id;
    }
    return {};
}

bool SliceCoordinator::sound_room() const {
    // Leave one queue entry per generator so a noisy player cannot stall the session tick.
    return session_->simulation.noise_slots() > session_->shelters.sites().size();
}

Result SliceCoordinator::fire() {
    if (vehicle_) return {Conflict};
    const auto mag = magazine();
    if (!mag) return {NotFound};
    const auto round = find_supply(session_->inventory.physical(), mag, "ammo");
    if (!round) return {Exhausted};
    if (!sound_room()) return {Capacity};
    if (auto r = session_->inventory.consume_one(round, "ammo", session_->inventory.revision()); !r) return r;
    if (auto r = session_->simulation.emit_sound({actor().position, gunshot_db, NoiseKind::Gunshot}); !r) return r;
    // Success means a round was spent. Whether anything was struck is never reported (D-008).
    if (session_->combat.components().contains(aim_)) {
        Impact impact;
        return session_->combat.strike(aim_, sidearm_shot, aim_distance_, impact);
    }
    return {};
}

Result SliceCoordinator::reload() {
    const auto mag = magazine();
    if (!mag) return {NotFound};
    auto& inventory = session_->inventory;
    const auto& state = inventory.physical();
    const auto loaded = find_supply(state, mag, "ammo");
    ItemId source{};
    for (const auto& [id, item] : state.items)
        if (!source && item.definition == "ammo" && item.location != mag &&
            contains(state, slice_rig, item.location)) source = id;
    if (!source) return {NotFound};
    const auto& def = state.definitions.at("ammo");
    const auto limits = state.containers.at(mag);
    const auto used = *inventory.load(mag);
    auto room = def.max_stack - (loaded ? inventory.find_item(loaded)->count : 0);
    if (def.weight_grams) room = std::min(room, (limits.max_weight_grams - used.weight_grams) / def.weight_grams);
    if (def.volume_ml) room = std::min(room, (limits.max_volume_ml - used.volume_ml) / def.volume_ml);
    if (!room) return {Capacity};
    const auto from = inventory.find_item(source)->location;
    if (inventory.find_item(source)->count > room) {
        // shortcut: needs one free slot beside the source stack, use an atomic partial move if that annoys players
        const auto portion = inventory.next_item_id();
        if (auto r = inventory.split_stack(source, room); !r) return r;
        source = portion;
    }
    return loaded ? inventory.merge_stack(source, loaded) : inventory.transfer_item(source, from, mag);
}

Result SliceCoordinator::toggle_vehicle() {
    if (vehicle_) {
        const auto& v = session_->vehicles.vehicles().at(vehicle_);
        auto a = actor();
        // Left of the heading in a frame where positive angles turn from X towards Y (UE axes).
        a.position = {v.position.x + 1.5 * std::sin(v.heading), v.position.y - 1.5 * std::cos(v.heading)};
        if (auto r = session_->simulation.set_actor(a); !r) return r;
        sample_ = {a.position, 0, sample_.crouched};
        vehicle_ = {};
        throttle_ = steer_ = 0;
        return {};
    }
    if (!session_->vehicles.vehicles().contains(target_)) return {NotFound};
    if (!router_.in_reach(*session_, target_)) return {Conflict};
    vehicle_ = target_;
    site_ = {};
    return {};
}

ContainerId SliceCoordinator::opened() const {
    if (vehicle_) return session_->vehicles.vehicles().at(vehicle_).cab;
    const auto it = router_.placements().find(opened_);
    return it == router_.placements().end() ? ContainerId{} : storage_of(it->second);
}

bool SliceCoordinator::accessible(ContainerId id) const {
    const auto& state = session_->inventory.physical();
    return contains(state, slice_rig, id) || contains(state, opened(), id);
}

Result SliceCoordinator::submit(InventoryCommand command, std::uint64_t revision) {
    const auto held = [&](ItemId id) {
        const auto* item = session_->inventory.find_item(id);
        return item && accessible(item->location);
    };
    const bool allowed = std::visit([&](const auto& c) {
        using T = std::decay_t<decltype(c)>;
        if constexpr (std::is_same_v<T, Transfer>) return accessible(c.from) && accessible(c.to);
        else if constexpr (std::is_same_v<T, Split>) return held(c.item);
        else if constexpr (std::is_same_v<T, Merge>) return held(c.source) && held(c.target);
        else if constexpr (std::is_same_v<T, Equip>) return c.rig == slice_rig && held(c.item);
        else if constexpr (std::is_same_v<T, Unequip>) return c.rig == slice_rig;
        else if constexpr (std::is_same_v<T, Drop>) return accessible(c.from) && c.world == opened();
        else return false; // Consumption and cargo registration have dedicated paths.
    }, command);
    return allowed ? session_->inventory.submit(std::move(command), revision) : Result{InvalidArgument};
}

InventoryProjection SliceCoordinator::inventory() const {
    return project_inventory(*session_, {slice_player, slice_rig, opened(), site_, vehicle_, tablet_power_});
}

StepReport SliceCoordinator::advance(double seconds) {
    StepReport report;
    if (!(seconds >= 0 && seconds <= 86400)) {
        report.result = {InvalidArgument};
        return report;
    }
    pending_ns_ += static_cast<std::uint64_t>(std::llround(seconds * 1e9));
    while (pending_ns_ >= Simulation::step_ns && report.steps < max_steps_per_frame) {
        pending_ns_ -= Simulation::step_ns;
        if (report.result = step(); !report.result) break;
        ++report.steps;
    }
    if (pending_ns_ >= Simulation::step_ns) {
        const auto keep = pending_ns_ % Simulation::step_ns;
        report.dropped_seconds = static_cast<double>(pending_ns_ - keep) / 1e9;
        pending_ns_ = keep;
    }
    return report;
}

Result SliceCoordinator::step() {
    auto& s = *session_;
    auto a = actor();
    if (vehicle_) {
        const auto& v = s.vehicles.vehicles().at(vehicle_);
        // An empty tank or overloaded bicycle simply stops. That must not stall the world.
        if (throttle_ > 0 && sound_room())
            (void)s.vehicles.drive_step(vehicle_, throttle_ * cruise_mps,
                                        v.heading + steer_ * steer_rate * Simulation::step_sec, s.simulation);
        a.position = v.position;
        a.stance = Stance::Standing;
    } else {
        stride_ += sample_.speed_mps * Simulation::step_sec;
        if (stride_ >= 0.75) {
            stride_ = std::fmod(stride_, 0.75);
            const bool fast = sprinting() && sample_.speed_mps > 2;
            if (sound_room())
                if (auto r = s.simulation.emit_sound({a.position, sample_.crouched ? 28. : fast ? 58. : 42.,
                        fast ? NoiseKind::FootstepSprint : NoiseKind::FootstepWalk}); !r) return r;
        }
    }
    a.flashlight = flashlight_;
    a.tablet_glow = tablet_;
    if (auto r = s.simulation.set_actor(a); !r) return r;
    if (opened_ && !vehicle_ && !router_.in_reach(s, opened_)) opened_ = {};

    // Session rejects a stale interior volume, so confirm its range here.
    const auto site = s.shelters.sites().find(site_);
    const bool inside = site != s.shelters.sites().end() &&
        std::hypot(a.position.x - site->second.position.x, a.position.y - site->second.position.y) <= 5;
    return s.tick(inside ? site_ : EntityId{});
}

Result SliceCoordinator::save() {
    return hooks_.save ? hooks_.save(*session_) : Result{IoError};
}

Result SliceCoordinator::load() {
    if (!hooks_.load) return {IoError};
    std::unique_ptr<Session> candidate;
    if (auto r = hooks_.load(candidate); !r) return r;
    if (!candidate || !candidate->simulation.actor() || candidate->simulation.actor()->id != slice_player ||
        !candidate->combat.patients().contains(slice_player)) return {InvalidSave};
    const auto rig = candidate->inventory.container(slice_rig);
    if (!rig || rig->kind != ContainerKind::PlayerRig) return {InvalidSave};
    session_ = std::move(candidate);
    adopt_session();
    return {};
}

SliceHud SliceCoordinator::hud() const {
    SliceHud out{devices_.active_device(), {}, health_readout(*session_, slice_player)};
    if (target_ && !vehicle_ && focus_ == UiFocus::Gameplay) {
        const auto offer = router_.offer(*session_, {slice_player, slice_rig}, target_);
        if (offer.verb != InteractionVerb::None) out.offer = offer;
    }
    return out;
}

BodycamStrain SliceCoordinator::strain() const {
    const auto it = session_->combat.patients().find(slice_player);
    return bodycam_strain(session_->physiology.inspect(),
                          it == session_->combat.patients().end() ? nullptr : &it->second);
}

bool SliceCoordinator::sprinting() const {
    return !vehicle_ && !sample_.crouched && input_.held(Action::Sprint) &&
           session_->physiology.inspect().fatigue < 0.95;
}

double SliceCoordinator::move_speed_mps() const {
    if (vehicle_) return 0;
    double speed = sample_.crouched ? 0.9 : sprinting() ? 4.5 : 1.8;
    speed *= session_->inventory.load(slice_rig)->movement_multiplier(comfortable_grams);
    if (const auto it = session_->combat.patients().find(slice_player); it != session_->combat.patients().end())
        for (auto leg : {BodyZone::LeftLeg, BodyZone::RightLeg}) {
            const auto& wound = it->second.zones[static_cast<unsigned>(leg)];
            if (wound.fractured) speed *= wound.splinted ? leg_splinted : leg_fractured;
        }
    return speed;
}

} // namespace survival_core
