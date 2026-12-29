#include "check.hpp"
#include "soak_24h.hpp"
#include "survival_core/json.hpp"
#include "survival_core/replication.hpp"

#include <chrono>
#include <cmath>
#include <fstream>
#include <functional>
#include <iterator>

using namespace survival_core;
namespace fs = std::filesystem;
using enum ErrorCode;
using enum RecoveryPolicy;

namespace {
constexpr EntityId home{1000}, door{1001};
constexpr Projectile cut{100, 20}, break_bone{100, 40}, claw{100, 8};
constexpr double full_day = 1;
bool near(double a, double b) { return std::abs(a - b) < 1e-6; }

struct Body {
    CombatWorld world;
    explicit Body(MedicalRules rules) { CHECK(world.add_patient(slice_player) && world.set_medical_rules(rules)); }
    const MedicalState& state() const { return world.patients().at(slice_player); }
    const Wound& zone(BodyZone z) const { return state().zones[static_cast<unsigned>(z)]; }
    void hurt(BodyZone z, Projectile p, WoundSource source = WoundSource::Round) { CHECK(world.wound(slice_player, z, p, source)); }
    // Every treatment item in one bag.
    InventoryWorld bag = [] {
        PhysicalInventory state;
        state.definitions = world_items();
        state.containers[slice_rig] = {ContainerKind::PlayerRig, 100000, 100000, 20};
        std::uint64_t id = 0;
        for (const char* name : {"bandage", "tourniquet", "splint", "saline", "painkiller", "antiseptic", "antibiotics"})
            state.items[{++id}] = {name, slice_rig, 4};
        InventoryWorld out;
        CHECK(InventoryWorld::create(std::move(state), out));
        return out;
    }();
    Result treat(BodyZone z, Treatment t) {
        return world.treat({slice_player, z, t, {static_cast<std::uint64_t>(t) + 1}, bag.revision()}, bag);
    }
    void live(double days, Convalescence c) {
        c.game_days = 0.01;
        for (int i = 0; i < std::lround(days * 100); ++i) CHECK(world.recover(slice_player, c));
    }
};
constexpr Convalescence bed{0, true, true, 1}, hungry_bed{0, false, true, 1}, cold_bed{0, true, false, 1}, busy{0, true, true, 0};

void test_policies() {
    // Q227 baseline: whatever the care, injury stays.
    Body never({});
    never.hurt(BodyZone::Torso, cut);
    CHECK(never.treat(BodyZone::Torso, Treatment::Bandage));
    const auto before = CombatSave::save(never.world, never.bag);
    never.live(30 * full_day, bed);
    CHECK(CombatSave::save(never.world, never.bag) == before && never.zone(BodyZone::Torso).trauma == 20);
    CHECK(before.find("medical_rules") == std::string::npos && before.find("dirt") == std::string::npos);

    const auto left = [](RecoveryPolicy policy, const Convalescence& c, bool treated = true) {
        Body b({policy, false});
        b.hurt(BodyZone::Torso, cut);
        if (treated) CHECK(b.treat(BodyZone::Torso, Treatment::Bandage));
        b.live(0.5, c);
        return b.zone(BodyZone::Torso).trauma;
    };
    CHECK(near(left(RestWhenFedAndTreated, bed), 5));
    for (const auto& c : {hungry_bed, cold_bed, busy}) CHECK(left(RestWhenFedAndTreated, c) == 20);
    CHECK(left(RestWhenFedAndTreated, bed, false) == 20 && left(SlowPassive, bed, false) == 20);
    for (const auto& c : {bed, hungry_bed, busy}) CHECK(near(left(SlowPassive, c), 17.5));

    // Blood and shock return by themselves, slower than saline, and never while bleeding.
    Body b({RestWhenFedAndTreated, false});
    b.hurt(BodyZone::LeftArm, {100, 30});
    CHECK(b.world.tick_seconds(100));
    const double blood = b.state().blood_volume, shock = b.state().shock;
    b.live(0.1, busy);
    CHECK(b.state().blood_volume == blood && b.state().shock == shock);
    CHECK(b.treat(BodyZone::LeftArm, Treatment::Tourniquet));
    b.live(1, hungry_bed);
    CHECK(b.state().blood_volume == blood && b.state().shock < shock);
    b.live(1, busy);
    CHECK(near(b.state().blood_volume, blood + 15) && b.state().shock == 0);

    // Nobody gets up by waiting, and bad input is refused.
    Body dead({SlowPassive, false});
    dead.hurt(BodyZone::Torso, {100, 100}, WoundSource::Blunt);
    CHECK(dead.zone(BodyZone::Torso).bleeding_per_second == 0);
    dead.live(5, bed);
    CHECK(dead.zone(BodyZone::Torso).trauma == 100);
    CHECK(!b.world.recover({99}, {}) && !b.world.recover(slice_player, {std::nan("")}) && !b.world.recover(slice_player, {0.1, true, true, 2}));
    CHECK(!b.world.set_medical_rules({static_cast<RecoveryPolicy>(3), false}));
}

void test_infection() {
    using enum BodyZone;
    const auto clawed = [](const std::function<void(Body&)>& care, const Convalescence& c, double days) {
        Body b({RestWhenFedAndTreated, true});
        b.hurt(LeftArm, claw, WoundSource::Claw);
        CHECK(b.treat(LeftArm, Treatment::Bandage));
        care(b);
        b.live(days, c);
        return b;
    };
    const auto nothing = [](Body&) {};
    CHECK(clawed(nothing, bed, 1.5).zone(LeftArm).infection >= infected_at);      // Dressed but dirty.
    CHECK(clawed(nothing, bed, 1.5).zone(LeftArm).trauma == 8);                   // It does not heal meanwhile.
    CHECK(clawed([](Body& b) { CHECK(b.treat(LeftArm, Treatment::Antiseptic)); }, bed, 1.5).zone(LeftArm).trauma == 0);
    auto fed = clawed(nothing, bed, 20);
    CHECK(fed.zone(LeftArm).trauma == 0 && !downed(fed.state()));                 // A healthy body wins in the end.
    auto starved = clawed(nothing, hungry_bed, 20);
    CHECK(downed(starved.state()) && starved.state().shock == 100);               // A starving one turns septic.
    // A clean cut in a healthy body never takes hold.
    Body clean({None, true});
    clean.hurt(RightLeg, cut);
    CHECK(clean.treat(RightLeg, Treatment::Bandage));
    clean.live(5, bed);
    CHECK(clean.zone(RightLeg).infection == 0 && clean.zone(RightLeg).trauma == 20);
    // A blow through armor breaks no skin.
    Body bruise({None, true});
    bruise.hurt(Torso, cut, WoundSource::Blunt);
    CHECK(bruise.zone(Torso).dirt == 0 && !bruise.treat(Torso, Treatment::Antiseptic));

    // Antibiotics turn an established infection around, even in a hungry patient.
    auto ill = clawed(nothing, hungry_bed, 1.6);
    CHECK(worst_infection(ill.state()) >= septic_at && ill.state().shock > 0);
    CHECK(ill.treat(LeftArm, Treatment::Antibiotics) && ill.treat(LeftArm, Treatment::Antibiotics).error == Conflict);
    CHECK(ill.bag.find_item({7})->count == 3);
    CHECK(ill.treat(LeftArm, Treatment::Antiseptic));
    ill.live(2, hungry_bed);
    CHECK(worst_infection(ill.state()) == 0 && ill.state().antibiotic_days < 0.011);
    CHECK(ill.treat(LeftArm, Treatment::Antibiotics).error == Conflict);          // Nothing left to treat.
    // Without the rule neither medicine has a use.
    Body off({});
    off.hurt(LeftArm, claw, WoundSource::Claw);
    CHECK(!off.treat(LeftArm, Treatment::Antiseptic) && !off.treat(LeftArm, Treatment::Antibiotics));
}

void test_splints() {
    using enum BodyZone;
    const auto days_to_mend = [](Projectile hit, bool splint) {
        Body b({RestWhenFedAndTreated, false});
        b.hurt(LeftLeg, hit);
        CHECK(b.treat(LeftLeg, Treatment::Tourniquet));
        if (splint) CHECK(b.treat(LeftLeg, Treatment::Splint));
        for (int i = 1; i < 2000; ++i) {
            b.live(0.01, bed);
            const auto& leg = b.zone(LeftLeg);
            if (!leg.fractured && !leg.sprained) {
                CHECK(!leg.splinted && leg.knit == 0);
                return i / 100.;
            }
            CHECK(leg.trauma >= (leg.fractured ? 35 : 15)); // The zone stays hurt until the bone has mended.
        }
        CHECK(false);
        return 0.;
    };
    CHECK(std::abs(days_to_mend(break_bone, true) - 2) < 0.02 && std::abs(days_to_mend(break_bone, false) - 8) < 0.02);
    CHECK(std::abs(days_to_mend(cut, true) - 0.67) < 0.02 && std::abs(days_to_mend(cut, false) - 2.67) < 0.02);

    // A second break starts over and needs a new splint. Sprains exist only under a recovery policy.
    Body b({SlowPassive, false});
    b.hurt(RightArm, cut);
    CHECK(b.zone(RightArm).sprained && !b.zone(RightArm).fractured);
    CHECK(b.treat(RightArm, Treatment::Tourniquet) && b.treat(RightArm, Treatment::Splint));
    b.live(1, bed);
    CHECK(b.zone(RightArm).knit > 0);
    b.hurt(RightArm, break_bone);
    CHECK(b.zone(RightArm).fractured && !b.zone(RightArm).sprained && !b.zone(RightArm).splinted && b.zone(RightArm).knit == 0);
    b.hurt(Torso, cut);
    Body plain({});
    plain.hurt(RightArm, cut);
    CHECK(!b.zone(Torso).sprained && !plain.zone(RightArm).sprained && !plain.treat(RightArm, Treatment::Splint));
}

std::unique_ptr<Session> homestead(MedicalRules rules) {
    auto seed = starter_seed();
    seed.medical = rules;
    Placement power{.id = home, .kind = InteractableKind::ShelterPower};
    power.shelter = {ShelterKind::OccupiedBuilding, {}, {}, 12, 1, 2, {500, 500, 100, true, true}, {}};
    seed.placements = {power};
    for (std::uint64_t id : {5, 6}) seed.inventory.items.erase({id}); // Meals are served by the test.
    seed.inventory.quick_slots.clear();
    std::unique_ptr<Session> s;
    CHECK(build_session(std::move(seed), s) && s->simulation.configure_clock(20, 8));
    return s;
}

// Two claw wounds a day for two weeks. Returns the day the survivor went down, or zero.
unsigned attrition(MedicalRules rules, bool fed, bool reload) {
    auto s = homestead(rules);
    const auto alive = [&] { return !downed(s->combat.patients().at(slice_player)); };
    const auto care = [&] {
        const auto serve = [&](const char* name, double need) { // Fresh, and eaten at once.
            if (!fed || need < 0.3) return;
            CHECK(s->inventory.submit(Exchange{slice_rig, {}, {}, {{name, 1}}}, s->inventory.revision()));
            const ItemId meal{s->inventory.next_item_id().value - 1};
            CHECK(s->physiology.consume(meal, s->inventory.revision()));
        };
        serve("cooked_food", s->physiology.inspect().hunger);
        serve("water", s->physiology.inspect().thirst);
        while (const auto t = choose_treatment(*s, slice_player, slice_rig)) CHECK(s->combat.treat(*t, s->inventory));
        if (!reload) return;
        const auto bytes = SessionSnapshot::save(*s);
        std::unique_ptr<Session> copy;
        CHECK(SessionSnapshot::load(bytes, copy) && SessionSnapshot::save(*copy) == bytes);
        s = std::move(copy);
    };
    for (unsigned day = 1; day <= 14; ++day) {
        CHECK(s->inventory.submit(Exchange{slice_rig, {}, {}, {{"bandage", 2}, {"antiseptic", 2}}}, s->inventory.revision()));
        for (int i = 0; i < 2; ++i) CHECK(wound_actor(s->combat, s->inventory, slice_player, BodyZone::Torso, claw, WoundSource::Claw));
        care();
        if (!alive()) return day;
        for (int hour = 0; hour < 16; ++hour) {
            for (int i = 0; i < 1000; ++i) CHECK(s->tick(home)); // One game hour at 20 minutes per day.
            if (hour % 5 == 0) care();
        }
        for (int i = 0; i < 4; ++i) {
            CHECK(s->sleep(home, 2));
            care();
        }
        if (!alive()) return day;
    }
    return 0;
}

void test_attrition() {
    const auto day = attrition({}, true, false);
    CHECK(day == 7);                                                          // Sixteen a day adds up to a hundred.
    CHECK(attrition({RestWhenFedAndTreated, true}, true, false) == 0);        // Fed, treated and sheltered.
    CHECK(attrition({RestWhenFedAndTreated, true}, true, true) == 0);         // The same across 84 reloads.
    const auto starving = attrition({RestWhenFedAndTreated, false}, false, false);
    CHECK(starving && starving <= 8);                                         // Rest alone is not enough.
}

void test_armor() {
    using enum BodyZone;
    const auto round = [](Caliber c, double metres = 10) { return flight(c, metres).projectile; };
    const auto dressed = [](std::initializer_list<std::pair<const char*, ContainerId>> gear, MedicalRules rules = {}) {
        auto seed = starter_seed();
        seed.medical = rules;
        std::uint64_t id = 20;
        for (const auto& [name, where] : gear) seed.inventory.items[{id++}] = {name, where};
        std::unique_ptr<Session> s;
        CHECK(build_session(std::move(seed), s));
        return s;
    };
    const auto shoot = [](Session& s, BodyZone zone, Projectile p, WoundSource source = WoundSource::Round) {
        CHECK(wound_actor(s.combat, s.inventory, slice_player, zone, p, source));
        return s.combat.patients().at(slice_player).zones[static_cast<unsigned>(zone)];
    };
    constexpr ContainerId pack{2};
    const auto pistol = round(Caliber::Pistol9x19), rifle = round(Caliber::Rifle556x45), heavy = round(Caliber::Rifle308);

    auto bare = dressed({}), packed = dressed({{"soft_vest", pack}}), vest = dressed({{"soft_vest", slice_rig}});
    const auto open = shoot(*bare, Torso, pistol), carried = shoot(*packed, Torso, pistol), stopped = shoot(*vest, Torso, pistol);
    CHECK(near(open.trauma, pistol.damage) && open.trauma == carried.trauma && packed->inventory.find_item({20})->condition == 1);
    CHECK(near(stopped.trauma, pistol.damage * 0.15) && stopped.bleeding_per_second == 0 && open.bleeding_per_second > 0);
    const double dented = vest->inventory.find_item({20})->condition;
    CHECK(dented < 1 && dented > 0.9);

    // A rifle goes through the same vest, weakened, and ruins it faster.
    const auto through = shoot(*vest, Torso, rifle);
    const double torn = vest->inventory.find_item({20})->condition;
    CHECK(through.bleeding_per_second > 0 && through.trauma - stopped.trauma < rifle.damage && dented - torn > 2 * (1 - dented));
    // Other zones are not covered, and a helmet covers only the head.
    CHECK(near(shoot(*vest, LeftArm, claw).trauma, 8) && vest->inventory.find_item({20})->condition == torn);
    // Damaged armor stops less, then nothing.
    CHECK(through_armor(pistol, ArmorTier::Soft).stopped && !through_armor(pistol, ArmorTier::Soft, 0.4).stopped);
    CHECK(near(through_armor(pistol, ArmorTier::HeavyPlate, 0).through.damage, pistol.damage));
    for (int i = 0; i < 4; ++i) (void)shoot(*vest, Torso, {rifle.velocity, 1});
    CHECK(vest->inventory.find_item({20})->condition == 0 && !worn_armor(vest->inventory.physical(), slice_rig, Torso));

    const auto barely = through_armor(round(Caliber::Rifle762x39), ArmorTier::Plate);
    CHECK(!barely.stopped && barely.through.damage >= 0.15 * round(Caliber::Rifle762x39).damage);

    // The stronger piece counts, and pieces do not add up.
    auto both = dressed({{"soft_vest", slice_rig}, {"plate_carrier", slice_rig}, {"helmet", slice_rig}});
    CHECK(shoot(*both, Torso, rifle).bleeding_per_second == 0 && both->inventory.find_item({20})->condition == 1);
    CHECK(both->inventory.find_item({21})->condition < 1 && shoot(*both, Torso, heavy).bleeding_per_second > 0);
    CHECK(shoot(*both, Head, pistol).bleeding_per_second == 0 && !downed(both->combat.patients().at(slice_player)));
    CHECK(both->inventory.find_item({22})->condition < 1);

    // Live infected go through the same path. Covered skin stays clean, the rest gets dirty.
    auto mobbed = dressed({{"plate_carrier", slice_rig}}, {None, true});
    CHECK(mobbed->director.start(3, 500) && mobbed->director.add_cluster({8, 0}, 8));
    CHECK(mobbed->simulation.emit_noise({{}, 130, NoiseKind::Gunshot}));
    const auto& body = mobbed->combat.patients().at(slice_player);
    for (int i = 0; i < 4000 && !(body.zones[1].trauma > 0 && body.zones[3].trauma > 0); ++i) CHECK(mobbed->tick());
    CHECK(body.zones[1].trauma > 0 && body.zones[1].dirt == 0 && body.zones[1].bleeding_per_second == 0);
    CHECK(body.zones[3].dirt > 0.7 && mobbed->inventory.find_item({20})->condition < 1);
}

// ---- Coordinator --------------------------------------------------------------------------------

SliceSeed range(double condition = 1) {
    auto seed = starter_seed();
    seed.inventory.items.at({2}).condition = condition;
    seed.inventory.items.at({3}).count = 50;
    seed.placements = {{.id = door, .kind = InteractableKind::Door}};
    return seed;
}
struct Shooter {
    std::string slot;
    std::unique_ptr<SliceCoordinator> slice;
    explicit Shooter(SliceSeed seed) {
        const PersistenceHooks hooks{[this](Session& s) { slot = SessionSnapshot::save(s); return Result{}; },
                                     [this](std::unique_ptr<Session>& out) { return SessionSnapshot::load(slot, out); }};
        CHECK(SliceCoordinator::create(std::move(seed), hooks, slice));
    }
    Result tap(Action action) {
        const auto r = slice->button(InputDevice::Gamepad, action, true);
        (void)slice->button(InputDevice::Gamepad, action, false);
        return r;
    }
    // Shoots every round there is at one trace. Returns the number of jams on the way.
    unsigned empty(const AimTrace& trace, unsigned reload_every = 0) {
        unsigned jams = 0;
        for (unsigned i = 1; i <= 3000; ++i) {
            CHECK(slice->set_aim(trace));
            const auto fired = tap(Action::PrimaryAction);
            if (!fired) (void)tap(Action::Reload);
            else jams += slice->weapon().state.jam != Jam::None;
            CHECK(slice->advance(Simulation::step_sec).result);
            if (reload_every && i % reload_every == 0) CHECK(slice->save() && slice->load());
        }
        CHECK(slice->weapon().rounds == 0);
        return jams;
    }
    double door_health() const { return slice->session().combat.components().at(door).health; }
};

void test_slice_ballistics() {
    // Someone unarmed behind a wall, far off.
    const auto target = [](SliceSeed seed) {
        seed.tactics = TacticsSeed{1, {}, {{{40, -50}, {40, 50}}}, {{.position = {300, 0}, .magazines = 0}}};
        return seed;
    };
    const EntityId enemy{TacticsWorld::first_hostile};
    const auto hurt = [&](const Shooter& s) {
        const auto& all = s.slice->session().combat.patients();
        return all.contains(enemy) ? all.at(enemy).zones[4].trauma : 100.; // Buried once it falls.
    };
    const auto after = [&](AimTrace trace) {
        Shooter s(target(range()));
        (void)s.empty(trace);
        return std::pair{hurt(s), s.door_health()};
    };
    // Spread and drop: sure up close, hopeless with a pistol far away. Without a radius the old rule holds.
    CHECK(after({enemy, 5, BodyZone::LeftLeg, 0.25}).first >= 100 && after({enemy, 300, BodyZone::LeftLeg, 0.25}).first == 0);
    CHECK(after({enemy, 300, BodyZone::LeftLeg}).first > 0);
    Shot level{Caliber::Pistol9x19, 1, 0, {{0, 0}}};
    CHECK(hits_on_target(level, 50, 0.01) == 1 && hits_on_target(level, 100, 0.1) == 0 && hits_on_target(level, 0, 0.01) == 1);

    // A shallow hit on concrete skips some rounds past the door into whoever stands beyond. A square one never does.
    const auto shallow = after({door, 10, BodyZone::Torso, 0, Graze{Material::Concrete, 4, enemy, BodyZone::LeftLeg}});
    const auto square = after({door, 10, BodyZone::Torso, 0, Graze{Material::Concrete, 60, enemy, BodyZone::LeftLeg}});
    CHECK(shallow.first > 0 && shallow.second < 100 && square.first == 0 && square.second < 100);

    Shooter s(range());
    CHECK(!s.slice->set_aim(AimTrace{{}, -1}) && !s.slice->set_aim(AimTrace{{}, 1, BodyZone::Torso, std::nan("")}));
    CHECK(!s.slice->set_aim(AimTrace{{}, 1, BodyZone::Torso, 0, Graze{Material::Wood, 91}}));

    // A neglected weapon jams along the way. Every round is still spent once, and reloads from saves change nothing.
    const AimTrace trace{door, 10, BodyZone::Torso, 0.5, Graze{Material::Concrete, 6, enemy, BodyZone::LeftLeg}};
    Shooter straight(target(range(0.1))), resumed(target(range(0.1)));
    const auto jams = straight.empty(trace);
    CHECK(jams > 0 && resumed.empty(trace, 7) == jams);
    CHECK(SessionSnapshot::save(resumed.slice->session()) == SessionSnapshot::save(straight.slice->session()));
}

// The same gunman, with and without a vest, under the full rules and across reloads.
void test_slice_firefight() {
    const auto fight = [](const char* gear, unsigned reload_every) {
        auto seed = starter_seed();
        seed.medical = {RestWhenFedAndTreated, true};
        if (gear) seed.inventory.items[{20}] = {gear, slice_rig};
        seed.tactics = TacticsSeed{11, {}, {}, {{.position = {25, 0}, .heading = 3.14}}};
        Shooter s(std::move(seed));
        for (unsigned i = 1; i <= 400; ++i) {
            CHECK(s.slice->advance(Simulation::step_sec).result);
            if (reload_every && i % reload_every == 0) CHECK(s.slice->save() && s.slice->load());
        }
        return SessionSnapshot::save(s.slice->session());
    };
    const auto read = [](const std::string& bytes) {
        std::unique_ptr<Session> s;
        CHECK(SessionSnapshot::load(bytes, s));
        return s;
    };
    const auto bare = read(fight(nullptr, 0)), vest = read(fight("soft_vest", 0));
    const auto torso = [](const Session& s) { return s.combat.patients().at(slice_player).zones[1]; };
    CHECK(torso(*bare).trauma > 0 && torso(*vest).trauma > 0 && torso(*vest).trauma < 0.5 * torso(*bare).trauma);
    CHECK(vest->inventory.find_item({20})->condition < 1);
    CHECK(fight("soft_vest", 0) == fight("soft_vest", 13));

    // Quick heal reaches the new medicines, and the readout shows only the player's own state.
    auto seed = starter_seed();
    seed.medical = {RestWhenFedAndTreated, true};
    seed.inventory.items[{20}] = {"antiseptic", slice_rig};
    seed.inventory.items[{21}] = {"antibiotics", slice_rig};
    std::unique_ptr<Session> hurt;
    CHECK(build_session(std::move(seed), hurt));
    CHECK(hurt->combat.wound(slice_player, BodyZone::LeftLeg, cut, WoundSource::Claw));
    CHECK(health_readout(*hurt, slice_player).sprained && !health_readout(*hurt, slice_player).infected);
    CHECK(near(foot_speed_mps(*hurt, slice_player, slice_rig, false, false), 1.8 * 0.85));
    for (int i = 0; i < 40; ++i) CHECK(hurt->combat.recover(slice_player, {0.01, false, true, 0}));
    CHECK(health_readout(*hurt, slice_player).infected);
    std::vector<Treatment> order;
    while (const auto t = choose_treatment(*hurt, slice_player, slice_rig)) {
        order.push_back(t->treatment);
        CHECK(hurt->combat.treat(*t, hurt->inventory));
    }
    CHECK(order == std::vector{Treatment::Bandage, Treatment::Antiseptic, Treatment::Antibiotics});
    std::string wire;
    CommandEnvelope back;
    CHECK(encode_command({slice_player, 1, 1, Treat{slice_player, BodyZone::LeftLeg, Treatment::Antibiotics, {21}, 0}}, wire));
    CHECK(decode_command(wire, back) && std::get<Treat>(back.payload).treatment == Treatment::Antibiotics);
}

// ---- Saves --------------------------------------------------------------------------------------

void test_saves() {
    // Written by the code of Packages 9, 13, 16 and 18, one for each schema.
    for (int version = 1; version <= 4; ++version) {
        std::ifstream in(fs::path(REPO_ROOT) / "core/survival_core/tests/legacy_saves" / ("schema" + std::to_string(version) + ".json"), std::ios::binary);
        std::string bytes;
        CHECK(std::getline(in, bytes) && json::parse(bytes).at("schema_version").uint() == static_cast<unsigned>(version));
        std::unique_ptr<Session> s;
        CHECK(SessionSnapshot::load(bytes, s) && s->generation == 7 && s->combat.medical_rules() == MedicalRules{});
        const auto& body = s->combat.patients().at(slice_player);
        CHECK(body.zones[4].fractured && body.zones[4].trauma == 60 && body.zones[1].trauma == 20 && body.blood_volume < 100);
        CHECK(worst_infection(body) == 0 && body.antibiotic_days == 0 && !worn_armor(s->inventory.physical(), slice_rig, BodyZone::Torso));
        if (version == 4) CHECK(SessionSnapshot::save(*s) == bytes); // The default rules add nothing to the format.
        for (int i = 0; i < 100; ++i) CHECK(s->tick());
        CHECK(body.zones[1].trauma == 20);
        // An old game can opt in, and then saves the new state.
        CHECK(s->combat.set_medical_rules({SlowPassive, true}));
        while (const auto t = choose_treatment(*s, slice_player, slice_rig)) CHECK(s->combat.treat(*t, s->inventory));
        for (int i = 0; i < 100; ++i) CHECK(s->tick());
        CHECK(body.zones[1].trauma < 20);
        std::unique_ptr<Session> again;
        const auto now = SessionSnapshot::save(*s);
        CHECK(SessionSnapshot::load(now, again) && SessionSnapshot::save(*again) == now);
        CHECK(again->combat.medical_rules() == MedicalRules{SlowPassive, true});
    }

    // Every new field survives, and impossible values are refused.
    Body b({RestWhenFedAndTreated, true});
    b.hurt(BodyZone::LeftArm, cut, WoundSource::Claw);
    CHECK(b.treat(BodyZone::LeftArm, Treatment::Tourniquet) && b.treat(BodyZone::LeftArm, Treatment::Splint));
    b.hurt(BodyZone::RightArm, cut);
    b.live(0.2, bed);
    CHECK(b.treat(BodyZone::LeftArm, Treatment::Antibiotics) && b.treat(BodyZone::RightArm, Treatment::Tourniquet));
    b.live(0.5, bed);
    const auto good = CombatSave::save(b.world, b.bag);
    for (const char* key : {"dirt", "knit", "sprained", "antibiotic_days", "medical_rules"}) CHECK(good.find(key) != std::string::npos);
    CombatWorld copy;
    CHECK(CombatSave::load(good, copy, b.bag) && CombatSave::save(copy, b.bag) == good);
    const auto rejects = [&](const std::function<void(json::Object& root, json::Object& patient, json::Array& zones)>& edit) {
        auto root = json::parse(good).as<json::Object>();
        auto& patient = std::get<json::Object>(std::get<json::Array>(root.at("patients").data)[0].data);
        edit(root, patient, std::get<json::Array>(patient.at("zones").data));
        CombatWorld out;
        return CombatSave::load(json::serialize(root), out, b.bag).error;
    };
    const auto zone = [](json::Array& zones, std::size_t i) -> json::Object& { return std::get<json::Object>(zones[i].data); };
    CHECK(rejects([](auto&, auto&, auto&) {}) == Ok);
    CHECK(rejects([](auto& r, auto&, auto&) { r["medical_rules"] = json::Object{{"recovery", 3}, {"infection", true}}; }) == InvalidSave);
    CHECK(rejects([](auto& r, auto&, auto&) { r["medical_rules"] = json::Object{{"recovery", 1}}; }) == InvalidSave);
    CHECK(rejects([](auto& r, auto&, auto&) { r["extra"] = 1; }) == InvalidSave);
    CHECK(rejects([](auto&, auto& p, auto&) { p["antibiotic_days"] = 2.5; }) == InvalidSave);
    CHECK(rejects([](auto&, auto& p, auto&) { p["extra"] = 1; }) == InvalidSave);
    CHECK(rejects([&](auto&, auto&, auto& z) { zone(z, 2)["infection"] = 1.5; }) == InvalidSave);
    CHECK(rejects([&](auto&, auto&, auto& z) { zone(z, 2)["dirt"] = -0.1; }) == InvalidSave);
    CHECK(rejects([&](auto&, auto&, auto& z) { zone(z, 2)["knit"] = 1.0; }) == InvalidSave);
    CHECK(rejects([&](auto&, auto&, auto& z) { zone(z, 2)["fractured"] = true; }) == InvalidSave);  // Both at once.
    CHECK(rejects([&](auto&, auto&, auto& z) { zone(z, 1)["sprained"] = true; }) == InvalidSave);   // Not a limb.
    CHECK(rejects([&](auto&, auto&, auto& z) { zone(z, 4)["infection"] = 0.5; }) == InvalidSave);   // No wound there.
    CHECK(rejects([&](auto&, auto&, auto& z) { zone(z, 4)["knit"] = 0.5; }) == InvalidSave);

    // Blood lost to a wound that has since closed is a normal state.
    Body healed({SlowPassive, false});
    healed.hurt(BodyZone::Torso, {100, 5});
    CHECK(healed.world.tick_seconds(400) && healed.treat(BodyZone::Torso, Treatment::Bandage));
    healed.live(1.1, hungry_bed);
    CHECK(healed.zone(BodyZone::Torso).trauma == 0 && healed.state().blood_volume < 100);
    CHECK(CombatSave::load(CombatSave::save(healed.world, healed.bag), copy, healed.bag));
}

// ---- Full scenarios -----------------------------------------------------------------------------

void test_scenarios() {
    const auto dir = fs::current_path() / ("medical-" + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
    CHECK(fs::create_directory(dir));
    unsigned runs = 0;
    const auto injury = [&](const auto& play, const headless::Scenario& scenario, bool compare = true) {
        const auto name = std::to_string(++runs);
        const auto a = play(dir / (name + "a.json"), false, scenario);
        if (!a.failure.empty()) std::cerr << "scenario " << name << ": " << a.failure << '\n';
        CHECK(a.failure.empty());
        if (compare) CHECK(play(dir / (name + "b.json"), true, scenario).final_state == a.final_state); // Disk reloads change nothing.
        std::unique_ptr<Session> s;
        CHECK(SessionSnapshot::load(a.final_state, s) && s->combat.medical_rules() == scenario.medical);
        double sum = 0;
        for (const auto& w : s->combat.patients().at(slice_player).zones) sum += w.trauma;
        std::cout << "scenario " << name << " policy " << static_cast<unsigned>(scenario.medical.recovery) << " armored " << scenario.armored
                  << " handling " << scenario.handling << " injury " << sum << " infected down " << s->director.down() << '\n';
        return sum;
    };
    const headless::Scenario full{{RestWhenFedAndTreated, true}, true, true};
    const double lasting = injury(headless::run, {});
    CHECK(lasting > 0 && injury(headless::run, {{RestWhenFedAndTreated, true}}) == lasting); // Clawed, with nothing to clean it.
    CHECK(injury(headless::run, {{RestWhenFedAndTreated, true}, true}) < lasting);
    CHECK(injury(headless::run, {{SlowPassive, false}}) < lasting);
    (void)injury(headless::run, full);
    // Twelve game days of the same script.
    CHECK(injury(soak::run, full) < 0.5 * injury(soak::run, {{}, true, true}, false));
    fs::remove_all(dir);
}
} // namespace

int main() {
    test_policies();
    test_infection();
    test_splints();
    test_attrition();
    test_armor();
    test_slice_ballistics();
    test_slice_firefight();
    test_saves();
    test_scenarios();
}
