#include "check.hpp"
#include "survival_core/json.hpp"
#include "survival_core/slice.hpp"

#include <cmath>
#include <functional>

using namespace survival_core;
using enum ErrorCode;

namespace {
constexpr ContainerId rig{1}, chamber{2}, crate{3};
constexpr ItemId weapon{1}, pocket{2};

// A session with one weapon in the rig, rounds beside it and every attachment in a crate.
std::unique_ptr<Session> armed(std::string_view definition, double condition = 1, Quantity spare = 60,
                               std::string_view ammo = {}) {
    const auto& model = *weapon_model(definition);
    PhysicalInventory inv;
    inv.definitions = world_items();
    inv.containers = {{rig, {ContainerKind::PlayerRig, 45000, 60000, 30}}, {chamber, weapon_container},
                      {crate, {ContainerKind::WorldContainer, 200000, 300000, 60}}};
    inv.items[weapon] = {std::string(definition), rig, 1, chamber, 0, condition};
    const std::string rounds(ammo.empty() ? caliber_profile(model.calibers[0]).ammo : ammo);
    const auto stack = inv.definitions.at(rounds).max_stack;
    std::uint64_t next = pocket.value;
    for (; spare; spare -= std::min(spare, stack)) inv.items[{next++}] = {rounds, rig, std::min(spare, stack)};
    next = 100;
    for (const auto& a : attachments()) inv.items[{next++}] = {std::string(a.definition), crate};
    auto s = std::make_unique<Session>();
    CHECK(InventoryWorld::create(std::move(inv), s->inventory));
    CHECK(s->simulation.set_actor({{1}, {}}) && s->combat.add_patient({1}));
    return s;
}
ItemId part(std::string_view name) {
    std::uint64_t id = 100;
    for (const auto& a : attachments()) {
        if (a.definition == name) return {id};
        ++id;
    }
    CHECK(false);
    return {};
}
Result attach(Session& s, std::string_view name) {
    const Transfer move{part(name), s.inventory.find_item(part(name))->location, chamber};
    if (!weapon_permits(s.inventory.physical(), move)) return {InvalidArgument};
    return s.inventory.submit(move, s.inventory.revision());
}
unsigned settle(Session& s) { // Steps until the hands are free.
    unsigned n = 0;
    for (; s.weapons.handling(); ++n) CHECK(s.tick() && n < 2000);
    return n;
}
Quantity total(const Session& s, std::string_view name) {
    Quantity n = 0;
    for (const auto& [id, item] : s.inventory.physical().items) if (item.definition == name) n += item.count;
    return n;
}
Shot shoot(Session& s, double grime = 0) {
    Shot shot;
    CHECK(s.weapons.fire(weapon, grime, {}, shot));
    return shot;
}

void test_flight() {
    for (const auto& c : calibers()) {
        CHECK(&caliber_profile(c.caliber) == &c && world_items().contains(std::string(c.ammo)));
        const auto muzzle = flight(c.caliber, 0);
        CHECK(muzzle.velocity_mps == c.muzzle_mps && muzzle.drop_m == 0 && muzzle.seconds == 0 && muzzle.supersonic);
        CHECK(std::abs(muzzle.projectile.energy() - c.penetration) < 1e-9 && muzzle.projectile.damage == c.damage);
        auto last = muzzle;
        for (double d = 10; d <= 800; d += 10) {
            const auto f = flight(c.caliber, d);
            CHECK(f.velocity_mps < last.velocity_mps && f.energy_j < last.energy_j && f.drop_m > last.drop_m);
            CHECK(f.seconds > last.seconds && f.projectile.damage < last.projectile.damage);
            // The closed form stays between vacuum at muzzle speed and free fall for the whole flight.
            CHECK(f.drop_m >= 4.905 * std::pow(d / c.muzzle_mps, 2) - 1e-9 && f.drop_m <= 4.905 * f.seconds * f.seconds + 1e-9);
            last = f;
        }
        // Compare with small integration steps of the same equations.
        double x = 0, y = 0, vx = c.muzzle_mps, vy = 0, h = 1e-5;
        while (x < 300) {
            x += vx * h;
            y += vy * h;
            vy += (9.81 - c.drag_per_m * vx * vy) * h;
            vx -= c.drag_per_m * vx * vx * h;
        }
        CHECK(std::abs(flight(c.caliber, x).drop_m - y) < 0.01 * y + 0.001);
        CHECK(flight(c.caliber, 50, 0.9).velocity_mps < flight(c.caliber, 50).velocity_mps);
    }
    using enum Caliber;
    CHECK(flight(Rifle308, 300).drop_m < flight(Rifle762x39, 300).drop_m && flight(Rifle762x39, 300).drop_m < flight(Pistol9x19, 300).drop_m);
    CHECK(!flight(Pistol9x19, 50).supersonic && flight(Rifle556x45, 300).supersonic);
    CHECK(pellets_on_target(Buckshot12, 5) == 9 && pellets_on_target(Buckshot12, 25) < 9 && pellets_on_target(Buckshot12, 25) > 1);
    CHECK(pellets_on_target(Buckshot12, 500) == 1 && pellets_on_target(Slug12, 500) == 1);
}

void test_penetration() {
    using enum Caliber;
    const auto passes = [](Caliber c, double distance, Material m, double thickness) {
        Impact out;
        CHECK(penetrate(flight(c, distance).projectile, 0, m, thickness, out));
        return out.penetrated();
    };
    CHECK(passes(Pistol9x19, 5, Material::Wood, 2) && !passes(Pistol9x19, 5, Material::Concrete, 2));
    CHECK(passes(Rifle308, 5, Material::Concrete, 2) && passes(Rifle762x39, 5, Material::SheetMetal, 5));
    CHECK(!passes(Pistol9x19, 5, Material::SheetMetal, 5) && !passes(Buckshot12, 5, Material::Stone, 1));
    CHECK(passes(Rifle556x45, 5, Material::Concrete, 2) && !passes(Rifle556x45, 300, Material::Concrete, 2)); // Range matters.

    const auto stopped = [](Caliber c, ArmorTier tier, double distance = 10) {
        const auto shot = flight(c, distance).projectile;
        const auto out = through_armor(shot, tier);
        CHECK(out.through.damage > 0 && out.through.damage <= shot.damage && out.through.velocity > 0);
        return out.stopped;
    };
    for (const auto& c : calibers()) {
        CHECK(!stopped(c.caliber, ArmorTier::None));
        CHECK(stopped(c.caliber, ArmorTier::HeavyPlate));
    }
    CHECK(stopped(Pistol9x19, ArmorTier::Soft) && stopped(Buckshot12, ArmorTier::Soft) && !stopped(Slug12, ArmorTier::Soft));
    CHECK(stopped(Rifle556x45, ArmorTier::Plate) && !stopped(Rifle762x39, ArmorTier::Plate) && !stopped(Rifle308, ArmorTier::Plate));
    // A stopped round still bruises, and the result is a legal wound.
    CombatWorld combat;
    CHECK(combat.add_patient({1}));
    CHECK(combat.wound({1}, BodyZone::Torso, through_armor(flight(Pistol9x19, 5).projectile, ArmorTier::Soft).through));
    const double bruise = combat.patients().at({1}).zones[1].trauma;
    CHECK(bruise > 0 && bruise < 10);
}

void test_ricochet() {
    const auto shot = flight(Caliber::Rifle762x39, 20).projectile;
    for (auto m : {Material::Wood, Material::Stone, Material::Concrete, Material::SheetMetal, Material::Glass}) {
        double last = 2;
        for (double angle = 0; angle <= 90; angle += 1) {
            const auto r = ricochet(shot, m, angle, 0);
            CHECK(r.chance <= last && r.chance >= 0 && r.chance < 1);
            CHECK(r.deflected == (r.chance > 0)); // The lowest roll always follows the chance.
            if (r.deflected) CHECK(r.exit_degrees <= angle && r.residual.energy() < shot.energy() && r.residual.damage < shot.damage);
            last = r.chance;
        }
        CHECK(last == 0);
    }
    CHECK(ricochet(shot, Material::SheetMetal, 5, 0).chance > ricochet(shot, Material::Wood, 5, 0).chance);
    const auto a = ricochet(shot, Material::Stone, 5, 0.3), b = ricochet(shot, Material::Stone, 5, 0.3);
    CHECK(a.deflected && a.exit_degrees == b.exit_degrees && a.residual.velocity == b.residual.velocity);
    SplitMix64 random(4);
    unsigned skips = 0;
    for (int i = 0; i < 10000; ++i) skips += ricochet(shot, Material::Stone, 5, random.unit()).deflected;
    CHECK(std::abs(skips / 10000. - a.chance) < 0.02);
    for (double bad : {-1., 91., std::nan("")}) CHECK(!ricochet(shot, Material::Stone, bad, 0).deflected);
    CHECK(!ricochet(shot, Material::Stone, 5, 1).deflected);
}

void test_near_miss() {
    using enum Caliber;
    double last = 2;
    for (double miss = 0; miss < near_miss_m; miss += 0.25) {
        const auto n = near_miss(Rifle308, flight(Rifle308, 50), miss);
        CHECK(n.impulse < last && n.impulse > 0 && n.crack);
        last = n.impulse;
    }
    CHECK(near_miss(Rifle308, flight(Rifle308, 50), near_miss_m).impulse == 0);
    const auto slow = near_miss(Pistol9x19, flight(Pistol9x19, 60), 1), fast = near_miss(Rifle556x45, flight(Rifle556x45, 60), 1);
    CHECK(!slow.crack && fast.crack && fast.impulse > slow.impulse);
    CHECK(near_miss_sound(slow, {}).source_db < near_miss_sound(fast, {}).source_db);
    CHECK(suppression_feel(0).tremor == 0 && suppression_feel(0).low_pass_hz == 20000);
    CHECK(suppression_feel(1).low_pass_hz < suppression_feel(0.5).low_pass_hz && suppression_feel(5).tremor <= 1);
}

void test_attachments() {
    auto s = armed("carbine");
    const auto bare = s->weapons.stats(weapon);
    CHECK(bare.capacity == 30 && bare.magnification == 1 && !bare.suppressed && bare.weight_grams == 3000);
    const auto carried = s->inventory.load(rig)->weight_grams;
    for (const char* name : {"scope_4x", "suppressor", "extended_magazine", "foregrip"}) CHECK(attach(*s, name));
    const auto kitted = s->weapons.stats(weapon);
    CHECK(kitted.magnification == 4 && kitted.suppressed && kitted.capacity == 45 && !kitted.light);
    CHECK(kitted.dispersion_mrad < bare.dispersion_mrad && kitted.recoil_degrees < bare.recoil_degrees);
    CHECK(kitted.reload_scale > 1 && kitted.fouling_scale > 1 && kitted.velocity_scale < 1);
    CHECK(kitted.weight_grams == 4100 && s->inventory.load(rig)->weight_grams == carried + 1100); // M2 bills the weight.
    // One per slot. Nothing else fits, and a tube-fed shotgun takes no magazine.
    for (const char* name : {"red_dot", "compensator", "weapon_light"}) CHECK(attach(*s, name).error == InvalidArgument);
    CHECK(!weapon_permits(s->inventory.physical(), Transfer{pocket, rig, chamber}));
    auto shotgun = armed("shotgun");
    CHECK(attach(*shotgun, "extended_magazine").error == InvalidArgument && attach(*shotgun, "weapon_light"));
    CHECK(shotgun->weapons.stats(weapon).light);

    // Rounds only come out by hand, never in, and an overfull magazine stays put.
    CHECK(s->weapons.reload(weapon, rig));
    settle(*s);
    CHECK(s->weapons.rounds(weapon) == 45 && total(*s, "ammo_556x45") == 60);
    CHECK(!weapon_permits(s->inventory.physical(), Transfer{part("extended_magazine"), chamber, crate}));
    CHECK(weapon_permits(s->inventory.physical(), Transfer{part("suppressor"), chamber, crate}));
    const auto loaded = find_supply(s->inventory.physical(), chamber, "ammo_556x45");
    CHECK(!weapon_permits(s->inventory.physical(), Merge{pocket, loaded}) && !weapon_permits(s->inventory.physical(), Split{loaded, 1}));
    CHECK(weapon_permits(s->inventory.physical(), Transfer{loaded, chamber, rig}));
    CHECK(s->inventory.transfer_item(loaded, chamber, rig));
    CHECK(!s->weapons.state(weapon).chambered && weapon_permits(s->inventory.physical(), Transfer{part("extended_magazine"), chamber, crate}));
    // The shared player rule applies it to solo and co-op alike.
    CHECK(!player_may(s->inventory, Transfer{pocket, rig, chamber}, rig, [](ContainerId) { return true; }));
    CHECK(player_may(s->inventory, Transfer{part("red_dot"), crate, rig}, rig, [](ContainerId) { return true; }));
}

void test_sound_signature() {
    const auto heard_at = [](std::string_view gun, bool quiet) {
        auto s = armed(gun);
        if (quiet) CHECK(attach(*s, "suppressor"));
        CHECK(s->weapons.reload(weapon, rig));
        settle(*s);
        const auto shot = shoot(*s);
        CHECK(shot.sound.kind == (quiet ? AudioEventKind::ShotSuppressed : AudioEventKind::ShotUnsuppressed));
        CHECK(shot.sound.attention == NoiseKind::Gunshot);
        return shot.sound.source_db;
    };
    // The sidearm keeps the catalogue levels exactly.
    CHECK(heard_at("sidearm", false) == audio_profile(AudioEventKind::ShotUnsuppressed).source_db);
    CHECK(heard_at("sidearm", true) == audio_profile(AudioEventKind::ShotSuppressed).source_db);
    CHECK(heard_at("hunting_rifle", false) > heard_at("carbine", false) && heard_at("carbine", false) > heard_at("sidearm", false));
    // A distant group hears one shot and not the other.
    const auto attracted = [&](bool quiet) {
        auto s = armed("carbine");
        if (quiet) CHECK(attach(*s, "suppressor"));
        CHECK(s->director.start(7, 3000) && s->director.add_cluster({900, 0}, 4) && s->weapons.reload(weapon, rig));
        settle(*s);
        CHECK(emit(s->simulation, shoot(*s).sound) && s->tick());
        return s->director.clusters().begin()->second.interest > 0;
    };
    CHECK(attracted(false) && !attracted(true));
}

void test_reload_states() {
    auto s = armed("sidearm", 1, 40);
    auto& w = s->weapons;
    Shot shot;
    CHECK(w.fire(weapon, 0, {}, shot).error == Exhausted && w.clear(weapon, rig, ClearAction::TapRack).error == Conflict);
    CHECK(w.reload({99}, rig).error == NotFound && w.reload(pocket, rig).error == NotFound && w.reload(weapon, crate).error == Conflict);

    CHECK(w.reload(weapon, rig) && w.handling()->dry && w.handling()->step == HandlingStep::RemoveMagazine);
    CHECK(w.reload(weapon, rig).error == Conflict && w.fire(weapon, 0, {}, shot).error == Conflict);
    std::vector<HandlingStep> seen;
    unsigned dry = 0;
    for (; w.handling(); ++dry) {
        if (seen.empty() || seen.back() != w.handling()->step) seen.push_back(w.handling()->step);
        const auto view = w.inspect(weapon);
        CHECK(view.step == seen.back() && view.progress >= 0 && view.progress < 1);
        CHECK(s->tick());
    }
    using enum HandlingStep;
    CHECK(seen == std::vector{RemoveMagazine, InsertMagazine, ChargeBolt});
    CHECK(w.rounds(weapon) == 12 && w.state(weapon).chambered && w.reload(weapon, rig).error == Capacity);

    for (int i = 0; i < 5; ++i) shoot(*s);
    CHECK(w.rounds(weapon) == 7 && w.reload(weapon, rig) && !w.handling()->dry);
    const auto tactical = settle(*s);
    CHECK(tactical < dry && dry - tactical == 12 && w.rounds(weapon) == 12 && total(*s, "ammo") == 35);

    // Interrupted before the magazine goes in: nothing moved. After it: loaded but not chambered.
    while (w.rounds(weapon)) shoot(*s);
    CHECK(!w.state(weapon).chambered && w.reload(weapon, rig) && s->tick());
    w.cancel();
    CHECK(w.rounds(weapon) == 0 && total(*s, "ammo") == 23 && w.reload(weapon, rig));
    while (w.handling()->step != ChargeBolt) CHECK(s->tick());
    w.cancel();
    CHECK(w.rounds(weapon) == 12 && w.fire(weapon, 0, {}, shot).error == Conflict);
    CHECK(w.clear(weapon, rig, ClearAction::TapRack));
    settle(*s);
    shoot(*s);
    // Handing the weapon over stops the work.
    CHECK(w.reload(weapon, rig) && s->inventory.transfer_item(weapon, rig, crate) && s->tick() && !w.handling());
    CHECK(total(*s, "ammo") == 22);
}

void test_single_rounds_and_actions() {
    auto s = armed("shotgun", 1, 20);
    auto& w = s->weapons;
    CHECK(w.reload(weapon, rig));
    settle(*s);
    CHECK(w.rounds(weapon) == 6 && w.state(weapon).chambered);
    const auto shot = shoot(*s);
    CHECK(shot.offsets_mrad.size() == 9 && shot.caliber == Caliber::Buckshot12);
    Shot next;
    CHECK(w.handling()->step == HandlingStep::CycleAction && w.fire(weapon, 0, {}, next).error == Conflict);
    CHECK(settle(*s) == 12);
    shoot(*s);
    settle(*s);
    shoot(*s);
    settle(*s);
    // Topping up can be broken off by firing.
    CHECK(w.rounds(weapon) == 3 && w.reload(weapon, rig));
    while (w.rounds(weapon) < 4) CHECK(s->tick());
    CHECK(w.handling() && w.handling()->step == HandlingStep::InsertRound);
    shoot(*s);
    settle(*s);
    CHECK(w.rounds(weapon) == 3 && total(*s, "ammo_12ga_buck") == 16);

    auto slugs = armed("shotgun", 1, 5, "ammo_12ga_slug");
    CHECK(slugs->weapons.reload(weapon, rig));
    settle(*slugs);
    CHECK(slugs->weapons.rounds(weapon) == 5 && shoot(*slugs).caliber == Caliber::Slug12);
}

void test_malfunctions() {
    CHECK(jam_chance(1, 0, 1, 1) == 0 && jam_chance(0.95, 0.2, 1, 1) == 0); // Looked after, even in rain.
    CHECK(jam_chance(0.3, 0, 0, 1) > 0 && jam_chance(0.3, 0, 1, 1) > jam_chance(0.3, 0, 0, 1));
    CHECK(jam_chance(0.3, 0.8, 0, 1) > jam_chance(0.3, 0, 0, 1) && jam_chance(0, 1, 1, 100) == 0.35);
    Climate storm{10, 12, 1, 0};
    CHECK(weapon_grime(storm, 1, false) == 1 && weapon_grime(storm, 1, true) == 0 && weapon_grime({20, 2, 0, 1}, 0, false) == 0);

    // A neglected weapon, fired until every kind of jam has been seen and cleared the right way.
    auto s = armed("sidearm", 0.05, 1200);
    auto& w = s->weapons;
    std::map<Jam, unsigned> jams;
    unsigned shots = 0;
    Shot shot;
    while (s->weapons.reload(weapon, rig) || w.rounds(weapon)) {
        settle(*s);
        const auto jam = w.state(weapon).jam;
        if (jam == Jam::None) {
            if (!w.state(weapon).chambered) break;
            shoot(*s);
            ++shots;
            continue;
        }
        ++jams[jam];
        const auto rounds = w.rounds(weapon);
        CHECK(!w.state(weapon).chambered && w.fire(weapon, 0, {}, shot).error == Conflict);
        CHECK(w.reload(weapon, rig).error == Conflict);
        CHECK(w.clear(weapon, rig, ClearAction::TapRack));
        const auto quick = settle(*s);
        CHECK((w.state(weapon).jam == Jam::None) == (jam != Jam::DoubleFeed));
        if (jam == Jam::DoubleFeed) {
            CHECK(w.clear(weapon, rig, ClearAction::StripAndClear));
            CHECK(settle(*s) > quick && w.state(weapon).jam == Jam::None);
        }
        CHECK(w.rounds(weapon) == rounds && w.state(weapon).chambered == (rounds > 0)); // Clearing loses nothing.
    }
    CHECK(shots == 1200 && total(*s, "ammo") == 0);
    CHECK(jams[Jam::FailureToFeed] && jams[Jam::Stovepipe] && jams[Jam::DoubleFeed]);
    const auto sum = jams[Jam::FailureToFeed] + jams[Jam::Stovepipe] + jams[Jam::DoubleFeed];
    CHECK(sum > 1200 * jam_chance(0.05, 0, 0, 1) * 0.7 && sum < 1200 * jam_chance(0, 1, 0, 1) * 1.3);
    CHECK(w.state(weapon).fouling == 1 && s->inventory.find_item(weapon)->condition == 0);
    std::cout << "worn sidearm: " << sum << " jams in " << shots << " shots\n";

    // A sound weapon cleaned every 30 shots in wet weather never jams for 200 rounds.
    auto good = armed("sidearm", 1, 200);
    unsigned fired = 0;
    while (good->weapons.reload(weapon, rig)) {
        settle(*good);
        while (good->weapons.rounds(weapon)) {
            shoot(*good, 0.5);
            CHECK(good->weapons.state(weapon).jam == Jam::None);
            if (++fired % 30 == 0) good->weapons.cleaned(weapon);
        }
    }
    CHECK(fired == 200);
}

void test_cleaning_recipe() {
    auto s = armed("carbine");
    CHECK(s->weapons.reload(weapon, rig));
    settle(*s);
    shoot(*s, 1);
    CHECK(s->weapons.state(weapon).fouling > 0);
    const CraftRequest clean{RecipeId::CleanWeapon, rig, {}, weapon};
    CHECK(s->crafting.can_craft(clean, s->workshop()).error == NotFound); // Right target, no cloth.
    PhysicalInventory inv = s->inventory.physical();
    inv.items[{200}] = {"cloth", rig, 2};
    inv.items[{201}] = {"cleaning_kit", rig};
    CHECK(InventoryWorld::create(std::move(inv), s->inventory));
    CHECK(s->crafting.start(clean, s->workshop()));
    while (s->crafting.job()) CHECK(s->tick());
    CHECK(s->crafting.last_outcome() && s->weapons.state(weapon).fouling == 0);
    CHECK(s->inventory.find_item(weapon)->condition == 1);
    CHECK(s->crafting.can_craft(clean, s->workshop()).error == Conflict); // Already clean.
}

// Save at every kind of moment, then continue both copies through more shots, jams and reloads.
void test_save_round_trip() {
    auto s = armed("sidearm", 0.05, 600);
    CHECK(attach(*s, "suppressor") && attach(*s, "red_dot"));
    unsigned jammed = 0, busy = 0;
    for (int i = 0; i < 400; ++i) {
        const auto bytes = SessionSnapshot::save(*s);
        std::unique_ptr<Session> copy;
        CHECK(SessionSnapshot::load(bytes, copy) && SessionSnapshot::save(*copy) == bytes);
        const auto view = s->weapons.inspect(weapon), other = copy->weapons.inspect(weapon);
        CHECK(view.state.jam == other.state.jam && view.stats.shot_db == other.stats.shot_db && other.stats.suppressed);
        jammed += view.state.jam != Jam::None;
        busy += view.step != HandlingStep::None;
        for (auto* w : {s.get(), copy.get()}) {
            Shot shot;
            if (!w->weapons.fire(weapon, 0.3, {}, shot) && !w->weapons.clear(weapon, rig, ClearAction::StripAndClear))
                (void)w->weapons.reload(weapon, rig);
            for (int k = 0; k < 7; ++k) CHECK(w->tick());
        }
        CHECK(SessionSnapshot::save(*copy) == SessionSnapshot::save(*s));
        if (i % 2) s = std::move(copy); // Generations of reloads must not drift either.
    }
    CHECK(jammed > 0 && busy > 0);

    // Damaged weapon data is refused.
    const auto good = WeaponSave::save(s->weapons);
    const auto rejects = [&](const std::function<void(json::Object&)>& edit) {
        auto root = json::parse(good).as<json::Object>();
        edit(root);
        WeaponWorld out(s->inventory);
        return WeaponSave::load(json::serialize(root), out).error;
    };
    const auto entry = [](json::Value id, double fouling, unsigned jam) {
        return json::Array{json::Object{{"id", id}, {"chambered", true}, {"fouling", fouling}, {"jam", jam}}};
    };
    CHECK(rejects([](auto&) {}) == Ok);
    CHECK(rejects([](auto& r) { r["schema_version"] = 2; }) == UnsupportedVersion);
    CHECK(rejects([](auto& r) { r["inventory_revision"] = 0; }) == InvalidSave);
    CHECK(rejects([&](auto& r) { r["weapons"] = entry(1, 1.5, 0); }) == InvalidSave);
    CHECK(rejects([&](auto& r) { r["weapons"] = entry(1, 0.5, 4); }) == InvalidSave);
    CHECK(rejects([&](auto& r) { r["weapons"] = entry(1, 0.5, 1); }) == InvalidSave);  // Jammed yet chambered.
    CHECK(rejects([&](auto& r) { r["weapons"] = entry(2, 0.5, 0); }) == InvalidSave);  // Not a weapon.
    CHECK(rejects([](auto& r) { r["handling"] = json::Object{{"weapon", 1}, {"rig", 1}, {"step", 2}, {"remaining", 9},
                                                             {"total", 3}, {"dry", false}}; }) == InvalidSave);
}

void test_slice_controls() {
    const auto play = [](InputDevice device) {
        auto seed = starter_seed();
        seed.inventory.items.at({2}).condition = 0;
        seed.inventory.items.at({3}).count = 50;
        std::unique_ptr<SliceCoordinator> slice;
        CHECK(SliceCoordinator::create(std::move(seed), {}, slice));
        CHECK(slice->weapon().weapon == ItemId{2} && slice->weapon().rounds == 0);
        unsigned jams = 0;
        const auto tap = [&](Action action) {
            const auto r = slice->button(device, action, true);
            (void)slice->button(device, action, false);
            return r;
        };
        // Two buttons are enough to fire, clear and reload until the pockets are empty.
        for (int i = 0; i < 4000; ++i) {
            jams += slice->weapon().state.jam != Jam::None && slice->weapon().step == HandlingStep::None;
            if (!tap(Action::PrimaryAction)) (void)tap(Action::Reload);
            CHECK(slice->advance(Simulation::step_sec).result);
        }
        CHECK(jams > 0 && slice->weapon().rounds == 0 && !find_supply(slice->session().inventory.physical(), slice_rig, "ammo"));
        return SessionSnapshot::save(slice->session());
    };
    CHECK(play(InputDevice::KeyboardMouse) == play(InputDevice::Gamepad)); // D-003
}
} // namespace

int main() {
    test_flight();
    test_penetration();
    test_ricochet();
    test_near_miss();
    test_attachments();
    test_sound_signature();
    test_reload_states();
    test_single_rounds_and_actions();
    test_malfunctions();
    test_cleaning_recipe();
    test_save_round_trip();
    test_slice_controls();
    // Tables for the design notes.
    std::cout << "caliber distance_m velocity_mps energy_j drop_cm damage penetration supersonic pellets\n";
    for (const auto& c : calibers())
        for (double d : {0., 25., 50., 100., 200., 300.}) {
            const auto f = flight(c.caliber, d);
            std::cout << c.name << ' ' << d << ' ' << std::lround(f.velocity_mps) << ' ' << std::lround(f.energy_j) << ' '
                      << std::lround(f.drop_m * 1000) / 10. << ' ' << std::lround(f.projectile.damage) << ' '
                      << std::lround(f.projectile.energy()) << ' ' << f.supersonic << ' ' << pellets_on_target(c.caliber, d) << '\n';
        }
    std::cout << "caliber loud_m suppressed_m (distant group, still air)\n";
    for (const auto& c : calibers())
        std::cout << c.name << ' ' << std::lround(audible_radius_m(130 + c.shot_db, 0, 0, DirectorWorld::hearing_db)) << ' '
                  << std::lround(audible_radius_m(98 + c.shot_db, 0, 0, DirectorWorld::hearing_db)) << '\n';
}
