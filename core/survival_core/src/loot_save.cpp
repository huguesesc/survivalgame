#include "survival_core/loot.hpp"
#include "save_fields.hpp"

namespace survival_core {
namespace {
using namespace fields;

Array encode(const LootStock& stock) { return Array(stock.begin(), stock.end()); }
LootStock decode(const Value& v) {
    const auto& a = v.as<Array>();
    LootStock stock{};
    check(a.size() == stock.size());
    for (std::size_t i = 0; i < stock.size(); ++i) stock[i] = a[i].uint();
    return stock;
}
} // namespace

std::string LootSave::save(const LootWorld& w) {
    Array zones, caches;
    for (const auto& [id, z] : w.zones_)
        zones.emplace_back(Object{{"id",id.value}, {"initial",encode(z.initial)}, {"remaining",encode(z.remaining)}});
    for (const auto& [id, c] : w.caches_) {
        Object record{{"id",id.value}, {"zone",c.zone.value}, {"archetype",code(c.archetype)},
            {"storage",c.storage.value}, {"position",Array{c.position.x, c.position.y}},
            {"base_seconds",c.base_seconds}, {"searched",c.searched}};
        if (c.restocks) record["restocks"] = c.restocks; // Absent in older saves.
        caches.emplace_back(std::move(record));
    }
    Value search;
    if (w.active_) search = Object{{"cache",w.active_->cache.value}, {"progress",w.active_->progress}};
    return json::serialize(Object{{"schema_version",1}, {"inventory_revision",w.inventory_.revision()},
        {"seed",w.seed_}, {"zones",std::move(zones)}, {"caches",std::move(caches)}, {"search",std::move(search)}});
}

Result LootSave::load(std::string_view bytes, LootWorld& destination) {
    try {
        const auto root = json::parse(bytes);
        if (root.at("schema_version").uint() != 1) return {ErrorCode::UnsupportedVersion};
        check(root.as<Object>().size() == 6);
        check(root.at("inventory_revision").uint() == destination.inventory_.revision());
        LootWorld w(destination.inventory_);
        w.seed_ = root.at("seed").uint();
        for (const auto& v : root.at("zones").as<Array>()) {
            check(v.as<Object>().size() == 3);
            const EntityId id{v.at("id").uint()};
            check(bool(w.add_zone(id, decode(v.at("initial")))));
            auto& zone = w.zones_.at(id);
            zone.remaining = decode(v.at("remaining"));
            for (std::size_t i = 0; i < loot_categories; ++i) check(zone.remaining[i] <= zone.initial[i]);
        }
        for (const auto& v : root.at("caches").as<Array>()) {
            const bool reopened = v.as<Object>().contains("restocks");
            check(v.as<Object>().size() == (reopened ? 8u : 7u));
            const auto& p = v.at("position").as<Array>();
            check(p.size() == 2);
            check(bool(w.add_cache({v.at("id").uint()}, {{v.at("zone").uint()},
                enumeration(v.at("archetype"), Archetype::RuinShed), {v.at("storage").uint()},
                {p[0].number(), p[1].number()}, v.at("base_seconds").number(), v.at("searched").as<bool>(),
                reopened ? small(v.at("restocks")) : 0})));
        }
        if (const auto& s = root.at("search"); !s.is_null()) {
            check(s.as<Object>().size() == 2);
            w.active_ = LootSearch{{s.at("cache").uint()}, s.at("progress").number()};
            const auto cache = w.caches_.find(w.active_->cache);
            check(cache != w.caches_.end() && !cache->second.searched);
            check(w.active_->progress >= 0 && w.active_->progress < 1);
        }
        destination.seed_ = w.seed_;
        destination.zones_.swap(w.zones_);
        destination.caches_.swap(w.caches_);
        destination.active_ = w.active_;
        destination.last_ = {};
        return {};
    } catch (const json::Error&) {
        return {ErrorCode::InvalidSave};
    }
}

} // namespace survival_core
