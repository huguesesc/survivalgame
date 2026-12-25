#include "survival_core/shelter.hpp"
#include "save_fields.hpp"

namespace survival_core {
using namespace fields;

std::string ShelterSave::save(const ShelterWorld& world) {
    Array sites;
    for (const auto& [id, s] : world.sites_) {
        Array openings;
        for (const auto& [key, b] : s.openings) {
            Object record{{"id",key.value}, {"kind",code(b.opening)},
                {"durability",b.durability}, {"work_steps",b.work_steps}};
            if (b.reinforcement) record["reinforcement"] = b.reinforcement; // Absent in older saves.
            openings.emplace_back(std::move(record));
        }
        const auto& g = s.grid;
        Object grid{{"solar_w",g.solar_w}, {"capacity_wh",g.capacity_wh}, {"charge_wh",g.charge_wh},
            {"refrigerator",g.refrigerator}, {"workshop",g.workshop}, {"fuel_steps",g.fuel_steps},
            {"cooling",g.cooling}, {"bench_powered",g.bench_powered}, {"supply",code(g.supply)}};
        sites.emplace_back(Object{{"id",id.value}, {"kind",code(s.kind)}, {"storage",s.storage.value},
            {"x",s.position.x}, {"y",s.position.y}, {"warmth_c",s.warmth_c},
            {"rain_protection",s.rain_protection}, {"support",s.support},
            {"grid",std::move(grid)}, {"openings",std::move(openings)}});
    }
    return json::serialize(Object{{"schema_version",1}, {"inventory_revision",world.inventory_.revision()},
                                  {"sites",std::move(sites)}});
}

Result ShelterSave::load(std::string_view bytes, ShelterWorld& destination) {
    try {
        const auto root = json::parse(bytes);
        if (root.at("schema_version").uint() != 1) return {ErrorCode::UnsupportedVersion};
        check(root.as<Object>().size() == 3);
        check(root.at("inventory_revision").uint() == destination.inventory_.revision());
        ShelterWorld candidate(destination.inventory_);
        for (const auto& v : root.at("sites").as<Array>()) {
            const auto& g = v.at("grid");
            check(v.as<Object>().size() == 10 && g.as<Object>().size() == 9);
            ShelterSite site{enumeration(v.at("kind"), ShelterKind::OccupiedBuilding),
                {v.at("storage").uint()}, {v.at("x").number(), v.at("y").number()},
                v.at("warmth_c").number(), v.at("rain_protection").number(), small(v.at("support")),
                {g.at("solar_w").number(), g.at("capacity_wh").number(), g.at("charge_wh").number(),
                 g.at("refrigerator").as<bool>(), g.at("workshop").as<bool>(), small(g.at("fuel_steps")),
                 g.at("cooling").as<bool>(), g.at("bench_powered").as<bool>(),
                 enumeration(g.at("supply"), Supply::Online)}};
            for (const auto& b : v.at("openings").as<Array>()) {
                const bool layered = b.as<Object>().contains("reinforcement");
                check(b.as<Object>().size() == (layered ? 5u : 4u));
                Barricade wall{enumeration(b.at("kind"), Opening::Window),
                               small(b.at("durability")), small(b.at("work_steps")),
                               layered ? small(b.at("reinforcement")) : 0};
                check(site.openings.emplace(EntityId{b.at("id").uint()}, wall).second);
            }
            check(bool(candidate.add_site({v.at("id").uint()}, std::move(site))));
        }
        destination.sites_.swap(candidate.sites_);
        return {};
    } catch (const json::Error&) {
        return {ErrorCode::InvalidSave};
    }
}

} // namespace survival_core
