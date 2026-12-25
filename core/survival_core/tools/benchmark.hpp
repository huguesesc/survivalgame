#pragma once

#include <cstddef>
#include <cstdint>
#include <string>

namespace survival_core::bench {

inline constexpr unsigned ticks = 10'000, warmup = 200, agents = 32, snapshots = 20;

struct Latency {
    double p50, p95, p99, max;
    std::size_t over_step;
};

struct Report {
    Latency tick_us{}, simulation_us{};
    double impact_us{}, medical_us{}, vehicle_us{}, shelter_us{}, physiology_us{};
    double placement_per_sec{}, lookup_per_sec{}, transfer_per_sec{};
    double serialize_mb_s{}, deserialize_mb_s{}, round_trip_us{};
    std::size_t snapshot_bytes{};
    std::uint64_t checksum{};

    std::string json() const;
    std::string markdown() const;
};

// Throws on rejected commands, nonfinite samples or divergent replays.
Report run();

} // namespace survival_core::bench
