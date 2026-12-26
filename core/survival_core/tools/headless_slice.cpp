#include "headless_slice.hpp"

#include "survival_persistence/atomic_save.hpp"

#include <algorithm>
#include <cmath>
#include <set>
#include <stdexcept>

namespace headless {
namespace {
using namespace survival_core;
using json::Array;
using json::Object;

constexpr unsigned per_second = 1000 / Simulation::step_ms, total_steps = duration_s * per_second;
constexpr std::uint64_t seed = 20261225;
constexpr double start_hour = 4;

constexpr EntityId home{1000}, front{1001}, side{1002}, pantry{1004}, truck{1008}, first_cache{1010},
    hamlet{1}, valley{2}, tire{3000}, storeroom{3001};
constexpr AgentId sentry{1};
constexpr ContainerId pack{2};
enum Site { Home, House, Cottage, DarkBarn, Shed, HayBarn, LargeHouse, Chapel, Farmhouse, Mill, Abbey };

constexpr Point route[]{
    {{-388.4, -271.0}, 186.8}, {{-363.5, -276.9}, 186.2}, {{-342.6, -270.8}, 187.3}, {{-276.0, -278.2}, 190.7},
    {{-238.9, -275.0}, 195.3}, {{-182.1, -301.4}, 200.7}, {{-152.8, -296.9}, 207.7}, {{-142.7, -305.5}, 210.9},
    {{-37.9, -302.4}, 219.3}, {{-21.6, -299.6}, 220.6}, {{32.2, -271.9}, 222.8}, {{53.6, -270.1}, 223.2},
    {{121.1, -278.9}, 224.7}, {{152.8, -274.9}, 225.9}, {{269.7, -224.2}, 234.2}, {{302.1, -198.8}, 237.4},
    {{334.3, -182.4}, 232.2}, {{376.6, -216.3}, 229.9}, {{432.6, -352.5}, 230.0}, {{455.6, -369.5}, 229.7},
    {{518.5, -378.9}, 230.5}, {{587.4, -380.7}, 232.3}, {{604.8, -372.3}, 233.1}, {{645.1, -396.0}, 235.7},
    {{666.8, -401.4}, 236.3}, {{689.5, -397.0}, 239.5}, {{707.9, -383.4}, 242.4}, {{753.4, -366.9}, 248.3},
    {{788.2, -345.3}, 252.2}, {{825.3, -314.6}, 255.4}, {{843.5, -289.3}, 257.0}, {{861.7, -293.9}, 256.3},
    {{883.7, -288.4}, 256.5}, {{915.5, -299.9}, 256.3}};
static_assert(abbey_stop == std::size(route) - 1);

double distance(Vec2 a, Vec2 b) { return std::hypot(a.x - b.x, a.y - b.y); }
double rounded(double v, int digits) {
    const double scale = std::pow(10., digits);
    return std::round(v * scale) / scale + 0.; // Avoid -0.0 in the trace.
}
constexpr const char* weather_names[]{"clear", "overcast", "rain", "fog", "storm"};
constexpr const char* director_names[]{"heard", "smelled", "horde_formed", "encounter", "attack", "down", "dispersed"};
constexpr const char* supply_names[]{"blackout", "brownout", "online"};

EntityId cache_of(Site site) { return {first_cache.value + site}; }

SliceSeed scenario() {
    using enum InteractableKind;
    auto out = starter_seed();
    out.spawn = places()[Home].at;
    out.inventory.items.at({2}).condition = 0.5; // A neglected sidearm.
    Placement power{.id = home, .kind = ShelterPower, .position = out.spawn};
    power.shelter = {ShelterKind::OccupiedBuilding, {}, {}, 10, 1, 2, {400, 600, 60, true, true}};
    Placement car{.id = truck, .kind = Vehicle, .position = route[0].at};
    car.vehicle = VehicleKind::CombustionUtility;
    car.vehicle_energy = 12;
    out.placements = {power, car,
        {.id = front, .kind = Barricade, .position = out.spawn, .site = home, .opening = Opening::Door},
        {.id = side, .kind = Barricade, .position = out.spawn, .site = home, .opening = Opening::Window},
        {.id = pantry, .kind = LootContainer, .position = out.spawn, .site = home,
         .stock = {{"plank", 4}, {"nails", 12}, {"cloth", 8}, {"dirty_water", 4}, {"purification_tablet", 2},
                   {"duct_tape", 2}, {"rubber_patch", 1}, {"fuel", 2}, {"multitool", 1}, {"cleaning_kit", 1},
                   {"cooked_food", 3}, {"scrap_metal", 2}, {"ammo", 24}}}};
    for (std::size_t i = House; i < places().size(); ++i)
        out.placements.push_back({.id = cache_of(static_cast<Site>(i)), .kind = LootContainer, .position = places()[i].at});
    InfectedAgent guard{.id = sentry, .position = {-427, -388}, .heading = 3.14, .speed = 0.4,
                        .home_anchor = {-427, -388}, .waypoints = {{-440, -388}, {-427, -388}}};
    out.agents = {guard};
    return out;
}

class Hour {
public:
    Hour(const std::filesystem::path& slot, bool reload, const Scenario& rules) : slot_(slot), reload_(reload), handling_(rules.handling) {
        auto start = scenario();
        equip(start, rules);
        for (const auto& p : start.placements) must(router_.add(p), "placement");
        must(build_session(std::move(start), s), "session");
        // The 60-minute test preset (D-019 is still R) fits a full day and night into the run.
        must(s->simulation.configure_clock(60, start_hour), "clock");
        must(s->weather.start(seed, WeatherState::Clear, s->simulation), "weather");
        must(s->loot.start(seed), "loot");
        must(s->loot.add_zone(hamlet, {14, 10, 40, 6, 12, 5}), "zone");
        must(s->loot.add_zone(valley, {24, 16, 40, 8, 30, 8}), "zone");
        const Archetype kinds[]{Archetype::Residential, Archetype::Residential, Archetype::RuralAgricultural,
            Archetype::RuinShed, Archetype::RuralAgricultural, Archetype::Residential, Archetype::CivicIndustrial,
            Archetype::Residential,
            Archetype::Commercial, Archetype::CivicIndustrial}; // The mill plays the shop.
        for (std::size_t i = House; i < places().size(); ++i) {
            const auto id = cache_of(static_cast<Site>(i));
            must(s->loot.add_cache(id, {i <= LargeHouse ? hamlet : valley, kinds[i - 1], container_for(id), places()[i].at}), "cache");
        }
        must(s->combat.add_component(tire, ComponentKind::VehicleTire, Material::SheetMetal, 1), "tire");
        must(s->combat.add_component(storeroom, ComponentKind::Door, Material::Wood, 2), "door");
        must(s->physiology.wear(0.5, 0.75), "clothing");
        must(s->director.start(seed, 2000), "director");
        const std::pair<Vec2, unsigned> groups[]{{{985, -200}, 4}, {{800, -60}, 3}, {{1150, -350}, 4}, {{950, -560}, 3},
            {{640, -120}, 3}, {{120, 260}, 6}, {{-250, 420}, 5}, {{-900, -900}, 8}, {{1500, 300}, 9}, {{-1500, 200}, 14}};
        for (const auto& [at, count] : groups) must(s->director.add_cluster(at, count), "cluster");
        opening_ = s->inventory.physical();
        opening_ledger_ = s->inventory.ledger().size();
        z_ = places()[Home].z;
        sample();
    }

    void play();
    Report report();
    unsigned steps() const { return steps_; }

private:
    [[noreturn]] void fail(const std::string& what) const {
        throw std::runtime_error("t=" + std::to_string(steps_ / per_second) + "s " + what);
    }
    void must(Result r, const std::string& what) const {
        if (!r) fail(what + " returned error " + std::to_string(static_cast<int>(r.error)));
    }
    void require(bool ok, const std::string& what) const { if (!ok) fail(what); }

    Vec2 at() const { return s->simulation.actor()->position; }
    const PhysicalInventory& items() const { return s->inventory.physical(); }
    Quantity count(ContainerId root, std::string_view name) const {
        Quantity n = 0;
        for (const auto& [id, item] : items().items)
            if (item.definition == name && contains(items(), root, item.location)) n += item.count;
        return n;
    }
    ContainerId store() const { return container_for(home); }
    void log(std::string kind, Object extra = {}) {
        seen_.insert(kind);
        extra["t"] = rounded(steps_ * Simulation::step_sec, 2);
        extra["kind"] = std::move(kind);
        if (!extra.contains("x")) {
            extra["x"] = rounded(at().x, 1);
            extra["y"] = rounded(at().y, 1);
            extra["z"] = rounded(z_, 1);
        }
        events_.emplace_back(std::move(extra));
    }

    // Advance one 50 ms step with the actor already placed by its movement.
    void step(Vec2 position, double speed);
    void observe();
    void reflexes();
    void defend();
    void checkpoint();
    void sample();
    void invariants();
    void audit() const;

    void wait(double seconds) {
        for (auto n = static_cast<unsigned>(std::lround(seconds * per_second)); n; --n) step(at(), 0);
    }
    void until(unsigned second) { while (steps_ < second * per_second) step(at(), 0); }
    void enter() { require(distance(at(), places()[Home].at) < 5, "not at home"); site_ = home; log("enter_shelter"); }
    void leave() { site_ = {}; log("leave_shelter"); }
    void walk(Vec2 to, double to_z, Stance stance = Stance::Standing, bool sprint = false);
    void walk(Site site, Stance stance = Stance::Standing) { walk(places()[site].at, places()[site].z, stance); }
    void drive(std::size_t from, std::size_t to);
    void search(Site site);
    void shoot();
    void breach(EntityId door);
    void craft(CraftRequest request);
    void use(EntityId target, const char* label);
    void store_supplies(ContainerId from);

    std::filesystem::path slot_;
    bool reload_, handling_;
    std::unique_ptr<Session> s;
    InteractionRouter router_;
    PhysicalInventory opening_;
    std::size_t opening_ledger_{};
    unsigned steps_{}, checkpoints_{}, cooldown_{}, shots_{}, attacks_{}, treatments_{}, stealth_steps_{};
    double z_{}, stride_{}, driven_{}, walked_{}, closest_{1e9}, alarm_{}, lowest_blood_{100}, coldest_{37}, wettest_{};
    bool stealth_{}, exposed_{};
    Stance stance_{};
    bool light_{}, was_powered_{};
    EntityId site_{}, driving_{};
    SplitMix64 aim_{seed};
    std::set<std::string> seen_;
    std::set<WeatherState> skies_;
    Array samples_, events_;
};

void Hour::step(Vec2 position, double speed) {
    require(steps_ < total_steps, "script overran the hour");
    if (!driving_ && speed > 0) {
        walked_ += speed * Simulation::step_sec;
        stride_ += speed * Simulation::step_sec;
        if (stride_ >= 0.75) {
            stride_ -= 0.75;
            const bool fast = speed > 2;
            must(s->simulation.emit_sound({position, stance_ == Stance::Crouching ? 28. : fast ? 58. : 42.,
                 fast ? NoiseKind::FootstepSprint : NoiseKind::FootstepWalk}), "footstep");
        }
    }
    must(s->simulation.set_actor({slice_player, position, stance_, light_}), "actor");
    must(s->tick(site_), "tick");
    ++steps_;
    observe();
    invariants();
    if (steps_ % per_second == 0) reflexes();
    defend();
    if (steps_ % (sample_s * per_second) == 0) sample();
    if (steps_ % (checkpoint_s * per_second) == 0) checkpoint();
}

void Hour::observe() {
    for (const auto& e : s->director.events()) {
        if (e.kind == DirectorEventKind::Attack) ++attacks_;
        log(std::string("infected_") + director_names[static_cast<unsigned>(e.kind)],
            {{"x", rounded(e.position.x, 1)}, {"y", rounded(e.position.y, 1)}, {"count", e.count}});
    }
    if (skies_.insert(s->weather.state()).second)
        log("weather", {{"state", weather_names[static_cast<unsigned>(s->weather.state())]}});
    const bool powered = s->shelters.sites().at(home).grid.bench_powered;
    if (powered != was_powered_) log(powered ? "power_online" : "power_lost");
    was_powered_ = powered;

    if (!stealth_) return;
    const auto& guard = s->simulation.agents().at(sentry);
    const auto& actor = *s->simulation.actor();
    ++stealth_steps_;
    closest_ = std::min(closest_, distance(guard.position, actor.position));
    alarm_ = std::max(alarm_, guard.suspicion);
    auto careless = actor; // The same spot, upright with a flashlight.
    careless.stance = Stance::Standing;
    careless.flashlight = true;
    exposed_ |= sees(guard, careless, s->simulation.ambient_light(), s->simulation.weather_effects().visibility_multiplier);
}

void Hour::invariants() {
    const auto& v = s->physiology.inspect();
    for (double n : {v.hunger, v.thirst, v.fatigue, v.wetness, v.condition}) require(n >= 0 && n <= 1, "vitals out of range");
    require(v.body_c >= 30 && v.body_c <= 43, "body temperature out of range");
    const auto& body = s->combat.patients().at(slice_player);
    require(!downed(body), "the survivor went down");
    lowest_blood_ = std::min(lowest_blood_, body.blood_volume);
    coldest_ = std::min(coldest_, v.body_c);
    wettest_ = std::max(wettest_, v.wetness);
    require(std::abs(at().x) <= 1000 && std::abs(at().y) <= 1000, "left the pilot core");
    require(s->director.alive() + s->director.down() == s->director.initial(), "infected not conserved");
    require(s->vehicles.vehicles().at(truck).energy >= 0, "negative fuel");
    const auto& grid = s->shelters.sites().at(home).grid;
    require(grid.charge_wh >= 0 && grid.charge_wh <= grid.capacity_wh, "battery out of range");
}

// Eat, drink and dress wounds as needed, from the pack first and then the pantry at home.
void Hour::reflexes() {
    const auto supply = [&](std::string_view name) {
        const auto carried = find_supply(items(), slice_rig, name);
        return carried || !site_ ? carried : find_supply(items(), store(), name);
    };
    const auto& v = s->physiology.inspect();
    if (v.thirst > 0.45)
        if (const auto id = supply("water")) {
            must(s->physiology.consume(id, s->inventory.revision()), "drink");
            log("drink");
        }
    if (v.hunger > 0.4)
        if (const auto id = supply("cooked_food"); id && s->inventory.find_item(id)->spoilage < 1) {
            must(s->physiology.consume(id, s->inventory.revision()), "eat");
            log("eat");
        }
    auto care = choose_treatment(*s, slice_player, slice_rig);
    if (!care && site_) care = choose_treatment(*s, slice_player, store());
    if (care) {
        const std::string item = s->inventory.find_item(care->item)->definition;
        must(s->combat.treat(*care, s->inventory), "treatment");
        ++treatments_;
        log("treat", {{"item", item}, {"zone", static_cast<unsigned>(care->zone)}});
    }
}

// Shoot back at close, alerted infected. The script stands in for a host trace.
void Hour::defend() {
    if (cooldown_) --cooldown_;
    if (cooldown_ || driving_ || site_) return;
    const InfectedAgent* target = nullptr;
    for (const auto& [id, cooldown] : s->director.agents()) {
        const auto& a = s->simulation.agents().at(id);
        if (a.state < InfectedState::Alert || distance(a.position, at()) > 20) continue;
        if (!target || distance(a.position, at()) < distance(target->position, at())) target = &a;
    }
    const auto round = target ? find_supply(items(), slice_rig, "ammo") : ItemId{};
    if (!round) return;
    if (handling_) {
        if (!pull_trigger(*s, {target->id.value}, distance(target->position, at()), BodyZone::Torso)) return;
        if (!shots_++) log("first_shot");
        cooldown_ = per_second * 7 / 10;
        return;
    }
    shoot();
    const double range = distance(target->position, at());
    if (aim_.unit() < 0.7 - range / 40)
        must(s->combat.wound({target->id.value}, BodyZone::Torso, {100, 40}), "impact");
}

void Hour::shoot() {
    if (!shots_) log("first_shot");
    must(s->inventory.consume_one(find_supply(items(), slice_rig, "ammo"), "ammo", s->inventory.revision()), "round");
    must(s->simulation.emit_sound({at(), 130, NoiseKind::Gunshot}), "gunshot");
    ++shots_;
    cooldown_ = shots_ % 12 ? per_second * 7 / 10 : per_second * 3; // Every twelfth shot is followed by a reload.
}

// Shooting a door open is quick and heard across the valley.
void Hour::breach(EntityId door) {
    while (s->combat.components().at(door).state() != ComponentState::Breached) {
        shoot();
        Impact impact;
        must(s->combat.strike(door, {100, 40}, 1, impact), "door strike");
        while (cooldown_) step(at(), 0);
    }
    log("door_breached");
}

void Hour::checkpoint() {
    must(survival_persistence::save(slot_, *s), "save");
    std::unique_ptr<Session> restored;
    must(survival_persistence::load(slot_, restored), "load");
    require(SessionSnapshot::save(*restored) == SessionSnapshot::save(*s), "restored state differs");
    if (reload_) s = std::move(restored);
    ++checkpoints_;
    log("checkpoint", {{"generation", s->generation}, {"crafting", s->crafting.job().has_value()},
                       {"searching", s->loot.searching().has_value()}, {"driving", bool(driving_)},
                       {"infected_near", s->director.agents().size()}});
}

void Hour::sample() {
    const auto& w = s->weather.sample();
    const auto climate = s->simulation.climate();
    const auto& v = s->physiology.inspect();
    const auto& body = s->combat.patients().at(slice_player);
    const auto& grid = s->shelters.sites().at(home).grid;
    samples_.emplace_back(Array{steps_ / per_second, rounded(s->simulation.clock().hour(), 2),
        rounded(at().x, 1), rounded(at().y, 1), rounded(z_, 1),
        weather_names[static_cast<unsigned>(s->weather.state())], rounded(s->simulation.ambient_light(), 3),
        rounded(climate.ambient_c, 1), rounded(w.rain, 2), rounded(w.fog, 2), rounded(w.wind_mps, 1),
        site_ ? "shelter" : driving_ ? "vehicle" : stance_ == Stance::Crouching ? "crouch" : "foot",
        rounded(s->vehicles.vehicles().at(truck).energy, 2), rounded(grid.charge_wh, 1),
        supply_names[static_cast<unsigned>(grid.supply)],
        rounded(v.hunger, 3), rounded(v.thirst, 3), rounded(v.fatigue, 3), rounded(v.wetness, 3), rounded(v.body_c, 2),
        rounded(v.condition, 3), rounded(body.blood_volume, 1), rounded(body.shock, 1),
        s->inventory.load(slice_rig)->weight_grams, count(slice_rig, "ammo"),
        s->director.agents().size(), s->director.alive(), rounded(s->director.pressure(at()), 3)});
}

void Hour::walk(Vec2 to, double to_z, Stance stance, bool sprint) {
    stance_ = stance;
    const Vec2 from = at();
    const double from_z = z_, length = distance(from, to);
    const double base = stance == Stance::Crouching ? 0.9 : sprint ? 4.5 : 1.8;
    for (double done = 0; done < length;) {
        const double speed = base * s->inventory.load(slice_rig)->movement_multiplier(10000);
        done = std::min(length, done + speed * Simulation::step_sec);
        const double part = done / length;
        z_ = std::lerp(from_z, to_z, part);
        step(done == length ? to : Vec2{std::lerp(from.x, to.x, part), std::lerp(from.y, to.y, part)}, speed);
    }
}

void Hour::drive(std::size_t from, std::size_t to) {
    require(router_.in_reach(*s, truck), "truck out of reach");
    driving_ = truck;
    stance_ = Stance::Standing;
    log("drive_start", {{"energy", rounded(s->vehicles.vehicles().at(truck).energy, 2)}});
    while (from != to) {
        const std::size_t next = to > from ? from + 1 : from - 1;
        const auto& goal = route[next];
        const double from_z = z_, length = std::max(1., distance(at(), goal.at));
        // Stop within one step of each corner. The fleet has no arrival behaviour.
        for (double left; (left = distance(s->vehicles.vehicles().at(truck).position, goal.at)) > 0.01;) {
            const auto p = s->vehicles.vehicles().at(truck).position;
            const double speed = std::min(8., left / Simulation::step_sec);
            must(s->vehicles.drive_step(truck, speed, std::atan2(goal.at.y - p.y, goal.at.x - p.x), s->simulation), "drive");
            driven_ += speed * Simulation::step_sec;
            z_ = std::lerp(goal.z, from_z, std::min(1., left / length));
            step(s->vehicles.vehicles().at(truck).position, speed);
        }
        from = next;
    }
    driving_ = {};
    log("drive_end", {{"energy", rounded(s->vehicles.vehicles().at(truck).energy, 2)}});
}

void Hour::search(Site site) {
    const auto id = cache_of(site);
    must(s->loot.search(id, s->simulation), "search");
    const auto began = steps_;
    while (s->loot.searching()) step(at(), 0);
    require(s->loot.caches().at(id).searched, "search did not finish");
    Object found;
    std::vector<std::pair<ItemId, ItemInstance>> finds;
    for (const auto& [item, value] : items().items)
        if (value.location == container_for(id)) finds.emplace_back(item, value);
    Quantity carried = 0;
    for (const auto& [item, value] : finds) {
        found[value.definition] = value.count;
        for (auto bag : {pack, slice_rig}) // Whatever does not fit stays behind.
            if (s->inventory.transfer_item(item, container_for(id), bag)) { carried += value.count; break; }
    }
    log("search", {{"place", places()[site].name}, {"seconds", rounded((steps_ - began) * Simulation::step_sec, 1)},
                   {"found", std::move(found)}, {"carried", carried}});
}

void Hour::craft(CraftRequest request) {
    const auto& recipe = recipes()[static_cast<std::size_t>(request.recipe)];
    must(s->crafting.start(request, s->workshop()), std::string(recipe.name));
    while (s->crafting.job()) step(at(), 0);
    must(s->crafting.last_outcome(), std::string(recipe.name));
    log("craft_" + std::string(recipe.name));
}

void Hour::use(EntityId target, const char* label) {
    must(router_.interact(*s, {slice_player, slice_rig}, target, stance_ == Stance::Crouching).availability, label);
    log(label);
}

void Hour::store_supplies(ContainerId from) {
    std::vector<ItemId> moving;
    for (const auto& [id, item] : items().items) {
        const auto& d = item.definition;
        if (item.location == from && (d == "plank" || d == "nails" || d == "cloth" || d == "scrap_metal" || d == "fuel" ||
            d == "dirty_water" || d == "duct_tape" || d == "rubber_patch" || d == "purification_tablet" || d == "cooked_food"))
            moving.push_back(id);
    }
    for (auto id : moving) must(s->inventory.transfer_item(id, from, store()), "unload");
    log("unload", {{"stacks", moving.size()}});
}

void Hour::play() {
    const auto fetch = [&](std::string_view name) { // From the pantry to the rig.
        const auto id = find_supply(items(), store(), name);
        require(bool(id), "pantry has no " + std::string(name));
        must(s->inventory.transfer_item(id, store(), slice_rig), "fetch");
    };
    const auto park = [&](std::size_t stop) { walk(route[stop].at, route[stop].z); };

    // 04:00. Prepare in the dark, then cross to the barn unseen.
    enter();
    fetch("ammo");
    craft({RecipeId::CleanWeapon, slice_rig, home, {2}});
    craft({RecipeId::Bandage, slice_rig, home});
    leave();
    stealth_ = true;
    log("stealth_start");
    walk(DarkBarn, Stance::Crouching);
    search(DarkBarn);
    walk({-398, -340}, 187, Stance::Crouching);
    stealth_ = false;
    log("stealth_end", {{"closest_m", rounded(closest_, 1)}, {"peak_suspicion", rounded(alarm_, 3)}});
    require(alarm_ == 0 && closest_ < 25 && exposed_, "the quiet approach was noticed or proved nothing");

    // Dawn. Power, water and the first boards.
    walk(Home);
    enter();
    store_supplies(pack);
    fetch("fuel");
    fetch("plank");
    use(home, "refuel_generator");
    use(side, "fortify");
    wait(ShelterWorld::build_seconds + 1);
    require(s->shelters.sites().at(home).openings.at(side).durability == 100, "window not boarded");
    craft({RecipeId::BoilWater, slice_rig, home});
    craft({RecipeId::PurifyWater, slice_rig, home});
    craft({RecipeId::ReinforceBarricade, slice_rig, home, {}, side});
    leave();

    // Morning. Search the hamlet on foot.
    for (auto site : {House, Cottage, Shed}) {
        walk(site);
        search(site);
    }
    walk(Home);
    enter();
    store_supplies(pack);
    craft({RecipeId::Splint, slice_rig, home});
    leave();

    // Up the valley by truck.
    park(0);
    if (const auto fuel = find_supply(items(), slice_rig, "fuel")) {
        must(s->vehicles.refuel(truck, fuel, s->inventory.revision()), "refuel truck");
        log("refuel_truck");
    }
    std::size_t stop = 0;
    for (const auto& [next, site] : {std::pair{chapel_stop, Chapel}, {farm_stop, Farmhouse}, {mill_stop, Mill}, {abbey_stop, Abbey}}) {
        drive(stop, next);
        stop = next;
        walk(site);
        if (site == Abbey) breach(storeroom);
        search(site);
        if (site == Abbey) wait(150); // Hold the doorway against whoever heard it.
        park(stop);
        std::vector<ItemId> cargo;
        for (const auto& [id, item] : items().items)
            if (item.location == pack && item.definition != "ammo" && item.definition != "bandage") cargo.push_back(id);
        for (auto id : cargo) must(s->inventory.transfer_item(id, pack, container_for(truck)), "load trunk");
        log("load_trunk", {{"stacks", cargo.size()}});
    }

    // Back on a damaged tire.
    drive(stop, chapel_stop);
    Impact debris;
    must(s->combat.strike(tire, {100, 60}, 0, debris), "road debris");
    log("tire_damaged", {{"health", rounded(s->combat.components().at(tire).health, 1)}});
    drive(chapel_stop, 0);
    for (auto name : {"rubber_patch", "duct_tape", "multitool"})
        if (!count(slice_rig, name)) {
            if (distance(at(), places()[Home].at) > 5) walk(Home);
            fetch(name);
        }
    park(0);
    craft({RecipeId::PatchTire, slice_rig, {}, {}, tire});
    std::vector<ItemId> cargo;
    for (const auto& [id, item] : items().items) if (item.location == container_for(truck)) cargo.push_back(id);
    for (auto id : cargo) // Unload what fits in the pack. The rest is safe in the trunk.
        if (!s->inventory.transfer_item(id, container_for(truck), pack)) continue;
    walk(Home);
    enter();
    store_supplies(pack);

    until(2000);
    leave();

    // Dusk. Two more buildings by flashlight, then home through the storm.
    light_ = true;
    log("flashlight_on");
    walk(HayBarn);
    search(HayBarn);
    must(s->weather.force(WeatherState::Storm, 5, s->simulation), "storm front");
    walk(LargeHouse);
    search(LargeHouse);
    walk(places()[Home].at, places()[Home].z, Stance::Standing, true);
    light_ = false;
    enter();
    store_supplies(pack);

    // The outer layer breaks, then the boards need work.
    until(2700);
    must(s->shelters.damage(home, side, DamageSource::Environment, 80), "storm damage");
    log("storm_damage", {{"durability", s->shelters.sites().at(home).openings.at(side).durability}});
    fetch("plank");
    use(side, "repair_barricade");
    wait(ShelterWorld::repair_seconds + 1);
    if (!count(slice_rig, "plank")) fetch("plank");
    use(front, "fortify"); // In for the night.
    wait(ShelterWorld::build_seconds + 1);
    if (!count(slice_rig, "fuel")) fetch("fuel");
    use(home, "refuel_generator");
    craft({RecipeId::MendClothing, slice_rig, home});
    craft({RecipeId::ImproviseTool, slice_rig, home});
    until(duration_s);
}

// Replay every accepted inventory command on the opening stock. Food age is time-driven, so skip it.
void Hour::audit() const {
    InventoryWorld replay;
    must(InventoryWorld::create(opening_, replay), "audit opening");
    const auto& ledger = s->inventory.ledger();
    for (std::size_t i = opening_ledger_; i < ledger.size(); ++i)
        if (ledger[i].outcome) must(replay.submit(ledger[i].command, replay.revision()), "audit replay");
    auto expected = replay.physical(), actual = items();
    for (auto* state : {&expected, &actual}) for (auto& [id, item] : state->items) item.spoilage = 0;
    require(expected == actual, "inventory does not match its ledger");

    Quantity found = 0, missing = 0;
    for (std::size_t i = opening_ledger_; i < ledger.size(); ++i)
        if (const auto* e = std::get_if<Exchange>(&ledger[i].command);
            e && ledger[i].outcome && std::ranges::any_of(s->loot.caches(), [&](const auto& c) { return c.second.storage == e->to; }))
            for (const auto& give : e->give) found += give.count;
    for (const auto& [id, zone] : s->loot.zones())
        for (std::size_t i = 0; i < loot_categories; ++i) missing += zone.initial[i] - zone.remaining[i];
    require(found > 0 && found == missing, "regional loot not conserved");
}

Report Hour::report() {
    require(steps_ == total_steps, "the hour is incomplete");
    audit();
    const char* columns[]{"t_s", "hour", "x", "y", "z", "weather", "light", "air_c", "rain", "fog", "wind_mps", "mode",
        "truck_energy", "battery_wh", "power", "hunger", "thirst", "fatigue", "wetness", "body_c", "clothing", "blood",
        "shock", "carried_g", "ammo", "infected_near", "infected_alive", "pressure"};
    Object summary{{"checkpoints", checkpoints_}, {"walked_m", rounded(walked_, 0)}, {"driven_m", rounded(driven_, 0)},
        {"shots", shots_}, {"attacks_taken", attacks_}, {"treatments", treatments_},
        {"infected_initial", s->director.initial()}, {"infected_down", s->director.down()},
        {"caches_searched", std::ranges::count_if(s->loot.caches(), [](const auto& c) { return c.second.searched; })},
        {"stealth_closest_m", rounded(closest_, 1)}, {"stealth_peak_suspicion", rounded(alarm_, 3)},
        {"lowest_blood", rounded(lowest_blood_, 1)}, {"coldest_body_c", rounded(coldest_, 2)},
        {"peak_wetness", rounded(wettest_, 2)}, {"inventory_commands", s->inventory.ledger().size()}};
    Report out;
    out.final_state = SessionSnapshot::save(*s);
    out.steps = steps_;
    out.checkpoints = checkpoints_;
    out.trace = Object{{"schema_version", 1}, {"scenario", "gemenos_solo_hour"}, {"seed", seed}, {"step_ms", Simulation::step_ms},
        {"day_minutes", 60}, {"duration_s", duration_s},
        {"coordinates", Object{{"crs", "EPSG:2154"}, {"origin", Array{915200, 6247550}}, {"units", "m"},
            {"axes", "x east, y north, z elevation interpolated between mapped points"}}},
        {"credits", Array{"Source IGN, RGE ALTI, Licence Ouverte Etalab 2.0", "OpenStreetMap contributors, ODbL 1.0"}},
        {"columns", Array(std::begin(columns), std::end(columns))}, {"samples", std::move(samples_)},
        {"events", std::move(events_)}, {"summary", std::move(summary)}};
    return out;
}
} // namespace

const std::vector<Place>& places() {
    static const std::vector<Place> all{
        {"way/1189614859", "Maison du Parc", {-397.75, -296.71}, 184.269},
        {"way/155495896", "Hamlet house", {-430.623, -277.872}, 187.117},
        {"way/155498739", "Hamlet cottage", {-460.8, -312.326}, 184.553},
        {"way/155491532", "Barn", {-411.593, -400.277}, 187.797},
        {"way/155494884", "Shed", {-455.895, -327.693}, 181.749},
        {"way/155499896", "Hay barn", {-540.355, -283.259}, 180.405},
        {"way/155490551", "Large house", {-506.786, -297.726}, 181.694},
        {"way/155499918", "Chapelle Saint-Martin", {-29.974, -356.007}, 220.1},
        {"way/155493573", "Valley house", {305.543, -246.993}, 225.952},
        {"node/10937031374", "Moulin de Saint-Pons", {759.574, -428.656}, 239.567},
        {"way/155491913", "Abbaye de Saint-Pons", {936.023, -306.912}, 257.297}};
    return all;
}

std::span<const Point> road() { return route; }

void equip(SliceSeed& seed, const Scenario& scenario) {
    seed.medical = scenario.medical;
    auto& items = seed.inventory.items;
    auto next = items.rbegin()->first.value;
    if (scenario.handling) items[{++next}] = {"suppressor", *items.at({2}).container_id};
    if (!scenario.armored) return;
    for (const char* name : {"soft_vest", "helmet"}) items[{++next}] = {name, slice_rig};
    for (const char* name : {"antiseptic", "antibiotics"}) items[{++next}] = {name, pack, 5}; // The rig needs its slots for finished work.
}

bool pull_trigger(Session& s, EntityId target, double range, BodyZone zone) {
    constexpr ItemId weapon{2};
    const auto& actor = *s.simulation.actor();
    Shot shot;
    if (!s.weapons.fire(weapon, weapon_grime(s.simulation.climate(), s.weather.ground_wetness(), actor.indoors), actor.position, shot)) {
        // Each is refused while the hands are busy or when it does not apply.
        const auto jam = s.weapons.state(weapon).jam;
        if (jam != Jam::None || !s.weapons.reload(weapon, slice_rig))
            (void)s.weapons.clear(weapon, slice_rig, jam == Jam::DoubleFeed ? ClearAction::StripAndClear : ClearAction::TapRack);
        return false;
    }
    (void)emit(s.simulation, shot.sound);
    if (hits_on_target(shot, range, 0.12)) // A steady aim at the centre of the zone.
        (void)s.combat.wound(target, zone, flight(shot.caliber, range, shot.velocity_scale).projectile);
    return true;
}

Report run(const std::filesystem::path& slot, bool reload, const Scenario& scenario) {
    try {
        Hour hour(slot, reload, scenario);
        hour.play();
        return hour.report();
    } catch (const std::exception& e) {
        Report out;
        out.failure = e.what();
        return out;
    }
}

} // namespace headless
