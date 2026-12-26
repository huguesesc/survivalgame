#pragma once

#include "types.hpp"

#include <map>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace survival_core {

struct Vec2 {
    double x{}, y{};
    bool operator==(const Vec2&) const = default;
};

// D-019 (R) experiment. The default profile starts at noon.
class DayNightClock {
public:
    Result configure(unsigned day_minutes, double hour);
    unsigned day_minutes() const { return minutes_; }
    double hour() const;
    double solar_elevation() const; // radians
    double ambient_light() const;
    std::uint64_t days() const { return days_; }
private:
    friend class Simulation;
    friend struct SimulationSave;
    void step();
    unsigned minutes_{120};
    std::uint64_t phase_ms_{3600000}, days_{};
};

enum class WeatherState { Clear, Overcast, Rain, Fog, Storm };
struct Climate {
    double ambient_c, wind_mps, rain, sunlight;
    double drying{1}; // Scales how fast wet clothing dries.
};
struct WeatherEffects {
    double visibility_multiplier, acoustic_masking_db, track_decay_multiplier;
};
WeatherEffects effects(WeatherState weather);

// Continuous conditions from WeatherWorld. They replace the fixed WeatherState profile while set.
struct Atmosphere {
    Climate climate;
    WeatherEffects effects;
    double light, wind_heading; // Radians towards which the wind blows.
};

enum class NoiseKind { FootstepWalk, FootstepSprint, Vehicle, Gunshot, Door, Generator };
struct NoiseEvent {
    Vec2 origin;
    double source_db;
    NoiseKind kind;
};
double received_db(const NoiseEvent& event, Vec2 listener, double masking_db);
double received_db(const NoiseEvent& event, Vec2 listener, WeatherState weather);

struct TrackMark {
    Vec2 position;
    double heading, age_sec, intensity;
};

enum class Stance { Standing, Crouching, Prone };
struct Actor {
    EntityId id;
    Vec2 position;
    Stance stance{Stance::Standing};
    bool flashlight{}, tablet_glow{};
    bool indoors{}; // Walls hide most of the actor. Set by the session while the director runs.
};

enum class InfectedState { Idle, Patrol, Investigate, Alert, Hunt };
struct InfectedAgent {
    AgentId id;
    Vec2 position;
    double heading{}; // radians from +X
    double speed{1.5}; // metres per second
    InfectedState state{InfectedState::Idle};
    double suspicion{};
    Vec2 home_anchor;
    std::vector<Vec2> waypoints;
    std::size_t waypoint{};
    double vision_range{35}, half_angle{0.95}, hearing_threshold_db{25};
    std::optional<Vec2> last_known{};
    std::optional<Vec2> last_track{};
};

bool sees(const InfectedAgent& agent, const Actor& actor, double ambient_light, double visibility_multiplier);
bool sees(const InfectedAgent& agent, const Actor& actor, double ambient_light, WeatherState weather);

class Simulation {
public:
    static constexpr std::uint64_t step_ms = 50;
    static constexpr std::uint64_t step_ns = step_ms * 1000000;
    static constexpr double step_sec = step_ms / 1000.0;
    static constexpr std::size_t max_tracks = 1024;
    static constexpr std::size_t max_noises = 256;

    Result configure_clock(unsigned minutes, double hour) { return clock_.configure(minutes, hour); }
    Result set_weather(WeatherState weather);
    Result set_actor(Actor actor);
    void clear_actor() { actor_.reset(); actor_track_.reset(); }
    Result add_agent(InfectedAgent agent);
    Result emit_noise(NoiseEvent event);
    Result emit_sound(NoiseEvent event) { return emit_noise(event); }
    Result tick(double dt_sec);
    Result can_tick(double dt_sec) const;
    std::size_t noise_slots() const { return max_noises - noises_.size(); }
    const auto& noises() const { return noises_; }
    // Muffle queued sounds that start within radius of centre, such as inside a building.
    void muffle(Vec2 centre, double radius, double db);

    // Derived state. WeatherWorld supplies it again after a load, so it is not saved here.
    void set_atmosphere(const Atmosphere& atmosphere) { atmosphere_ = atmosphere; }
    Climate climate() const;
    WeatherEffects weather_effects() const { return atmosphere_ ? atmosphere_->effects : effects(weather_); }
    double ambient_light() const { return atmosphere_ ? atmosphere_->light : clock_.ambient_light(); }
    double wind_heading() const { return atmosphere_ ? atmosphere_->wind_heading : 0; }

    const auto& clock() const { return clock_; }
    WeatherState weather() const { return weather_; }
    const auto& agents() const { return agents_; }
    const auto& tracks() const { return tracks_; }
    const auto& actor() const { return actor_; }

private:
    friend struct SimulationSave;
    friend class DirectorWorld;
    friend class TacticsWorld;
    Result remove_agent(AgentId id); // Only for agents the director handed over.
    void step();
    void footprint(Vec2 position, std::optional<Vec2>& previous);
    DayNightClock clock_;
    WeatherState weather_{WeatherState::Clear};
    std::optional<Atmosphere> atmosphere_;
    std::uint64_t remainder_ns_{};
    std::optional<Actor> actor_;
    std::optional<Vec2> actor_track_;
    std::map<AgentId, InfectedAgent> agents_;
    std::vector<NoiseEvent> noises_;
    std::vector<TrackMark> tracks_;
};

struct SimulationSave {
    static std::string save(const Simulation& world);
    static Result load(std::string_view bytes, Simulation& destination);
};

} // namespace survival_core
