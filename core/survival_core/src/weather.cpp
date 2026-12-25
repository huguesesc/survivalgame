#include "survival_core/weather.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <numbers>

namespace survival_core {
namespace {
constexpr double pi = std::numbers::pi;
constexpr double latitude = 43.29 * pi / 180;
constexpr double blend_hours = 0.5; // Game time for conditions to approach a new spell.

struct Spell {
    WeatherSample base;
    double min_hours, max_hours;
    std::array<unsigned, 5> next; // Weights in WeatherState order.
};
constexpr std::array spells{
    Spell{{0, 0, 0, 2}, 2, 6, {0, 6, 1, 1, 0}},          // Clear
    Spell{{0.9, 0, 0.05, 3}, 1, 3, {4, 0, 4, 1, 1}},     // Overcast
    Spell{{1, 0.6, 0.1, 5}, 1, 3, {1, 5, 0, 1, 2}},      // Rain
    Spell{{0.6, 0, 0.9, 1}, 1, 3, {4, 3, 1, 0, 0}},      // Fog
    Spell{{1, 1, 0.15, 13}, 0.5, 1.5, {1, 3, 5, 0, 0}}}; // Storm

bool valid(WeatherState state) { return state >= WeatherState::Clear && state <= WeatherState::Storm; }
double game_hours_per_step(const DayNightClock& clock) {
    return Simulation::step_ms / (clock.day_minutes() * 2500.0);
}
} // namespace

double diurnal_temperature(double hour, double cloud) {
    const double h = hour < 6 ? hour + 24 : hour;
    const double wave = h < 15 ? -std::cos(pi * (h - 6) / 9) : std::cos(pi * (h - 15) / 15);
    return 16 + 8 * (1 - 0.5 * cloud) * wave;
}

double solar_elevation(double hour) {
    return std::asin(std::cos(latitude) * std::cos((hour - 12) * pi / 12));
}

Atmosphere WeatherWorld::atmosphere(const DayNightClock& clock) const {
    const auto& w = now_;
    // Normalized to clear noon so rated panel watts keep their meaning.
    const double height = std::sin(solar_elevation(clock.hour())) / std::cos(latitude);
    const double sun = std::max(0.0, height) * (1 - 0.6 * w.cloud) * (1 - 0.5 * w.rain) * (1 - 0.4 * w.fog);
    const double light = std::clamp((0.12 + 0.88 * height) * (1 - 0.45 * w.cloud) * (1 - 0.35 * w.fog), 0.015, 1.0);
    const double chill = state_ == WeatherState::Clear ? 3 * std::clamp((w.wind_mps - 10) / 8, 0.0, 1.0) : 0;
    const double air = diurnal_temperature(clock.hour(), w.cloud) - 4 * w.rain - 1.5 * w.fog - chill;
    const double drying = std::clamp(0.4 + 0.6 * sun + 0.05 * w.wind_mps - 0.5 * w.fog, 0.1, 2.0);
    const double visibility = (1 - 0.17 * w.cloud) * (1 - 0.3 * w.rain) * (1 - 0.65 * w.fog);
    const double masking = 16 * w.rain + 0.6 * std::max(0.0, w.wind_mps - 3) + 2 * w.fog;
    // Damp ground holds prints longer until rain washes them out.
    const double tracks = (1 + 4 * w.rain) * (1 - 0.4 * ground_ * (1 - w.rain));
    return {{air, w.wind_mps, w.rain, sun, drying}, {visibility, masking, tracks}, light, heading_};
}

void WeatherWorld::begin(WeatherState state, double hours, const DayNightClock& clock) {
    state_ = state;
    target_ = spells[static_cast<unsigned>(state)].base;
    // Draw a fixed number of values so every spell advances the sequence equally.
    const double gust = random_.unit(), turn = random_.unit();
    target_.wind_mps *= 0.75 + 0.5 * gust;
    heading_ = 2 * pi * turn - pi;
    if (state == WeatherState::Clear && gust < 0.25) { // Mistral, blowing towards the south-east.
        target_.wind_mps = 12 + 6 * turn;
        heading_ = -pi / 4;
    } else if (state == WeatherState::Rain || state == WeatherState::Storm) {
        heading_ = 3 * pi / 4; // Marin, from the south-east.
    }
    remaining_steps_ = std::max<std::uint64_t>(1, std::llround(hours / game_hours_per_step(clock)));
}

void WeatherWorld::publish(Simulation& simulation) const {
    (void)simulation.set_weather(state_); // Always a valid enumerator here.
    simulation.set_atmosphere(atmosphere(simulation.clock()));
}

Result WeatherWorld::start(std::uint64_t seed, WeatherState first, Simulation& simulation) {
    if (!valid(first)) return {ErrorCode::InvalidArgument};
    *this = {};
    active_ = true;
    random_ = SplitMix64(seed);
    const auto& spell = spells[static_cast<unsigned>(first)];
    begin(first, spell.min_hours + (spell.max_hours - spell.min_hours) * random_.unit(), simulation.clock());
    now_ = target_;
    publish(simulation);
    return {};
}

Result WeatherWorld::force(WeatherState state, double hours, Simulation& simulation) {
    if (!valid(state) || !(hours > 0 && hours <= 240)) return {ErrorCode::InvalidArgument};
    if (!active_) return {ErrorCode::Conflict};
    begin(state, hours, simulation.clock());
    publish(simulation);
    return {};
}

void WeatherWorld::tick(Simulation& simulation) {
    if (!active_) return;
    const double hours = game_hours_per_step(simulation.clock());
    if (--remaining_steps_ == 0) {
        const auto& weights = spells[static_cast<unsigned>(state_)].next;
        unsigned total = 0;
        for (auto weight : weights) total += weight;
        auto pick = static_cast<unsigned>(random_.next() % total);
        unsigned next = 0;
        while (pick >= weights[next]) pick -= weights[next++];
        const auto& spell = spells[next];
        begin(static_cast<WeatherState>(next),
              spell.min_hours + (spell.max_hours - spell.min_hours) * random_.unit(), simulation.clock());
    }
    const double part = std::min(1.0, hours / blend_hours);
    const auto approach = [part](double& value, double goal) { value += (goal - value) * part; };
    approach(now_.cloud, target_.cloud);
    approach(now_.rain, target_.rain);
    approach(now_.fog, target_.fog);
    approach(now_.wind_mps, target_.wind_mps);
    const double sun = atmosphere(simulation.clock()).climate.sunlight;
    ground_ = std::clamp(ground_ + hours * (2 * now_.rain - (0.04 + 0.2 * sun + 0.01 * now_.wind_mps) *
                                                                (1 - now_.rain)), 0.0, 1.0);
    publish(simulation);
}

} // namespace survival_core
