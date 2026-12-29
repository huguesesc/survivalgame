#include "session_fixture.hpp"
#include "survival_core/json.hpp"

#include <cmath>
#include <numbers>
#include <set>

using namespace survival_core;
using enum WeatherState;

namespace {
bool near_to(double a, double b, double tolerance = 1e-9) { return std::abs(a - b) <= tolerance; }

void test_curves() {
    for (double cloud : {0., 1.}) {
        for (double h = 0; h < 24; h += 0.25) {
            CHECK(diurnal_temperature(h, cloud) >= diurnal_temperature(6, cloud));
            CHECK(diurnal_temperature(h, cloud) <= diurnal_temperature(15, cloud));
        }
        CHECK(near_to(diurnal_temperature(23.9999, cloud), diurnal_temperature(0, cloud), 1e-3)); // Midnight.
    }
    CHECK(diurnal_temperature(15, 1) < diurnal_temperature(15, 0) && diurnal_temperature(6, 1) > diurnal_temperature(6, 0));
    CHECK(near_to(solar_elevation(12), (90 - 43.29) * std::numbers::pi / 180));
    CHECK(near_to(solar_elevation(6), 0) && near_to(solar_elevation(18), 0) && solar_elevation(0) < -0.8);
}

void test_commands() {
    Simulation sim;
    WeatherWorld w;
    CHECK(w.force(Rain, 1, sim).error == ErrorCode::Conflict && !w.active());
    CHECK(!w.start(1, static_cast<WeatherState>(9), sim) && !w.active());
    CHECK(w.start(1, Clear, sim) && w.active() && sim.weather() == Clear);
    const auto before = WeatherSave::save(w);
    CHECK(!w.force(Rain, 0, sim) && !w.force(Rain, NAN, sim) && !w.force(Rain, 241, sim) &&
          !w.force(static_cast<WeatherState>(9), 1, sim));
    CHECK(WeatherSave::save(w) == before);
    CHECK(w.force(Fog, 1, sim) && w.state() == Fog && sim.weather() == Fog && w.sample().fog < 0.5); // Blends in.

    Session idle; // Without a start, the fixed profiles still apply.
    CHECK(idle.simulation.set_weather(Rain) && idle.tick());
    CHECK(idle.simulation.weather() == Rain && idle.simulation.weather_effects().acoustic_masking_db == 12);
}

void test_long_cycle() {
    Session a, b, other;
    for (auto* s : {&a, &b, &other}) CHECK(s->simulation.configure_clock(1, 0)); // 1,200 steps per day.
    CHECK(a.weather.start(42, Clear, a.simulation) && b.weather.start(42, Clear, b.simulation));
    CHECK(other.weather.start(43, Clear, other.simulation));
    std::set<WeatherState> seen;
    bool mistral = false;
    double noon = 1, midnight = 0;
    for (int i = 0; i < 1200 * 40; ++i) {
        CHECK(a.tick() && b.tick() && other.tick());
        const auto& w = a.weather;
        const auto climate = a.simulation.climate();
        const auto fx = a.simulation.weather_effects();
        seen.insert(w.state());
        mistral |= w.mistral();
        for (double v : {w.sample().cloud, w.sample().rain, w.sample().fog, w.ground_wetness(), climate.sunlight})
            CHECK(v >= 0 && v <= 1);
        CHECK(climate.ambient_c > -10 && climate.ambient_c < 30 && climate.wind_mps >= 0 && climate.wind_mps < 25);
        CHECK(fx.visibility_multiplier > 0 && fx.visibility_multiplier <= 1 && fx.acoustic_masking_db >= 0 &&
              fx.track_decay_multiplier > 0 && climate.drying > 0);
        const double hour = a.simulation.clock().hour(), light = a.simulation.ambient_light();
        CHECK(light >= 0.015 && light <= 1);
        if (hour > 11.5 && hour < 12.5) noon = std::min(noon, light);
        if (hour > 23 || hour < 1) midnight = std::max(midnight, light);
        if (hour < 5 || hour > 19) CHECK(climate.sunlight == 0);
    }
    CHECK(seen.size() == 5 && mistral && noon > 3 * midnight);
    CHECK(SessionSnapshot::save(a) == SessionSnapshot::save(b));
    CHECK(WeatherSave::save(a.weather) != WeatherSave::save(other.weather));
    CHECK(a.simulation.clock().days() == 40);
}

void test_rain_effects() {
    Session s;
    CHECK(s.simulation.set_actor({{1}, {}}) && s.weather.start(7, Clear, s.simulation));
    steps(s, 20);
    const auto dry = s.simulation.weather_effects();
    const double sun = s.simulation.climate().sunlight, light = s.simulation.ambient_light();
    CHECK(s.weather.force(Storm, 2, s.simulation));
    steps(s, 6000); // One game hour at the default 120-minute day.
    const auto wet = s.simulation.weather_effects();
    CHECK(s.weather.sample().rain > 0.8 && s.weather.ground_wetness() > 0.9);
    CHECK(wet.acoustic_masking_db > dry.acoustic_masking_db + 12 && wet.visibility_multiplier < dry.visibility_multiplier);
    CHECK(wet.track_decay_multiplier > 3 * dry.track_decay_multiplier);
    CHECK(s.simulation.climate().sunlight < sun && s.simulation.ambient_light() < light);
    CHECK(s.physiology.inspect().wetness > 0.4);
    // After the rain the ground holds prints longer, then dries.
    CHECK(s.weather.force(Clear, 20, s.simulation));
    steps(s, 12000);
    CHECK(s.weather.sample().rain < 0.05 && s.simulation.weather_effects().track_decay_multiplier < 1);
    const double damp = s.weather.ground_wetness();
    // Prints on damp ground outlive the 60 s of dry ground and must survive a save.
    CHECK(s.simulation.set_actor({{1}, {5, 0}}));
    steps(s, 1300);
    CHECK(s.simulation.tracks().size() == 1 && s.simulation.tracks()[0].age_sec > 64);
    std::unique_ptr<Session> copy;
    CHECK(SessionSnapshot::load(SessionSnapshot::save(s), copy) && copy->simulation.tracks().size() == 1);
    steps(s, 12000);
    CHECK(s.simulation.tracks().empty());
    CHECK(s.weather.ground_wetness() < damp);
}

void test_save() {
    Session s;
    CHECK(s.simulation.configure_clock(1, 5) && s.weather.start(99, Overcast, s.simulation));
    steps(s, 777);
    std::unique_ptr<Session> copy;
    CHECK(SessionSnapshot::load(SessionSnapshot::save(s), copy));
    CHECK(copy->simulation.ambient_light() == s.simulation.ambient_light()); // Conditions are republished at once.
    CHECK(copy->simulation.climate().ambient_c == s.simulation.climate().ambient_c);
    for (int i = 0; i < 5; ++i) {
        steps(s, 500);
        steps(*copy, 500);
        CHECK(SessionSnapshot::save(*copy) == SessionSnapshot::save(s));
    }
    const auto good = WeatherSave::save(s.weather);
    WeatherWorld w;
    Simulation sim;
    CHECK(WeatherSave::load(good, w, sim) && WeatherSave::save(w) == good);
    const auto reject = [&](const char* key, json::Value value, ErrorCode expected = ErrorCode::InvalidSave) {
        auto root = json::parse(good).as<json::Object>();
        root[key] = std::move(value);
        CHECK(WeatherSave::load(json::serialize(root), w, sim).error == expected && WeatherSave::save(w) == good);
    };
    reject("state", 5);
    reject("remaining_steps", 0);
    reject("ground_wetness", 1.5);
    reject("wind_heading", 9.0);
    reject("now", json::Object{{"cloud", 2.0}, {"rain", 0.0}, {"fog", 0.0}, {"wind_mps", 1.0}});
    reject("extra", 1);
    reject("schema_version", 2, ErrorCode::UnsupportedVersion);
}
} // namespace

int main() {
    test_curves();
    test_commands();
    test_long_cycle();
    test_rain_effects();
    test_save();
}
