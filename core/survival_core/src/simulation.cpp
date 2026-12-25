#include "survival_core/simulation.hpp"

#include <algorithm>
#include <cmath>
#include <limits>
#include <numbers>
#include <utility>

namespace survival_core {
namespace {
constexpr double pi = std::numbers::pi;

double distance(Vec2 a, Vec2 b) { return std::hypot(a.x - b.x, a.y - b.y); }
double bearing(Vec2 from, Vec2 to) { return std::atan2(to.y - from.y, to.x - from.x); }
bool valid(Vec2 p) { return std::abs(p.x) <= 1e9 && std::abs(p.y) <= 1e9; }

void perceive(InfectedAgent& agent, const std::optional<Actor>& actor, double light,
              const WeatherEffects& weather, const std::vector<NoiseEvent>& noises) {
    double strongest = agent.hearing_threshold_db;
    const NoiseEvent* heard = nullptr;
    for (const auto& event : noises) {
        double db = received_db(event, agent.position, weather.acoustic_masking_db);
        if (db >= strongest) {
            strongest = db;
            heard = &event;
        }
    }
    const bool visible = actor && sees(agent, *actor, light, weather.visibility_multiplier);
    if (visible) {
        agent.last_known = actor->position;
        agent.suspicion += 1.6 * Simulation::step_sec;
    } else if (heard) {
        agent.last_known = heard->origin;
        agent.suspicion += 0.28 + (strongest - agent.hearing_threshold_db) * 0.012;
    } else {
        agent.suspicion -= 0.14 * Simulation::step_sec;
    }
    agent.suspicion = std::clamp(agent.suspicion, 0.0, 1.0);
    using enum InfectedState;
    if (agent.suspicion == 0) {
        agent.last_known.reset();
        agent.state = agent.waypoints.empty() && agent.position == agent.home_anchor ? Idle : Patrol;
    } else if (agent.suspicion >= 0.85) agent.state = Hunt;
    else if (agent.suspicion >= 0.55) agent.state = Alert;
    else agent.state = Investigate;
}

void move(InfectedAgent& agent) {
    const bool on_route = !agent.last_known && !agent.waypoints.empty();
    const auto goal = on_route ? agent.waypoints[agent.waypoint]
                               : agent.last_known.value_or(agent.home_anchor);
    const double d = distance(agent.position, goal);
    if (d > 0) agent.heading = bearing(agent.position, goal);
    const double stride = agent.speed * Simulation::step_sec;
    if (d <= stride) {
        agent.position = goal;
        if (on_route) agent.waypoint = (agent.waypoint + 1) % agent.waypoints.size();
    } else {
        agent.position.x += (goal.x - agent.position.x) * (stride / d);
        agent.position.y += (goal.y - agent.position.y) * (stride / d);
    }
}
} // namespace

Result DayNightClock::configure(unsigned minutes, double hour) {
    if (minutes < 1 || minutes > 1440 || !(hour >= 0 && hour < 24))
        return {ErrorCode::InvalidArgument};
    minutes_ = minutes;
    phase_ms_ = static_cast<std::uint64_t>(hour * minutes * 2500);
    days_ = 0;
    return {};
}

void DayNightClock::step() {
    phase_ms_ += Simulation::step_ms;
    if (phase_ms_ >= minutes_ * 60000ULL) {
        phase_ms_ -= minutes_ * 60000ULL;
        ++days_;
    }
}

double DayNightClock::hour() const {
    return static_cast<double>(phase_ms_) / (minutes_ * 2500.0);
}
double DayNightClock::solar_elevation() const {
    return -pi / 2 * std::cos(hour() * pi / 12);
}
double DayNightClock::ambient_light() const {
    return std::clamp(0.12 + 0.88 * std::sin(solar_elevation()), 0.015, 1.0);
}

WeatherEffects effects(WeatherState weather) {
    using enum WeatherState;
    switch (weather) {
    case Overcast: return {0.83, 2, 1.1};
    case Rain: return {0.65, 12, 3};
    case Fog: return {0.35, 3, 1.2};
    case Storm: return {0.45, 20, 6};
    case Clear: return {1, 0, 1};
    }
    return {};
}

Climate Simulation::climate() const {
    if (atmosphere_) return atmosphere_->climate;
    const double sun = std::max(0.0, std::sin(clock_.solar_elevation()));
    const double air = 9 + 24 * sun;
    switch (weather_) {
    case WeatherState::Clear: return {air, 1, 0, sun};
    case WeatherState::Overcast: return {air - 4, 3, 0, sun * 0.55};
    case WeatherState::Rain: return {air - 7, 5, 0.6, sun * 0.3};
    case WeatherState::Fog: return {air - 5, 1, 0, sun * 0.4};
    case WeatherState::Storm: return {air - 10, 12, 1, sun * 0.1};
    }
    return {};
}

double received_db(const NoiseEvent& event, Vec2 listener, double masking_db) {
    return event.source_db - 20 * std::log10(std::max(1.0, distance(event.origin, listener))) - masking_db;
}
double received_db(const NoiseEvent& event, Vec2 listener, WeatherState weather) {
    return received_db(event, listener, effects(weather).acoustic_masking_db);
}

bool sees(const InfectedAgent& agent, const Actor& actor, double light, WeatherState weather) {
    return sees(agent, actor, light, effects(weather).visibility_multiplier);
}

bool sees(const InfectedAgent& agent, const Actor& actor, double light, double multiplier) {
    double silhouette = actor.stance == Stance::Standing ? 1 :
                        actor.stance == Stance::Crouching ? 0.7 : 0.42;
    double emission = actor.flashlight ? 1.0 : actor.tablet_glow ? 0.3 : 0.0;
    double visibility = multiplier * (silhouette * (0.08 + 0.92 * light) + emission);
    if (actor.indoors) visibility *= 0.15;
    double d = distance(agent.position, actor.position);
    if (d == 0) return true;
    double angle = std::remainder(bearing(agent.position, actor.position) - agent.heading, 2 * pi);
    double cone = agent.half_angle * (0.55 + 0.45 * std::min(visibility, 1.0));
    return d <= agent.vision_range * visibility && std::abs(angle) <= cone;
}

Result Simulation::set_weather(WeatherState weather) {
    if (weather < WeatherState::Clear || weather > WeatherState::Storm)
        return {ErrorCode::InvalidArgument};
    weather_ = weather;
    return {};
}

Result Simulation::set_actor(Actor actor) {
    if (!actor.id || !valid(actor.position) || actor.stance < Stance::Standing ||
        actor.stance > Stance::Prone) return {ErrorCode::InvalidArgument};
    if (!actor_ || actor_->id != actor.id) actor_track_ = actor.position;
    actor_ = actor;
    return {};
}

Result Simulation::add_agent(InfectedAgent a) {
    if (!a.id || !valid(a.position) || !valid(a.home_anchor) || !std::isfinite(a.heading)
        || !(a.speed >= 0 && a.speed <= 1000) || !(a.suspicion >= 0 && a.suspicion <= 1)
        || a.state < InfectedState::Idle || a.state > InfectedState::Hunt
        || !(a.vision_range >= 0 && a.vision_range <= 1e9)
        || !(a.half_angle >= 0 && a.half_angle <= pi) || !std::isfinite(a.hearing_threshold_db)
        || (a.last_known && !valid(*a.last_known)) || (a.last_track && !valid(*a.last_track))
        || (a.waypoints.empty() ? a.waypoint != 0 : a.waypoint >= a.waypoints.size())
        || !std::all_of(a.waypoints.begin(), a.waypoints.end(), valid))
        return {ErrorCode::InvalidArgument};
    if (!a.last_track) a.last_track = a.position;
    if (!agents_.emplace(a.id, std::move(a)).second) return {ErrorCode::Conflict};
    return {};
}

Result Simulation::remove_agent(AgentId id) {
    return agents_.erase(id) ? Result{} : Result{ErrorCode::NotFound};
}

void Simulation::muffle(Vec2 centre, double radius, double db) {
    for (auto& event : noises_)
        if (distance(event.origin, centre) <= radius) event.source_db -= db;
}

Result Simulation::emit_noise(NoiseEvent event) {
    if (!valid(event.origin) || !std::isfinite(event.source_db) ||
        event.kind < NoiseKind::FootstepWalk || event.kind > NoiseKind::Generator)
        return {ErrorCode::InvalidArgument};
    if (noises_.size() == max_noises) return {ErrorCode::Capacity};
    noises_.push_back(event);
    return {};
}

void Simulation::footprint(Vec2 position, std::optional<Vec2>& previous) {
    if (previous && distance(*previous, position) >= 0.8) {
        if (tracks_.size() == max_tracks) tracks_.erase(tracks_.begin());
        tracks_.push_back({position, bearing(*previous, position), 0, 1});
        previous = position;
    }
}

void Simulation::step() {
    clock_.step();
    const auto weather = weather_effects();
    const double fade = weather.track_decay_multiplier * step_sec / 60;
    for (auto& mark : tracks_) {
        mark.age_sec += step_sec;
        mark.intensity -= fade;
    }
    std::erase_if(tracks_, [](const TrackMark& m) { return m.intensity <= 1e-12; });
    if (actor_) footprint(actor_->position, actor_track_);
    const double light = ambient_light();
    for (auto& [id, agent] : agents_) {
        perceive(agent, actor_, light, weather, noises_);
        move(agent);
        footprint(agent.position, agent.last_track);
    }
    noises_.clear();
}

Result Simulation::can_tick(double dt_sec) const {
    if (!(dt_sec >= 0 && dt_sec <= 86400)) return {ErrorCode::InvalidArgument};
    auto elapsed = remainder_ns_ + static_cast<std::uint64_t>(std::llround(dt_sec * 1e9));
    auto days = (clock_.phase_ms_ + (elapsed / step_ns) * step_ms) / (clock_.minutes_ * 60000ULL);
    if (days > std::numeric_limits<std::uint64_t>::max() - clock_.days_)
        return {ErrorCode::Exhausted};
    return {};
}

Result Simulation::tick(double dt_sec) {
    if (auto r = can_tick(dt_sec); !r) return r;
    remainder_ns_ += static_cast<std::uint64_t>(std::llround(dt_sec * 1e9));
    while (remainder_ns_ >= step_ns) {
        step();
        remainder_ns_ -= step_ns;
    }
    return {};
}

} // namespace survival_core
