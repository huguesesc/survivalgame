#pragma once

#include "audio_events.hpp"

namespace survival_core {

// ---- Rounds in flight. Familiar names, fictional game tuning. Not reference data (D-008, Q071).

enum class Caliber { Pistol9x19, Rifle556x45, Rifle762x39, Buckshot12, Slug12, Rifle308 };
struct CaliberProfile {
    Caliber caliber;
    std::string_view name, ammo; // ammo is the M2 item definition.
    double muzzle_mps, mass_g;   // Per pellet for buckshot.
    double drag_per_m;           // Speed falls by exp(-drag * metres).
    double damage, penetration;  // M4 units per pellet at the muzzle.
    unsigned pellets;
    double pattern_mrad;         // Extra cone for pellets.
    double shot_db;              // Added to the catalogue level of a shot.
};
std::span<const CaliberProfile> calibers();
const CaliberProfile& caliber_profile(Caliber caliber);

inline constexpr double sound_mps = 343;
struct Flight {
    double velocity_mps, energy_j, seconds, drop_m; // Drop below a level bore line.
    bool supersonic;
    Projectile projectile; // Feed to penetrate, strike or wound with distance 0. Range is already applied.
};
Flight flight(Caliber caliber, double distance_m, double velocity_scale = 1);
// How many pellets of one shot land on a target of the given radius. Always 1 for single projectiles.
unsigned pellets_on_target(Caliber caliber, double distance_m, double radius_m = 0.3);

enum class ArmorTier { None, Soft, Plate, HeavyPlate };
struct ArmorResult {
    bool stopped;
    Projectile through; // Residual, or the blunt remainder when stopped. Always valid for wound.
};
// Worn armor stops less. At condition 0 it stops nothing.
ArmorResult through_armor(Projectile shot, ArmorTier tier, double condition = 1);

// Wearable armor is an M2 item. Directly in the rig it is worn, in a bag it is only carried.
struct ArmorModel {
    std::string_view definition;
    ArmorTier tier;
    BodyZone zone;
    double wear_stopped, wear_through; // Condition lost to one hit. A weak stopped hit costs less.
};
std::span<const ArmorModel> armor_models();
const ArmorModel* armor_model(std::string_view definition);
// The strongest piece over this zone. Pieces do not add up.
ItemId worn_armor(const PhysicalInventory& state, ContainerId rig, BodyZone zone);
// Lowest player rig. shortcut: one simulated actor, link rigs to actors when a second one exists (M8).
ContainerId actor_rig(const PhysicalInventory& state);
// The one path for harm to the simulated actor: armor first, then the wound, then armor wear.
Result wound_actor(CombatWorld& combat, InventoryWorld& inventory, EntityId actor, BodyZone zone,
                   Projectile incident, WoundSource source);

struct Ricochet {
    double chance{};       // 0 at or above the material's critical angle.
    bool deflected{};
    double exit_degrees{}; // From the surface. Never steeper than the approach.
    Projectile residual{};
};
// Grazing angle from the surface, 0..90. The roll in [0, 1) decides everything, so it repeats.
Ricochet ricochet(Projectile shot, Material material, double grazing_degrees, double roll);

// A round passing somebody. It carries no information about the shooter's success (D-008).
struct NearMiss {
    double impulse{}; // 0..1 suppression to add.
    bool crack{};     // Supersonic crack, otherwise a whiz.
};
inline constexpr double near_miss_m = 4;
NearMiss near_miss(Caliber caliber, const Flight& at_closest, double miss_m);
AudioEvent near_miss_sound(const NearMiss& miss, Vec2 closest);

// ---- Weapons and attachments. An attachment is an M2 item inside the weapon's own container, next
// to its rounds, so weight, conservation, saving and the single inventory view come from M2 (D-021).

enum class AttachmentSlot { Optic, Muzzle, Magazine, Underbarrel };
struct AttachmentModel {
    std::string_view definition;
    AttachmentSlot slot;
    double dispersion{1}, recoil{1}, magnification{1}, reload{1}, fouling{1}, velocity{1};
    double shot_db{};
    double capacity{1};
    bool light{};
};
std::span<const AttachmentModel> attachments();
const AttachmentModel* attachment_model(std::string_view definition);

struct WeaponModel {
    std::string_view definition;
    std::array<Caliber, 2> calibers; // Same twice when only one fits.
    unsigned capacity;               // Includes the chambered round.
    double dispersion_mrad, recoil_degrees;
    double reload_s, charge_s;       // reload_s is per round when loaded singly.
    double cycle_s;                  // Hand-worked action after each shot. 0 when self-loading.
    double jam_factor;
    bool single_rounds;
};
std::span<const WeaponModel> weapon_models();
const WeaponModel* weapon_model(std::string_view definition);
// Room for a full magazine and one attachment per slot.
inline constexpr Container weapon_container{ContainerKind::Pouch, 5000, 3000, 5};

// The one rule for what players may put into or take out of a weapon. Rounds go in by reloading.
bool weapon_permits(const PhysicalInventory& state, const InventoryCommand& command);

struct WeaponStats {
    double dispersion_mrad{}, recoil_degrees{}, magnification{1}, reload_scale{1}, fouling_scale{1};
    double velocity_scale{1}, shot_db{};
    Quantity weight_grams{}; // Weapon, attachments and rounds.
    unsigned capacity{};
    bool suppressed{}, light{};
};

enum class Jam { None, FailureToFeed, Stovepipe, DoubleFeed };
enum class HandlingStep { None, CycleAction, RemoveMagazine, InsertMagazine, InsertRound, ChargeBolt, TapRack, StripAndClear };
enum class ClearAction { TapRack, StripAndClear };

struct WeaponState {
    bool chambered{};
    double fouling{}; // 0 clean to 1 filthy. Wear lives in ItemInstance::condition.
    Jam jam{};
};
struct Handling {
    ItemId weapon;
    ContainerId rig;
    HandlingStep step;
    unsigned remaining, total; // Simulation steps in the current stage.
    bool dry;                  // The chamber was empty, so the bolt must be worked at the end.
};
struct Shot {
    Caliber caliber{};
    double velocity_scale{1}, recoil_degrees{};
    std::vector<Vec2> offsets_mrad{}; // One per pellet, right and up from the aim line.
    AudioEvent sound{};
    std::uint64_t seed{}; // For later rolls about this shot, such as ricochets.
};
// Rounds of a shot that land on a target of the given radius, after spread and drop. Sights are zeroed at 50 m.
inline constexpr double sight_zero_m = 50;
unsigned hits_on_target(const Shot& shot, double distance_m, double radius_m);
// Everything an owner may see or feel about their own weapon. No outcome of any shot (D-008).
struct WeaponView {
    ItemId weapon{};
    std::string definition{};
    unsigned rounds{};
    WeaponState state{};
    double condition{1};
    HandlingStep step{};
    double progress{}; // 0..1 through the current stage.
    WeaponStats stats{};
};

// 0..1 dirt from rain and wet ground.
double weapon_grime(const Climate& climate, double ground_wetness, bool indoors);
// Zero for a cared-for weapon, at most 0.35.
double jam_chance(double condition, double fouling, double grime, double jam_factor);

// One weapon is handled at a time. Rounds and attachments stay in M2 throughout.
class WeaponWorld {
public:
    explicit WeaponWorld(InventoryWorld& inventory) : inventory_(inventory) {}
    WeaponWorld(const WeaponWorld&) = delete;
    WeaponWorld& operator=(const WeaponWorld&) = delete;

    // Conflict: busy, jammed or nothing chambered. Exhausted: empty. A jam follows the shot that causes it.
    Result fire(ItemId weapon, double grime, Vec2 origin, Shot& out);
    // Tactical with a round chambered, dry otherwise. Capacity when full, NotFound without rounds below rig.
    Result reload(ItemId weapon, ContainerId rig);
    // A tap-rack frees a failed feed or a stovepipe and chambers a round. It cannot free a double feed.
    Result clear(ItemId weapon, ContainerId rig, ClearAction action);
    void cancel() { handling_.reset(); } // Keeps whatever finished stages achieved.
    void cleaned(ItemId weapon);

    WeaponState state(ItemId weapon) const;
    WeaponStats stats(ItemId weapon) const;
    unsigned rounds(ItemId weapon) const;
    WeaponView inspect(ItemId weapon) const;
    const auto& handling() const { return handling_; }

private:
    friend struct WeaponSave;
    friend struct Session;
    const WeaponModel* model(ItemId weapon) const;
    void begin(ItemId weapon, ContainerId rig, HandlingStep step, double seconds, bool dry = false);
    ItemId supply(ItemId weapon, ContainerId rig) const;
    bool load(const Handling& job, unsigned limit);
    void tick();
    InventoryWorld& inventory_;
    std::map<ItemId, WeaponState> states_; // Weapons without an entry are clean and ready.
    std::optional<Handling> handling_;
    SplitMix64 random_{0x5EED16};
};

struct WeaponSave {
    static std::string save(const WeaponWorld& world);
    static Result load(std::string_view bytes, WeaponWorld& destination); // Restore M2 first.
};

} // namespace survival_core
