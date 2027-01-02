#include "check.hpp"
#include "survival_core/json.hpp"
#include "survival_core/session_snapshot.hpp"

#include <cmath>
#include <numbers>

using namespace survival_core;
using enum DirectorEventKind;

namespace {
constexpr double pi = std::numbers::pi;
constexpr EntityId player{1};

struct World {
    std::unique_ptr<Session> s = std::make_unique<Session>();
    unsigned events[7]{};
    explicit World(std::uint64_t seed = 3, bool shelter = false) {
        PhysicalInventory inv;
        inv.containers[{1}] = {ContainerKind::WorldContainer, 1000, 1000, 5};
        CHECK(InventoryWorld::create(std::move(inv), s->inventory));
        CHECK(s->simulation.set_actor({player, {}}) && s->combat.add_patient(player));
        if (shelter) CHECK(s->shelters.add_site({1}, {ShelterKind::OccupiedBuilding, {1}, {}, 10, 1, 2}));
        CHECK(s->director.start(seed, 2000));
    }
    unsigned& seen(DirectorEventKind kind) { return events[static_cast<unsigned>(kind)]; }
    void run(unsigned seconds, EntityId site = {}) {
        for (unsigned i = 0; i < seconds * 20; ++i) {
            CHECK(s->tick(site));
            for (const auto& e : s->director.events()) ++seen(e.kind);
            CHECK(s->director.alive() + s->director.down() == s->director.initial());
            CHECK(s->director.agents().size() <= DirectorWorld::max_active);
        }
    }
};

void test_signals() {
    const NoiseEvent shot{{}, 130, NoiseKind::Gunshot};
    CHECK(propagated_db(shot, {100, 0}, 0) == received_db(shot, {100, 0}, 0.) - 3);
    CHECK(propagated_db(shot, {500, 0}, 0) > propagated_db(shot, {500, 0}, 16));
    const Climate calm{15, 5, 0, 1}, rain{15, 5, 1, 1}, still{15, 0, 0, 1};
    CHECK(scent_transfer({}, {40, 0}, calm, 0) > 2 * scent_transfer({}, {-40, 0}, calm, 0)); // Downwind.
    CHECK(scent_transfer({}, {40, 0}, rain, 0) < 0.5 * scent_transfer({}, {40, 0}, calm, 0));
    CHECK(scent_transfer({}, {40, 0}, still, 0) < scent_transfer({}, {40, 0}, calm, 0));
    CHECK(scent_transfer({}, {}, calm, pi) == 1);
    CHECK(indoor_damping_db({.kind = ShelterKind::OccupiedBuilding, .rain_protection = 1}) == 15);
    CHECK(indoor_damping_db({.kind = ShelterKind::Camp, .rain_protection = 1}) == 0);
}

void test_setup_rules() {
    DirectorWorld d;
    CHECK(!d.add_cluster({}, 1) && !d.start(1, 50) && !d.start(1, NAN) && d.start(1, 1000) && !d.start(1, 1000));
    CHECK(!d.add_cluster({1001, 0}, 1) && !d.add_cluster({}, 0) && !d.add_cluster({}, 1001) && !d.add_cluster({NAN, 0}, 1));
    CHECK(d.add_cluster({10, 0}, 4) && d.initial() == 4 && d.alive() == 4 && d.down() == 0);
    CHECK(d.pressure({10, 0}) > d.pressure({900, 0}));
}

void test_noise_draws_clusters() {
    World loud, quiet, muffled(3, true), open(3, true);
    for (auto* w : {&loud, &quiet}) CHECK(w->s->director.add_cluster({400, 0}, 5));
    CHECK(loud.s->simulation.emit_noise({{}, 130, NoiseKind::Gunshot}));
    loud.run(60);
    quiet.run(60);
    CHECK(loud.seen(Heard) == 1 && quiet.seen(Heard) == 0);
    CHECK(loud.s->director.clusters().begin()->second.position.x < 340);
    CHECK(loud.s->director.heat_at({}) > 5 && quiet.s->director.heat_at({}) == 0);
    const double hot = loud.s->director.heat_at({});
    loud.run(60);
    CHECK(loud.s->director.heat_at({}) < hot);

    // The same 75 dB sound inside a building and out in the open.
    for (auto* w : {&muffled, &open}) CHECK(w->s->director.add_cluster({110, 0}, 5));
    CHECK(muffled.s->simulation.emit_noise({{}, 75, NoiseKind::Generator}));
    CHECK(open.s->simulation.emit_noise({{20, 0}, 75, NoiseKind::Generator}));
    muffled.run(1);
    open.run(1);
    CHECK(muffled.seen(Heard) == 0 && open.seen(Heard) == 1);
}

void test_scent() {
    World w; // Idle weather has a wind heading of zero, blowing towards +X.
    CHECK(w.s->director.add_cluster({80, 0}, 2) && w.s->director.add_cluster({-80, 0}, 2));
    CHECK(w.s->combat.wound(player, BodyZone::LeftArm, {50, 60}));
    w.run(1);
    const auto& c = w.s->director.clusters();
    CHECK(w.seen(Smelled) >= 1 && c.at(1).interest > 0);
    World rain;
    CHECK(rain.s->simulation.set_weather(WeatherState::Storm) && rain.s->director.add_cluster({100, 0}, 2));
    rain.run(1);
    CHECK(rain.seen(Smelled) == 0);
}

void test_horde_forms() {
    World w;
    for (Vec2 p : {Vec2{300, 0}, {310, 30}, {290, -30}}) CHECK(w.s->director.add_cluster(p, 5));
    CHECK(w.s->simulation.set_actor({player, {-900, 0}}));
    CHECK(w.s->simulation.emit_noise({{100, 0}, 130, NoiseKind::Gunshot}));
    w.run(240);
    CHECK(w.seen(HordeFormed) == 1 && w.s->director.clusters().size() == 1);
    CHECK(w.s->director.clusters().begin()->second.count == 15);
}

void test_budget_and_dispersal() {
    World w;
    CHECK(w.s->director.add_cluster({40, 0}, 40));
    w.run(1);
    CHECK(w.s->director.agents().size() == DirectorWorld::max_active && w.s->simulation.agents().size() == 25);
    CHECK(w.s->director.clusters().begin()->second.count == 15 && w.seen(Encounter) == 1);
    CHECK(w.s->combat.patients().size() == 26);
    CHECK(w.s->simulation.set_actor({player, {1500, 0}}));
    w.run(2);
    CHECK(w.s->director.agents().empty() && w.s->simulation.agents().empty() && w.s->combat.patients().size() == 1);
    // Released agents rejoin the group they came from.
    CHECK(w.s->director.clusters().size() == 1 && w.s->director.clusters().begin()->second.count == 40);

    World lone; // With no group nearby they form one.
    CHECK(lone.s->director.add_cluster({40, 0}, 3));
    lone.run(1);
    CHECK(lone.s->simulation.set_actor({player, {1500, 0}}));
    lone.run(2);
    CHECK(lone.seen(Dispersed) == 1 && lone.s->director.clusters().begin()->second.count == 3);
}

void test_attack_and_down() {
    World w;
    CHECK(w.s->director.add_cluster({4, 0}, 1));
    CHECK(w.s->simulation.emit_noise({{}, 60, NoiseKind::Door}));
    w.run(12);
    CHECK(w.seen(Attack) >= 2 && w.seen(Attack) <= 9); // One hit per 1.5 s at most.
    double trauma = 0;
    for (const auto& zone : w.s->combat.patients().at(player).zones) trauma += zone.trauma;
    CHECK(std::abs(trauma - 8. * w.seen(Attack)) < 1e-9 && w.s->combat.patients().at(player).zones[0].trauma == 0);
    CHECK(w.s->physiology.inspect().condition < 1);
    const EntityId target{w.s->director.agents().begin()->first.value};
    CHECK(target.value >= DirectorWorld::first_agent);
    for (int i = 0; i < 3; ++i) CHECK(w.s->combat.wound(target, BodyZone::Torso, {100, 40}));
    w.run(1);
    CHECK(w.seen(Down) == 1 && w.s->director.down() == 1 && w.s->director.alive() == 0);
    CHECK(!w.s->combat.patients().contains(target));
    w.run(120); // Nobody respawns.
    CHECK(w.s->director.alive() == 0);

    World safe(3, true); // Q152: walls hold while infected ignore doors and windows.
    CHECK(safe.s->director.add_cluster({4, 0}, 1));
    safe.run(12, {1});
    CHECK(safe.seen(Attack) == 0 && safe.s->simulation.actor()->indoors);
    safe.run(1);
    CHECK(!safe.s->simulation.actor()->indoors);
}

void test_pursuit_outlasts_suspicion() {
    // One shot far away. The group walks the whole distance across the hand-over at 70 m.
    World w;
    CHECK(w.s->simulation.set_actor({player, {0, 30}}) && w.s->director.add_cluster({200, 0}, 3));
    CHECK(w.s->simulation.emit_noise({{}, 130, NoiseKind::Gunshot}));
    double nearest = 1e9;
    const auto approach = [&](World& world, unsigned seconds) {
        for (unsigned i = 0; i < seconds; ++i) {
            world.run(1);
            for (const auto& [id, cooldown] : world.s->director.agents()) {
                const auto p = world.s->simulation.agents().at(id).position;
                nearest = std::min(nearest, std::hypot(p.x, p.y));
            }
        }
    };
    approach(w, 240);
    CHECK(w.seen(Encounter) >= 1 && nearest < 2);

    // The same for infected already near the player and unaware until the shot.
    World near_by;
    CHECK(near_by.s->simulation.set_actor({player, {0, 30}}) && near_by.s->director.add_cluster({60, 0}, 3));
    near_by.run(1);
    CHECK(near_by.s->director.agents().size() == 3 && near_by.s->simulation.emit_noise({{}, 130, NoiseKind::Gunshot}));
    nearest = 1e9;
    approach(near_by, 60);
    CHECK(nearest < 2);
}

void test_wander_is_bounded_and_seeded() {
    World a(11), b(11), c(12);
    for (auto* w : {&a, &b, &c}) {
        for (Vec2 p : {Vec2{1990, 1990}, {-1500, 0}, {0, -1900}}) CHECK(w->s->director.add_cluster(p, 3));
        w->run(1800);
        for (const auto& [id, cluster] : w->s->director.clusters())
            CHECK(std::abs(cluster.position.x) <= 2000 && std::abs(cluster.position.y) <= 2000);
    }
    CHECK(SessionSnapshot::save(*a.s) == SessionSnapshot::save(*b.s));
    CHECK(DirectorSave::save(a.s->director) != DirectorSave::save(c.s->director));
    CHECK(std::hypot(a.s->director.clusters().at(1).position.x - 1990,
                     a.s->director.clusters().at(1).position.y - 1990) > 50); // Q149, Q154.
}

void test_save() {
    World w;
    CHECK(w.s->director.add_cluster({30, 10}, 8) && w.s->director.add_cluster({500, 0}, 6));
    CHECK(w.s->simulation.emit_noise({{}, 130, NoiseKind::Gunshot}));
    w.run(7);
    CHECK(!w.s->director.agents().empty());
    std::unique_ptr<Session> copy;
    CHECK(SessionSnapshot::load(SessionSnapshot::save(*w.s), copy));
    for (int i = 0; i < 600; ++i) CHECK(w.s->tick() && copy->tick());
    CHECK(SessionSnapshot::save(*copy) == SessionSnapshot::save(*w.s));

    const auto good = DirectorSave::save(w.s->director);
    DirectorWorld d;
    CHECK(DirectorSave::load(good, d, w.s->simulation, w.s->combat) && DirectorSave::save(d) == good);
    CHECK(!DirectorSave::load(good, d, Simulation{}, w.s->combat)); // Handed-over agents must exist.
    for (const auto& [key, value] : {std::pair{"initial", 15}, {"substep", 20}, {"next_agent", 1}, {"next_cluster", 0}}) {
        auto root = json::parse(good).as<json::Object>();
        root[key] = value;
        CHECK(!DirectorSave::load(json::serialize(root), d, w.s->simulation, w.s->combat) && DirectorSave::save(d) == good);
    }
}
} // namespace

int main() {
    test_signals();
    test_setup_rules();
    test_noise_draws_clusters();
    test_scent();
    test_horde_forms();
    test_budget_and_dispersal();
    test_attack_and_down();
    test_pursuit_outlasts_suspicion();
    test_wander_is_bounded_and_seeded();
    test_save();
}
