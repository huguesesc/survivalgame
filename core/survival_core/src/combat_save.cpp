#include "survival_core/combat.hpp"
#include "save_fields.hpp"

namespace survival_core {
namespace {
using namespace fields;

double bounded(const Value& value, double maximum = 100) {
    double n = value.number();
    check(n >= 0 && n <= maximum);
    return n;
}

MedicalState decode_patient(const Value& v) {
    MedicalState patient;
    std::size_t fields = 4;
    // Written only when set, so saves without the opt-in medical rules keep the older format.
    const auto extra = [](const Value& from, const char* key, std::size_t& count, double maximum = 1) {
        if (!from.as<Object>().contains(key)) return 0.;
        ++count;
        return bounded(from.at(key), maximum);
    };
    patient.antibiotic_days = extra(v, "antibiotic_days", fields, 2);
    check(v.as<Object>().size() == fields);
    patient.blood_volume = bounded(v.at("blood_volume"));
    patient.shock = bounded(v.at("shock"));
    const auto& zones = v.at("zones").as<Array>();
    check(zones.size() == patient.zones.size());
    for (std::size_t i = 0; i < zones.size(); ++i) {
        const auto& z = zones[i];
        auto& w = patient.zones[i];
        w = {bounded(z.at("trauma")), bounded(z.at("bleeding_per_second"), 10),
             z.at("fractured").as<bool>(), z.at("splinted").as<bool>()};
        std::size_t parts = 4;
        w.dirt = extra(z, "dirt", parts);
        w.infection = extra(z, "infection", parts);
        w.knit = extra(z, "knit", parts);
        if (z.as<Object>().contains("sprained")) {
            w.sprained = z.at("sprained").as<bool>();
            ++parts;
        }
        check(z.as<Object>().size() == parts);
        const bool limb = i >= code(BodyZone::LeftArm);
        check(!w.splinted || ((w.fractured || w.sprained) && limb));
        check(!w.fractured || w.trauma >= 35);
        check(!w.sprained || (limb && !w.fractured && w.trauma >= 15));
        check(w.knit < 1 && (w.knit == 0 || w.fractured || w.sprained));
        check(w.trauma > 0 || (w.bleeding_per_second == 0 && w.dirt == 0 && w.infection == 0));
    }
    // Lost blood and shock can outlast a healed wound, so they are valid on their own.
    return patient;
}
} // namespace

std::string CombatSave::save(const CombatWorld& world, const InventoryWorld& inventory) {
    Array patients, components;
    for (const auto& [id, p] : world.patients_) {
        Array zones;
        for (const auto& w : p.zones) {
            Object zone{{"trauma",w.trauma}, {"bleeding_per_second",w.bleeding_per_second},
                        {"fractured",w.fractured}, {"splinted",w.splinted}};
            if (w.dirt > 0) zone["dirt"] = w.dirt;
            if (w.infection > 0) zone["infection"] = w.infection;
            if (w.knit > 0) zone["knit"] = w.knit;
            if (w.sprained) zone["sprained"] = true;
            zones.emplace_back(std::move(zone));
        }
        Object patient{{"id",id.value}, {"blood_volume",p.blood_volume}, {"shock",p.shock}, {"zones",std::move(zones)}};
        if (p.antibiotic_days > 0) patient["antibiotic_days"] = p.antibiotic_days;
        patients.emplace_back(std::move(patient));
    }
    for (const auto& [id, c] : world.components_)
        components.emplace_back(Object{{"id",id.value}, {"kind",code(c.kind)},
            {"material",code(c.material)}, {"thickness",c.thickness}, {"health",c.health}});
    Object root{{"schema_version",1}, {"inventory_revision",inventory.revision()},
                {"patients",std::move(patients)}, {"components",std::move(components)}};
    if (world.rules_ != MedicalRules{})
        root["medical_rules"] = Object{{"recovery",code(world.rules_.recovery)}, {"infection",world.rules_.infection}};
    return json::serialize(root);
}

Result CombatSave::load(std::string_view bytes, CombatWorld& destination, const InventoryWorld& inventory) {
    try {
        const auto root = json::parse(bytes);
        if (root.at("schema_version").uint() != 1) return {ErrorCode::UnsupportedVersion};
        const bool ruled = root.as<Object>().contains("medical_rules");
        check(root.as<Object>().size() == (ruled ? 5u : 4u));
        check(root.at("inventory_revision").uint() == inventory.revision());
        CombatWorld candidate;
        if (ruled) {
            const auto& rules = root.at("medical_rules");
            check(rules.as<Object>().size() == 2);
            candidate.rules_ = {enumeration(rules.at("recovery"), RecoveryPolicy::SlowPassive), rules.at("infection").as<bool>()};
        }
        for (const auto& v : root.at("patients").as<Array>()) {
            EntityId id{v.at("id").uint()};
            check(bool(candidate.add_patient(id)));
            candidate.patients_.at(id) = decode_patient(v);
        }
        for (const auto& v : root.at("components").as<Array>()) {
            check(v.as<Object>().size() == 5);
            EntityId id{v.at("id").uint()};
            check(bool(candidate.add_component(id, enumeration(v.at("kind"), ComponentKind::VehicleEngine),
                enumeration(v.at("material"), Material::Glass), v.at("thickness").number())));
            candidate.components_.at(id).health = bounded(v.at("health"));
        }
        destination = std::move(candidate);
        return {};
    } catch (const json::Error&) {
        return {ErrorCode::InvalidSave};
    }
}

} // namespace survival_core
