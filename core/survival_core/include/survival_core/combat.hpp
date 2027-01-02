#pragma once

#include "inventory.hpp"

#include <array>

namespace survival_core {

enum class Material { Wood, Stone, Concrete, SheetMetal, Glass };

// Abstract game units with one fixed projectile mass. Range applies to the
// current segment only. Feed the residual into the next segment.
struct Projectile {
    double velocity{}, damage{};
    double energy() const { return velocity * velocity / 100; }
};
struct Impact {
    Projectile incident, residual;
    bool penetrated() const { return residual.velocity > 0; }
};
Result penetrate(Projectile shot, double distance, Material material, double thickness, Impact& out);

enum class BodyZone { Head, Torso, LeftArm, RightArm, LeftLeg, RightLeg };
enum class Treatment { Bandage, Tourniquet, Splint, Saline, Painkiller, Antiseptic, Antibiotics };
enum class WoundSource { Round, Claw, Blunt }; // Blunt leaves the skin whole, so it neither bleeds nor gets dirty.
struct Wound {
    double trauma{}, bleeding_per_second{};
    bool fractured{}, splinted{};
    // Stay at zero under the default MedicalRules.
    double dirt{}, infection{}; // 0..1
    bool sprained{};            // Limbs only. A fracture replaces it.
    double knit{};              // 0..1 through the mending of a fracture or sprain.
};
struct MedicalState {
    std::array<Wound, 6> zones{};
    double blood_volume{100}, shock{};
    double antibiotic_days{}; // Game days left in the course.
};
inline constexpr double infected_at = 0.25, septic_at = 0.6;
double worst_infection(const MedicalState& state);

// Q227 is open, so the default keeps wounds for good. Everything else is opt-in.
enum class RecoveryPolicy {
    None,
    RestWhenFedAndTreated, // Asleep at full pace, awake in a shelter at half. Needs food, water and warmth.
    SlowPassive            // Anywhere, at a sixth of the pace.
};
struct MedicalRules {
    RecoveryPolicy recovery{};
    bool infection{}; // Q136
    bool operator==(const MedicalRules&) const = default;
};
struct Convalescence {
    double game_days{}; // Length of this step.
    bool nourished{}, warm{};
    double rest{}; // 0 active to 1 asleep.
};
// Experimental rule for infected. The player's death policy (Q146) stays with the host.
bool downed(const MedicalState& state);
struct Treat {
    EntityId patient;
    BodyZone zone;
    Treatment treatment;
    ItemId item;
    std::uint64_t inventory_revision;
};

enum class ComponentKind { Door, Shutter, Window, VehicleTire, VehicleGlass, VehicleEngine };
enum class ComponentState { Intact, Damaged, Breached };
struct Destructible {
    ComponentKind kind;
    Material material;
    double thickness;
    double health{100};
    ComponentState state() const;
};

class CombatWorld {
public:
    Result add_patient(EntityId id);
    Result wound(EntityId patient, BodyZone zone, Projectile incident, WoundSource source = WoundSource::Round);
    Result set_medical_rules(MedicalRules rules);
    MedicalRules medical_rules() const { return rules_; }
    // Healing, infection and mending of one patient. Session calls it once per step for the simulated actor.
    Result recover(EntityId patient, const Convalescence& step);
    Result treat(Treat command, InventoryWorld& inventory);
    Result tick_seconds(double seconds);
    Result add_component(EntityId id, ComponentKind kind, Material material, double thickness);
    Result strike(EntityId component, Projectile shot, double distance, Impact& out);

    Result repair(EntityId component, double amount);

    const auto& patients() const { return patients_; }
    const auto& components() const { return components_; }

private:
    friend struct CombatSave;
    friend class DirectorWorld;
    friend class TacticsWorld;
    Result remove_patient(EntityId id);
    MedicalRules rules_;
    std::map<EntityId, MedicalState> patients_;
    std::map<EntityId, Destructible> components_;
};

struct CombatSave {
    static std::string save(const CombatWorld& world, const InventoryWorld& inventory);
    static Result load(std::string_view bytes, CombatWorld& destination, const InventoryWorld& inventory);
};

} // namespace survival_core
