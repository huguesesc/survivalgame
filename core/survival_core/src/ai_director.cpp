#include "survival_core/ai_director.hpp"
#include "survival_core/ballistics.hpp"

#include <algorithm>
#include <cmath>
#include <numbers>

namespace survival_core {
namespace {
constexpr double pi = std::numbers::pi;
constexpr unsigned steps_per_second = 1000 / Simulation::step_ms;
constexpr unsigned attack_steps = 3 * steps_per_second / 2;
constexpr double heat_keep = 0.99769;  // Per second. Halves in five minutes.
constexpr double heat_radius_m = 500, notable_heat = 5, scent_threshold = 0.35, merge_m = 20;
constexpr Projectile claw{100, 8};     // Fictional melee hit in M4 units.

double distance(Vec2 a, Vec2 b) { return std::hypot(a.x - b.x, a.y - b.y); }

// Seconds of attention one queued event is worth. Engines queue an event every step.
double weight(NoiseKind kind) {
    switch (kind) {
    case NoiseKind::Gunshot: return 10;
    case NoiseKind::Door: return 1;
    case NoiseKind::Vehicle:
    case NoiseKind::Generator: return Simulation::step_sec;
    case NoiseKind::FootstepWalk:
    case NoiseKind::FootstepSprint: return 0.5;
    }
    return 0;
}
} // namespace

double propagated_db(const NoiseEvent& event, Vec2 listener, double masking_db) {
    return received_db(event, listener, masking_db) - 0.03 * distance(event.origin, listener);
}

double scent_transfer(Vec2 origin, Vec2 listener, const Climate& climate, double wind_heading) {
    const double d = distance(origin, listener);
    const double bearing = std::atan2(listener.y - origin.y, listener.x - origin.x);
    const double downwind = d == 0 ? 1 : (1 + std::cos(bearing - wind_heading)) / 2;
    const double reach = 50 + 6 * std::min(climate.wind_mps, 10.0);
    return std::exp(-d / reach) * (0.35 + 0.65 * downwind) * (1 - 0.7 * climate.rain);
}

double scent_source(const Actor& actor, const CombatWorld& combat) {
    double bleeding = 0;
    if (const auto p = combat.patients().find(actor.id); p != combat.patients().end())
        for (const auto& zone : p->second.zones) bleeding += zone.bleeding_per_second;
    return (1 + 2 * std::min(1.0, bleeding)) * (actor.indoors ? 0.3 : 1);
}

double indoor_damping_db(const ShelterSite& site) {
    return site.kind == ShelterKind::OccupiedBuilding ? 15 * site.rain_protection : 0;
}

Result DirectorWorld::start(std::uint64_t seed, double half_extent) {
    if (active_) return {ErrorCode::Conflict};
    if (!(half_extent >= cell_m && half_extent <= 100000)) return {ErrorCode::InvalidArgument};
    active_ = true;
    extent_ = half_extent;
    random_ = SplitMix64(seed);
    return {};
}

Result DirectorWorld::add_cluster(Vec2 p, unsigned count) {
    if (!active_) return {ErrorCode::Conflict};
    if (!count || count > 1000 || !(std::abs(p.x) <= extent_ && std::abs(p.y) <= extent_))
        return {ErrorCode::InvalidArgument};
    if (clusters_.size() == 1000) return {ErrorCode::Capacity};
    clusters_.emplace(next_cluster_++, Cluster{p, p, count, 0});
    initial_ += count;
    return {};
}

DirectorWorld::Cell DirectorWorld::cell(Vec2 p) {
    return {static_cast<int>(std::floor(p.x / cell_m)), static_cast<int>(std::floor(p.y / cell_m))};
}

Vec2 DirectorWorld::inside(Vec2 p) const {
    return {std::clamp(p.x, -extent_, extent_), std::clamp(p.y, -extent_, extent_)};
}

double DirectorWorld::heat_at(Vec2 p) const {
    const auto it = heat_.find(cell(p));
    return it == heat_.end() ? 0 : it->second;
}

unsigned DirectorWorld::alive() const {
    auto n = static_cast<unsigned>(agents_.size());
    for (const auto& [id, c] : clusters_) n += c.count;
    return n;
}

double DirectorWorld::pressure(Vec2 p) const {
    auto mass = static_cast<double>(agents_.size());
    for (const auto& [id, c] : clusters_) mass += c.count * std::exp(-distance(c.position, p) / 300);
    return std::min(1.0, mass / static_cast<double>(max_active));
}

void DirectorWorld::listen(Simulation& simulation, const ShelterWorld& shelters) {
    events_.clear();
    if (!active_) return;
    for (const auto& [id, site] : shelters.sites())
        if (const double db = indoor_damping_db(site); db > 0) simulation.muffle(site.position, 5, db);
    const double masking = simulation.weather_effects().acoustic_masking_db;
    std::map<std::uint64_t, std::pair<double, Vec2>> loudest;
    for (const auto& event : simulation.noises()) {
        if (std::abs(event.origin.x) > extent_ || std::abs(event.origin.y) > extent_) continue;
        if (const double gain = (event.source_db - masking - 40) / 40 * weight(event.kind); gain > 0) {
            auto& heat = heat_[cell(event.origin)];
            heat = std::min(max_heat, heat + gain);
        }
        for (const auto& [id, c] : clusters_) {
            const double db = propagated_db(event, c.position, masking);
            if (db < hearing_db) continue;
            const auto [it, added] = loudest.try_emplace(id, db, event.origin);
            if (!added && db > it->second.first) it->second = {db, event.origin};
        }
    }
    for (const auto& [id, sound] : loudest) {
        auto& c = clusters_.at(id);
        if (c.interest == 0) events_.push_back({DirectorEventKind::Heard, c.position, c.count});
        c.interest = std::max(c.interest, std::min(1.0, 0.3 + (sound.first - hearing_db) / 50));
        c.goal = sound.second;
    }
    // Suspicion fades within seconds, so the last sound also becomes the route to walk afterwards.
    for (const auto& [id, cooldown] : agents_) {
        auto& a = simulation.agents_.at(id);
        double strongest = a.hearing_threshold_db;
        for (const auto& event : simulation.noises()) {
            const double db = received_db(event, a.position, masking);
            if (db < strongest) continue;
            strongest = db;
            a.waypoints = {a.home_anchor = event.origin};
            a.waypoint = 0;
        }
    }
}

void DirectorWorld::roam(Cluster& c) {
    // Follow the strongest recent commotion nearby, otherwise wander. Two draws either way.
    const double angle = 2 * pi * random_.unit(), range = 150 + 250 * random_.unit();
    double best = notable_heat;
    Vec2 goal{c.position.x + std::cos(angle) * range, c.position.y + std::sin(angle) * range};
    for (const auto& [key, heat] : heat_) {
        const Vec2 centre{(key.first + 0.5) * cell_m, (key.second + 0.5) * cell_m};
        const double d = distance(c.position, centre);
        if (d <= heat_radius_m && heat * (1 - d / (2 * heat_radius_m)) > best && d > cell_m / 2) {
            best = heat * (1 - d / (2 * heat_radius_m));
            goal = centre;
        }
    }
    c.goal = inside(goal);
}

void DirectorWorld::second(const Simulation& simulation, const CombatWorld& combat) {
    for (auto it = heat_.begin(); it != heat_.end();)
        it = (it->second *= heat_keep) < 0.01 ? heat_.erase(it) : std::next(it);

    if (const auto& actor = simulation.actor()) {
        const double source = scent_source(*actor, combat);
        for (auto& [id, c] : clusters_) {
            const double smell = source * scent_transfer(actor->position, c.position, simulation.climate(),
                                                         simulation.wind_heading());
            if (smell < scent_threshold) continue;
            if (c.interest == 0) events_.push_back({DirectorEventKind::Smelled, c.position, c.count});
            if (c.interest <= scent_threshold) {
                c.interest = scent_threshold;
                c.goal = inside(actor->position);
            }
        }
    }

    for (auto& [id, c] : clusters_) {
        const double left = distance(c.position, c.goal);
        const double stride = 0.5 + 1.1 * c.interest;
        if (left > stride) {
            c.position.x += (c.goal.x - c.position.x) * (stride / left);
            c.position.y += (c.goal.y - c.position.y) * (stride / left);
            c.interest = std::max(0.0, c.interest - 1.0 / 900);
        } else {
            c.position = c.goal;
            c.interest = std::max(0.0, c.interest - 1.0 / 60); // Search the spot, then lose interest.
            if (c.interest == 0) roam(c);
        }
    }

    // Groups drawn to the same place combine.
    for (auto a = clusters_.begin(); a != clusters_.end(); ++a) {
        if (a->second.interest == 0) continue;
        for (auto b = std::next(a); b != clusters_.end();) {
            if (b->second.interest == 0 || distance(a->second.position, b->second.position) > merge_m) {
                ++b;
                continue;
            }
            const auto before = std::max(a->second.count, b->second.count);
            a->second.count += b->second.count;
            a->second.interest = std::max(a->second.interest, b->second.interest);
            if (before < horde_size && a->second.count >= horde_size)
                events_.push_back({DirectorEventKind::HordeFormed, a->second.position, a->second.count});
            b = clusters_.erase(b);
        }
    }
}

void DirectorWorld::hand_over(Simulation& simulation, CombatWorld& combat) {
    const auto& actor = simulation.actor();
    if (!actor) return;
    for (auto it = clusters_.begin(); it != clusters_.end() && agents_.size() < max_active;) {
        auto& c = it->second;
        if (distance(c.position, actor->position) > handoff_m) {
            ++it;
            continue;
        }
        const auto n = std::min<std::size_t>(c.count, max_active - agents_.size());
        for (std::size_t i = 0; i < n; ++i) {
            const double turn = 2.399963 * static_cast<double>(i), spread = 1.5 * std::sqrt(static_cast<double>(i));
            InfectedAgent a;
            a.id = {next_agent_++};
            a.position = a.home_anchor = {c.position.x + spread * std::cos(turn), c.position.y + spread * std::sin(turn)};
            a.heading = std::atan2(c.goal.y - c.position.y, c.goal.x - c.position.x);
            a.speed = 1.2 + 0.1 * static_cast<double>(i % 7);
            if (c.interest > 0) { // Arrive searching, not already aware of the player.
                a.state = InfectedState::Investigate;
                a.suspicion = 0.3;
                a.last_known = c.goal;
                a.waypoints = {a.home_anchor = c.goal}; // Keep going once suspicion fades.
            } else {
                a.state = InfectedState::Patrol;
                a.waypoints = {c.goal, c.position};
            }
            const EntityId patient{a.id.value};
            if (!combat.add_patient(patient)) return; // Reserved range already used by the host.
            if (!simulation.add_agent(a)) {
                (void)combat.remove_patient(patient);
                return;
            }
            agents_.emplace(a.id, 0);
            --c.count;
        }
        events_.push_back({DirectorEventKind::Encounter, c.position, static_cast<unsigned>(n)});
        it = c.count ? std::next(it) : clusters_.erase(it);
    }
}

void DirectorWorld::settle(Simulation& simulation, CombatWorld& combat) {
    const auto& actor = simulation.actor();
    for (auto it = agents_.begin(); it != agents_.end();) {
        const auto& a = simulation.agents().at(it->first);
        const EntityId patient{it->first.value};
        const bool is_down = downed(combat.patients().at(patient));
        const double d = actor ? distance(a.position, actor->position) : forget_m + 1;
        const Vec2 at = inside(a.position);
        if (is_down) {
            ++down_;
            events_.push_back({DirectorEventKind::Down, at, 1});
        } else if (d > forget_m || (d > release_m && a.suspicion == 0)) {
            const auto near = std::find_if(clusters_.begin(), clusters_.end(),
                [&](const auto& entry) { return distance(entry.second.position, at) <= 40; });
            if (near != clusters_.end()) ++near->second.count;
            else {
                clusters_.emplace(next_cluster_++, Cluster{at, inside(a.last_known.value_or(at)), 1, a.suspicion});
                events_.push_back({DirectorEventKind::Dispersed, at, 1});
            }
        } else {
            ++it;
            continue;
        }
        (void)simulation.remove_agent(it->first);
        (void)combat.remove_patient(patient);
        it = agents_.erase(it);
    }
}

void DirectorWorld::attack(const Simulation& simulation, CombatWorld& combat, PhysiologyWorld& physiology, InventoryWorld& inventory) {
    const auto& actor = simulation.actor();
    for (auto& [id, cooldown] : agents_) {
        if (cooldown) --cooldown;
        const auto& a = simulation.agents().at(id);
        if (cooldown || !actor || a.state != InfectedState::Hunt ||
            distance(a.position, actor->position) > attack_reach_m) continue;
        cooldown = attack_steps;
        const auto zone = static_cast<BodyZone>(1 + random_.next() % 5); // Torso and limbs.
        if (!wound_actor(combat, inventory, actor->id, zone, claw, WoundSource::Claw)) continue;
        (void)physiology.damage_clothing(0.02);
        events_.push_back({DirectorEventKind::Attack, actor->position, 1});
    }
}

void DirectorWorld::tick(Simulation& simulation, CombatWorld& combat, PhysiologyWorld& physiology, InventoryWorld& inventory, bool walled) {
    if (!active_) return;
    if (++substep_ == steps_per_second) {
        substep_ = 0;
        second(simulation, combat);
    }
    settle(simulation, combat);
    hand_over(simulation, combat);
    if (!walled) attack(simulation, combat, physiology, inventory); // Q152: no door or window interaction.
}

} // namespace survival_core
