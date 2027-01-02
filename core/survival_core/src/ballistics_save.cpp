#include "survival_core/ballistics.hpp"
#include "save_fields.hpp"

namespace survival_core {
using namespace fields;

std::string WeaponSave::save(const WeaponWorld& w) {
    Array weapons;
    for (const auto& [id, s] : w.states_)
        weapons.emplace_back(Object{{"id",id.value}, {"chambered",s.chambered}, {"fouling",s.fouling}, {"jam",code(s.jam)}});
    Value handling;
    if (const auto& h = w.handling_)
        handling = Object{{"weapon",h->weapon.value}, {"rig",h->rig.value}, {"step",code(h->step)},
                          {"remaining",h->remaining}, {"total",h->total}, {"dry",h->dry}};
    return json::serialize(Object{{"schema_version",1}, {"inventory_revision",w.inventory_.revision()},
        {"weapons",std::move(weapons)}, {"handling",std::move(handling)}, {"random",w.random_.state()}});
}

Result WeaponSave::load(std::string_view bytes, WeaponWorld& destination) {
    try {
        const auto root = json::parse(bytes);
        if (root.at("schema_version").uint() != 1) return {ErrorCode::UnsupportedVersion};
        check(root.as<Object>().size() == 5);
        check(root.at("inventory_revision").uint() == destination.inventory_.revision());
        std::map<ItemId, WeaponState> states;
        for (const auto& v : root.at("weapons").as<Array>()) {
            check(v.as<Object>().size() == 4);
            const ItemId id{v.at("id").uint()};
            const WeaponState s{v.at("chambered").as<bool>(), v.at("fouling").number(), enumeration(v.at("jam"), Jam::DoubleFeed)};
            check(destination.model(id) && s.fouling >= 0 && s.fouling <= 1 && !(s.chambered && s.jam != Jam::None));
            check(states.emplace(id, s).second);
        }
        std::optional<Handling> handling;
        if (const auto& v = root.at("handling"); !v.is_null()) {
            check(v.as<Object>().size() == 6);
            const Handling h{{v.at("weapon").uint()}, {v.at("rig").uint()}, enumeration(v.at("step"), HandlingStep::StripAndClear),
                             small(v.at("remaining")), small(v.at("total")), v.at("dry").as<bool>()};
            check(states.contains(h.weapon) && h.step != HandlingStep::None);
            check(h.remaining > 0 && h.remaining <= h.total && h.total <= 1200);
            check(h.rig ? destination.inventory_.container(h.rig).has_value() : h.step == HandlingStep::CycleAction);
            handling = h;
        }
        destination.random_ = SplitMix64(root.at("random").uint());
        destination.states_ = std::move(states);
        destination.handling_ = handling;
        return {};
    } catch (const json::Error&) {
        return {ErrorCode::InvalidSave};
    }
}

} // namespace survival_core
