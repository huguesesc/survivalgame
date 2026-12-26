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
enum class Treatment { Bandage, Tourniquet, Splint, Saline, Painkiller };
struct Wound {
    double trauma{}, bleeding_per_second{};
    bool fractured{}, splinted{};
};
struct MedicalState {
    std::array<Wound, 6> zones{};
    double blood_volume{100}, shock{};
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
    Result wound(EntityId patient, BodyZone zone, Projectile incident);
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
    std::map<EntityId, MedicalState> patients_;
    std::map<EntityId, Destructible> components_;
};

struct CombatSave {
    static std::string save(const CombatWorld& world, const InventoryWorld& inventory);
    static Result load(std::string_view bytes, CombatWorld& destination, const InventoryWorld& inventory);
};

} // namespace survival_core
