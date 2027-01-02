#include "soak_24h.hpp"

#include "survival_core/replication.hpp"
#include "survival_persistence/atomic_save.hpp"

#include <algorithm>
#include <cmath>
#include <set>
#include <stdexcept>

namespace soak {
namespace {
using namespace survival_core;
using headless::places;
using headless::road;

// The 120-minute preset is D-019's test profile (still R). It gives twelve full days and nights.
constexpr unsigned day_minutes = 120, days = duration_s / (day_minutes * 60), searches_per_day = 4;
constexpr std::uint64_t seed = 20261225, steps_per_second = 1000 / Simulation::step_ms;
constexpr double start_hour = 5, bed_hour = 22;
constexpr EntityId home{1000}, front{1001}, side{1002}, pantry{1004}, truck{1008}, first_cache{2000}, tire{3000};
constexpr EntityId region{1};
constexpr AgentId sentry{1};
constexpr ContainerId pack{2};
constexpr std::size_t dark_barn = 3; // Index in places(). Zero is home.

double distance(Vec2 a, Vec2 b) { return std::hypot(a.x - b.x, a.y - b.y); }
double rounded(double v) { return std::round(v * 1000) / 1000 + 0.; }

struct Visit { std::size_t place, stop; }; // stop is a road index, zero on foot.
Visit visit(unsigned day, unsigned n) {
    constexpr std::size_t hamlet[]{1, 2, 4, 5, 6};
    constexpr Visit valley[]{{7, headless::chapel_stop}, {8, headless::farm_stop}, {9, headless::mill_stop}, {10, headless::abbey_stop}};
    return n == 0 ? Visit{dark_barn, 0} : n < 3 ? Visit{hamlet[(2 * day + n) % 5], 0} : valley[day % 4];
}
EntityId cache_of(unsigned day, unsigned n) { return {first_cache.value + day * searches_per_day + n}; }

class Soak {
public:
    Soak(const std::filesystem::path& slot, bool reload, const headless::Scenario& rules)
        : slot_(slot), reload_(reload), handling_(rules.handling) {
        using enum InteractableKind;
        auto start = starter_seed();
        headless::equip(start, rules);
        start.spawn = places()[0].at;
        start.inventory.items.at({2}).condition = 0.5;
        Placement power{.id = home, .kind = ShelterPower, .position = start.spawn};
        power.shelter = {ShelterKind::OccupiedBuilding, {}, {}, 10, 1, 2, {400, 600, 60, true, true}, {}};
        Placement car{.id = truck, .kind = InteractableKind::Vehicle, .position = road()[0].at};
        car.vehicle = VehicleKind::CombustionUtility;
        car.vehicle_energy = 40;
        start.placements = {power, car,
            {.id = front, .kind = InteractableKind::Barricade, .position = start.spawn, .site = home, .opening = Opening::Door},
            {.id = side, .kind = InteractableKind::Barricade, .position = start.spawn, .site = home, .opening = Opening::Window},
            {.id = pantry, .kind = LootContainer, .position = start.spawn, .site = home,
             .stock = {{"plank", 40}, {"nails", 200}, {"cloth", 60}, {"dirty_water", 30}, {"water", 12}, {"cooked_food", 6},
                       {"purification_tablet", 12}, {"duct_tape", 10}, {"rubber_patch", 5}, {"fuel", 30}, {"multitool", 2},
                       {"cleaning_kit", 2}, {"scrap_metal", 6}, {"ammo", 600}, {"painkiller", 20}, {"saline", 8}, {"bandage", 60}}}};
        for (unsigned d = 0; d < days; ++d) for (unsigned n = 0; n < searches_per_day; ++n)
            start.placements.push_back({.id = cache_of(d, n), .kind = LootContainer, .position = places()[visit(d, n).place].at});
        InfectedAgent guard;
        guard.id = sentry;
        guard.position = guard.home_anchor = {-427, -388};
        guard.speed = 0.4;
        guard.waypoints = {{-440, -388}, {-427, -388}};
        start.agents = {guard};
        for (const auto& p : start.placements) must(router_.add(p), "placement");
        must(build_session(std::move(start), s), "session");
        must(s->simulation.configure_clock(day_minutes, start_hour), "clock");
        must(s->weather.start(seed, WeatherState::Clear, s->simulation), "weather");
        must(s->loot.start(seed), "loot");
        must(s->loot.add_zone(region, {120, 80, 240, 50, 200, 40}), "zone");
        constexpr Archetype kinds[]{Archetype::Residential, Archetype::RuralAgricultural, Archetype::Residential, Archetype::Commercial};
        for (unsigned d = 0; d < days; ++d) for (unsigned n = 0; n < searches_per_day; ++n) {
            const auto id = cache_of(d, n);
            must(s->loot.add_cache(id, {region, kinds[n], container_for(id), places()[visit(d, n).place].at}), "cache");
        }
        must(s->combat.add_component(tire, ComponentKind::VehicleTire, Material::SheetMetal, 1), "tire");
        must(s->physiology.wear(0.5, 0.75), "clothing");
        must(s->director.start(seed, 2000), "director");
        SplitMix64 spread(seed);
        for (unsigned n = 0; n < 12; ++n) { // 54 infected, none within 300 m of home.
            Vec2 at;
            do at = {spread.unit() * 3600 - 1800, spread.unit() * 3600 - 1800}; while (distance(at, places()[0].at) < 300);
            must(s->director.add_cluster(at, 3 + n % 4), "cluster");
        }
        must(InventoryWorld::create(s->inventory.physical(), books_), "opening books");
        booked_ = s->inventory.ledger().size();
        must(protocol_.join(*s, slice_player, slice_rig, {}), "join");
        audit();
    }

    void play() { for (unsigned d = 0; d < days; ++d) day(d); }
    Report report();
    std::uint64_t steps() const { return steps_; }

private:
    [[noreturn]] void fail(const std::string& what) const {
        throw std::runtime_error("t=" + std::to_string(steps_ / steps_per_second) + "s " + what);
    }
    void must(Result r, const std::string& what) const {
        if (!r) fail(what + " returned error " + std::to_string(static_cast<int>(r.error)));
    }
    void require(bool ok, const char* what) const { if (!ok) fail(what); }

    Vec2 at() const { return s->simulation.actor()->position; }
    const PhysicalInventory& items() const { return s->inventory.physical(); }
    ItemId carried(std::string_view name) const { return find_supply(items(), slice_rig, name); }
    ItemId stored(std::string_view name) const { return find_supply(items(), container_for(home), name); }
    Quantity count(std::string_view name) const {
        Quantity n = 0;
        for (const auto& [id, item] : items().items)
            if (item.definition == name && contains(items(), slice_rig, item.location)) n += item.count;
        return n;
    }
    void did(const char* what) { ++done_[what]; }

    void step(Vec2 position, double speed, Surface surface = Surface::Gravel);
    void elapsed(std::uint64_t steps);
    void invariants();
    void audit();
    void checkpoint();
    void reflexes();
    void defend();

    void wait(double seconds) { for (auto n = std::llround(seconds * steps_per_second); n; --n) step(at(), 0); }
    void until(std::uint64_t second) { while (steps_ < second * steps_per_second) step(at(), 0); }
    void walk(Vec2 to, Stance stance = Stance::Standing, bool sprint = false);
    void drive(std::size_t from, std::size_t to);
    void search(unsigned day, unsigned n);
    void craft(CraftRequest request, const char* label);
    void interact(EntityId target, const char* label);
    void fetch(std::string_view name) {
        if (const auto id = stored(name)) (void)s->inventory.transfer_item(id, container_for(home), slice_rig);
    }
    void unpack();
    void upkeep(unsigned day);
    void sleep(std::uint64_t until_second);
    void day(unsigned d);

    std::filesystem::path slot_;
    bool reload_, handling_;
    std::unique_ptr<Session> s;
    InteractionRouter router_;
    InventoryWorld books_; // Independent replay of every accepted inventory command.
    std::size_t booked_{};
    ReplicationAuthority protocol_;
    ReplicaState remote_;
    std::uint64_t steps_{};
    EntityId site_{}, driving_{};
    Stance stance_{};
    bool light_{};
    double stride_{}, walked_{}, driven_{};
    unsigned cooldown_{};
    SplitMix64 aim_{seed};
    std::map<std::string, unsigned> done_;
    std::set<WeatherState> skies_;
    std::vector<std::uint64_t> digests_;
    std::size_t peak_noises_{}, peak_events_{}, peak_tracks_{}, peak_heat_{}, peak_groups_{}, peak_near_{};
    std::size_t delta_bytes_{}, deltas_{};
    double coldest_air_{99}, warmest_air_{-99}, darkest_{1}, brightest_{}, coldest_body_{99}, lowest_blood_{100}, highest_shock_{};
};

void Soak::step(Vec2 position, double speed, Surface surface) {
    require(steps_ < duration_s * steps_per_second, "script overran the day count");
    if (!driving_ && speed > 0) {
        walked_ += speed * Simulation::step_sec;
        if ((stride_ += speed * Simulation::step_sec) >= 0.75) {
            stride_ -= 0.75;
            const auto gait = stance_ == Stance::Crouching ? Gait::Crouch : speed > 2 ? Gait::Sprint : Gait::Walk;
            must(emit(s->simulation, footstep(weathered(surface, s->weather.ground_wetness()), gait,
                                              s->inventory.load(slice_rig)->weight_grams, position)), "footstep");
        }
    }
    must(s->simulation.set_actor({slice_player, position, stance_, light_}), "actor");
    peak_noises_ = std::max(peak_noises_, s->simulation.noises().size());
    must(s->tick(site_), "tick");
    for (const auto& e : s->director.events()) if (e.kind == DirectorEventKind::Attack) did("attack_taken");
    elapsed(1);
    if (steps_ % steps_per_second == 0) reflexes();
    defend();
}

void Soak::elapsed(std::uint64_t n) {
    const auto before = steps_;
    steps_ += n;
    invariants();
    const auto crossed = [&](unsigned seconds) { return before / (seconds * steps_per_second) != steps_ / (seconds * steps_per_second); };
    if (crossed(audit_s)) audit();
    if (crossed(checkpoint_s)) checkpoint();
}

// Cheap enough for every step.
void Soak::invariants() {
    const auto& v = s->physiology.inspect();
    for (double n : {v.hunger, v.thirst, v.fatigue, v.wetness, v.condition}) require(n >= 0 && n <= 1, "vitals out of range");
    require(v.body_c >= 30 && v.body_c <= 43, "body temperature out of range");
    const auto& body = s->combat.patients().at(slice_player);
    if (downed(body)) {
        std::string state = "the survivor went down, blood " + std::to_string(body.blood_volume) + " shock " + std::to_string(body.shock);
        for (const auto& w : body.zones) state += " " + std::to_string(w.trauma);
        for (const auto& [name, n] : done_) state += ", " + name + " " + std::to_string(n);
        fail(state + ", ammo " + std::to_string(count("ammo")) + ", active infected " + std::to_string(s->director.agents().size()));
    }
    const auto air = s->simulation.climate();
    const auto effect = s->simulation.weather_effects();
    const double light = s->simulation.ambient_light();
    for (double n : {air.ambient_c, air.wind_mps, air.rain, air.sunlight, air.drying, effect.visibility_multiplier,
                     effect.acoustic_masking_db, effect.track_decay_multiplier, light, s->simulation.wind_heading(),
                     at().x, at().y, body.blood_volume, body.shock}) require(std::isfinite(n), "non-finite value");
    require(std::abs(at().x) <= 1000 && std::abs(at().y) <= 1000, "left the pilot core");
    require(s->director.alive() + s->director.down() == s->director.initial(), "infected not conserved");
    require(s->vehicles.vehicles().at(truck).energy >= 0, "negative fuel");
    const auto& grid = s->shelters.sites().at(home).grid;
    require(grid.charge_wh >= 0 && grid.charge_wh <= grid.capacity_wh, "battery out of range");
    require(s->simulation.noises().empty() && s->simulation.tracks().size() <= Simulation::max_tracks, "queue not bounded");
    require(s->director.agents().size() <= DirectorWorld::max_active, "too many active infected");
    require(s->director.clusters().size() <= s->director.initial() && s->director.heat().size() <= 41 * 41, "director not bounded");
    require(s->combat.patients().size() == s->director.agents().size() + 1, "patients not bounded");

    peak_events_ = std::max(peak_events_, s->director.events().size());
    peak_tracks_ = std::max(peak_tracks_, s->simulation.tracks().size());
    peak_heat_ = std::max(peak_heat_, s->director.heat().size());
    peak_groups_ = std::max(peak_groups_, s->director.clusters().size());
    peak_near_ = std::max(peak_near_, s->director.agents().size());
    coldest_air_ = std::min(coldest_air_, air.ambient_c);
    warmest_air_ = std::max(warmest_air_, air.ambient_c);
    darkest_ = std::min(darkest_, light);
    brightest_ = std::max(brightest_, light);
    coldest_body_ = std::min(coldest_body_, v.body_c);
    lowest_blood_ = std::min(lowest_blood_, body.blood_volume);
    highest_shock_ = std::max(highest_shock_, body.shock);
    skies_.insert(s->weather.state());
}

// Every five minutes: items, weight, a remote replica and every saved float.
void Soak::audit() {
    const auto& ledger = s->inventory.ledger();
    for (; booked_ < ledger.size(); ++booked_)
        if (ledger[booked_].outcome) must(books_.submit(ledger[booked_].command, books_.revision()), "books");
    auto expected = books_.physical(), actual = items();
    for (auto* state : {&expected, &actual}) for (auto& [id, item] : state->items) item.spoilage = 0; // Time-driven.
    require(expected == actual, "inventory does not match its ledger");
    Quantity grams = 0, roots = 0;
    for (const auto& [id, item] : actual.items) grams += actual.definitions.at(item.definition).weight_grams * item.count;
    for (const auto& [id, box] : actual.containers)
        if (box.kind != ContainerKind::Backpack && box.kind != ContainerKind::Pouch) roots += s->inventory.load(id)->weight_grams;
    require(grams == roots, "container weights do not add up");

    // The JSON writer refuses NaN and infinity, so this also covers every float in the save.
    const auto now = protocol_.full(*s);
    const auto delta = encode_delta(remote_, now);
    must(apply_delta(delta, remote_), "replica delta");
    require(remote_ == now, "replica diverged");
    if (deltas_++) delta_bytes_ += delta.size(); // The first one is a full frame.
}

void Soak::checkpoint() {
    must(survival_persistence::save(slot_, *s), "save");
    std::unique_ptr<Session> restored;
    must(survival_persistence::load(slot_, restored), "load");
    digests_.push_back(state_digest(*s));
    require(state_digest(*restored) == digests_.back(), "restored state differs");
    if (reload_) s = std::move(restored);
}

void Soak::reflexes() {
    const auto supply = [&](std::string_view name) {
        const auto id = carried(name);
        return id || !site_ ? id : stored(name);
    };
    const auto& v = s->physiology.inspect();
    if (v.thirst > 0.5)
        if (const auto id = supply("water")) {
            must(s->physiology.consume(id, s->inventory.revision()), "drink");
            did("drink");
        }
    if (v.hunger > 0.4)
        for (const auto& [id, item] : items().items) { // Skip spoiled stacks, which find_supply would return first.
            if (item.definition != "cooked_food" || item.spoilage >= 1 ||
                !(contains(items(), slice_rig, item.location) || (site_ && item.location == container_for(home)))) continue;
            must(s->physiology.consume(id, s->inventory.revision()), "eat");
            did("eat");
            break;
        }
    auto care = choose_treatment(*s, slice_player, slice_rig);
    if (!care && site_) care = choose_treatment(*s, slice_player, container_for(home));
    if (care) {
        must(s->combat.treat(*care, s->inventory), "treatment");
        did("treatment");
    }
}

// Shoot back at close, alerted infected. The script stands in for a host trace.
void Soak::defend() {
    if (cooldown_) --cooldown_;
    if (cooldown_ || driving_ || site_) return;
    const InfectedAgent* target = nullptr;
    for (const auto& [id, cooldown] : s->director.agents()) {
        const auto& a = s->simulation.agents().at(id);
        if (a.state >= InfectedState::Alert && distance(a.position, at()) <= 20 &&
            (!target || distance(a.position, at()) < distance(target->position, at()))) target = &a;
    }
    const auto round = target ? carried("ammo") : ItemId{};
    if (!round) return;
    if (handling_) {
        const double range = distance(target->position, at());
        if (!headless::pull_trigger(*s, {target->id.value}, range, range < 10 ? BodyZone::Head : BodyZone::Torso)) return;
        did("shot");
        cooldown_ = 14;
        return;
    }
    must(s->inventory.consume_one(round, "ammo", s->inventory.revision()), "round");
    must(emit(s->simulation, audio_event(AudioEventKind::ShotSuppressed, at())), "gunshot");
    did("shot");
    cooldown_ = done_["shot"] % 12 ? 14 : 60;
    const double range = distance(target->position, at());
    if (aim_.unit() < 0.7 - range / 40) // A practised survivor. Wounds never heal in the core, so long fights are fatal.
        must(s->combat.wound({target->id.value}, range < 10 ? BodyZone::Head : BodyZone::Torso, {100, 40}), "impact");
}

void Soak::walk(Vec2 to, Stance stance, bool sprint) {
    stance_ = stance;
    const Vec2 from = at();
    const double length = distance(from, to);
    for (double done = 0; done < length;) {
        const double speed = foot_speed_mps(*s, slice_player, slice_rig, stance == Stance::Crouching, sprint);
        done = std::min(length, done + speed * Simulation::step_sec);
        step(done == length ? to : Vec2{std::lerp(from.x, to.x, done / length), std::lerp(from.y, to.y, done / length)},
             speed, stance == Stance::Crouching ? Surface::Grass : Surface::Gravel);
    }
    stance_ = Stance::Standing;
}

void Soak::drive(std::size_t from, std::size_t to) {
    require(router_.in_reach(*s, truck), "truck out of reach");
    driving_ = truck;
    while (from != to) {
        from = to > from ? from + 1 : from - 1;
        const Vec2 goal = road()[from].at;
        for (double left; (left = distance(s->vehicles.vehicles().at(truck).position, goal)) > 0.01;) {
            const auto p = s->vehicles.vehicles().at(truck).position;
            const double speed = std::min(8., left / Simulation::step_sec);
            must(s->vehicles.drive_step(truck, speed, std::atan2(goal.y - p.y, goal.x - p.x), s->simulation), "drive");
            driven_ += speed * Simulation::step_sec;
            step(s->vehicles.vehicles().at(truck).position, speed);
        }
    }
    driving_ = {};
}

void Soak::search(unsigned d, unsigned n) {
    const auto id = cache_of(d, n);
    must(s->loot.search(id, s->simulation), "search");
    while (s->loot.searching()) step(at(), 0);
    require(s->loot.caches().at(id).searched, "search did not finish");
    std::vector<ItemId> finds;
    for (const auto& [item, value] : items().items) if (value.location == container_for(id)) finds.push_back(item);
    for (auto item : finds) (void)s->inventory.transfer_item(item, container_for(id), pack); // Leave what does not fit.
    did("search");
}

// Supplies run low over twelve days. Skipping a job is normal play, a failed one is not.
void Soak::craft(CraftRequest request, const char* label) {
    if (!s->crafting.can_craft(request, s->workshop())) { did("craft_skipped"); return; }
    must(s->crafting.start(request, s->workshop()), label);
    // A blackout pauses the bench without a time limit, so give up after twice the normal time.
    const auto patience = steps_ + 2ULL * recipes()[static_cast<std::size_t>(request.recipe)].seconds * steps_per_second;
    while (s->crafting.job()) {
        step(at(), 0);
        if (steps_ >= patience && s->crafting.job()) {
            s->crafting.cancel();
            did("craft_abandoned");
            return;
        }
    }
    must(s->crafting.last_outcome(), label);
    did(label);
}

void Soak::interact(EntityId target, const char* label) {
    if (router_.interact(*s, {slice_player, slice_rig}, target, false).availability) did(label);
}

void Soak::unpack() {
    const std::set<std::string_view> keep{"backpack", "sidearm", "ammo", "bandage", "water", "cooked_food", "tourniquet", "painkiller",
        "suppressor", "soft_vest", "helmet", "antiseptic", "antibiotics"};
    std::vector<ItemId> moving;
    for (const auto& [id, item] : items().items)
        if (!keep.contains(item.definition) && contains(items(), slice_rig, item.location)) moving.push_back(id);
    for (auto id : moving) (void)s->inventory.transfer_item(id, s->inventory.find_item(id)->location, container_for(home));
    // Combine part stacks so storage slots do not run out.
    std::map<std::string, ItemId> open;
    std::vector<ItemId> shelf;
    for (const auto& [id, item] : items().items)
        if (item.location == container_for(home) && !item.perishable() && items().definitions.at(item.definition).stackable) shelf.push_back(id);
    for (auto id : shelf) {
        const auto name = s->inventory.find_item(id)->definition;
        const auto limit = items().definitions.at(name).max_stack;
        auto& target = open[name];
        if (target && s->inventory.find_item(target)->count + s->inventory.find_item(id)->count <= limit) {
            must(s->inventory.merge_stack(id, target), "merge");
            did("merge");
        } else target = id;
    }
}

void Soak::upkeep(unsigned d) {
    site_ = home;
    unpack();
    while (count("ammo") < 100 && stored("ammo")) { // Two spare stacks are enough for a day.
        const auto before = count("ammo");
        fetch("ammo");
        if (count("ammo") == before) break;
    }
    if (!carried("fuel")) fetch("fuel");
    if (!carried("plank")) fetch("plank");
    for (auto name : {"bandage", "painkiller"}) if (count(name) < 10) fetch(name);
    const auto hit = d % 2 ? DamageSource::Infected : DamageSource::Environment;
    for (auto opening : {front, side}) {
        if (s->shelters.damage(home, opening, hit, 60)) did("barricade_damaged");
        if (!carried("plank")) fetch("plank");
        interact(opening, "fortify");
        wait(ShelterWorld::build_seconds + 1);
        craft({RecipeId::ReinforceBarricade, slice_rig, home, {}, opening}, "reinforce");
    }
    must(s->combat.wound(slice_player, static_cast<BodyZone>(2 + d % 4), {100, 4}), "accident"); // A cut while working.
    wait(2);
    interact(home, "refuel_generator"); // One unit covers both boils.
    wait(1); // The bench reports power from the next step.
    craft({RecipeId::BoilWater, slice_rig, home}, "boil_water");
    craft({RecipeId::BoilWater, slice_rig, home}, "boil_water");
    craft({RecipeId::PurifyWater, slice_rig, home}, "purify_water");
    craft({RecipeId::Bandage, slice_rig, home}, "bandage");
    craft({RecipeId::CleanWeapon, slice_rig, home, {2}}, "clean_weapon");
    craft({RecipeId::MendClothing, slice_rig, home}, "mend_clothing");
}

void Soak::sleep(std::uint64_t until_second) {
    constexpr std::uint64_t hour_steps = day_minutes * 2500ULL / Simulation::step_ms;
    const auto clock_ms = [&] { return s->simulation.clock().days() * day_minutes * 60000ULL +
        static_cast<std::uint64_t>(std::llround(s->simulation.clock().hour() * day_minutes * 2500)); };
    while (steps_ + hour_steps <= until_second * steps_per_second) {
        const auto before = clock_ms();
        const auto r = s->sleep(home, 1);
        elapsed((clock_ms() - before) / Simulation::step_ms); // An interrupted sleep keeps its elapsed steps.
        reflexes();
        if (r) did("slept_hour");
        else {
            require(r.error == ErrorCode::Conflict, "sleep failed");
            did("sleep_interrupted");
            wait(30);
        }
    }
    until(until_second);
}

void Soak::day(unsigned d) {
    const std::uint64_t dawn = std::uint64_t{d} * day_minutes * 60;
    // Before dawn, cross to the barn past the sentry, crouched and unlit.
    site_ = {};
    double alarm = 0;
    for (const Vec2 to : {places()[dark_barn].at, Vec2{-398, -340}}) {
        walk(to, Stance::Crouching);
        alarm = std::max(alarm, s->simulation.agents().at(sentry).suspicion);
        if (to == places()[dark_barn].at) search(d, 0);
    }
    did(alarm == 0 ? "stealth_unseen" : "stealth_noticed");
    walk(places()[0].at);
    upkeep(d);

    site_ = {};
    for (unsigned n : {1u, 2u}) {
        walk(places()[visit(d, n).place].at);
        search(d, n);
    }
    walk(places()[0].at);
    site_ = home;
    unpack();
    if (!carried("fuel")) fetch("fuel");
    site_ = {};

    const auto trip = visit(d, 3);
    walk(road()[0].at);
    while (s->vehicles.vehicles().at(truck).energy < 30 && carried("fuel")) {
        must(s->vehicles.refuel(truck, carried("fuel"), s->inventory.revision()), "refuel truck");
        did("refuel_truck");
    }
    drive(0, trip.stop);
    walk(places()[trip.place].at);
    search(d, 3);
    walk(road()[trip.stop].at);
    std::vector<ItemId> cargo;
    for (const auto& [id, item] : items().items) if (item.location == pack && item.definition != "ammo") cargo.push_back(id);
    for (auto id : cargo) must(s->inventory.transfer_item(id, pack, container_for(truck)), "load trunk");
    drive(trip.stop, 0);
    for (auto id : cargo) must(s->inventory.transfer_item(id, container_for(truck), pack), "unload trunk");
    did("truck_trip");
    if (d % 3 == 0) {
        Impact debris;
        must(s->combat.strike(tire, {100, 60}, 0, debris), "road debris");
    }
    walk(places()[0].at);
    site_ = home;
    unpack();
    for (auto name : {"rubber_patch", "duct_tape", "multitool"}) fetch(name);
    site_ = {};
    walk(road()[0].at);
    craft({RecipeId::PatchTire, slice_rig, {}, {}, tire}, "patch_tire");

    // A short patrol by flashlight at dusk, then home for the night.
    until(dawn + static_cast<std::uint64_t>((19 - start_hour) * day_minutes * 2.5));
    light_ = true;
    walk({-300, -330});
    light_ = false;
    walk(places()[0].at, Stance::Standing, true);
    site_ = home;
    unpack();
    until(dawn + static_cast<std::uint64_t>((bed_hour - start_hour) * day_minutes * 2.5));
    sleep(dawn + day_minutes * 60);
}

Report Soak::report() {
    require(steps_ == duration_s * steps_per_second, "the day count is incomplete");
    require(s->simulation.clock().days() == days && std::abs(s->simulation.clock().hour() - start_hour) < 1e-9, "clock drifted");
    Report out;
    out.final_state = SessionSnapshot::save(*s);
    out.steps = steps_;
    out.digests = digests_;
    json::Object actions;
    for (const auto& [name, n] : done_) actions[name] = n;
    out.summary = {{"actions", std::move(actions)}, {"checkpoints", digests_.size()}, {"audits", deltas_},
        {"game_days", s->simulation.clock().days()}, {"weather_states", skies_.size()},
        {"walked_m", rounded(walked_)}, {"driven_m", rounded(driven_)},
        {"infected_initial", s->director.initial()}, {"infected_down", s->director.down()},
        {"air_c", json::Array{rounded(coldest_air_), rounded(warmest_air_)}}, {"light", json::Array{rounded(darkest_), rounded(brightest_)}},
        {"coldest_body_c", rounded(coldest_body_)}, {"lowest_blood", rounded(lowest_blood_)}, {"highest_shock", rounded(highest_shock_)},
        {"peak_noises", peak_noises_}, {"peak_director_events", peak_events_}, {"peak_tracks", peak_tracks_},
        {"peak_heat_cells", peak_heat_}, {"peak_groups", peak_groups_}, {"peak_active_infected", peak_near_},
        {"item_records", items().items.size()}, {"ledger_entries", s->inventory.ledger().size()},
        {"final_save_bytes", out.final_state.size()}, {"mean_delta_bytes", delta_bytes_ / (deltas_ - 1)}};
    return out;
}
} // namespace

Report run(const std::filesystem::path& slot, bool reload, const headless::Scenario& scenario) {
    try {
        Soak soak(slot, reload, scenario);
        soak.play();
        return soak.report();
    } catch (const std::exception& e) {
        Report out;
        out.failure = e.what();
        return out;
    }
}

} // namespace soak
