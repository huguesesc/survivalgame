#pragma once

#include "ballistics.hpp"

#include <array>

namespace survival_core {

enum class RecipeId {
    Bandage, Splint, PurifyWater, BoilWater, ImproviseTool, CleanWeapon, MendClothing,
    ReinforceBarricade, PatchTire
};
inline constexpr std::size_t recipe_count = 9;
enum class Station { Field, Workbench, PoweredBench };

struct Ingredient { std::string_view definition{}; Quantity count{}; };
// Fictional game costs. No real-world instructions (Q071).
struct Recipe {
    RecipeId id;
    std::string_view name;
    std::array<Ingredient, 2> ingredients;
    std::string_view tool; // Empty when bare hands suffice.
    double tool_wear;      // Condition spent per use. The tool needs at least this much left.
    Station station;
    unsigned seconds;
    std::string_view output{}; // Empty when the recipe acts on a target instead.
    double output_condition{1};
};
const std::array<Recipe, recipe_count>& recipes();

struct CraftRequest {
    RecipeId recipe;
    ContainerId rig;    // Supplies come from here, then from the site storage. Output goes here.
    EntityId site{};    // Shelter the player stands in. Zero outdoors.
    ItemId item{};      // CleanWeapon: any weapon.
    EntityId target{};  // ReinforceBarricade: the opening. PatchTire: the combat component.
};

struct CraftContext {
    const Simulation& simulation;
    ShelterWorld& shelters;
    CombatWorld& combat;
    PhysiologyWorld& physiology;
    WeaponWorld& weapons;
};

// One timed job at a time. Supplies are spent on completion in one M2 command, so an
// interrupted or failed job costs nothing. The host confirms reach to a PatchTire target.
class CraftingWorld {
public:
    explicit CraftingWorld(InventoryWorld& inventory) : inventory_(inventory) {}
    CraftingWorld(const CraftingWorld&) = delete;
    CraftingWorld& operator=(const CraftingWorld&) = delete;

    static constexpr double weapon_repair = 0.35, clothing_repair = 0.3, tire_repair = 50;
    // Conflict covers a wrong target or place, NotFound a missing supply, Exhausted a dead bench.
    Result can_craft(const CraftRequest& request, const CraftContext& context) const;
    Result start(const CraftRequest& request, const CraftContext& context);
    void cancel() { job_.reset(); }

    struct Job { CraftRequest request; unsigned remaining_steps; };
    const auto& job() const { return job_; }
    Result last_outcome() const { return last_; } // Of the last finished job. Not saved.

private:
    friend struct CraftingSave;
    friend struct Session;
    Result plan(const CraftRequest& request, const CraftContext& context, Exchange& out) const;
    void tick(const CraftContext& context);
    Result finish(const CraftRequest& request, const CraftContext& context);
    InventoryWorld& inventory_;
    std::optional<Job> job_;
    Result last_{};
};

struct CraftingSave {
    static std::string save(const CraftingWorld& world);
    static Result load(std::string_view bytes, CraftingWorld& destination);
};

} // namespace survival_core
