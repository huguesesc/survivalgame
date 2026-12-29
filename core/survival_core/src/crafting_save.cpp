#include "survival_core/crafting.hpp"
#include "save_fields.hpp"

namespace survival_core {
using namespace fields;

std::string CraftingSave::save(const CraftingWorld& w) {
    Value job;
    if (w.job_) {
        const auto& r = w.job_->request;
        job = Object{{"recipe",code(r.recipe)}, {"rig",r.rig.value}, {"site",r.site.value}, {"item",r.item.value},
                     {"target",r.target.value}, {"remaining_steps",w.job_->remaining_steps}};
    }
    return json::serialize(Object{{"schema_version",1}, {"inventory_revision",w.inventory_.revision()},
                                  {"job",std::move(job)}});
}

Result CraftingSave::load(std::string_view bytes, CraftingWorld& destination) {
    try {
        const auto root = json::parse(bytes);
        if (root.at("schema_version").uint() != 1) return {ErrorCode::UnsupportedVersion};
        check(root.as<Object>().size() == 3);
        check(root.at("inventory_revision").uint() == destination.inventory_.revision());
        std::optional<CraftingWorld::Job> job;
        if (const auto& v = root.at("job"); !v.is_null()) {
            check(v.as<Object>().size() == 6);
            job = CraftingWorld::Job{{enumeration(v.at("recipe"), RecipeId::PatchTire), {v.at("rig").uint()},
                {v.at("site").uint()}, {v.at("item").uint()}, {v.at("target").uint()}},
                small(v.at("remaining_steps"))};
            const auto limit = recipes()[code(job->request.recipe)].seconds * 1000 / Simulation::step_ms;
            check(job->remaining_steps > 0 && job->remaining_steps <= limit);
        }
        destination.job_ = job;
        destination.last_ = {};
        return {};
    } catch (const json::Error&) {
        return {ErrorCode::InvalidSave};
    }
}

} // namespace survival_core
