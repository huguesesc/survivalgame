#include "benchmark.hpp"
#include "survival_core/json.hpp"
#include "survival_core/session_snapshot.hpp"

#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <iomanip>
#include <initializer_list>
#include <sstream>
#include <stdexcept>
#include <vector>

namespace survival_core::bench {
namespace {
using Clock = std::chrono::steady_clock;
using Duration = Clock::duration;

double microseconds(Duration duration) {
    const auto us = std::chrono::duration<double, std::micro>(duration).count();
    if (!(us > 0 && std::isfinite(us))) throw std::runtime_error("invalid timing");
    return us;
}

void require(Result result, const char* operation) {
    if (!result) throw std::runtime_error(operation);
}

Latency distribution(std::vector<Duration>& samples) {
    std::sort(samples.begin(), samples.end());
    auto rank = [&](unsigned percent) {
        return microseconds(samples[(samples.size() * percent + 99) / 100 - 1]);
    };
    const auto limit = std::chrono::milliseconds(Simulation::step_ms);
    const auto over = std::upper_bound(samples.begin(), samples.end(), limit);
    return {rank(50), rank(95), rank(99), rank(100),
            static_cast<std::size_t>(samples.end() - over)};
}

void populate(Session& s) {
    PhysicalInventory inv;
    inv.containers[{1}] = {ContainerKind::WorldContainer, 10000, 10000, 20};
    inv.definitions["raw_food"] = {100, 100};
    inv.items[{1}] = {"raw_food", {1}};
    require(InventoryWorld::create(std::move(inv), s.inventory), "inventory setup");
    require(s.shelters.add_site({1}, {ShelterKind::OccupiedBuilding, {1}, {}, 5, 0.8, 2,
                                      {500, 100, 50, true, true}}), "shelter setup");
    require(s.vehicles.add_vehicle({2}, {VehicleKind::QuietEv, {2}, {3}, 100}), "vehicle setup");
    require(s.combat.add_patient({3}), "patient setup");
    require(s.combat.wound({3}, BodyZone::LeftArm, {50, 10}), "wound setup");
    require(s.combat.add_component({4}, ComponentKind::Door, Material::Wood, 1), "door setup");
    require(s.simulation.set_weather(WeatherState::Rain), "weather setup");
    require(s.simulation.set_actor({{3}, {}, Stance::Crouching, false, true}), "actor setup");
    for (unsigned i = 0; i < agents; ++i) {
        InfectedAgent a{};
        a.id = {i + 1};
        const double y = i * 2.0;
        a.position = a.home_anchor = {0, y};
        a.waypoints = {{40, y}, {40, y + 5}, {0, y + 5}, {0, y}};
        require(s.simulation.add_agent(std::move(a)), "agent setup");
    }
}

// Outside the timed interval. The canonical codec also rejects any nonfinite
// field in the entire final snapshot, including optional and static values.
void check_state(const Session& s) {
    auto finite = [](std::initializer_list<double> values) {
        for (double v : values)
            if (!std::isfinite(v)) throw std::runtime_error("nonfinite simulation state");
    };
    const auto& v = s.physiology.inspect();
    const auto& car = s.vehicles.vehicles().at({2});
    const auto& patient = s.combat.patients().at({3});
    const auto* food = s.inventory.find_item({1});
    if (!food) throw std::runtime_error("missing stored food");
    finite({v.hunger, v.thirst, v.fatigue, v.wetness, v.body_c, v.condition,
            car.position.x, car.position.y, car.energy, car.heading,
            patient.blood_volume, patient.shock, s.shelters.sites().at({1}).grid.charge_wh,
            food->spoilage, s.simulation.clock().hour(), s.combat.components().at({4}).health});
    for (const auto& [id, a] : s.simulation.agents()) {
        finite({a.position.x, a.position.y, a.heading, a.suspicion});
        if (a.last_known) finite({a.last_known->x, a.last_known->y});
        if (a.last_track) finite({a.last_track->x, a.last_track->y});
    }
    for (const auto& t : s.simulation.tracks())
        finite({t.position.x, t.position.y, t.heading, t.age_sec, t.intensity});
}

Result drive(Session& s) {
    return s.vehicles.drive_step({2}, 5, 0, s.simulation);
}

struct ImpactTiming {
    Duration elapsed{};
    unsigned count{};
};

template<class Step>
Latency replay(Session& s, Step step, ImpactTiming& impacts) {
    populate(s);
    std::vector<Duration> samples;
    samples.reserve(ticks);
    for (unsigned i = 0; i < warmup + ticks; ++i) {
        if (i % 20 == 0)
            require(s.simulation.emit_noise({{4, 2}, 53, NoiseKind::FootstepSprint}), "noise");
        if (i % 100 == 0) {
            Impact hit;
            const auto start = Clock::now();
            require(s.combat.strike({4}, {100, 1}, 10, hit), "impact");
            if (i >= warmup) {
                impacts.elapsed += Clock::now() - start;
                ++impacts.count;
            }
            if (!hit.penetrated() || !std::isfinite(hit.residual.damage) ||
                !std::isfinite(hit.residual.velocity)) throw std::runtime_error("invalid impact");
        }
        if (i < warmup) {
            require(drive(s), "warmup drive");
            require(s.tick({1}), "warmup tick");
        } else {
            samples.push_back(step(s));
        }
        check_state(s);
    }
    if (s.combat.components().at({4}).state() != ComponentState::Damaged ||
        s.simulation.agents().size() != agents || s.simulation.tracks().empty() ||
        s.physiology.inspect().hunger <= 0 || s.combat.patients().at({3}).blood_volume >= 100 ||
        s.vehicles.vehicles().at({2}).energy >= 100 || s.inventory.find_item({1})->spoilage <= 0)
        throw std::runtime_error("inactive workload");
    return distribution(samples);
}

void measure_inventory(Report& report) {
    // The core owns container membership. This local 8x8 projection measures
    // first-free placement of one-slot items without inventing a gameplay rule.
    constexpr unsigned cells = 8 * 8, batches = 32;
    PhysicalInventory initial;
    initial.containers[{1}] = {ContainerKind::PlayerRig, 10000, 10000, cells};
    initial.containers[{2}] = {ContainerKind::WorldContainer, 10000, 10000, cells};
    initial.definitions["tool"] = {100, 100};
    std::array<ItemId, cells> order{};
    for (unsigned i = 0; i < cells; ++i) {
        order[i] = {i + 1};
        initial.items[order[i]] = {"tool", {1}};
    }
    InventoryWorld world;
    require(InventoryWorld::create(initial, world), "grid setup");
    SplitMix64 rng(19);
    Duration placement{}, lookup{}, transfer{};
    ContainerId source{1}, destination{2};
    for (unsigned batch = 0; batch < batches; ++batch) {
        for (unsigned n = cells; n > 1; --n) std::swap(order[n - 1], order[rng.next() % n]);
        std::array<ItemId, cells> grid{};
        const auto start = Clock::now();
        for (auto id : order) {
            auto slot = std::find(grid.begin(), grid.end(), ItemId{});
            if (slot == grid.end()) throw std::runtime_error("grid full");
            *slot = id;
        }
        const auto placed = Clock::now();
        for (auto id : grid) {
            const auto* item = world.find_item(id);
            if (!item || item->location != source) throw std::runtime_error("lookup mismatch");
        }
        const auto found = Clock::now();
        for (auto id : grid) require(world.transfer_item(id, source, destination), "transfer");
        transfer += Clock::now() - found;
        lookup += found - placed;
        placement += placed - start;
        if (grid != order) throw std::runtime_error("placement mismatch");
        std::swap(source, destination);
    }
    constexpr unsigned count = cells * batches;
    if (world.revision() != count || world.view(0).physical != initial)
        throw std::runtime_error("inventory mismatch");
    report.placement_per_sec = count * 1e6 / microseconds(placement);
    report.lookup_per_sec = count * 1e6 / microseconds(lookup);
    report.transfer_per_sec = count * 1e6 / microseconds(transfer);
}

void measure_snapshot(Report& report, const Session& session, const std::string& baseline) {
    Duration encode{}, decode{};
    std::unique_ptr<Session> restored;
    for (unsigned i = 0; i < snapshots; ++i) {
        const auto start = Clock::now();
        const auto bytes = SessionSnapshot::save(session);
        const auto saved = Clock::now();
        const auto result = SessionSnapshot::load(bytes, restored);
        decode += Clock::now() - saved;
        encode += saved - start;
        require(result, "snapshot restore");
        if (bytes != baseline || SessionSnapshot::save(*restored) != baseline)
            throw std::runtime_error("snapshot mismatch");
    }
    report.snapshot_bytes = baseline.size();
    const double total = static_cast<double>(baseline.size()) * snapshots;
    report.serialize_mb_s = total / microseconds(encode);
    report.deserialize_mb_s = total / microseconds(decode);
    report.round_trip_us = microseconds(encode + decode) / snapshots;
}
} // namespace

// Replay in Session::advance order. Clock reads for attribution never enter
// the integrated tick samples. A change in update order must still replay exactly.
struct StepProfiler {
    Duration vehicle{}, shelter{}, physiology{}, medical{};

    Duration step(Session& s) {
        const auto& site = s.shelters.sites().at({1});
        const auto start = Clock::now();
        require(drive(s), "drive");
        const auto driven = Clock::now();
        require(s.shelters.tick(s.simulation), "shelter");
        const auto powered = Clock::now();
        s.physiology.tick(s.simulation, &site, false);
        const auto fed = Clock::now();
        require(s.combat.tick_seconds(Simulation::step_sec), "medical");
        const auto treated = Clock::now();
        require(s.simulation.tick(Simulation::step_sec), "simulation");
        const auto end = Clock::now();
        vehicle += driven - start;
        shelter += powered - driven;
        physiology += fed - powered;
        medical += treated - fed;
        return end - treated;
    }
};

Report run() {
    Report report;
    Session session, profiled;
    ImpactTiming impacts;
    report.tick_us = replay(session, [](Session& s) {
        const auto start = Clock::now();
        require(drive(s), "drive");
        require(s.tick({1}), "session tick");
        return Clock::now() - start;
    }, impacts);
    StepProfiler profiler;
    report.simulation_us = replay(profiled, [&](Session& s) { return profiler.step(s); }, impacts);
    report.impact_us = microseconds(impacts.elapsed) / impacts.count;
    report.vehicle_us = microseconds(profiler.vehicle) / ticks;
    report.shelter_us = microseconds(profiler.shelter) / ticks;
    report.physiology_us = microseconds(profiler.physiology) / ticks;
    report.medical_us = microseconds(profiler.medical) / ticks;
    const auto bytes = SessionSnapshot::save(session);
    if (SessionSnapshot::save(profiled) != bytes) throw std::runtime_error("replay mismatch");
    report.checksum = json::parse(bytes).at("checksum").uint();
    measure_snapshot(report, session, bytes);
    measure_inventory(report);
    return report;
}

std::string Report::json() const {
    using json::Object;
    auto latency = [](Latency d) {
        return Object{{"p50", d.p50}, {"p95", d.p95}, {"p99", d.p99}, {"max", d.max},
                      {"over_step", d.over_step}};
    };
    return json::serialize(Object{
        {"ticks", ticks}, {"warmup", warmup}, {"agents", agents}, {"step_ms", Simulation::step_ms},
        {"tick_us", latency(tick_us)}, {"simulation_us", latency(simulation_us)},
        {"mean_impact_us", impact_us},
        {"mean_step_us", Object{{"combat_medical", medical_us}, {"vehicle", vehicle_us},
                                {"shelter", shelter_us}, {"physiology", physiology_us}}},
        {"inventory_items_per_sec", Object{{"placement", placement_per_sec}, {"lookup", lookup_per_sec},
                                          {"transfer", transfer_per_sec}}},
        {"snapshot", Object{{"bytes", snapshot_bytes}, {"round_trips", snapshots},
                            {"serialize_mb_s", serialize_mb_s}, {"deserialize_mb_s", deserialize_mb_s},
                            {"round_trip_us", round_trip_us}}},
        {"checksum", std::to_string(checksum)}, {"deterministic", true}, {"nonfinite", 0}});
}

std::string Report::markdown() const {
    std::ostringstream out;
    out << std::fixed << std::setprecision(3)
        << "### Offline CPU benchmark\n\n"
        << agents << " agents, " << warmup << " warm-up and " << ticks << " measured "
        << Simulation::step_ms << " ms steps per replay.\n\n"
        << "| Latency (us) | p50 | p95 | p99 | max | Over step |\n|---|---:|---:|---:|---:|---:|\n";
    auto row = [&](const char* name, Latency d) {
        out << "| " << name << " | " << d.p50 << " | " << d.p95 << " | "
            << d.p99 << " | " << d.max << " | " << d.over_step << " |\n";
    };
    row("Drive + session", tick_us);
    row("Simulation / stealth", simulation_us);
    out << "\n- Mean step (us) · combat/medical " << medical_us << ", vehicle " << vehicle_us
        << ", shelter " << shelter_us << ", physiology " << physiology_us
        << "\n- Mean impact (us) · " << impact_us
        << "\n- Inventory (items/s) · grid placement " << placement_per_sec << ", lookup "
        << lookup_per_sec << ", transfer " << transfer_per_sec
        << "\n- Snapshot (" << snapshot_bytes << " bytes, " << snapshots << " in-memory round trips) · "
        << "serialize " << serialize_mb_s << " MB/s, deserialize " << deserialize_mb_s
        << " MB/s, mean round trip " << round_trip_us << " us"
        << "\n- Replays matched, checksum `" << checksum << "`, zero nonfinite values.";
    return out.str();
}
} // namespace survival_core::bench
