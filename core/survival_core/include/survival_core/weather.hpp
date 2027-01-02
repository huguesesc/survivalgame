#pragma once

#include "simulation.hpp"

namespace survival_core {

// Experimental mid-season day at 43.29° N (Gémenos). Seasons stay open under Q167.
double diurnal_temperature(double hour, double cloud); // °C, lowest at 06:00 and highest at 15:00.
double solar_elevation(double hour);                   // Radians on an equinox.

// Continuous conditions. Cloud, rain and fog are 0..1.
struct WeatherSample {
    double cloud{}, rain{}, fog{}, wind_mps{2};
    bool operator==(const WeatherSample&) const = default;
};

// Seeded weather that drives Simulation once started. Idle by default, which keeps the
// fixed WeatherState profiles for hosts that call Simulation::set_weather themselves.
class WeatherWorld {
public:
    Result start(std::uint64_t seed, WeatherState first, Simulation& simulation);
    // Replace the current spell. The seeded sequence resumes afterwards.
    Result force(WeatherState state, double game_hours, Simulation& simulation);

    bool active() const { return active_; }
    WeatherState state() const { return state_; }
    const WeatherSample& sample() const { return now_; }
    double ground_wetness() const { return ground_; }
    double wind_heading() const { return heading_; }
    bool mistral() const { return state_ == WeatherState::Clear && now_.wind_mps >= 10; }
    Atmosphere atmosphere(const DayNightClock& clock) const;

private:
    friend struct WeatherSave;
    friend struct Session;
    void begin(WeatherState state, double hours, const DayNightClock& clock);
    void publish(Simulation& simulation) const;
    void tick(Simulation& simulation); // After Simulation::tick, once per step.

    bool active_{};
    WeatherState state_{};
    WeatherSample now_, target_;
    double ground_{}, heading_{};
    std::uint64_t remaining_steps_{};
    SplitMix64 random_{0};
};

struct WeatherSave {
    static std::string save(const WeatherWorld& world);
    // Republishes the atmosphere to an already restored simulation.
    static Result load(std::string_view bytes, WeatherWorld& destination, Simulation& simulation);
};

} // namespace survival_core
