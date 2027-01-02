#include "check.hpp"
#include "survival_core/slice.hpp"

#include <cmath>
#include <set>

using namespace survival_core;

namespace {
constexpr Surface surfaces[]{Surface::Asphalt, Surface::Gravel, Surface::Grass, Surface::ForestFloor,
                             Surface::InteriorWood, Surface::InteriorStone, Surface::Puddle};
constexpr double infected_db = 25;

void test_catalog() {
    const auto all = audio_catalog();
    CHECK(all.size() == static_cast<std::size_t>(AudioEventKind::BulletWhiz) + 1);
    std::set<std::string_view> cues;
    for (std::size_t i = 0; i < all.size(); ++i) {
        CHECK(static_cast<std::size_t>(all[i].kind) == i && &audio_profile(all[i].kind) == &all[i]);
        CHECK(all[i].source_db > 0 && all[i].source_db <= 130 && cues.insert(all[i].cue).second);
        // D-008: nothing the player hears may confirm a hit or a kill.
        for (const char* word : {"hit", "kill", "impact", "confirm"}) CHECK(all[i].cue.find(word) == all[i].cue.npos);
    }
    const auto db = [](AudioEventKind kind) { return audio_profile(kind).source_db; };
    CHECK(db(AudioEventKind::ShotSuppressed) < db(AudioEventKind::ShotUnsuppressed));
    CHECK(db(AudioEventKind::DoorWood) < db(AudioEventKind::DoorMetal));
    CHECK(db(AudioEventKind::BarricadeWood) < db(AudioEventKind::BarricadeMetal));
}

void test_footsteps() {
    for (auto surface : surfaces) {
        const auto level = [&](Gait gait, Quantity grams) { return footstep(surface, gait, grams, {}).source_db; };
        CHECK(level(Gait::Crouch, 5000) < level(Gait::Walk, 5000) && level(Gait::Walk, 5000) < level(Gait::Sprint, 5000));
        CHECK(level(Gait::Crouch, 0) < level(Gait::Crouch, 20000) && level(Gait::Crouch, 20000) < level(Gait::Crouch, 40000));
    }
    const auto walk = [](Surface s) { return footstep(s, Gait::Walk, 0, {}).source_db; };
    CHECK(walk(Surface::Grass) < walk(Surface::ForestFloor) && walk(Surface::ForestFloor) < walk(Surface::Asphalt));
    CHECK(walk(Surface::Asphalt) < walk(Surface::Puddle) && walk(Surface::Puddle) < walk(Surface::Gravel));
    // An empty-handed step on asphalt keeps the level used since Package 3.
    CHECK(std::abs(walk(Surface::Asphalt) - 42) < 0.01);
    CHECK(gear_rustle(45000, {}).source_db == gear_rustle(90000, {}).source_db);
    CHECK(footstep({}, Gait::Sprint, 0, {}).attention == NoiseKind::FootstepSprint);

    CHECK(weathered(Surface::Asphalt, 0.59) == Surface::Asphalt && weathered(Surface::Asphalt, 0.6) == Surface::Puddle);
    CHECK(weathered(Surface::InteriorWood, 1) == Surface::InteriorWood && weathered(Surface::Grass, 1) == Surface::Grass);
}

void test_propagation() {
    const ShelterSite house{ShelterKind::OccupiedBuilding, {1}, {}, 10, 1, 2, {}, {}}, other = house;
    const ShelterSite camp{ShelterKind::Camp, {2}, {}, 0, 1, 0, {}, {}};
    CHECK(occlusion_db(nullptr, nullptr) == 0 && occlusion_db(&house, &house) == 0 && occlusion_db(&camp, nullptr) == 0);
    CHECK(occlusion_db(&house, nullptr) == 15 && occlusion_db(nullptr, &house) == 15 && occlusion_db(&house, &other) == 30);

    const auto shot = audio_event(AudioEventKind::ShotUnsuppressed, {});
    double previous = 1e9;
    for (double d = 0; d <= 3000; d += 10) {
        const double heard = audible_db(shot, {d, 0}, 0, 0);
        CHECK(heard <= previous && std::isfinite(heard));
        CHECK(std::abs(audible_db(shot, {d, 0}, 12, 15) - (heard - 27)) < 1e-9);
        previous = heard;
    }
    for (double source : {28., 42., 98., 130.}) {
        const double radius = audible_radius_m(source, 0, 0, infected_db);
        const AudioEvent event{{}, {}, source, {}, {}};
        CHECK(audible_db(event, {radius, 0}, 0, 0) >= infected_db && audible_db(event, {radius + 0.01, 0}, 0, 0) < infected_db);
        CHECK(audible_radius_m(source, 10, 0, infected_db) < radius && audible_radius_m(source, 0, 15, infected_db) < radius);
    }
    CHECK(audible_radius_m(20, 0, 0, infected_db) == 0);

    const auto open = audio_cue(shot, {100, 0}, 0, 0), walled = audio_cue(shot, {100, 0}, 0, 30);
    CHECK(open.cue == "weapon.shot" && open.low_pass_hz == 20000 && walled.low_pass_hz == 1250);
    CHECK(walled.volume < open.volume && open.volume <= 1 && audio_cue(shot, {1e6, 0}, 0, 0).volume == 0);
    CHECK(!open.looping && audio_cue(audio_event(AudioEventKind::GeneratorHum, {}), {}, 0, 0).looping);
}

// The same events reach nearby infected and distant groups through the existing queue.
void test_ai_bridge() {
    const auto heard = [](AudioEventKind kind, double distance, WeatherState weather) {
        Session s;
        CHECK(s.simulation.set_weather(weather) && s.simulation.set_actor({{1}, {}}));
        CHECK(s.director.start(7, 3000) && s.director.add_cluster({distance, 0}, 4));
        CHECK(emit(s.simulation, audio_event(kind, {})) && s.tick());
        return s.director.clusters().begin()->second.interest > 0;
    };
    const double suppressed = audible_radius_m(audio_profile(AudioEventKind::ShotSuppressed).source_db, 0, 0, DirectorWorld::hearing_db);
    CHECK(heard(AudioEventKind::ShotSuppressed, suppressed - 5, WeatherState::Clear));
    CHECK(!heard(AudioEventKind::ShotSuppressed, suppressed + 5, WeatherState::Clear));
    CHECK(heard(AudioEventKind::ShotUnsuppressed, suppressed + 5, WeatherState::Clear));
    CHECK(!heard(AudioEventKind::ShotSuppressed, suppressed - 5, WeatherState::Storm));

    // Worlds queue their own engines, so a cue cannot be counted twice.
    Simulation sim;
    for (auto kind : {AudioEventKind::VehicleEngine, AudioEventKind::VehicleTire, AudioEventKind::GeneratorHum})
        CHECK(emit(sim, audio_event(kind, {})).error == ErrorCode::Conflict && sim.noises().empty());
    CHECK(vehicle_engine(VehicleKind::CombustionUtility, 8, {}).source_db == vehicle_noise_db(VehicleKind::CombustionUtility, 8));
    CHECK(vehicle_tire(Surface::Gravel, 8, {}).source_db == vehicle_tire(Surface::Asphalt, 8, {}).source_db + 6);
}

// The playable coordinator turns the host's ground trace into louder or quieter steps.
void test_slice_surface() {
    const auto suspicion = [](Surface surface) {
        auto seed = starter_seed();
        InfectedAgent agent;
        agent.id = {1};
        agent.position = agent.home_anchor = {0, 9};
        agent.speed = 0;
        agent.vision_range = 0;
        seed.agents = {agent};
        std::unique_ptr<SliceCoordinator> slice;
        CHECK(SliceCoordinator::create(std::move(seed), {}, slice));
        CHECK(slice->observe({{}, 1.8, false, surface}));
        for (int i = 0; i < 9; ++i) CHECK(slice->advance(Simulation::step_sec).result); // One stride.
        return slice->session().simulation.agents().at({1}).suspicion;
    };
    CHECK(suspicion(Surface::Gravel) > 0 && suspicion(Surface::Grass) == 0);
}
} // namespace

int main() {
    test_catalog();
    test_footsteps();
    test_propagation();
    test_ai_bridge();
    test_slice_surface();
    // Tables for the design notes.
    const auto row = [](std::string_view name, double db) {
        std::cout << name << ' ' << db;
        for (double threshold : {infected_db, DirectorWorld::hearing_db})
            for (double masking : {0., effects(WeatherState::Storm).acoustic_masking_db})
                std::cout << ' ' << std::lround(audible_radius_m(db, masking, 0, threshold));
        std::cout << '\n';
    };
    std::cout << "cue source_db near_clear near_storm far_clear far_storm\n";
    for (const auto& p : audio_catalog()) row(p.cue, p.source_db);
    const char* names[]{"asphalt", "gravel", "grass", "forest_floor", "interior_wood", "interior_stone", "puddle"};
    for (auto s : surfaces) for (auto g : {Gait::Crouch, Gait::Walk, Gait::Sprint})
        row(std::string(names[static_cast<int>(s)]) + (g == Gait::Crouch ? "/crouch" : g == Gait::Walk ? "/walk" : "/sprint"),
            footstep(s, g, 10000, {}).source_db);
}
