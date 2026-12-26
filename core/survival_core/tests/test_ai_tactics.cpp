#include "session_fixture.hpp"
#include "survival_core/json.hpp"
#include "survival_core/slice.hpp"
#include "survival_persistence/atomic_save.hpp"

#include <chrono>
#include <cmath>
#include <functional>
#include <set>

using namespace survival_core;
using enum ErrorCode;

namespace {
constexpr double pi = 3.14159265358979323846;
double gap(Vec2 a, Vec2 b) { return std::hypot(a.x - b.x, a.y - b.y); }

// The player stands at the origin at noon.
std::unique_ptr<Session> field(std::uint64_t seed = 5) {
    auto s = std::make_unique<Session>();
    CHECK(InventoryWorld::create({}, s->inventory));
    CHECK(s->simulation.set_actor({{1}, {}}) && s->combat.add_patient({1}) && s->tactics.start(seed));
    return s;
}
AgentId hostile(Session& s, Hostile h) {
    AgentId id;
    CHECK(s.tactics.add_hostile(std::move(h), s.combat, id));
    return id;
}
void infected(Session& s, std::uint64_t id, Vec2 at, double heading = pi) {
    InfectedAgent a;
    a.id = {id};
    a.position = a.home_anchor = at;
    a.heading = heading;
    CHECK(s.simulation.add_agent(a) && s.combat.add_patient({id}));
}
void run(Session& s, unsigned count) { for (unsigned i = 0; i < count; ++i) CHECK(s.tick()); }
const Hostile& of(const Session& s, AgentId id) { return s.tactics.hostiles().at(id); }
const InfectedMind& mind(const Session& s, std::uint64_t id) { return s.tactics.minds().at({id}); }
const InfectedAgent& body(const Session& s, std::uint64_t id) { return s.simulation.agents().at({id}); }
// Runs until the hostile enters a state, with a limit.
bool reaches(Session& s, AgentId id, HumanTactic tactic, unsigned limit = 600) {
    for (unsigned i = 0; i < limit && s.tactics.hostiles().contains(id); ++i) {
        if (of(s, id).tactic == tactic) return true;
        CHECK(s.tick());
    }
    return false;
}
void move_player(Session& s, Vec2 to, Stance stance = Stance::Standing) {
    CHECK(s.simulation.set_actor({{1}, to, stance}));
}

// ---- Infected -----------------------------------------------------------------------------------

void test_infected_hunt() {
    auto s = field();
    infected(*s, 10, {30, 0});
    std::vector<InfectedTactic> seen{InfectedTactic::Dormant};
    double fastest = 0;
    for (int i = 0; i < 600 && gap(body(*s, 10).position, {}) > 1; ++i) {
        const auto before = body(*s, 10).position;
        run(*s, 1);
        fastest = std::max(fastest, gap(before, body(*s, 10).position) / Simulation::step_sec);
        if (seen.back() != mind(*s, 10).tactic) seen.push_back(mind(*s, 10).tactic);
    }
    using enum InfectedTactic;
    CHECK(seen == std::vector{Dormant, Investigate, Stalk, PackAlert, Stalk, Lunge} ||
          seen == std::vector{Dormant, Investigate, Stalk, PackAlert, Stalk, Lunge, Stalk});
    CHECK(std::abs(fastest - 4.5) < 1e-6 && mind(*s, 10).base_speed == 1.5);
}

void test_infected_noise_and_memory() {
    auto s = field();
    infected(*s, 10, {60, 0}, 0); // Facing away.
    run(*s, 20);
    CHECK(mind(*s, 10).tactic == InfectedTactic::Dormant && body(*s, 10).position == Vec2{60, 0});
    CHECK(emit(s->simulation, audio_event(AudioEventKind::DoorWood, {60, 20})));
    run(*s, 2);
    CHECK(mind(*s, 10).tactic == InfectedTactic::Investigate && mind(*s, 10).confidence == 1);
    // Plain infected forget after about seven seconds. This one searches for about half a minute.
    s->simulation.clear_actor();
    double last = 2;
    unsigned held = 0;
    while (mind(*s, 10).confidence > 0) {
        CHECK(mind(*s, 10).confidence <= last && mind(*s, 10).tactic == InfectedTactic::Investigate && held < 2000);
        last = mind(*s, 10).confidence;
        run(*s, 1);
        ++held;
    }
    CHECK(held > 28 * 20 && held < 45 * 20);
    run(*s, 40);
    CHECK(mind(*s, 10).tactic == InfectedTactic::Dormant && !mind(*s, 10).memory);
}

void test_infected_scent() {
    const auto notices = [](bool bleeding, double distance) {
        auto s = field();
        CHECK(s->simulation.configure_clock(120, 0)); // Midnight, crouched and silent.
        infected(*s, 10, {distance, 0}, 0);
        move_player(*s, {}, Stance::Crouching);
        if (bleeding) CHECK(s->combat.wound({1}, BodyZone::LeftArm, {10, 60}));
        run(*s, 60);
        return mind(*s, 10).tactic != InfectedTactic::Dormant;
    };
    CHECK(notices(true, 20) && !notices(false, 20) && !notices(true, 200));
}

void test_infected_pack_and_wounds() {
    auto s = field();
    infected(*s, 10, {20, 0});
    infected(*s, 11, {30, 10}, 0);  // Near the first, looking away.
    infected(*s, 12, {120, 0}, 0);  // Too far to notice the call.
    do run(*s, 1); while (mind(*s, 10).tactic != InfectedTactic::PackAlert);
    CHECK(body(*s, 11).suspicion >= 0.5 && body(*s, 11).last_known && mind(*s, 11).called);
    CHECK(body(*s, 12).suspicion == 0);
    run(*s, 2);
    CHECK(mind(*s, 11).tactic != InfectedTactic::PackAlert && mind(*s, 11).tactic != InfectedTactic::Dormant);

    // A solid torso wound stops it for 1.2 seconds. A graze does not.
    CHECK(s->combat.wound({12}, BodyZone::Torso, {10, 5}));
    run(*s, 1);
    CHECK(mind(*s, 12).tactic == InfectedTactic::Dormant);
    CHECK(s->combat.wound({10}, BodyZone::Torso, {10, 30}));
    const auto at = body(*s, 10).position;
    for (int i = 0; i < 24; ++i) {
        run(*s, 1);
        CHECK(mind(*s, 10).tactic == InfectedTactic::Stagger && body(*s, 10).position == at);
    }
    run(*s, 2);
    CHECK(mind(*s, 10).tactic != InfectedTactic::Stagger && body(*s, 10).position != at);
    // A broken leg leaves it crawling for good.
    CHECK(s->combat.wound({10}, BodyZone::LeftLeg, {10, 40}));
    run(*s, 30);
    for (int i = 0; i < 100; ++i) {
        const auto before = body(*s, 10).position;
        run(*s, 1);
        CHECK(mind(*s, 10).tactic == InfectedTactic::Crawl && gap(before, body(*s, 10).position) <= 0.45 * 0.05 + 1e-9);
    }
}

// The director still hands over, attacks and retires its infected with tactics running.
void test_director_together() {
    auto s = field();
    CHECK(s->director.start(3, 1000) && s->director.add_cluster({60, 0}, 10));
    CHECK(emit(s->simulation, audio_event(AudioEventKind::ShotUnsuppressed, {}))); // Draws them in.
    std::set<InfectedTactic> seen;
    bool attacked = false;
    for (int i = 0; i < 2400; ++i) {
        run(*s, 1);
        CHECK(s->director.alive() + s->director.down() == 10);
        for (const auto& [id, m] : s->tactics.minds()) seen.insert(m.tactic);
        for (const auto& e : s->director.events()) attacked |= e.kind == DirectorEventKind::Attack;
        if (i % 400 == 0 && !s->director.agents().empty())
            CHECK(s->combat.wound({s->director.agents().begin()->first.value}, BodyZone::Head, {10, 60}));
    }
    CHECK(attacked && s->director.down() > 0 && seen.contains(InfectedTactic::Lunge) && seen.contains(InfectedTactic::PackAlert));
}

// ---- Humans -------------------------------------------------------------------------------------

void test_patrol_and_alert() {
    auto s = field();
    const auto id = hostile(*s, {.position = {200, 0}, .route = {{200, 0}, {200, 20}}});
    run(*s, 200);
    CHECK(of(*s, id).tactic == HumanTactic::Patrol && of(*s, id).position.y > 5);
    CHECK(emit(s->simulation, audio_event(AudioEventKind::DoorMetal, {200, 60})));
    run(*s, 1);
    CHECK(of(*s, id).tactic == HumanTactic::Alert && s->tactics.threatened());
    const double before = gap(of(*s, id).position, {200, 60});
    run(*s, 100);
    CHECK(gap(of(*s, id).position, {200, 60}) < before - 5); // Walks over to look.
    run(*s, 20 * 20);
    CHECK(of(*s, id).tactic == HumanTactic::Patrol && !s->tactics.threatened() && !of(*s, id).last_known);
    CHECK(s->tactics.player_suppression() == 0);
}

void test_cover_then_fire() {
    auto s = field();
    CHECK(s->tactics.add_cover({{40, 8}, pi}) && s->tactics.add_cover({{38, 2}, 0})); // The nearer one faces away.
    const auto id = hostile(*s, {.position = {40, 0}, .caliber = Caliber::Rifle556x45, .heading = pi});
    run(*s, 1);
    CHECK(of(*s, id).tactic == HumanTactic::TakeCover && of(*s, id).goal == Vec2{40, 8});
    CHECK(reaches(*s, id, HumanTactic::SuppressiveFire) && gap(of(*s, id).position, {40, 8}) < 1e-9);
    bool pressed = false;
    for (int i = 0; i < 60; ++i) {
        run(*s, 1);
        pressed |= s->tactics.player_suppression() > 0;
    }
    CHECK(pressed && of(*s, id).rounds < 30);
    // It runs dry, reloads behind cover and fights on.
    CHECK(reaches(*s, id, HumanTactic::ReloadInCover, 1200) && of(*s, id).rounds == 0 && of(*s, id).magazines == 3);
    CHECK(reaches(*s, id, HumanTactic::SuppressiveFire) && of(*s, id).magazines == 2);
}

void test_lost_sight() {
    auto s = field();
    CHECK(s->tactics.add_wall({{20, 4}, {20, 40}}));
    const auto id = hostile(*s, {.position = {40, 0}, .heading = pi});
    CHECK(reaches(*s, id, HumanTactic::SuppressiveFire));
    run(*s, 30);
    move_player(*s, {0, 25}); // Behind the wall.
    CHECK(!s->tactics.clear_line(of(*s, id).position, {0, 25}));
    run(*s, 1);
    CHECK(!of(*s, id).visible && of(*s, id).last_known == Vec2{});
    run(*s, 40);
    CHECK(of(*s, id).tactic == HumanTactic::SuppressiveFire); // Keeps firing where the player was.
    const auto wounds = [&] {
        double sum = 0;
        for (const auto& z : s->combat.patients().at({1}).zones) sum += z.trauma;
        return sum;
    };
    const double hurt = wounds();
    run(*s, 25);
    CHECK(of(*s, id).tactic == HumanTactic::Alert && wounds() == hurt); // Then goes to look.
    move_player(*s, {-500, 0});
    CHECK(reaches(*s, id, HumanTactic::Patrol, 500));
}

void test_squad_flanks() {
    auto s = field();
    std::vector<AgentId> squad;
    for (int i = 0; i < 3; ++i)
        squad.push_back(hostile(*s, {.position = {60, -4. + 4 * i}, .squad = 1, .caliber = Caliber::Rifle762x39, .heading = pi}));
    run(*s, 2);
    CHECK(of(*s, squad[0]).tactic == HumanTactic::SuppressiveFire);
    CHECK(of(*s, squad[1]).tactic == HumanTactic::FlankLeft && of(*s, squad[2]).tactic == HumanTactic::FlankRight);
    // Facing -X, left is +Y and right is -Y with UE's axes.
    CHECK(of(*s, squad[1]).goal->y > 10 && of(*s, squad[2]).goal->y < -10);
    CHECK(reaches(*s, squad[1], HumanTactic::SuppressiveFire, 800) && of(*s, squad[1]).flanked);
    const auto side = [&](AgentId id) { return std::atan2(of(*s, id).position.y, of(*s, id).position.x); };
    CHECK(side(squad[1]) > 1 && std::abs(side(squad[0])) < 0.2);

    // A strangers' squad neither shares sightings nor takes a role.
    auto t = field();
    const auto spotter = hostile(*t, {.position = {60, 0}, .squad = 1, .heading = pi});
    const auto mate = hostile(*t, {.position = {60, 5}, .squad = 1, .heading = 0});
    const auto stranger = hostile(*t, {.position = {60, -5}, .squad = 2, .heading = 0});
    run(*t, 1);
    CHECK(of(*t, spotter).visible && of(*t, mate).last_known == Vec2{} && !of(*t, stranger).last_known);
}

void test_suppression() {
    auto s = field();
    CHECK(s->tactics.add_cover({{62, 6}, pi}));
    const auto id = hostile(*s, {.position = {60, 0}, .heading = 0}); // Unaware.
    const auto burst = [&](double heading, double reach) {
        for (int i = 0; i < 4; ++i) s->tactics.overflight({}, heading, reach, Caliber::Rifle308);
    };
    burst(0.5, 300);
    burst(0.01, 20); // Stopped long before it gets there.
    CHECK(of(*s, id).suppression == 0 && !of(*s, id).last_known);
    burst(0.01, 300);
    CHECK(of(*s, id).suppression >= TacticsWorld::pinned_at && of(*s, id).last_known == Vec2{});
    run(*s, 1);
    CHECK(of(*s, id).pinned && of(*s, id).tactic == HumanTactic::TakeCover && of(*s, id).goal == Vec2{62, 6});
    const auto rounds = of(*s, id).rounds;
    while (of(*s, id).pinned) {
        CHECK(of(*s, id).rounds == rounds); // Pinned hostiles do not shoot.
        run(*s, 1);
    }
    CHECK(of(*s, id).suppression <= TacticsWorld::steady_at && reaches(*s, id, HumanTactic::SuppressiveFire));
    CHECK(s->tactics.add_wall({{30, -10}, {30, 10}}));
    const double calm = of(*s, id).suppression;
    burst(0.1, 300);
    CHECK(of(*s, id).suppression == calm); // The wall takes the rounds.
}

void test_wounded_retreat() {
    auto s = field();
    CHECK(s->tactics.add_cover({{75, 5}, pi}));
    const auto id = hostile(*s, {.position = {50, 0}, .bandages = 2, .heading = pi});
    CHECK(reaches(*s, id, HumanTactic::SuppressiveFire));
    CHECK(s->combat.wound({id.value}, BodyZone::LeftArm, {10, 40}));
    run(*s, 1);
    CHECK(of(*s, id).tactic == HumanTactic::Retreat && of(*s, id).goal == Vec2{75, 5});
    CHECK(reaches(*s, id, HumanTactic::SelfBandage) && gap(of(*s, id).position, {75, 5}) < 1e-9);
    const double before = s->combat.patients().at({id.value}).zones[2].bleeding_per_second;
    while (of(*s, id).tactic == HumanTactic::SelfBandage) run(*s, 1);
    CHECK(s->combat.patients().at({id.value}).zones[2].bleeding_per_second < 1e-9 && before > 0.3);
    CHECK(of(*s, id).bandages == 0 && reaches(*s, id, HumanTactic::SuppressiveFire)); // Two dressings, then back.
}

void test_casualties() {
    auto s = field();
    std::vector<AgentId> squad;
    for (int i = 0; i < 4; ++i) squad.push_back(hostile(*s, {.position = {70, 5. * i}, .squad = 1, .heading = pi}));
    run(*s, 1);
    const auto drop = [&](AgentId id) {
        CHECK(s->combat.wound({id.value}, BodyZone::Head, {10, 60}));
        run(*s, 1);
        CHECK(!s->tactics.hostiles().contains(id) && !s->combat.patients().contains({id.value}));
    };
    drop(squad[0]);
    CHECK(of(*s, squad[1]).suppression > 0.3 && of(*s, squad[1]).tactic != HumanTactic::Retreat);
    drop(squad[1]);
    drop(squad[2]);
    CHECK(of(*s, squad[3]).tactic == HumanTactic::Retreat); // The last one breaks and runs.
    const double before = of(*s, squad[3]).position.x;
    run(*s, 100);
    CHECK(of(*s, squad[3]).position.x > before + 10);
}

// Being shot at reaches the player only as strain and wounds.
void test_player_side() {
    auto seed = starter_seed();
    seed.tactics = TacticsSeed{4, {}, {}, {{.position = {50, 0}, .caliber = Caliber::Rifle556x45, .heading = pi}}};
    std::unique_ptr<SliceCoordinator> slice;
    CHECK(SliceCoordinator::create(seed, {}, slice));
    CHECK(slice->threats().size() == 1 && slice->threats()[0].human && slice->threats(10).empty());
    const double calm = slice->strain().tremor;
    double worst = 0;
    for (int i = 0; i < 80; ++i) {
        CHECK(slice->advance(Simulation::step_sec).result);
        worst = std::max(worst, slice->suppression().tremor);
        CHECK(slice->strain().tremor >= std::min(1., calm + slice->suppression().tremor) - 1e-9);
    }
    CHECK(worst > 0);

    // The player's own fire suppresses, wounds and warns through the coordinator, and reports nothing back.
    seed.tactics->hostiles[0].heading = 0; // Looking away this time.
    std::unique_ptr<SliceCoordinator> quiet;
    CHECK(SliceCoordinator::create(seed, {}, quiet));
    CHECK(quiet->button(InputDevice::Gamepad, Action::Reload, true));
    while (quiet->session().weapons.handling()) CHECK(quiet->advance(Simulation::step_sec).result);
    const auto id = quiet->session().tactics.hostiles().begin()->first;
    CHECK(quiet->session().tactics.hostiles().at(id).tactic == HumanTactic::Patrol);
    CHECK(quiet->observe({{}, 0, false, {}, 0.02}) && !quiet->observe({{}, 0, false, {}, std::nan("")}));
    const auto hud = quiet->hud();
    CHECK(quiet->set_aim({}, 0) && quiet->button(InputDevice::Gamepad, Action::PrimaryAction, true));
    CHECK(quiet->session().tactics.hostiles().at(id).suppression > 0);
    CHECK(quiet->button(InputDevice::Gamepad, Action::PrimaryAction, false) && quiet->set_aim({id.value}, 50, BodyZone::LeftLeg));
    CHECK(quiet->button(InputDevice::Gamepad, Action::PrimaryAction, true));
    CHECK(quiet->session().combat.patients().at({id.value}).zones[4].trauma > 20);
    CHECK(quiet->hud().health == hud.health && quiet->session().tactics.player_suppression() == 0);
}

// ---- Determinism and saving -----------------------------------------------------------------------

std::unique_ptr<Session> battle() {
    auto s = field(77);
    CHECK(s->weather.start(9, WeatherState::Overcast, s->simulation));
    CHECK(s->director.start(9, 1500) && s->director.add_cluster({-60, 30}, 6) && s->director.add_cluster({300, 200}, 8));
    for (double y : {-12., -4., 4., 12.}) CHECK(s->tactics.add_cover({{35, y}, pi}));
    CHECK(s->tactics.add_wall({{15, -30}, {15, -6}}));
    for (int i = 0; i < 4; ++i)
        (void)hostile(*s, {.position = {70, -9. + 6 * i}, .squad = 1, .caliber = static_cast<Caliber>(i),
                           .route = {{70, -9. + 6 * i}, {60, 0}}, .heading = pi});
    return s;
}
// A fixed script, so two sessions can be driven alike.
void script(Session& s, unsigned step) {
    const double t = step * Simulation::step_sec;
    move_player(s, {8 * std::sin(t / 5), 12 * std::cos(t / 7)}, step / 200 % 2 ? Stance::Crouching : Stance::Standing);
    if (step % 37 == 0) s.tactics.overflight(s.simulation.actor()->position, 0.05 * std::sin(t), 200, Caliber::Rifle556x45);
    if (step % 500 == 250 && !s.tactics.hostiles().empty())
        CHECK(s.combat.wound({s.tactics.hostiles().rbegin()->first.value}, BodyZone::RightArm, {10, 30}));
    CHECK(s.tick());
}

void test_save_and_determinism() {
    const auto dir = std::filesystem::current_path() /
        ("tactics-" + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
    CHECK(std::filesystem::create_directory(dir));
    auto a = battle(), b = battle();
    std::set<HumanTactic> humans;
    std::set<InfectedTactic> others;
    for (unsigned step = 0; step < 3000; ++step) {
        for (const auto& [id, h] : a->tactics.hostiles()) humans.insert(h.tactic);
        for (const auto& [id, m] : a->tactics.minds()) others.insert(m.tactic);
        if (step % 25 == 0) { // Through memory often, through the disk slot now and then.
            const auto bytes = SessionSnapshot::save(*b);
            std::unique_ptr<Session> copy;
            CHECK(SessionSnapshot::load(bytes, copy) && SessionSnapshot::save(*copy) == bytes);
            if (step % 250 == 0) {
                CHECK(survival_persistence::save(dir / "slot.json", *b) && survival_persistence::load(dir / "slot.json", copy));
                CHECK(SessionSnapshot::save(*copy) == SessionSnapshot::save(*b));
                a->generation = copy->generation;
            }
            b = std::move(copy);
        }
        script(*a, step);
        script(*b, step);
        // Never reloaded against reloaded 120 times.
        if (step % 10 == 0 || step == 2999) CHECK(SessionSnapshot::save(*a) == SessionSnapshot::save(*b));
    }
    std::filesystem::remove_all(dir);
    using enum HumanTactic;
    for (auto t : {TakeCover, SuppressiveFire, FlankLeft, FlankRight, ReloadInCover, Retreat, SelfBandage}) CHECK(humans.contains(t));
    using enum InfectedTactic;
    for (auto t : {Investigate, Stalk, PackAlert, Lunge}) CHECK(others.contains(t));

    // Damaged tactical data is refused. Replace one field of the first hostile or mind at a time.
    auto s = battle();
    for (unsigned step = 0; step < 200; ++step) script(*s, step);
    const auto good = json::parse(TacticsSave::save(s->tactics, s->simulation)).as<json::Object>();
    const auto load = [&](const json::Object& root) {
        TacticsWorld out;
        return TacticsSave::load(json::serialize(root), out, s->simulation, s->combat).error;
    };
    CHECK(load(good) == Ok);
    const auto rejects = [&](const char* list, const char* field, json::Value value) {
        auto root = good;
        auto& entries = std::get<json::Array>(root.at(list).data);
        CHECK(!entries.empty());
        std::get<json::Object>(entries.front().data).insert_or_assign(field, std::move(value));
        return load(root) == InvalidSave;
    };
    const bool known = s->tactics.hostiles().begin()->second.last_known.has_value(); // Must agree with confidence.
    CHECK(rejects("hostiles", "id", 7) && rejects("hostiles", "suppression", 1.5) && rejects("hostiles", "tactic", 9));
    CHECK(rejects("hostiles", "waypoint", 2) && rejects("hostiles", "confidence", known ? 0 : 0.5) && rejects("hostiles", "caliber", 6));
    const bool remembered = s->tactics.minds().begin()->second.memory.has_value();
    CHECK(rejects("minds", "id", 7) && rejects("minds", "confidence", -0.5) && rejects("minds", "tactic", 7) && rejects("minds", "confidence", remembered ? 0 : 0.5));
    auto root = good;
    root["schema_version"] = 2;
    CHECK(load(root) == UnsupportedVersion);
    root = good;
    root["active"] = false;
    CHECK(load(root) == InvalidSave);
}

void test_setup_and_idle() {
    TacticsWorld idle;
    CombatWorld combat;
    AgentId id;
    CHECK(idle.add_cover({}).error == Conflict && idle.add_wall({{}, {1, 0}}).error == Conflict);
    CHECK(idle.add_hostile({}, combat, id).error == Conflict);
    CHECK(idle.start(1) && idle.start(1).error == Conflict);
    CHECK(idle.add_wall({}).error == InvalidArgument && idle.add_cover({{std::nan(""), 0}, 0}).error == InvalidArgument);
    CHECK(idle.add_hostile({.position = {1e12, 0}}, combat, id).error == InvalidArgument && combat.patients().empty());
    for (std::size_t i = 0; i < TacticsWorld::max_hostiles; ++i) CHECK(idle.add_hostile({}, combat, id));
    CHECK(idle.add_hostile({}, combat, id).error == Capacity && combat.patients().size() == TacticsWorld::max_hostiles);
    // Without a start, infected behave exactly as before.
    Session s;
    CHECK(s.simulation.set_actor({{1}, {}}));
    infected(s, 10, {30, 0});
    run(s, 300);
    CHECK(s.tactics.minds().empty() && body(s, 10).speed == 1.5);
    // Nobody sleeps through a search party.
    Session home;
    populate(home);
    CHECK(home.combat.add_patient({1}) && home.tactics.start(2) && home.sleep({1}, 1));
    CHECK(home.tactics.add_hostile({.position = {80, 0}}, home.combat, id) && home.sleep({1}, 1));
    CHECK(emit(home.simulation, audio_event(AudioEventKind::BarricadeMetal, {})) && home.sleep({1}, 1).error == Conflict);
}
} // namespace

int main() {
    test_setup_and_idle();
    test_infected_hunt();
    test_infected_noise_and_memory();
    test_infected_scent();
    test_infected_pack_and_wounds();
    test_director_together();
    test_patrol_and_alert();
    test_cover_then_fire();
    test_lost_sight();
    test_squad_flanks();
    test_suppression();
    test_wounded_retreat();
    test_casualties();
    test_player_side();
    test_save_and_determinism();
}
