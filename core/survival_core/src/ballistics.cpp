#include "survival_core/ballistics.hpp"
#include "survival_core/inventory_projection.hpp"

#include <algorithm>
#include <cmath>
#include <numbers>

namespace survival_core {
namespace {
using enum ErrorCode;
using enum Caliber;
constexpr double gravity = 9.81;

constexpr std::array caliber_table{
    CaliberProfile{Pistol9x19, "9x19mm", "ammo", 360, 8, 0.003, 40, 100, 1, 0, 0},
    CaliberProfile{Rifle556x45, "5.56x45mm", "ammo_556x45", 900, 4, 0.00105, 55, 260, 1, 0, 4},
    CaliberProfile{Rifle762x39, "7.62x39mm", "ammo_762x39", 715, 8, 0.0013, 62, 300, 1, 0, 4},
    CaliberProfile{Buckshot12, "12-gauge buckshot", "ammo_12ga_buck", 400, 3.5, 0.006, 16, 45, 9, 25, 5},
    CaliberProfile{Slug12, "12-gauge slug", "ammo_12ga_slug", 480, 28, 0.0028, 90, 220, 1, 0, 5},
    CaliberProfile{Rifle308, ".308 Win", "ammo_308", 830, 9.5, 0.0007, 85, 480, 1, 0, 7}};

constexpr std::array armor_cost{0., 130., 280., 500.};
constexpr double blunt_share = 0.15;
constexpr std::array armor_table{
    ArmorModel{"soft_vest", ArmorTier::Soft, BodyZone::Torso, 0.06, 0.25},
    ArmorModel{"plate_carrier", ArmorTier::Plate, BodyZone::Torso, 0.04, 0.15},
    ArmorModel{"helmet", ArmorTier::Soft, BodyZone::Head, 0.1, 0.4}};

struct Skip { double critical_degrees, share; }; // In Material order.
constexpr std::array skips{Skip{8, 0.4}, Skip{25, 0.8}, Skip{22, 0.75}, Skip{28, 0.9}, Skip{10, 0.2}};

using enum AttachmentSlot;
constexpr std::array attachment_table{
    AttachmentModel{.definition = "red_dot", .slot = Optic, .dispersion = 0.85},
    AttachmentModel{.definition = "scope_4x", .slot = Optic, .dispersion = 0.6, .recoil = 1.1, .magnification = 4},
    AttachmentModel{.definition = "suppressor", .slot = Muzzle, .dispersion = 0.95, .recoil = 0.9, .fouling = 1.6,
                    .velocity = 0.98, .shot_db = -32},
    AttachmentModel{.definition = "compensator", .slot = Muzzle, .recoil = 0.7, .shot_db = 3},
    AttachmentModel{.definition = "extended_magazine", .slot = Magazine, .recoil = 1.05, .reload = 1.25, .capacity = 1.5},
    AttachmentModel{.definition = "foregrip", .slot = Underbarrel, .dispersion = 0.95, .recoil = 0.8},
    AttachmentModel{.definition = "weapon_light", .slot = Underbarrel, .light = true}};

constexpr std::array weapon_table{
    WeaponModel{"sidearm", {Pistol9x19, Pistol9x19}, 12, 6, 2.2, 1.8, 0.6, 0, 1, false},
    WeaponModel{"carbine", {Rifle556x45, Rifle556x45}, 30, 2, 1.4, 2.4, 0.8, 0, 1, false},
    WeaponModel{"battle_rifle", {Rifle762x39, Rifle762x39}, 30, 3, 2.2, 2.6, 0.8, 0, 0.6, false},
    WeaponModel{"shotgun", {Buckshot12, Slug12}, 6, 4, 5, 0.7, 0.6, 0.6, 0.4, true},
    WeaponModel{"hunting_rifle", {Rifle308, Rifle308}, 5, 1, 4.5, 2.8, 1, 1.1, 0.3, false}};

Projectile scaled(Projectile p, double energy_share) {
    return {p.velocity * std::sqrt(energy_share), p.damage * energy_share};
}
unsigned steps(double seconds) {
    return std::max(1u, static_cast<unsigned>(std::lround(seconds / Simulation::step_sec)));
}
const CaliberProfile* round_for(const WeaponModel& model, std::string_view definition) {
    for (auto caliber : model.calibers)
        if (caliber_profile(caliber).ammo == definition) return &caliber_profile(caliber);
    return nullptr;
}
// The weapon that owns this container, if any.
const ItemInstance* weapon_of(const PhysicalInventory& state, ContainerId id) {
    if (!state.containers.contains(id) || state.containers.at(id).kind != ContainerKind::Pouch) return nullptr;
    for (const auto& [key, item] : state.items)
        if (item.container_id == id) return weapon_model(item.definition) ? &item : nullptr;
    return nullptr;
}
template<class Visit> void contents(const PhysicalInventory& state, const ItemInstance& weapon, Visit&& visit) {
    if (!weapon.container_id) return;
    for (const auto& [id, item] : state.items) if (item.location == *weapon.container_id) visit(id, item);
}
} // namespace

std::span<const CaliberProfile> calibers() { return caliber_table; }
const CaliberProfile& caliber_profile(Caliber caliber) { return caliber_table.at(static_cast<std::size_t>(caliber)); }
std::span<const AttachmentModel> attachments() { return attachment_table; }
const AttachmentModel* attachment_model(std::string_view name) {
    const auto it = std::ranges::find(attachment_table, name, &AttachmentModel::definition);
    return it == attachment_table.end() ? nullptr : &*it;
}
std::span<const WeaponModel> weapon_models() { return weapon_table; }
const WeaponModel* weapon_model(std::string_view name) {
    const auto it = std::ranges::find(weapon_table, name, &WeaponModel::definition);
    return it == weapon_table.end() ? nullptr : &*it;
}

// Drag proportional to speed squared, solved exactly for a nearly level shot.
Flight flight(Caliber caliber, double distance, double velocity_scale) {
    const auto& c = caliber_profile(caliber);
    const double x = std::clamp(distance, 0., 5000.), start = c.muzzle_mps * std::clamp(velocity_scale, 0.1, 2.);
    const double v = start * std::exp(-c.drag_per_m * x), a = c.drag_per_m * start;
    const double t = std::expm1(c.drag_per_m * x) / a;
    const double drop = gravity * (t * t / 4 + t / (2 * a) - std::log1p(a * t) / (2 * a * a));
    const double share = std::pow(v / c.muzzle_mps, 2);
    return {v, c.mass_g / 2000 * v * v, t, std::max(0., drop), v > sound_mps,
            {10 * std::sqrt(c.penetration * share), c.damage * share}};
}

unsigned pellets_on_target(Caliber caliber, double distance, double radius) {
    const auto& c = caliber_profile(caliber);
    const double spread = c.pattern_mrad * std::max(0., distance) / 1000;
    if (c.pellets == 1 || spread <= radius) return c.pellets;
    return std::max(1u, static_cast<unsigned>(c.pellets * std::pow(radius / spread, 2)));
}

ArmorResult through_armor(Projectile shot, ArmorTier tier, double condition) {
    const double cost = armor_cost.at(static_cast<std::size_t>(tier)) * std::clamp(condition, 0., 1.), energy = shot.energy();
    if (energy > cost) {
        auto through = scaled(shot, (energy - cost) / energy);
        through.damage = std::max(through.damage, shot.damage * blunt_share); // Piercing never hurts less than a bruise.
        return {false, through};
    }
    return {true, {shot.velocity, shot.damage * blunt_share}};
}

std::span<const ArmorModel> armor_models() { return armor_table; }
const ArmorModel* armor_model(std::string_view name) {
    const auto it = std::ranges::find(armor_table, name, &ArmorModel::definition);
    return it == armor_table.end() ? nullptr : &*it;
}

ItemId worn_armor(const PhysicalInventory& state, ContainerId rig, BodyZone zone) {
    ItemId best{};
    double strongest = 0;
    for (const auto& [id, item] : state.items) {
        const auto* armor = item.location == rig ? armor_model(item.definition) : nullptr;
        if (!armor || armor->zone != zone) continue;
        const double cost = armor_cost.at(static_cast<std::size_t>(armor->tier)) * item.condition;
        if (cost > strongest) {
            strongest = cost;
            best = id;
        }
    }
    return best;
}

ContainerId actor_rig(const PhysicalInventory& state) {
    for (const auto& [id, box] : state.containers) if (box.kind == ContainerKind::PlayerRig) return id;
    return {};
}

Result wound_actor(CombatWorld& combat, InventoryWorld& inventory, EntityId actor, BodyZone zone,
                   Projectile incident, WoundSource source) {
    const auto rig = actor_rig(inventory.physical());
    const auto id = worn_armor(inventory.physical(), rig, zone);
    if (!id) return combat.wound(actor, zone, incident, source);
    const auto& item = *inventory.find_item(id);
    const auto& armor = *armor_model(item.definition);
    const auto hit = through_armor(incident, armor.tier, item.condition);
    if (auto r = combat.wound(actor, zone, hit.through, hit.stopped ? WoundSource::Blunt : source); !r) return r;
    const double effort = std::min(1., incident.energy() / armor_cost.at(static_cast<std::size_t>(armor.tier)));
    Exchange wear{rig, {}, {{id, -(hit.stopped ? armor.wear_stopped * effort : armor.wear_through)}}};
    (void)inventory.submit(std::move(wear), inventory.revision()); // The hit has landed whether or not this is recorded.
    return {};
}

unsigned hits_on_target(const Shot& shot, double distance, double radius) {
    const auto drop = [&](double metres) { return flight(shot.caliber, metres, shot.velocity_scale).drop_m; };
    const double height = drop(sight_zero_m) * distance / sight_zero_m - drop(distance);
    return static_cast<unsigned>(std::ranges::count_if(shot.offsets_mrad, [&](Vec2 o) {
        return std::hypot(o.x * distance / 1000, o.y * distance / 1000 + height) <= radius;
    }));
}

Ricochet ricochet(Projectile shot, Material material, double grazing, double roll) {
    const auto& s = skips.at(static_cast<std::size_t>(material));
    if (!(grazing >= 0 && grazing < s.critical_degrees) || !(roll >= 0 && roll < 1)) return {};
    const double shallow = 1 - grazing / s.critical_degrees;
    Ricochet out{s.share * shallow};
    if (roll >= out.chance) return out;
    out.deflected = true;
    out.exit_degrees = grazing * (0.4 + 0.5 * roll / out.chance); // Uniform again below the threshold.
    out.residual = scaled(shot, 0.35 + 0.4 * shallow);
    return out;
}

NearMiss near_miss(Caliber caliber, const Flight& at, double miss) {
    if (!(miss >= 0 && miss < near_miss_m)) return {};
    const double weight = 0.15 + 0.35 * std::min(1., std::sqrt(at.energy_j * caliber_profile(caliber).pellets / 3300));
    const double close = 1 - miss / near_miss_m;
    return {std::min(1., weight * close * (at.supersonic ? 1.25 : 1)), at.supersonic};
}

AudioEvent near_miss_sound(const NearMiss& miss, Vec2 closest) {
    return audio_event(miss.crack ? AudioEventKind::BulletCrack : AudioEventKind::BulletWhiz, closest);
}

double weapon_grime(const Climate& climate, double wetness, bool indoors) {
    return indoors ? 0 : std::clamp(0.6 * climate.rain + 0.4 * wetness, 0., 1.);
}

double jam_chance(double condition, double fouling, double grime, double factor) {
    const double worn = std::max(0., 0.9 - condition), dirty = std::max(0., fouling - 0.2);
    return std::min(0.35, (0.3 * worn * worn + 0.15 * dirty * dirty) * (1 + grime) * factor);
}

bool weapon_permits(const PhysicalInventory& state, const InventoryCommand& command) {
    const auto find = [&](ItemId id) {
        const auto it = state.items.find(id);
        return it == state.items.end() ? nullptr : &it->second;
    };
    const auto move = [&](ItemId id, ContainerId to) {
        const auto* item = find(id);
        if (!item) return true; // M2 reports the missing item.
        const auto* part = attachment_model(item->definition);
        if (const auto* source = weapon_of(state, item->location); source && part && part->slot == Magazine) {
            // Empty an oversized magazine before removing it.
            Quantity loaded = 0;
            const auto& model = *weapon_model(source->definition);
            contents(state, *source, [&](ItemId, const ItemInstance& i) { if (round_for(model, i.definition)) loaded += i.count; });
            if (loaded > model.capacity) return false;
        }
        const auto* weapon = weapon_of(state, to);
        if (!weapon) return true;
        if (!part || (part->slot == Magazine && weapon_model(weapon->definition)->single_rounds)) return false;
        bool free = true;
        contents(state, *weapon, [&](ItemId, const ItemInstance& i) {
            const auto* other = attachment_model(i.definition);
            free &= !other || other->slot != part->slot;
        });
        return free;
    };
    if (const auto* t = std::get_if<Transfer>(&command)) return move(t->item, t->to);
    if (const auto* d = std::get_if<Drop>(&command)) return move(d->item, d->world);
    const auto* m = std::get_if<Merge>(&command);
    const auto* s = std::get_if<Split>(&command);
    const auto* grown = m ? find(m->target) : s ? find(s->item) : nullptr;
    return !grown || !weapon_of(state, grown->location);
}

// ---- WeaponWorld --------------------------------------------------------------------------------

const WeaponModel* WeaponWorld::model(ItemId id) const {
    const auto* item = inventory_.find_item(id);
    return item && item->container_id ? weapon_model(item->definition) : nullptr;
}

unsigned WeaponWorld::rounds(ItemId id) const {
    const auto* m = model(id);
    Quantity n = 0;
    if (m) contents(inventory_.physical(), *inventory_.find_item(id), [&](ItemId, const ItemInstance& i) {
        if (round_for(*m, i.definition)) n += i.count;
    });
    return static_cast<unsigned>(n);
}

WeaponState WeaponWorld::state(ItemId id) const {
    const bool loaded = rounds(id) > 0;
    const auto it = states_.find(id);
    if (it == states_.end()) return {loaded};
    auto out = it->second;
    out.chambered &= loaded; // The rounds may have been unloaded by hand.
    return out;
}

WeaponStats WeaponWorld::stats(ItemId id) const {
    const auto* m = model(id);
    if (!m) return {};
    const auto& item = *inventory_.find_item(id);
    const auto& defs = inventory_.physical().definitions;
    WeaponStats out;
    out.dispersion_mrad = m->dispersion_mrad * (2 - item.condition) * (1 + 0.5 * state(id).fouling);
    out.recoil_degrees = m->recoil_degrees;
    out.weight_grams = defs.at(item.definition).weight_grams + inventory_.load(*item.container_id)->weight_grams;
    double capacity = m->capacity;
    contents(inventory_.physical(), item, [&](ItemId, const ItemInstance& i) {
        const auto* a = attachment_model(i.definition);
        if (!a) return;
        out.dispersion_mrad *= a->dispersion;
        out.recoil_degrees *= a->recoil;
        out.magnification *= a->magnification;
        out.reload_scale *= a->reload;
        out.fouling_scale *= a->fouling;
        out.velocity_scale *= a->velocity;
        out.shot_db += a->shot_db;
        capacity *= a->capacity;
        out.suppressed |= a->slot == Muzzle && a->shot_db < 0;
        out.light |= a->light;
    });
    out.capacity = static_cast<unsigned>(capacity);
    return out;
}

WeaponView WeaponWorld::inspect(ItemId id) const {
    if (!model(id)) return {};
    const auto& item = *inventory_.find_item(id);
    WeaponView out{id, item.definition, rounds(id), state(id), item.condition, {}, 0, stats(id)};
    if (handling_ && handling_->weapon == id) {
        out.step = handling_->step;
        out.progress = 1 - static_cast<double>(handling_->remaining) / handling_->total;
    }
    return out;
}

void WeaponWorld::begin(ItemId weapon, ContainerId rig, HandlingStep step, double seconds, bool dry) {
    const auto n = steps(seconds);
    states_[weapon] = state(weapon); // Loading rounds must not chamber one by itself.
    handling_ = Handling{weapon, rig, step, n, n, dry};
}

Result WeaponWorld::fire(ItemId id, double grime, Vec2 origin, Shot& out) {
    const auto* m = model(id);
    if (!m) return {NotFound};
    auto now = state(id);
    const bool topping_up = handling_ && handling_->weapon == id && handling_->step == HandlingStep::InsertRound;
    if ((handling_ && !(topping_up && now.chambered)) || now.jam != Jam::None) return {Conflict};
    const auto loaded = rounds(id);
    if (!loaded) return {Exhausted};
    if (!now.chambered) return {Conflict};

    const auto& item = *inventory_.find_item(id);
    ItemId round{};
    const CaliberProfile* caliber = nullptr;
    contents(inventory_.physical(), item, [&](ItemId key, const ItemInstance& i) {
        if (!round && (caliber = round_for(*m, i.definition))) round = key;
    });
    const auto fit = stats(id);
    const double chance = jam_chance(item.condition, now.fouling, grime, m->jam_factor);
    Exchange spend{*item.container_id, {{round, 1}}, {{id, -0.0004}}};
    if (auto r = inventory_.submit(std::move(spend), inventory_.revision()); !r) return r;

    out = {caliber->caliber, fit.velocity_scale, fit.recoil_degrees, {},
           audio_event(fit.suppressed ? AudioEventKind::ShotSuppressed : AudioEventKind::ShotUnsuppressed, origin)};
    out.sound.source_db = audio_profile(AudioEventKind::ShotUnsuppressed).source_db + caliber->shot_db + fit.shot_db;
    const double cone = fit.dispersion_mrad + caliber->pattern_mrad;
    for (unsigned i = 0; i < caliber->pellets; ++i) {
        const double r = cone * std::sqrt(random_.unit()), angle = 2 * std::numbers::pi * random_.unit();
        out.offsets_mrad.push_back({r * std::cos(angle), r * std::sin(angle)});
    }

    // Two draws whatever happens, so later shots do not depend on this one.
    const double roll = random_.unit(), kind = random_.unit();
    out.seed = random_.state() ^ 0x5C1BULL; // Derived, so using it leaves the saved sequence alone.
    now.chambered = loaded > 1 && m->cycle_s == 0;
    now.fouling = std::min(1., now.fouling + 0.004 * fit.fouling_scale * (1 + grime));
    if (roll < chance) {
        now.jam = loaded == 1 || kind < 0.4 ? Jam::Stovepipe : kind < 0.8 ? Jam::FailureToFeed : Jam::DoubleFeed;
        now.chambered = false;
    }
    states_[id] = now;
    handling_.reset();
    if (m->cycle_s > 0 && loaded > 1 && now.jam == Jam::None) begin(id, {}, HandlingStep::CycleAction, m->cycle_s);
    return {};
}

// Rounds already loaded decide which kind goes in next. Shotguns never mix.
ItemId WeaponWorld::supply(ItemId weapon, ContainerId rig) const {
    const auto& state = inventory_.physical();
    const auto& item = *inventory_.find_item(weapon);
    const auto* m = model(weapon);
    std::string_view loaded;
    contents(state, item, [&](ItemId, const ItemInstance& i) { if (round_for(*m, i.definition)) loaded = i.definition; });
    for (const auto& [id, i] : state.items)
        if (round_for(*m, i.definition) && (loaded.empty() || loaded == i.definition) &&
            !weapon_of(state, i.location) && contains(state, rig, i.location)) return id;
    return {};
}

Result WeaponWorld::reload(ItemId id, ContainerId rig) {
    const auto* m = model(id);
    if (!m) return {NotFound};
    const auto now = state(id);
    if (handling_ || now.jam != Jam::None ||
        !contains(inventory_.physical(), rig, inventory_.find_item(id)->location)) return {Conflict};
    const auto fit = stats(id);
    if (rounds(id) >= fit.capacity) return {Capacity};
    if (!supply(id, rig)) return {NotFound};
    if (m->single_rounds) begin(id, rig, HandlingStep::InsertRound, m->reload_s, !now.chambered);
    else begin(id, rig, HandlingStep::RemoveMagazine, 0.4 * m->reload_s * fit.reload_scale, !now.chambered);
    return {};
}

Result WeaponWorld::clear(ItemId id, ContainerId rig, ClearAction action) {
    const auto* m = model(id);
    if (!m) return {NotFound};
    const auto now = state(id);
    if (handling_ || !contains(inventory_.physical(), rig, inventory_.find_item(id)->location)) return {Conflict};
    if (now.jam == Jam::None && (now.chambered || !rounds(id))) return {Conflict}; // Nothing to do.
    if (action == ClearAction::TapRack) begin(id, rig, HandlingStep::TapRack, m->charge_s + 0.4);
    else begin(id, rig, HandlingStep::StripAndClear, m->charge_s + 3);
    return {};
}

void WeaponWorld::cleaned(ItemId weapon) {
    if (const auto it = states_.find(weapon); it != states_.end()) it->second.fouling = 0;
}

bool WeaponWorld::load(const Handling& job, unsigned limit) {
    const auto held = rounds(job.weapon), capacity = stats(job.weapon).capacity;
    auto left = held < capacity ? std::min(limit, capacity - held) : 0;
    bool any = false;
    while (left) {
        const auto source = supply(job.weapon, job.rig);
        if (!source) break;
        const auto& stack = *inventory_.find_item(source);
        const auto n = std::min<Quantity>(left, stack.count);
        // One command moves the rounds, so nothing is lost if it is refused.
        Exchange move{*inventory_.find_item(job.weapon)->container_id, {{source, n}}, {}, {{stack.definition, n}}};
        if (!inventory_.submit(std::move(move), inventory_.revision())) break;
        left -= static_cast<unsigned>(n);
        any = true;
    }
    return any;
}

void WeaponWorld::tick() {
    if (!handling_) return;
    const auto job = *handling_;
    const auto* m = model(job.weapon);
    if (!m || (job.rig && !contains(inventory_.physical(), job.rig, inventory_.find_item(job.weapon)->location)))
        return cancel(); // Put away or handed over halfway.
    if (--handling_->remaining) return;
    handling_.reset();
    auto& now = states_[job.weapon];
    using enum HandlingStep;
    const auto next = [&](HandlingStep step, double seconds) { begin(job.weapon, job.rig, step, seconds, job.dry); };
    switch (job.step) {
    case RemoveMagazine: next(InsertMagazine, 0.6 * m->reload_s * stats(job.weapon).reload_scale); break;
    case InsertMagazine:
    case InsertRound: {
        const bool single = job.step == InsertRound;
        const bool loaded = load(job, single ? 1 : ~0u);
        if (single && loaded && rounds(job.weapon) < stats(job.weapon).capacity && supply(job.weapon, job.rig))
            next(InsertRound, m->reload_s);
        else if (job.dry && rounds(job.weapon)) next(ChargeBolt, m->charge_s);
        break;
    }
    case TapRack:
        if (now.jam == Jam::DoubleFeed) break; // Time lost. The weapon needs stripping.
        [[fallthrough]];
    case StripAndClear: now.jam = Jam::None; [[fallthrough]];
    case CycleAction:
    case ChargeBolt: now.chambered = rounds(job.weapon) > 0; break;
    case None: break;
    }
}

} // namespace survival_core
