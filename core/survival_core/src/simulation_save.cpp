#include "survival_core/simulation.hpp"
#include "save_fields.hpp"

#include <cmath>

namespace survival_core {
namespace {
using namespace fields;

Value point(Vec2 p) { return Array{p.x, p.y}; }

Vec2 read_point(const Value& value) {
    const auto& a = value.as<Array>();
    check(a.size() == 2);
    Vec2 p{a[0].number(), a[1].number()};
    check(std::abs(p.x) <= 1e9 && std::abs(p.y) <= 1e9);
    return p;
}

Object encode(const InfectedAgent& a) {
    Array route;
    for (auto p : a.waypoints) route.push_back(point(p));
    return {{"id",a.id.value}, {"position",point(a.position)}, {"heading",a.heading},
            {"speed",a.speed}, {"state",code(a.state)}, {"suspicion",a.suspicion},
            {"home_anchor",point(a.home_anchor)}, {"waypoints",std::move(route)},
            {"waypoint",a.waypoint}, {"vision_range",a.vision_range},
            {"half_angle",a.half_angle}, {"hearing_threshold_db",a.hearing_threshold_db},
            {"last_known",a.last_known ? point(*a.last_known) : Value(nullptr)},
            {"last_track",point(*a.last_track)}};
}

InfectedAgent decode(const Value& v) {
    InfectedAgent a;
    a.id = AgentId{v.at("id").uint()};
    a.position = read_point(v.at("position"));
    a.heading = v.at("heading").number();
    a.speed = v.at("speed").number();
    a.state = enumeration(v.at("state"), InfectedState::Hunt);
    a.suspicion = v.at("suspicion").number();
    a.home_anchor = read_point(v.at("home_anchor"));
    for (const auto& p : v.at("waypoints").as<Array>()) a.waypoints.push_back(read_point(p));
    a.waypoint = small(v.at("waypoint"));
    a.vision_range = v.at("vision_range").number();
    a.half_angle = v.at("half_angle").number();
    a.hearing_threshold_db = v.at("hearing_threshold_db").number();
    if (!v.at("last_known").is_null()) a.last_known = read_point(v.at("last_known"));
    a.last_track = read_point(v.at("last_track"));
    return a;
}
} // namespace

std::string SimulationSave::save(const Simulation& w) {
    Array agents, noises, tracks;
    for (const auto& [id, a] : w.agents_) agents.emplace_back(encode(a));
    for (const auto& e : w.noises_)
        noises.emplace_back(Object{{"origin",point(e.origin)}, {"source_db",e.source_db},
                                   {"kind",code(e.kind)}});
    for (const auto& t : w.tracks_)
        tracks.emplace_back(Object{{"position",point(t.position)}, {"heading",t.heading},
                                   {"age_sec",t.age_sec}, {"intensity",t.intensity}});
    Value actor;
    if (w.actor_) {
        const auto& a = *w.actor_;
        actor = Object{{"id",a.id.value}, {"position",point(a.position)}, {"stance",code(a.stance)},
                       {"flashlight",a.flashlight}, {"tablet_glow",a.tablet_glow},
                       {"last_track",point(*w.actor_track_)}};
        if (a.indoors) std::get<Object>(actor.data)["indoors"] = true;
    }
    const auto& clock = w.clock_;
    return json::serialize(Object{{"schema_version",1}, {"weather",code(w.weather_)},
        {"clock",Object{{"day_minutes",clock.minutes_}, {"phase_ms",clock.phase_ms_},
                        {"days",clock.days_}}},
        {"remainder_ns",w.remainder_ns_}, {"actor",std::move(actor)},
        {"agents",std::move(agents)}, {"noises",std::move(noises)}, {"tracks",std::move(tracks)}});
}

Result SimulationSave::load(std::string_view bytes, Simulation& destination) {
    try {
        const auto root = json::parse(bytes);
        if (root.at("schema_version").uint() != 1) return {ErrorCode::UnsupportedVersion};
        Simulation w;
        const auto& clock = root.at("clock");
        check(bool(w.configure_clock(small(clock.at("day_minutes")), 0)));
        w.clock_.days_ = clock.at("days").uint();
        w.clock_.phase_ms_ = clock.at("phase_ms").uint();
        check(w.clock_.phase_ms_ < w.clock_.minutes_ * 60000ULL);
        w.remainder_ns_ = root.at("remainder_ns").uint();
        check(w.remainder_ns_ < Simulation::step_ns);
        w.weather_ = enumeration(root.at("weather"), WeatherState::Storm);
        const auto& actor = root.at("actor");
        if (!actor.is_null()) {
            check(bool(w.set_actor({{actor.at("id").uint()}, read_point(actor.at("position")),
                enumeration(actor.at("stance"), Stance::Prone), actor.at("flashlight").as<bool>(),
                actor.at("tablet_glow").as<bool>(),
                actor.as<Object>().contains("indoors") && actor.at("indoors").as<bool>()})));
            w.actor_track_ = read_point(actor.at("last_track"));
        }
        for (const auto& v : root.at("agents").as<Array>()) check(bool(w.add_agent(decode(v))));
        for (const auto& v : root.at("noises").as<Array>())
            check(bool(w.emit_noise({read_point(v.at("origin")), v.at("source_db").number(),
                                     enumeration(v.at("kind"), NoiseKind::Generator)})));
        const auto& tracks = root.at("tracks").as<Array>();
        check(tracks.size() <= Simulation::max_tracks);
        for (const auto& v : tracks) {
            TrackMark mark{read_point(v.at("position")), v.at("heading").number(),
                           v.at("age_sec").number(), v.at("intensity").number()};
            // Fully damp ground slows fading to 0.6 of the dry rate, so a mark lasts up to 100 s.
            check(mark.age_sec >= 0 && mark.age_sec <= 101 &&
                  mark.intensity > 0 && mark.intensity <= 1);
            w.tracks_.push_back(mark);
        }
        destination = std::move(w);
        return {};
    } catch (const json::Error&) {
        return {ErrorCode::InvalidSave};
    }
}

} // namespace survival_core
