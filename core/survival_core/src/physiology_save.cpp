#include "survival_core/physiology.hpp"
#include "save_fields.hpp"

namespace survival_core {
using namespace fields;

std::string PhysiologySave::save(const PhysiologyWorld& world) {
    const auto& v = world.inspect();
    return json::serialize(Object{{"schema_version",1}, {"inventory_revision",world.inventory_.revision()},
        {"hunger",v.hunger}, {"thirst",v.thirst}, {"fatigue",v.fatigue}, {"wetness",v.wetness},
        {"body_c",v.body_c}, {"insulation",v.insulation}, {"condition",v.condition}});
}

Result PhysiologySave::load(std::string_view bytes, PhysiologyWorld& destination) {
    try {
        const auto root = json::parse(bytes);
        if (root.at("schema_version").uint() != 1) return {ErrorCode::UnsupportedVersion};
        check(root.as<Object>().size() == 9);
        check(root.at("inventory_revision").uint() == destination.inventory_.revision());
        auto fraction = [&](const char* key) {
            double value = root.at(key).number();
            check(value >= 0 && value <= 1);
            return value;
        };
        const double body = root.at("body_c").number();
        check(body >= 30 && body <= 43);
        destination.vitals_ = {fraction("hunger"), fraction("thirst"), fraction("fatigue"),
            fraction("wetness"), body, fraction("insulation"), fraction("condition")};
        return {};
    } catch (const json::Error&) {
        return {ErrorCode::InvalidSave};
    }
}

} // namespace survival_core
