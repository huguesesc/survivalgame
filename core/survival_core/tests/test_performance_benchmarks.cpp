#include "benchmark.hpp"
#include "check.hpp"
#include "survival_core/json.hpp"

#include <cmath>

using namespace survival_core;

int main() {
    const auto first = bench::run();
    const auto second = bench::run();
    CHECK(first.checksum != 0 && first.checksum == second.checksum);
    CHECK(first.snapshot_bytes > 0 && first.snapshot_bytes == second.snapshot_bytes);
    for (const auto& r : {first, second}) {
        // Sanity only. CI host speed and scheduler pauses are not gameplay gates.
        for (auto d : {r.tick_us, r.simulation_us}) {
            CHECK(0 < d.p50 && d.p50 <= d.p95 && d.p95 <= d.p99 && d.p99 <= d.max);
            CHECK(d.max < 60e6);
            CHECK(d.over_step <= bench::ticks);
        }
        for (double us : {r.impact_us, r.medical_us, r.vehicle_us, r.shelter_us,
                          r.physiology_us, r.round_trip_us})
            CHECK(std::isfinite(us) && us > 0 && us < 60e6);
        for (double rate : {r.placement_per_sec, r.lookup_per_sec, r.transfer_per_sec,
                            r.serialize_mb_s, r.deserialize_mb_s})
            CHECK(std::isfinite(rate) && rate > 0 && rate < 1e12);
        const auto doc = json::parse(r.json());
        CHECK(doc.at("ticks").uint() >= 10000 && doc.at("agents").uint() == 32);
        CHECK(doc.at("nonfinite").uint() == 0 && doc.at("deterministic").as<bool>());
        CHECK(doc.at("checksum").as<std::string>() == std::to_string(first.checksum));
        CHECK(doc.at("tick_us").at("p99").number() == r.tick_us.p99);
        CHECK(doc.at("snapshot").at("round_trips").uint() == 20);
        CHECK(r.markdown().find(std::to_string(first.checksum)) != std::string::npos);
    }
}
