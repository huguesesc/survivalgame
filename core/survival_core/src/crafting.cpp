#include "survival_core/crafting.hpp"
#include "survival_core/inventory_projection.hpp"

#include <algorithm>
#include <cmath>

namespace survival_core {
namespace {
using enum ErrorCode;
constexpr unsigned steps_per_second = 1000 / Simulation::step_ms;

constexpr std::array<Recipe, recipe_count> catalog{{
    {RecipeId::Bandage, "bandage", {{{"cloth", 2}}}, "", 0, Station::Field, 15, "bandage"},
    {RecipeId::Splint, "splint", {{{"plank", 1}, {"cloth", 1}}}, "multitool", 0.02, Station::Field, 30, "splint"},
    {RecipeId::PurifyWater, "purify_water", {{{"dirty_water", 1}, {"purification_tablet", 1}}}, "", 0,
     Station::Field, 20, "water"},
    {RecipeId::BoilWater, "boil_water", {{{"dirty_water", 1}}}, "", 0, Station::PoweredBench, 45, "water"},
    {RecipeId::ImproviseTool, "improvise_tool", {{{"scrap_metal", 2}, {"cloth", 1}}}, "", 0,
     Station::Workbench, 60, "multitool", 0.6},
    {RecipeId::CleanWeapon, "clean_weapon", {{{"cloth", 1}}}, "cleaning_kit", 0.1, Station::Field, 40},
    {RecipeId::MendClothing, "mend_clothing", {{{"cloth", 2}, {"duct_tape", 1}}}, "", 0, Station::Field, 45},
    {RecipeId::ReinforceBarricade, "reinforce_barricade", {{{"plank", 1}, {"nails", 6}}}, "multitool", 0.05,
     Station::Field, 30},
    {RecipeId::PatchTire, "patch_tire", {{{"rubber_patch", 1}, {"duct_tape", 1}}}, "multitool", 0.05,
     Station::Field, 60}}};
} // namespace

const std::array<Recipe, recipe_count>& recipes() { return catalog; }

Result CraftingWorld::plan(const CraftRequest& request, const CraftContext& c, Exchange& out) const {
    if (request.recipe < RecipeId::Bandage || request.recipe > RecipeId::PatchTire) return {InvalidArgument};
    const auto& recipe = catalog[static_cast<std::size_t>(request.recipe)];
    const auto rig = inventory_.container(request.rig);
    if (!rig || rig->kind != ContainerKind::PlayerRig) return {InvalidArgument};

    const ShelterSite* site = nullptr;
    if (request.site) {
        const auto it = c.shelters.sites().find(request.site);
        if (it == c.shelters.sites().end()) return {NotFound};
        site = &it->second;
        const auto& actor = c.simulation.actor();
        if (!actor || std::hypot(actor->position.x - site->position.x,
                                 actor->position.y - site->position.y) > 5) return {Conflict};
    }
    if (recipe.station != Station::Field) {
        if (!site || !site->grid.workshop) return {Conflict};
        if (recipe.station == Station::PoweredBench && !site->grid.bench_powered) return {Exhausted};
    }
    const auto& state = inventory_.physical();
    out = {request.rig};
    switch (request.recipe) {
    case RecipeId::CleanWeapon: {
        const auto* weapon = inventory_.find_item(request.item);
        if (!weapon) return {NotFound};
        if (!weapon_model(weapon->definition) ||
            (weapon->condition == 1 && c.weapons.state(request.item).fouling == 0) ||
            !contains(state, request.rig, weapon->location)) return {Conflict};
        out.wear.push_back({request.item, weapon_repair});
        break;
    }
    case RecipeId::MendClothing:
        if (c.physiology.inspect().condition == 1) return {Conflict};
        break;
    case RecipeId::ReinforceBarricade: {
        if (!site) return {Conflict};
        const auto it = site->openings.find(request.target);
        if (it == site->openings.end()) return {NotFound};
        if (!it->second.can_reinforce()) return {Conflict};
        break;
    }
    case RecipeId::PatchTire: {
        const auto it = c.combat.components().find(request.target);
        if (it == c.combat.components().end()) return {NotFound};
        if (it->second.kind != ComponentKind::VehicleTire || it->second.health == 100) return {Conflict};
        break;
    }
    default: break;
    }

    // Item order inside each root keeps the choice repeatable. The rig is spent first.
    const auto gather = [&](std::string_view definition, auto&& use) {
        for (const auto root : {request.rig, site ? site->storage : ContainerId{}})
            for (const auto& [id, item] : state.items)
                if (item.definition == definition && !item.container_id && contains(state, root, item.location) &&
                    use(id, item)) return true;
        return false;
    };
    for (const auto& need : recipe.ingredients) {
        if (!need.count) continue;
        auto left = need.count;
        if (!gather(need.definition, [&](ItemId id, const ItemInstance& item) {
                const auto part = std::min(left, item.count);
                out.take.push_back({id, part});
                return (left -= part) == 0;
            })) return {NotFound};
    }
    if (!recipe.tool.empty() && !gather(recipe.tool, [&](ItemId id, const ItemInstance& item) {
            if (item.condition < recipe.tool_wear) return false;
            out.wear.push_back({id, -recipe.tool_wear});
            return true;
        })) return {NotFound};
    if (!recipe.output.empty()) out.give.push_back({std::string(recipe.output), 1, recipe.output_condition});
    return {};
}

Result CraftingWorld::can_craft(const CraftRequest& request, const CraftContext& context) const {
    Exchange unused;
    return plan(request, context, unused);
}

Result CraftingWorld::start(const CraftRequest& request, const CraftContext& context) {
    if (job_) return {Conflict};
    if (auto r = can_craft(request, context); !r) return r;
    job_ = Job{request, catalog[static_cast<std::size_t>(request.recipe)].seconds * steps_per_second};
    return {};
}

Result CraftingWorld::finish(const CraftRequest& request, const CraftContext& c) {
    Exchange exchange;
    if (auto r = plan(request, c, exchange); !r) return r;
    if (auto r = inventory_.submit(std::move(exchange), inventory_.revision()); !r) return r;
    // The plan confirmed each target, so these cannot fail after the supplies are spent.
    switch (request.recipe) {
    case RecipeId::CleanWeapon: c.weapons.cleaned(request.item); return {};
    case RecipeId::MendClothing: return c.physiology.mend_clothing(clothing_repair);
    case RecipeId::ReinforceBarricade: return c.shelters.reinforce(request.site, request.target);
    case RecipeId::PatchTire: return c.combat.repair(request.target, tire_repair);
    default: return {};
    }
}

void CraftingWorld::tick(const CraftContext& context) {
    if (!job_) return;
    if (auto r = can_craft(job_->request, context); !r) {
        if (r.error == Exhausted) return; // A blackout pauses the bench.
        last_ = r;
        job_.reset();
        return;
    }
    if (--job_->remaining_steps) return;
    const auto request = job_->request;
    job_.reset();
    last_ = finish(request, context);
}

} // namespace survival_core
