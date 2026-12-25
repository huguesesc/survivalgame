#include "survival_core/weather.hpp"
#include "save_fields.hpp"

#include <cmath>

namespace survival_core {
namespace {
using namespace fields;

Object encode(const WeatherSample& s) {
    return {{"cloud",s.cloud}, {"rain",s.rain}, {"fog",s.fog}, {"wind_mps",s.wind_mps}};
}
WeatherSample decode(const Value& v) {
    check(v.as<Object>().size() == 4);
    WeatherSample s{v.at("cloud").number(), v.at("rain").number(), v.at("fog").number(), v.at("wind_mps").number()};
    for (double n : {s.cloud, s.rain, s.fog}) check(n >= 0 && n <= 1);
    check(s.wind_mps >= 0 && s.wind_mps <= 60);
    return s;
}
} // namespace

std::string WeatherSave::save(const WeatherWorld& w) {
    return json::serialize(Object{{"schema_version",1}, {"active",w.active_}, {"state",code(w.state_)},
        {"now",encode(w.now_)}, {"target",encode(w.target_)}, {"ground_wetness",w.ground_},
        {"wind_heading",w.heading_}, {"remaining_steps",w.remaining_steps_}, {"random",w.random_.state()}});
}

Result WeatherSave::load(std::string_view bytes, WeatherWorld& destination, Simulation& simulation) {
    try {
        const auto root = json::parse(bytes);
        if (root.at("schema_version").uint() != 1) return {ErrorCode::UnsupportedVersion};
        check(root.as<Object>().size() == 9);
        WeatherWorld w;
        w.active_ = root.at("active").as<bool>();
        w.state_ = enumeration(root.at("state"), WeatherState::Storm);
        w.now_ = decode(root.at("now"));
        w.target_ = decode(root.at("target"));
        w.ground_ = root.at("ground_wetness").number();
        w.heading_ = root.at("wind_heading").number();
        w.remaining_steps_ = root.at("remaining_steps").uint();
        w.random_ = SplitMix64(root.at("random").uint());
        check(w.ground_ >= 0 && w.ground_ <= 1 && std::abs(w.heading_) <= 4);
        check(!w.active_ || w.remaining_steps_);
        destination = w;
        if (w.active_) w.publish(simulation);
        return {};
    } catch (const json::Error&) {
        return {ErrorCode::InvalidSave};
    }
}

} // namespace survival_core
