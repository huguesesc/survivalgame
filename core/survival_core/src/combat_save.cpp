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
    check(v.as<Object>().size() == 4);
    MedicalState patient;
    patient.blood_volume = bounded(v.at("blood_volume"));
    patient.shock = bounded(v.at("shock"));
    const auto& zones = v.at("zones").as<Array>();
    check(zones.size() == patient.zones.size());
    bool injured = false;
    for (std::size_t i = 0; i < zones.size(); ++i) {
        const auto& z = zones[i];
        check(z.as<Object>().size() == 4);
        auto& w = patient.zones[i];
        w = {bounded(z.at("trauma")), bounded(z.at("bleeding_per_second"), 10),
             z.at("fractured").as<bool>(), z.at("splinted").as<bool>()};
        check(!w.splinted || (w.fractured && i >= code(BodyZone::LeftArm)));
        check(!w.fractured || w.trauma >= 35);
        check(w.trauma > 0 || w.bleeding_per_second == 0);
        injured |= w.trauma > 0;
    }
    check(injured || (patient.shock == 0 && patient.blood_volume == 100));
    return patient;
}
} // namespace

std::string CombatSave::save(const CombatWorld& world, const InventoryWorld& inventory) {
    Array patients, components;
    for (const auto& [id, p] : world.patients_) {
        Array zones;
        for (const auto& w : p.zones)
            zones.emplace_back(Object{{"trauma",w.trauma}, {"bleeding_per_second",w.bleeding_per_second},
                                      {"fractured",w.fractured}, {"splinted",w.splinted}});
        patients.emplace_back(Object{{"id",id.value}, {"blood_volume",p.blood_volume},
                                     {"shock",p.shock}, {"zones",std::move(zones)}});
    }
    for (const auto& [id, c] : world.components_)
        components.emplace_back(Object{{"id",id.value}, {"kind",code(c.kind)},
            {"material",code(c.material)}, {"thickness",c.thickness}, {"health",c.health}});
    return json::serialize(Object{{"schema_version",1}, {"inventory_revision",inventory.revision()},
                                  {"patients",std::move(patients)}, {"components",std::move(components)}});
}

Result CombatSave::load(std::string_view bytes, CombatWorld& destination, const InventoryWorld& inventory) {
    try {
        const auto root = json::parse(bytes);
        if (root.at("schema_version").uint() != 1) return {ErrorCode::UnsupportedVersion};
        check(root.as<Object>().size() == 4);
        check(root.at("inventory_revision").uint() == inventory.revision());
        CombatWorld candidate;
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
