#include "check.hpp"
#include "survival_core/json.hpp"
#include "survival_core/simulation.hpp"

#include <chrono>
#include <cmath>
#include <iomanip>
#include <limits>
#include <numbers>

using namespace survival_core;
namespace {
using enum WeatherState;
using enum InfectedState;
constexpr auto step = Simulation::step_sec;

InfectedAgent guard(std::uint64_t id = 1) {
    InfectedAgent a;
    a.id = AgentId{id};
    return a;
}

void clock_weather() {
    Simulation s;
    CHECK(s.clock().day_minutes() == 120);
    for (auto minutes : {60u,120u,180u}) {
        CHECK(s.configure_clock(minutes,0));
        CHECK(s.clock().solar_elevation() < 0 && s.clock().ambient_light() < 0.05);
        CHECK(s.tick(minutes * 15));
        double dawn = s.clock().ambient_light();
        CHECK(s.clock().hour() == 6 && dawn >= 0.05 && dawn < 0.5);
        CHECK(s.tick(minutes * 15));
        CHECK(s.clock().solar_elevation() > 0 && s.clock().ambient_light() == 1);
        CHECK(s.tick(minutes * 30));
        CHECK(s.clock().hour() == 0 && s.clock().days() == 1);
    }
    CHECK(!s.configure_clock(0,12));
    CHECK(!s.tick(-1));
    CHECK(!s.tick(std::numeric_limits<double>::quiet_NaN()));
    CHECK(effects(Fog).visibility_multiplier < effects(Rain).visibility_multiplier);
    CHECK(effects(Overcast).visibility_multiplier < effects(Clear).visibility_multiplier);
    CHECK(effects(Storm).track_decay_multiplier > effects(Rain).track_decay_multiplier);
    for (auto kind : {NoiseKind::FootstepWalk,NoiseKind::FootstepSprint,NoiseKind::Door,
                      NoiseKind::Vehicle,NoiseKind::Gunshot}) {
        NoiseEvent event{{0,0},50,kind};
        CHECK(received_db(event,{0,0},Clear) == 50);
        CHECK(received_db(event,{10,0},Clear) == 30);
        CHECK(received_db(event,{10,0},Rain) == 18);
        CHECK(received_db(event,{100,0},Storm) < 0);
    }
}

void tracks() {
    Simulation dry;
    CHECK(dry.set_actor({{1},{0,0}}));
    CHECK(dry.tick(step));
    CHECK(dry.tracks().empty());
    CHECK(dry.set_actor({{1},{0,1}}));
    CHECK(dry.tick(step));
    CHECK(dry.tracks().size() == 1);
    CHECK(dry.tracks().front().heading == std::numbers::pi / 2);
    CHECK(dry.tracks().front().position == Vec2{0,1});
    auto wet = dry, storm = dry;
    CHECK(wet.set_weather(Rain) && storm.set_weather(Storm));
    CHECK(dry.tick(10) && wet.tick(10) && storm.tick(10));
    CHECK(storm.tracks().empty());
    CHECK(dry.tracks().size() == 1 && wet.tracks().size() == 1);
    CHECK(std::abs(dry.tracks().front().age_sec - 10) < 1e-10);
    CHECK(wet.tracks().front().intensity < dry.tracks().front().intensity);
    CHECK(wet.tick(10) && wet.tracks().empty());
    CHECK(dry.tick(50) && dry.tracks().empty());
    for (int i = 0; i < 1100; ++i) {
        CHECK(dry.set_actor({{1},{double(i),1}}));
        CHECK(dry.tick(step));
    }
    CHECK(dry.tracks().size() == Simulation::max_tracks);
}

void stealth() {
    auto a = guard();
    Actor player{{7},{20,0}};
    CHECK(sees(a,player,1,Clear));
    CHECK(!sees(a,player,1,Fog));
    player.stance = Stance::Prone;
    CHECK(!sees(a,player,1,Clear));
    player.position = {-1,0};
    CHECK(!sees(a,player,1,Clear));
    player.position = {5,0};
    CHECK(!sees(a,player,0.015,Rain));
    player.tablet_glow = true;
    CHECK(sees(a,player,0.015,Rain));
    player.tablet_glow = false;

    Simulation s;
    CHECK(s.add_agent(a));
    CHECK(!s.add_agent(a));
    CHECK(s.configure_clock(120,0));
    CHECK(s.set_weather(Rain));
    CHECK(s.set_actor(player));
    CHECK(s.tick(2));
    const auto& agent = s.agents().at({1});
    CHECK(agent.state == Idle && agent.suspicion == 0);
    player.flashlight = true;
    CHECK(s.set_actor(player));
    CHECK(s.tick(step) && agent.state == Investigate);
    CHECK(s.tick(0.35) && agent.state == Alert);
    CHECK(s.tick(0.5) && agent.state == Hunt && agent.suspicion == 1);
    CHECK(agent.position.x > 0 && agent.last_known == player.position);
    player.position = {-100,0};
    CHECK(s.set_actor(player));
    CHECK(s.tick(step));
    CHECK(agent.last_known == Vec2{5,0}); // no knowledge of the hidden actor
    CHECK(s.tick(15) && agent.state == Idle && agent.position == agent.home_anchor);

    Simulation quiet;
    CHECK(quiet.add_agent(guard()));
    NoiseEvent walk{{-10,0},50,NoiseKind::FootstepWalk};
    CHECK(quiet.set_weather(Rain) && quiet.emit_noise(walk) && quiet.tick(step));
    const auto& listener = quiet.agents().at({1});
    CHECK(listener.state == Idle);
    CHECK(quiet.set_weather(Clear) && quiet.emit_noise(walk) && quiet.tick(step));
    CHECK(listener.state == Investigate && listener.position.x < 0);
    CHECK(quiet.emit_noise({{0,5},105,NoiseKind::Gunshot}));
    CHECK(quiet.tick(step) && listener.state == Hunt && listener.position.y > 0);
}

Simulation population() {
    Simulation s;
    CHECK(s.configure_clock(180,17.92));
    CHECK(s.set_weather(Overcast));
    CHECK(s.set_actor({{901},{10,4},Stance::Crouching,false,true}));
    for (int i = 0; i < 32; ++i) {
        auto a = guard(100 + i);
        double y = 2.0 * i;
        a.home_anchor = a.position = {0,y};
        a.waypoints = {{3,y},{50,y},{50,y+5},{0,y+5}};
        a.speed = 1.0 + 0.05 * i;
        a.half_angle = 1.12;
        a.hearing_threshold_db = 27.5;
        a.vision_range = 30;
        CHECK(s.add_agent(a));
    }
    return s;
}

void persistence() {
    auto s = population();
    CHECK(s.tick(3.017));
    CHECK(!s.tracks().empty() && s.agents().size() == 32);
    CHECK(s.agents().at({100}).state == Hunt);
    CHECK(s.agents().at({131}).state == Patrol && s.agents().at({131}).waypoint == 1);
    CHECK(s.emit_noise({{6,4},60,NoiseKind::Door}));
    auto bytes = SimulationSave::save(s);
    Simulation loaded;
    CHECK(SimulationSave::load(bytes,loaded));
    CHECK(loaded.agents().size() == 32 && SimulationSave::save(loaded) == bytes);
    CHECK(s.tick(1.033));
    for (int i = 0; i < 103; ++i) CHECK(loaded.tick(0.01));
    CHECK(loaded.tick(0.003));
    CHECK(SimulationSave::save(s) == SimulationSave::save(loaded));
    CHECK(s.agents().at({110}).last_known == Vec2{6,4});
    auto before = SimulationSave::save(loaded);
    CHECK(!SimulationSave::load(bytes.substr(0,bytes.size()-1),loaded));
    auto broken = json::parse(bytes).as<json::Object>();
    broken["weather"] = 99;
    CHECK(!SimulationSave::load(json::serialize(broken),loaded));
    broken["weather"] = 0;
    auto& agents = std::get<json::Array>(broken.at("agents").data);
    agents.push_back(agents.front());
    CHECK(!SimulationSave::load(json::serialize(broken),loaded));
    agents.pop_back();
    auto& first = std::get<json::Object>(agents.front().data);
    first["suspicion"] = 1.5;
    CHECK(!SimulationSave::load(json::serialize(broken),loaded));
    CHECK(before == SimulationSave::save(loaded));
}

void benchmark() {
    using Clock = std::chrono::steady_clock;
    auto s = population();
    constexpr int ticks = 1000;
    Clock::duration total{}, longest{};
    for (int i = 0; i < ticks; ++i) {
        if (i % 20 == 0) CHECK(s.emit_noise({{5,3},53,NoiseKind::FootstepSprint}));
        const auto start = Clock::now();
        auto result = s.tick(step);
        const auto elapsed = Clock::now() - start;
        CHECK(result);
        total += elapsed;
        if (elapsed > longest) longest = elapsed;
    }
    CHECK(s.agents().size() == 32 && !s.tracks().empty());
    for (const auto& entry : s.agents()) CHECK(entry.second.state != Idle);
    using Milliseconds = std::chrono::duration<double,std::milli>;
    std::cout << std::fixed << std::setprecision(9) << "32 agents, " << ticks
              << " ticks, average " << Milliseconds(total).count()/ticks
              << " ms/tick, max " << Milliseconds(longest).count() << " ms/tick\n";
}
} // namespace

int main() {
    clock_weather();
    tracks();
    stealth();
    persistence();
    benchmark();
}
