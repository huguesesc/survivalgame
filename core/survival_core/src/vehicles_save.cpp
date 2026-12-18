#include "survival_core/vehicles.hpp"
#include "save_fields.hpp"

namespace survival_core {
using namespace fields;

std::string VehicleSave::save(const VehicleWorld& world) {
    Array vehicles;
    for (const auto& [id, v] : world.vehicles_)
        vehicles.emplace_back(Object{{"id",id.value}, {"kind",code(v.kind)},
            {"trunk",v.trunk.value}, {"cab",v.cab.value}, {"energy",v.energy},
            {"position",Array{v.position.x, v.position.y}}, {"heading",v.heading}});
    return json::serialize(Object{{"schema_version",1}, {"inventory_revision",world.inventory_.revision()},
                                  {"vehicles",std::move(vehicles)}});
}

Result VehicleSave::load(std::string_view bytes, VehicleWorld& destination) {
    try {
        const auto root = json::parse(bytes);
        if (root.at("schema_version").uint() != 1) return {ErrorCode::UnsupportedVersion};
        check(root.as<Object>().size() == 3);
        check(root.at("inventory_revision").uint() == destination.inventory_.revision());
        const auto& entries = root.at("vehicles").as<Array>();
        check(entries.size() == destination.inventory_.vehicle_count());
        std::map<EntityId, Vehicle> candidate;
        for (const auto& entry : entries) {
            check(entry.as<Object>().size() == 7);
            EntityId id{entry.at("id").uint()};
            const auto& point = entry.at("position").as<Array>();
            check(point.size() == 2);
            Vehicle v{enumeration(entry.at("kind"), VehicleKind::CombustionUtility),
                      {entry.at("trunk").uint()}, {entry.at("cab").uint()}, entry.at("energy").number(),
                      {point[0].number(), point[1].number()}, entry.at("heading").number()};
            check(VehicleWorld::valid(id, v) && destination.cargo_matches(id, v));
            check(candidate.emplace(id, v).second);
        }
        destination.vehicles_.swap(candidate);
        return {};
    } catch (const json::Error&) {
        return {ErrorCode::InvalidSave};
    }
}

} // namespace survival_core
