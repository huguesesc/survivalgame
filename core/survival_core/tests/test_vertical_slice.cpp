#include "check.hpp"
#include "survival_core/slice.hpp"
#include "survival_persistence/atomic_save.hpp"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <limits>

using namespace survival_core;
namespace fs = std::filesystem;
using enum InputDevice;

namespace {
constexpr EntityId home{1000}, boards{1001}, door{1002}, bench{1003}, crate{1004}, pantry{1005},
    tap{1006}, clinic{1007}, truck{1008}, bike{1009}, distant{1010};

SliceSeed scene() {
    using enum InteractableKind;
    auto seed = starter_seed();
    Placement power{.id = home, .kind = ShelterPower};
    power.shelter = {ShelterKind::OccupiedBuilding, {}, {}, 12, 1, 2, {500, 2, 1, true, true}};
    Placement car{.id = truck, .kind = Vehicle, .position = {1, 0}};
    car.vehicle = VehicleKind::CombustionUtility;
    car.vehicle_energy = 5;
    seed.placements = {power, {.id = boards, .kind = Barricade, .site = home},
        {.id = door, .kind = Door, .blocked_by = boards}, {.id = bench, .kind = Workbench, .site = home},
        {.id = crate, .kind = LootContainer, .stock = {{"plank", 12}, {"fuel", 2}, {"ammo", 60}}},
        {.id = pantry, .kind = LootContainer, .site = home, .stock = {{"cooked_food", 2}}},
        {.id = tap, .kind = WaterStation, .stock = {{"water", 2}}},
        {.id = clinic, .kind = MedicalStation, .stock = {{"tourniquet", 1}, {"bandage", 1}}},
        car, {.id = bike, .kind = Vehicle},
        {.id = distant, .kind = LootContainer, .position = {50, 0}, .stock = {{"water", 1}}}};
    return seed;
}

struct Rig {
    std::unique_ptr<SliceCoordinator> slice;
    explicit Rig(PersistenceHooks hooks = {}) { CHECK(SliceCoordinator::create(scene(), hooks, slice)); }
    SliceCoordinator* operator->() const { return slice.get(); }
    Result tap_button(Action action, InputDevice device = KeyboardMouse) const {
        const auto r = slice->button(device, action, true);
        (void)slice->button(device, action, false);
        return r;
    }
    bool reload() const { // Reloading takes time since Package 16.
        if (!tap_button(Action::Reload)) return false;
        while (slice->session().weapons.handling()) run(1);
        return slice->weapon().state.chambered;
    }
    Result use(EntityId id) const { slice->set_target(id); return tap_button(Action::Interact); }
    void run(unsigned count) const {
        for (unsigned i = 0; i < count; ++i) CHECK(slice->advance(Simulation::step_sec).steps == 1);
    }
    const PhysicalInventory& items() const { return slice->session().inventory.physical(); }
    Quantity total(std::string_view name) const {
        Quantity sum = 0;
        for (const auto& [id, item] : items().items) if (item.definition == name) sum += item.count;
        return sum;
    }
    std::string bytes() const { return SessionSnapshot::save(slice->session()); }
};

// Setup that needs a wounded or tired player goes through a loaded session.
Rig with_session(const std::function<void(Session&)>& edit) {
    Rig rig({{}, [&edit](std::unique_ptr<Session>& out) {
        auto r = build_session(scene(), out);
        if (r) edit(*out);
        return r;
    }});
    CHECK(rig->load());
    return rig;
}

void test_seed_validation() {
    using enum InteractableKind;
    std::unique_ptr<Session> out;
    const auto rejects = [&](Placement p) {
        auto seed = scene();
        seed.placements.push_back(std::move(p));
        CHECK(!build_session(std::move(seed), out) && !out);
    };
    rejects({.id = {5}, .kind = LootContainer});                    // Reserved low ID.
    rejects({.id = crate, .kind = Door});                           // Duplicate ID.
    rejects({.id = {2000}, .kind = Barricade});                     // No shelter.
    rejects({.id = {2000}, .kind = LootContainer, .site = crate});  // Not a shelter.
    rejects({.id = {2000}, .kind = Door, .blocked_by = crate});     // Not a barricade.
    rejects({.id = {2000}, .kind = Vehicle, .stock = {{"water", 1}}});
    rejects({.id = {2000}, .kind = LootContainer, .stock = {{"unknown", 1}}});
    rejects({.id = {2000}, .kind = LootContainer, .stock = {{"water", ~0ULL}}});
    rejects({.id = {2000}, .kind = LootContainer, .reach_m = std::nan("")});
    auto seed = scene();
    seed.inventory.containers.clear();
    seed.inventory.items.clear();
    seed.inventory.quick_slots.clear();
    CHECK(!build_session(seed, out));
}

void test_interactions() {
    Rig s;
    s->set_target({});
    CHECK(!s->hud().offer && !s.use({}) && !s.use({9999}));
    CHECK(!s.use(distant)); // Trace target outside reach.

    CHECK(s.use(door) && s->interactions().door_open(door));
    CHECK(s->hud().offer->verb == InteractionVerb::CloseDoor);
    CHECK(s.use(door) && !s->interactions().door_open(door));

    s->set_target(boards); // No carried plank yet.
    CHECK(s->hud().offer->verb == InteractionVerb::Fortify && !s->hud().offer->availability);
    CHECK(s.use(crate) && s->focus() == UiFocus::Inventory && !s->hud().offer);
    const auto plank = find_supply(s.items(), container_for(crate), "plank");
    const auto fuel = find_supply(s.items(), container_for(crate), "fuel");
    const auto revision = s->session().inventory.revision();
    CHECK(s->submit(Transfer{plank, container_for(crate), slice_rig}, revision));
    CHECK(!s->submit(Transfer{fuel, container_for(crate), slice_rig}, revision)); // Stale view.
    CHECK(s->submit(Transfer{fuel, container_for(crate), {2}}, revision + 1));
    CHECK(!s->submit(Transfer{plank, slice_rig, container_for(distant)}, revision + 2));
    CHECK(!s->submit(Transfer{plank, slice_rig, container_for(tap)}, revision + 2)); // In reach, not opened.
    CHECK(!s->submit(ConsumeOne{plank}, revision + 2));
    CHECK(!s->submit(RegisterCargo{{77}, {770}, {771}, {}, {}}, revision + 2));
    CHECK(s->submit(Drop{plank, slice_rig, container_for(crate)}, revision + 2));
    CHECK(s->submit(Transfer{plank, container_for(crate), slice_rig}, revision + 3));
    CHECK(s.tap_button(Action::ToggleInventory) && s->focus() == UiFocus::Gameplay);
    CHECK(!s->submit(Transfer{plank, slice_rig, container_for(crate)}, revision + 4)); // Closed again.

    CHECK(s.use(boards) && s.total("plank") == 11 && !s.use(boards));
    s->set_site(home);
    s.run(600);
    CHECK(s->session().shelters.sites().at(home).openings.at(boards).durability == 100);
    CHECK(!s.use(door)); // Boards hold it shut.
    CHECK(s.use(bench));
    CHECK(s.use(home) && s.total("fuel") == 1 && !s.use(home));

    CHECK(s->session().physiology.inspect().thirst > 0);
    CHECK(s.use(tap) && s.total("water") == 3 && s->session().physiology.inspect().thirst == 0);
    CHECK(s.use(tap).error == ErrorCode::Conflict && s.total("water") == 3);
    CHECK(!s.use(clinic)); // Healthy.

    // Walking off closes external storage without closing the inventory.
    CHECK(s.use(pantry) && s->inventory().physical.panels.back().id == container_for(home));
    CHECK(s->observe({{20, 0}, 0, false}));
    s.run(1);
    CHECK(s->focus() == UiFocus::Inventory && s->inventory().physical.panels.back().id != container_for(home));
}

void test_unified_inventory() {
    Rig s;
    CHECK(s.use(crate));
    s->set_site(home);
    s->set_tablet_power(100);
    const auto powered = s->inventory();
    s->set_tablet_power(0);
    const auto dead = s->inventory();
    CHECK(powered.physical == dead.physical); // D-021
    CHECK(powered.physical.panels.size() == 4 && powered.physical.quick_slots[0] == ItemId{2});
    CHECK(powered.physical.panels[0].id == slice_rig && powered.physical.panels[3].id == container_for(crate));
    for (std::size_t i = 0; i < dead.telemetry.size(); ++i) {
        CHECK(dead.telemetry[i].kind == powered.telemetry[i].kind && !dead.telemetry[i].value);
        CHECK(powered.telemetry[i].value.has_value() == (powered.telemetry[i].kind != Telemetry::VehicleEnergy));
    }
    CHECK(s.tap_button(Action::ToggleTablet).error == ErrorCode::Exhausted);
    // Every essential action succeeds with a dead tablet (K07).
    const auto rev = [&] { return s->session().inventory.revision(); };
    const auto plank = find_supply(s.items(), container_for(crate), "plank");
    CHECK(s->submit(Transfer{plank, container_for(crate), slice_rig}, rev()));
    CHECK(s->submit(Unequip{slice_rig, 4}, rev()));
    CHECK(s->submit(Equip{slice_rig, 4, plank}, rev()));
    CHECK(s->submit(Split{plank, 3}, rev()));
    const auto part = ItemId{s->session().inventory.next_item_id().value - 1};
    CHECK(s->submit(Merge{part, plank}, rev()));
    CHECK(s->submit(Drop{plank, slice_rig, container_for(crate)}, rev()));
    CHECK(!s->use_item({5}, rev()) && !s->use_item({5}, rev() + 1)); // Not thirsty, then stale.

    // Text entry swallows shortcuts and returns to the same view.
    s->set_text_entry(true);
    CHECK(s.tap_button(Action::ToggleInventory) && s->focus() == UiFocus::TextEntry);
    s->set_text_entry(false);
    CHECK(s->focus() == UiFocus::Inventory);
    CHECK(s->axes(KeyboardMouse, false, 1, 1)[0].value == 0);
    CHECK(s.tap_button(Action::PrimaryAction) && s.total("ammo") == 84);
    CHECK(s.tap_button(Action::ToggleInventory, Gamepad));
    s->set_text_entry(true);
    CHECK(s->focus() == UiFocus::Gameplay);
}

void test_weapon_has_no_outcome_feedback(CameraMode mode) { // D-008 holds in both perspectives.
    Rig hit, miss;
    for (auto* s : {&hit, &miss}) {
        if (mode == CameraMode::ThirdPersonChase) CHECK(s->tap_button(Action::TogglePerspective));
        CHECK((*s)->perspective() == mode);
        CHECK(s->tap_button(Action::PrimaryAction).error == ErrorCode::Exhausted);
        CHECK(s->reload() && s->total("ammo") == 84);
        CHECK(find_supply(s->items(), {3}, "ammo") && s->tap_button(Action::Reload).error == ErrorCode::Capacity);
    }
    CHECK(hit->set_aim(door, 5) && miss->set_aim({}, 5) && !hit->set_aim(door, -1));
    bool breached = false;
    for (int i = 0; i < 12; ++i) {
        CHECK(hit.tap_button(Action::PrimaryAction).error == miss.tap_button(Action::PrimaryAction).error);
        const auto a = hit->hud(), b = miss->hud();
        CHECK(a.health == b.health && a.offer.has_value() == b.offer.has_value() && a.glyphs == b.glyphs);
        CHECK(hit->inventory().physical == miss->inventory().physical);
        CHECK(hit->strain().tremor == miss->strain().tremor);
        breached |= hit->session().combat.components().at(door).state() == ComponentState::Breached;
        hit.run(1);
        miss.run(1);
    }
    CHECK(breached && miss->session().combat.components().at(door).state() == ComponentState::Intact);
    CHECK(hit.total("ammo") == 72 && hit.tap_button(Action::PrimaryAction).error == ErrorCode::Exhausted);
    CHECK(!hit.use(door)); // Breached. Nothing left to open.
    CHECK(hit.reload() && hit.tap_button(Action::PrimaryAction));
    CHECK(hit.tap_button(Action::Reload).error == ErrorCode::NotFound); // Pockets are empty.
    CHECK(hit.use(crate));
    CHECK(hit->submit(Transfer{find_supply(hit.items(), container_for(crate), "ammo"), container_for(crate), {2}},
                      hit->session().inventory.revision()));
    CHECK(hit.tap_button(Action::ToggleInventory));
    CHECK(hit.reload()); // Merge into a partial load.
    CHECK(hit.items().items.at(find_supply(hit.items(), {3}, "ammo")).count == 12 && hit.total("ammo") == 71);
    // A held trigger repeated each frame fires once.
    for (int i = 0; i < 5; ++i) CHECK(hit->button(Gamepad, Action::PrimaryAction, true));
    CHECK(hit.total("ammo") == 70);
}

void test_sound_queue_cannot_stall() {
    auto s = with_session([](Session& w) {
        CHECK(w.shelters.refuel(home, find_supply(w.inventory.physical(), container_for(crate), "fuel"),
                                 w.inventory.revision()));
    });
    CHECK(s.reload());
    unsigned accepted = 0;
    for (int i = 0; i < 400; ++i) accepted += bool(s.use(door));
    CHECK(accepted == Simulation::max_noises - 1); // One slot stays reserved for the generator.
    CHECK(s.tap_button(Action::PrimaryAction).error == ErrorCode::Capacity && s.total("ammo") == 84);
    s.run(1);
    CHECK(s.use(door) && s.tap_button(Action::PrimaryAction));
}

void test_healing() {
    auto s = with_session([](Session& w) {
        CHECK(w.combat.wound(slice_player, BodyZone::LeftLeg, {50, 60}));
        CHECK(w.combat.wound(slice_player, BodyZone::Torso, {50, 20}));
    });
    CHECK(s->hud().health.bleeding && s->hud().health.fractured && s->strain().tremor > 0);
    const double hurt = s->move_speed_mps();
    CHECK(hurt < 1.8 * 0.61);
    CHECK(s.use(clinic) && s.total("tourniquet") == 0); // Worst limb first.
    CHECK(s->session().combat.patients().at(slice_player).zones[4].bleeding_per_second == 0);
    CHECK(s.tap_button(Action::QuickHeal, Gamepad) && s.total("bandage") == 2);
    CHECK(!s->hud().health.bleeding);
    CHECK(!s.tap_button(Action::QuickHeal) && !s.tap_button(Action::QuickSlot2) && s.total("bandage") == 2);
}

void test_movement_and_noise() {
    Rig s;
    CHECK(s->move_speed_mps() == 1.8);
    CHECK(s->button(Gamepad, Action::Sprint, true) && s->sprinting() && s->move_speed_mps() == 4.5);
    CHECK(s.tap_button(Action::ToggleInventory) && !s->sprinting());
    CHECK(s.tap_button(Action::ToggleInventory) && !s->sprinting()); // Needs a fresh press.
    CHECK(s->button(Gamepad, Action::Sprint, false) && s->button(Gamepad, Action::Sprint, true) && s->sprinting());
    CHECK(s.tap_button(Action::Crouch) && s->wants_crouch() && s->sprinting()); // Engine not crouched yet.
    CHECK(s->observe({{}, 0, true}) && !s->sprinting() && s->move_speed_mps() == 0.9);
    CHECK(!s->observe({{}, -1, false}) && !s->observe({{std::nan(""), 0}, 0, false}));

    const auto suspicion = [](bool fast, bool crouched) {
        auto seed = scene();
        InfectedAgent listener{};
        listener.id = {1};
        listener.position = listener.home_anchor = {0, 12};
        listener.heading = std::acos(-1.) / 2; // Facing away.
        listener.speed = 0;
        seed.agents = {listener};
        std::unique_ptr<SliceCoordinator> run;
        CHECK(SliceCoordinator::create(seed, {}, run));
        CHECK(run->button(KeyboardMouse, Action::Sprint, fast));
        for (int i = 0; i < 20; ++i) {
            CHECK(run->observe({{}, fast ? 4.5 : crouched ? 0.9 : 1.8, crouched}));
            CHECK(run->advance(Simulation::step_sec).result);
        }
        return run->session().simulation.agents().at({1}).suspicion;
    };
    CHECK(suspicion(true, false) > suspicion(false, false) && suspicion(false, true) == 0);
}

void test_vehicle() {
    Rig s;
    CHECK(!s.tap_button(Action::EnterExitVehicle));
    s->set_target(crate);
    CHECK(!s.tap_button(Action::EnterExitVehicle));
    CHECK(s.use(truck) && s->inventory().physical.panels.back().id == container_for(truck)); // Trunk on foot.
    CHECK(s.tap_button(Action::ToggleInventory));
    CHECK(s.tap_button(Action::EnterExitVehicle, Gamepad) && s->driving() == truck);
    CHECK(s->inventory().physical.panels.back().id == container_for(truck, 1)); // Cab while driving.
    CHECK(s->inventory().telemetry[5].value == 5. && s->move_speed_mps() == 0);
    CHECK(!s->observe({}) && !s.tap_button(Action::Interact) && !s.tap_button(Action::PrimaryAction));
    (void)s->axes(Gamepad, false, 0.5, 1);
    s.run(40);
    const auto& v = s->session().vehicles.vehicles().at(truck);
    CHECK(v.energy < 5 && v.heading > 0 && v.position.y > 0);
    CHECK(s->session().simulation.actor()->position == v.position);
    const auto parked = v.position;
    (void)s->axes(Gamepad, false, 0, 0);
    s.run(10);
    CHECK(v.position == parked);
    (void)s->axes(KeyboardMouse, false, 0, 1);
    s.run(3000); // The tank runs dry while the world keeps ticking.
    const auto empty = v.position;
    s.run(1);
    CHECK(v.position == empty);
    CHECK(s.tap_button(Action::EnterExitVehicle) && !s->driving());
    const auto out = s->session().simulation.actor()->position;
    CHECK(std::abs(std::hypot(out.x - empty.x, out.y - empty.y) - 1.5) < 1e-9);
    s->set_target(truck);
    CHECK(s->hud().offer->availability); // Reach follows the live vehicle pose.
}

void test_fixed_step() {
    Rig a, b;
    for (int i = 0; i < 600; ++i) (void)a->advance(1. / 60);
    for (int i = 0; i < 200; ++i) (void)b->advance(0.05);
    a.run(0);
    const double difference = a->session().simulation.clock().hour() - b->session().simulation.clock().hour();
    CHECK(std::abs(difference) < 1e-3);
    const auto before = a.bytes();
    CHECK(!a->advance(-1).result && !a->advance(std::nan("")).result && a.bytes() == before);
    Rig c;
    const auto hitch = c->advance(2.02);
    CHECK(hitch.steps == SliceCoordinator::max_steps_per_frame && std::abs(hitch.dropped_seconds - 1.75) < 1e-9);
    CHECK(c->advance(0.03).steps == 1); // The 20 ms remainder survives.
    c->set_site(home);
    CHECK(c->observe({{40, 0}, 0, false}) && c->advance(0.05).result); // A stale interior volume cannot stall.
}

void test_persistence() {
    const auto dir = fs::current_path() / ("slice-" + std::to_string(
        std::chrono::steady_clock::now().time_since_epoch().count()));
    CHECK(fs::create_directory(dir));
    const auto slot = dir / "slice.json";
    const PersistenceHooks hooks{
        [slot](Session& live) { return survival_persistence::save(slot, live); },
        [slot](std::unique_ptr<Session>& out) { return survival_persistence::load(slot, out); }};
    Rig bare;
    CHECK(bare.tap_button(Action::SaveSnapshot).error == ErrorCode::IoError);
    CHECK(bare->load().error == ErrorCode::IoError);

    Rig s(hooks);
    CHECK(s->load().error == ErrorCode::NotFound);
    CHECK(s.reload() && s.tap_button(Action::PrimaryAction) && s.use(door));
    CHECK(s.tap_button(Action::Reload)); // Several of the saves below land in the middle of this.
    for (int i = 0; i < 20; ++i) {
        CHECK(s->observe({{i * 0.1, 0}, 1, false}));
        s.run(3);
        CHECK(s.tap_button(Action::SaveSnapshot, i % 2 ? Gamepad : KeyboardMouse));
        Rig fresh(hooks); // A second host built from the same level data.
        CHECK(fresh->load() && fresh.bytes() == s.bytes());
        CHECK(fresh->inventory().physical == s->inventory().physical);
        fresh.run(2);
        CHECK(!fresh->interactions().door_open(door)); // Door pose is transient in schema 1.
    }
    CHECK(s->session().generation == 20);
    const auto saved = s.bytes();
    s.run(20);
    CHECK(s->button(KeyboardMouse, Action::Sprint, true));
    CHECK(s->load() && s.bytes() == saved && !s->sprinting() && !s->interactions().door_open(door));

    // A valid save from another game mode cannot replace the live session.
    Rig guarded({{}, [](std::unique_ptr<Session>& out) { out = std::make_unique<Session>(); return Result{}; }});
    const auto live = guarded.bytes();
    CHECK(guarded->load().error == ErrorCode::InvalidSave && guarded.bytes() == live);
    fs::remove_all(dir);
}

void test_perspective() { // D-025
    using enum CameraMode;
    Rig s, plain;
    CHECK(s->perspective() == FirstPersonBodycam);
    CHECK(s.tap_button(Action::TogglePerspective) && s->perspective() == ThirdPersonChase);
    CHECK(s.tap_button(Action::TogglePerspective, Gamepad) && s->perspective() == FirstPersonBodycam);
    for (int i = 0; i < 5; ++i) CHECK(s->button(Gamepad, Action::TogglePerspective, true)); // Held once.
    CHECK(s->perspective() == ThirdPersonChase && s->button(Gamepad, Action::TogglePerspective, false));

    CHECK(s.tap_button(Action::ToggleInventory) && s.tap_button(Action::TogglePerspective));
    CHECK(s->perspective() == ThirdPersonChase && s.tap_button(Action::ToggleInventory));

    // The view changes no rule, speed, reach or saved byte.
    s->set_target(crate);
    plain->set_target(crate);
    CHECK(s->hud().offer->availability.error == plain->hud().offer->availability.error);
    CHECK(s->move_speed_mps() == plain->move_speed_mps());
    s.run(40);
    plain.run(40);
    CHECK(s.bytes() == plain.bytes());

    // Seat changes and loads keep the player's choice.
    s->set_target(truck);
    CHECK(s.tap_button(Action::EnterExitVehicle) && s->perspective() == ThirdPersonChase);
    CHECK(s.tap_button(Action::TogglePerspective) && s->driving() == truck && s->perspective() == FirstPersonBodycam);
    Rig rig({{}, [](std::unique_ptr<Session>& out) { return build_session(scene(), out); }});
    CHECK(rig.tap_button(Action::TogglePerspective) && rig->load());
    CHECK(rig->perspective() == ThirdPersonChase);
}

void test_input_parity() {
    Rig keyboard, pad;
    using enum Action;
    for (auto action : {Crouch, Sprint, ToggleFlashlight, ToggleTablet, Reload, PrimaryAction, QuickSlot3,
                        QuickHeal, LeanLeft, Freelook, TogglePerspective, ToggleInventory, ToggleInventory})
        CHECK(keyboard.tap_button(action, KeyboardMouse).error == pad.tap_button(action, Gamepad).error);
    keyboard.run(5);
    pad.run(5);
    CHECK(keyboard.bytes() == pad.bytes());
}
} // namespace

int main() {
    test_seed_validation();
    test_interactions();
    test_unified_inventory();
    test_weapon_has_no_outcome_feedback(CameraMode::FirstPersonBodycam);
    test_weapon_has_no_outcome_feedback(CameraMode::ThirdPersonChase);
    test_perspective();
    test_sound_queue_cannot_stall();
    test_healing();
    test_movement_and_noise();
    test_vehicle();
    test_fixed_step();
    test_persistence();
    test_input_parity();
}
