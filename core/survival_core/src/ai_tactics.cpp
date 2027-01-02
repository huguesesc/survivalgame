#include "survival_core/ai_tactics.hpp"

#include <algorithm>
#include <cmath>
#include <numbers>

namespace survival_core {
namespace {
using enum ErrorCode;
constexpr double pi = std::numbers::pi, dt = Simulation::step_sec;
constexpr unsigned steps(double seconds) { return static_cast<unsigned>(seconds / dt + 0.5); }

// Infected.
constexpr double hot = 0.25;            // Suspicion above this means the senses are still fresh.
constexpr double infected_memory_s = 30, scent_notice = 0.8;
constexpr double stagger_trauma = 15, lunge_m = 10, lunge_speed = 3;
// Human hostiles.
constexpr double human_memory_s = 20, fight_confidence = 0.85, sound_confidence = 0.7, callout_confidence = 0.9;
constexpr double heavy_bleeding = 0.15, cover_radius_m = 25, squad_radius_m = 60, fire_range_m = 150;

struct Drill { unsigned magazine; double interval_s; };
constexpr std::array drills{Drill{15, 0.4}, Drill{30, 0.35}, Drill{30, 0.4}, Drill{6, 1}, Drill{6, 1}, Drill{5, 1.6}};
const Drill& drill(Caliber caliber) { return drills.at(static_cast<std::size_t>(caliber)); }

double distance(Vec2 a, Vec2 b) { return std::hypot(a.x - b.x, a.y - b.y); }
double bearing(Vec2 from, Vec2 to) { return std::atan2(to.y - from.y, to.x - from.x); }
Vec2 along(Vec2 from, double heading, double metres) {
    return {from.x + std::cos(heading) * metres, from.y + std::sin(heading) * metres};
}
double angle_between(double a, double b) { return std::abs(std::remainder(a - b, 2 * pi)); }
bool valid(Vec2 p) { return std::abs(p.x) <= 1e9 && std::abs(p.y) <= 1e9; }
double cross(Vec2 o, Vec2 a, Vec2 b) { return (a.x - o.x) * (b.y - o.y) - (a.y - o.y) * (b.x - o.x); }

double trauma(const MedicalState& body) {
    double sum = 0;
    for (const auto& zone : body.zones) sum += zone.trauma;
    return sum;
}
double bleeding(const MedicalState& body) {
    double sum = 0;
    for (const auto& zone : body.zones) sum += zone.bleeding_per_second;
    return sum;
}
bool lame(const MedicalState& body) {
    return body.zones[static_cast<unsigned>(BodyZone::LeftLeg)].fractured ||
           body.zones[static_cast<unsigned>(BodyZone::RightLeg)].fractured;
}
bool walk(Hostile& h, Vec2 goal, double speed) { // True on arrival.
    const double left = distance(h.position, goal), stride = speed * dt;
    if (left > 0) h.heading = bearing(h.position, goal);
    if (left <= stride) {
        h.position = goal;
        return true;
    }
    h.position = along(h.position, h.heading, stride);
    return false;
}
void change(Hostile& h, HumanTactic tactic, std::optional<Vec2> goal = {}, unsigned timer = 0) {
    h.tactic = tactic;
    h.goal = goal;
    h.timer = timer;
}
bool able(const Hostile& h) {
    using enum HumanTactic;
    return h.rounds && !h.pinned && h.confidence > fight_confidence && h.tactic != ReloadInCover &&
           h.tactic != Retreat && h.tactic != SelfBandage;
}
} // namespace

SuppressionFeel suppression_feel(double suppression) {
    const double s = std::clamp(suppression, 0., 1.);
    return {0.6 * s, 20000 * std::exp2(-4 * s), 0.5 * s};
}

Result TacticsWorld::start(std::uint64_t seed) {
    if (active_) return {Conflict};
    active_ = true;
    random_ = SplitMix64(seed);
    return {};
}

Result TacticsWorld::add_cover(CoverPoint c) {
    if (!active_) return {Conflict};
    if (!valid(c.position) || !std::isfinite(c.facing)) return {InvalidArgument};
    covers_.push_back(c);
    return {};
}

Result TacticsWorld::add_wall(Wall w) {
    if (!active_) return {Conflict};
    if (!valid(w.a) || !valid(w.b) || w.a == w.b) return {InvalidArgument};
    walls_.push_back(w);
    return {};
}

Result TacticsWorld::add_hostile(Hostile spec, CombatWorld& combat, AgentId& id) {
    if (!active_) return {Conflict};
    if (!valid(spec.position) || !std::isfinite(spec.heading) || !std::ranges::all_of(spec.route, valid) ||
        spec.caliber < Caliber::Pistol9x19 || spec.caliber > Caliber::Rifle308 || spec.magazines > 100 || spec.bandages > 100)
        return {InvalidArgument};
    if (hostiles_.size() == max_hostiles) return {Capacity};
    if (auto r = combat.add_patient({next_hostile_}); !r) return r;
    Hostile h{spec.position, spec.squad, spec.caliber, std::move(spec.route), spec.magazines, spec.bandages, spec.heading};
    h.rounds = drill(h.caliber).magazine;
    id = {next_hostile_++};
    hostiles_.emplace(id, std::move(h));
    return {};
}

bool TacticsWorld::threatened() const {
    return std::ranges::any_of(hostiles_, [](const auto& e) { return e.second.confidence > 0; });
}

bool TacticsWorld::clear_line(Vec2 a, Vec2 b) const {
    return std::ranges::none_of(walls_, [&](const Wall& w) {
        return cross(a, b, w.a) * cross(a, b, w.b) <= 0 && cross(w.a, w.b, a) * cross(w.a, w.b, b) < 0;
    });
}

void TacticsWorld::overflight(Vec2 from, double heading, double reach, Caliber caliber, double velocity_scale) {
    for (auto& [id, h] : hostiles_) {
        const double d = distance(from, h.position), turn = std::remainder(bearing(from, h.position) - heading, 2 * pi);
        const double forward = d * std::cos(turn);
        if (!(forward > 0 && forward <= reach) || !clear_line(from, along(from, heading, forward))) continue;
        const auto miss = near_miss(caliber, flight(caliber, forward, velocity_scale), std::abs(d * std::sin(turn)));
        if (miss.impulse <= 0) continue;
        h.suppression = std::min(1., h.suppression + miss.impulse);
        if (h.confidence < callout_confidence) {
            h.last_known = from;
            h.confidence = callout_confidence;
        }
    }
}

void TacticsWorld::tick(Simulation& simulation, CombatWorld& combat, InventoryWorld& inventory) {
    if (!active_) return;
    player_suppression_ = std::max(0., player_suppression_ - 0.35 * dt);
    substep_ = (substep_ + 1) % steps(1);
    infected(simulation, combat);
    bury(combat);
    perceive(simulation);
    for (auto& [id, h] : hostiles_) {
        const bool sheltered = std::ranges::any_of(covers_, [&](const auto& c) { return distance(c.position, h.position) < 1; });
        h.suppression = std::max(0., h.suppression - (sheltered ? 0.4 : 0.2) * dt);
        h.shaken = std::max(0., h.shaken - dt / 60);
        auto& body = combat.patients_.at({id.value});
        decide(id, h, body);
        act(h, body, simulation, combat, inventory);
    }
}

// ---- Infected. Simulation still senses and moves them. This sets pace, memory and calls. ----------

void TacticsWorld::infected(Simulation& simulation, const CombatWorld& combat) {
    using enum InfectedTactic;
    auto& agents = simulation.agents_;
    std::erase_if(minds_, [&](const auto& e) { return !agents.contains(e.first); });
    const auto hurt = [&](AgentId id) {
        const auto it = combat.patients().find({id.value});
        return it == combat.patients().end() ? MedicalState{} : it->second;
    };
    for (const auto& [id, a] : agents)
        if (const auto [it, added] = minds_.try_emplace(id); added) {
            it->second.base_speed = a.speed;
            it->second.trauma = trauma(hurt(id));
        }

    const auto& actor = simulation.actor();
    for (auto& [id, a] : agents) {
        auto& mind = minds_.at(id);
        const auto body = hurt(id);

        if (a.last_known && a.suspicion > hot) {
            mind.memory = a.last_known;
            mind.confidence = 1;
        } else if (mind.confidence > 0) {
            mind.confidence = std::max(0., mind.confidence - dt / infected_memory_s);
            if (mind.confidence > 0) { // Keep searching where Simulation alone would give up.
                a.last_known = mind.memory;
                a.suspicion = std::max(a.suspicion, hot * mind.confidence);
            } else {
                mind.memory.reset();
                mind.called = false;
            }
        }
        // A scent gives a direction, not a place, so the search starts halfway.
        if (substep_ == 0 && actor && mind.confidence < 0.5 &&
            scent_source(*actor, combat) * scent_transfer(actor->position, a.position, simulation.climate(),
                                                          simulation.wind_heading()) >= scent_notice) {
            a.last_known = Vec2{(a.position.x + actor->position.x) / 2, (a.position.y + actor->position.y) / 2};
            a.suspicion = std::max(a.suspicion, 0.3);
        }

        const double total = trauma(body), jump = total - mind.trauma;
        mind.trauma = total;
        if (mind.cooldown) --mind.cooldown;
        if (jump >= stagger_trauma) {
            mind.tactic = Stagger;
            mind.timer = steps(1.2);
        }
        const auto set = [&](InfectedTactic tactic, double pace) {
            mind.tactic = tactic;
            a.speed = mind.base_speed * pace;
        };
        const auto hold = [&](InfectedTactic tactic) { return mind.tactic == tactic && mind.timer && mind.timer--; };
        if (hold(Stagger)) set(Stagger, 0);
        else if (lame(body)) set(Crawl, 0.3);
        else if (a.suspicion <= 0) set(Dormant, 1);
        else if (a.state < InfectedState::Alert) set(Investigate, 1);
        else if (a.state == InfectedState::Hunt && !mind.called) {
            set(PackAlert, 0);
            mind.timer = steps(0.8);
            mind.called = true;
            for (auto& [other, b] : agents) {
                if (other == id || b.suspicion >= 0.55 || distance(a.position, b.position) > pack_radius_m) continue;
                b.last_known = a.last_known;
                b.suspicion = 0.55;
                minds_.at(other).called = true; // Answering does not start another call.
            }
        } else if (hold(PackAlert)) set(PackAlert, 0);
        else if (hold(Lunge)) set(Lunge, lunge_speed);
        else if (a.state == InfectedState::Hunt && a.last_known && !mind.cooldown &&
                 distance(a.position, *a.last_known) <= lunge_m) {
            set(Lunge, lunge_speed);
            mind.timer = steps(1.5);
            mind.cooldown = steps(5.5); // Four seconds of recovery after the lunge.
        } else set(Stalk, a.state == InfectedState::Hunt ? 1 : 0.6);
    }
}

// ---- Human hostiles ------------------------------------------------------------------------------

void TacticsWorld::bury(CombatWorld& combat) {
    for (auto it = hostiles_.begin(); it != hostiles_.end();) {
        if (!downed(combat.patients().at({it->first.value}))) {
            ++it;
            continue;
        }
        const auto fallen = it->second;
        (void)combat.remove_patient({it->first.value});
        it = hostiles_.erase(it);
        const auto witness = [&](const Hostile& h) {
            return h.squad == fallen.squad && distance(h.position, fallen.position) <= squad_radius_m;
        };
        const auto left = std::ranges::count_if(hostiles_, [&](const auto& e) { return witness(e.second); });
        for (auto& [id, h] : hostiles_) {
            if (!witness(h)) continue;
            h.shaken = std::min(2., h.shaken + 1. / static_cast<double>(left));
            h.suppression = std::min(1., h.suppression + 0.4);
        }
    }
}

void TacticsWorld::perceive(const Simulation& simulation) {
    const auto& actor = simulation.actor();
    const auto weather = simulation.weather_effects();
    for (auto& [id, h] : hostiles_) {
        InfectedAgent eyes; // Same sight rule as infected, with better eyes.
        eyes.position = h.position;
        eyes.heading = h.heading;
        eyes.vision_range = 80;
        eyes.half_angle = 1.05;
        h.visible = actor && sees(eyes, *actor, simulation.ambient_light(), weather.visibility_multiplier) &&
                    clear_line(h.position, actor->position);
        if (h.visible) {
            if (h.confidence <= fight_confidence) h.shot_delay = std::max(h.shot_delay, steps(0.6)); // Reaction.
            h.last_known = actor->position;
            h.confidence = 1;
            continue;
        }
        h.confidence = std::max(0., h.confidence - dt / human_memory_s);
        if (h.confidence <= sound_confidence) {
            double loudest = hearing_db;
            for (const auto& event : simulation.noises()) {
                const double db = received_db(event, h.position, weather.acoustic_masking_db);
                if (db < loudest) continue;
                loudest = db;
                h.last_known = event.origin;
                h.confidence = sound_confidence;
            }
        }
        if (h.confidence == 0) h.last_known.reset();
    }
    for (const auto& [spotter, a] : hostiles_) {
        if (!a.visible) continue;
        for (auto& [id, b] : hostiles_)
            if (!b.visible && b.squad == a.squad && b.confidence < callout_confidence &&
                distance(a.position, b.position) <= squad_radius_m) {
                b.last_known = a.last_known;
                b.confidence = callout_confidence;
            }
    }
}

unsigned TacticsWorld::rank(AgentId id, const Hostile& h) const {
    unsigned before = 0;
    for (const auto& [other, mate] : hostiles_) {
        if (other == id) break;
        before += mate.squad == h.squad && able(mate) && distance(mate.position, h.position) <= squad_radius_m;
    }
    return before;
}

std::optional<Vec2> TacticsWorld::cover_near(AgentId id, Vec2 from, Vec2 threat, double radius, double min_gap) const {
    std::optional<Vec2> best;
    for (const auto& c : covers_) {
        const double d = distance(from, c.position);
        if (d > radius || distance(c.position, threat) < min_gap ||
            angle_between(bearing(c.position, threat), c.facing) > pi / 3) continue;
        const bool taken = std::ranges::any_of(hostiles_, [&](const auto& e) {
            return e.first != id && distance(e.second.goal.value_or(e.second.position), c.position) < 1;
        });
        if (taken) continue;
        radius = d;
        best = c.position;
    }
    return best;
}

void TacticsWorld::decide(AgentId id, Hostile& h, const MedicalState& body) {
    using enum HumanTactic;
    h.pinned = h.suppression >= pinned_at || (h.pinned && h.suppression > steady_at);
    if (h.tactic == SelfBandage) return;
    const bool threat = h.last_known.has_value();
    const bool wounded = bleeding(body) >= heavy_bleeding && h.bandages, spent = !h.rounds && !h.magazines;
    const auto away = [&]() -> Vec2 {
        if (!threat) return h.position;
        const double gap = distance(h.position, *h.last_known);
        return cover_near(id, h.position, *h.last_known, 40, gap + 5)
            .value_or(along(h.position, bearing(*h.last_known, h.position), 30));
    };
    if (h.tactic == Retreat) {
        if (h.goal) return;
        if (wounded) return change(h, SelfBandage, {}, steps(4));
        if (spent || h.shaken >= 0.5) {
            if (h.visible) h.goal = away();
            return;
        }
    } else if (wounded || spent || h.shaken >= 1) {
        return change(h, Retreat, away());
    }

    if (!h.rounds) {
        if (h.tactic != ReloadInCover)
            change(h, ReloadInCover, threat ? cover_near(id, h.position, *h.last_known, 15) : std::nullopt, steps(2.5));
        return;
    }
    if (!threat) {
        h.flanked = false;
        if (h.tactic != Patrol) change(h, Patrol);
        return;
    }
    if (h.pinned) {
        if (h.tactic != TakeCover) change(h, TakeCover, cover_near(id, h.position, *h.last_known, cover_radius_m));
        return;
    }
    if (h.confidence <= fight_confidence) {
        h.flanked = false;
        if (h.tactic != Alert) change(h, Alert);
        return;
    }
    if (h.tactic == FlankLeft || h.tactic == FlankRight) { // Committed, even if the mate covering the move has to reload.
        if (h.goal) return;
        h.flanked = true;
        return change(h, SuppressiveFire);
    }
    const auto order = rank(id, h);
    if (order == 0 || h.flanked) { // Fix the player in place, from cover when there is some.
        if (h.tactic == SuppressiveFire || (h.tactic == TakeCover && h.goal)) return;
        const auto cover = h.flanked || h.tactic == TakeCover ? std::nullopt
                                                              : cover_near(id, h.position, *h.last_known, cover_radius_m);
        return cover ? change(h, TakeCover, cover) : change(h, SuppressiveFire);
    }
    // Positive angles turn from X towards Y as in UE, so the attacker's left is the positive side of the threat.
    const bool left = order % 2 == 1;
    const double side = bearing(*h.last_known, h.position) + (left ? 1 : -1) * 70 * pi / 180;
    const double radius = std::clamp(0.7 * distance(h.position, *h.last_known), 8., 20.);
    change(h, left ? FlankLeft : FlankRight, along(*h.last_known, side, radius));
}

void TacticsWorld::act(Hostile& h, MedicalState& body, Simulation& simulation, CombatWorld& combat, InventoryWorld& inventory) {
    using enum HumanTactic;
    const double pace = lame(body) ? 0.5 : 1;
    // shortcut: straight-line movement, replace with host navigation when hostiles get bodies in UE
    const auto run = [&](double speed) { if (h.goal && walk(h, *h.goal, speed * pace)) h.goal.reset(); };
    switch (h.tactic) {
    case Patrol:
        if (!h.route.empty() && walk(h, h.route[h.waypoint], 1.3 * pace))
            h.waypoint = (h.waypoint + 1) % static_cast<unsigned>(h.route.size());
        break;
    case Alert:
        if (distance(h.position, *h.last_known) > 2) (void)walk(h, *h.last_known, 1.8 * pace);
        else h.heading = std::remainder(h.heading + 0.8 * dt, 2 * pi);
        break;
    case TakeCover:
        run(3.2);
        if (!h.goal && h.last_known) h.heading = bearing(h.position, *h.last_known);
        break;
    case FlankLeft:
    case FlankRight: run(3.2); break;
    case SuppressiveFire:
        h.heading = bearing(h.position, *h.last_known);
        shoot(h, simulation, combat, inventory);
        break;
    case ReloadInCover:
        if (h.goal) run(3.2);
        else if (h.timer && --h.timer == 0) {
            h.rounds = drill(h.caliber).magazine;
            --h.magazines;
        }
        break;
    case Retreat: run(3.4); break;
    case SelfBandage:
        if (--h.timer) break;
        --h.bandages;
        {
            auto& worst = std::ranges::max_element(body.zones, {}, &Wound::bleeding_per_second)->bleeding_per_second;
            worst = std::max(0., worst - 0.3); // Same as a player's bandage.
        }
        if (bleeding(body) > 0 && h.bandages) h.timer = steps(4);
        else change(h, h.last_known ? Alert : Patrol);
        break;
    }
}

void TacticsWorld::shoot(Hostile& h, Simulation& simulation, CombatWorld& combat, InventoryWorld& inventory) {
    if (h.shot_delay) {
        --h.shot_delay;
        return;
    }
    if (distance(h.position, *h.last_known) > fire_range_m) return;
    const auto& round = caliber_profile(h.caliber);
    auto sound = audio_event(AudioEventKind::ShotUnsuppressed, h.position);
    sound.source_db += round.shot_db;
    if (!emit(simulation, sound)) return; // The queue is full. Try again next step.
    --h.rounds;
    h.shot_delay = steps(drill(h.caliber).interval_s);
    // Always the same number of draws.
    const double spread = random_.unit() + random_.unit() - 1, roll = random_.unit();
    const auto& actor = simulation.actor();
    if (!actor) return;
    const double cone = (h.visible ? 8 : 20) + 30 * h.suppression; // Milliradians.
    const double line = bearing(h.position, *h.last_known) + spread * cone / 1000;
    const double d = distance(h.position, actor->position);
    const double turn = std::remainder(bearing(h.position, actor->position) - line, 2 * pi);
    if (d * std::cos(turn) <= 0 && d > 0) return;
    const double miss = std::abs(d * std::sin(turn));
    const auto arriving = flight(h.caliber, d);
    const bool open = !actor->indoors && clear_line(h.position, actor->position);
    const double width = actor->stance == Stance::Standing ? 0.25 : actor->stance == Stance::Crouching ? 0.2 : 0.12;
    if (open && miss <= width + round.pattern_mrad / 1000 * d / 2) {
        const auto zone = roll < 0.05 ? BodyZone::Head : static_cast<BodyZone>(1 + static_cast<int>((roll - 0.05) / 0.95 * 5));
        auto wound = arriving.projectile;
        wound.damage *= pellets_on_target(h.caliber, d, width);
        (void)wound_actor(combat, inventory, actor->id, zone, wound, WoundSource::Round); // Hosts may run without a patient for the player.
    }
    // Rounds striking the wall in front still make the player duck.
    player_suppression_ = std::min(1., player_suppression_ + near_miss(h.caliber, arriving, miss).impulse * (open ? 1 : 0.5));
}

} // namespace survival_core
