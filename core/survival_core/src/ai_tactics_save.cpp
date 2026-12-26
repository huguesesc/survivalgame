#include "survival_core/ai_tactics.hpp"
#include "save_fields.hpp"

#include <cmath>

namespace survival_core {
namespace {
using namespace fields;

Value point(Vec2 p) { return Array{p.x, p.y}; }
Value point(const std::optional<Vec2>& p) { return p ? point(*p) : Value(nullptr); }
Vec2 read_point(const Value& v) {
    const auto& a = v.as<Array>();
    check(a.size() == 2);
    const Vec2 p{a[0].number(), a[1].number()};
    check(std::abs(p.x) <= 1e9 && std::abs(p.y) <= 1e9);
    return p;
}
std::optional<Vec2> read_optional(const Value& v) {
    if (v.is_null()) return std::nullopt;
    return read_point(v);
}
double within(const Value& v, double maximum = 1) {
    const double n = v.number();
    check(n >= 0 && n <= maximum);
    return n;
}
unsigned timer(const Value& v) {
    const auto n = small(v);
    check(n <= 1200);
    return n;
}
} // namespace

std::string TacticsSave::save(const TacticsWorld& w, const Simulation& simulation) {
    Array minds, hostiles, covers, walls;
    for (const auto& [id, m] : w.minds_)
        if (simulation.agents().contains(id))
            minds.emplace_back(Object{{"id",id.value}, {"tactic",code(m.tactic)}, {"timer",m.timer}, {"cooldown",m.cooldown},
                {"base_speed",m.base_speed}, {"trauma",m.trauma}, {"confidence",m.confidence},
                {"memory",point(m.memory)}, {"called",m.called}});
    for (const auto& [id, h] : w.hostiles_) {
        Array route;
        for (auto p : h.route) route.push_back(point(p));
        hostiles.emplace_back(Object{{"id",id.value}, {"position",point(h.position)}, {"squad",h.squad},
            {"caliber",code(h.caliber)}, {"route",std::move(route)}, {"magazines",h.magazines}, {"bandages",h.bandages},
            {"heading",h.heading}, {"tactic",code(h.tactic)}, {"rounds",h.rounds}, {"waypoint",h.waypoint},
            {"timer",h.timer}, {"shot_delay",h.shot_delay}, {"suppression",h.suppression}, {"shaken",h.shaken},
            {"confidence",h.confidence}, {"last_known",point(h.last_known)}, {"goal",point(h.goal)},
            {"visible",h.visible}, {"pinned",h.pinned}, {"flanked",h.flanked}});
    }
    for (const auto& c : w.covers_) covers.emplace_back(Array{c.position.x, c.position.y, c.facing});
    for (const auto& wall : w.walls_) walls.emplace_back(Array{point(wall.a), point(wall.b)});
    return json::serialize(Object{{"schema_version",1}, {"active",w.active_}, {"minds",std::move(minds)},
        {"hostiles",std::move(hostiles)}, {"covers",std::move(covers)}, {"walls",std::move(walls)},
        {"next_hostile",w.next_hostile_}, {"substep",w.substep_}, {"player_suppression",w.player_suppression_},
        {"random",w.random_.state()}});
}

Result TacticsSave::load(std::string_view bytes, TacticsWorld& destination,
                         const Simulation& simulation, const CombatWorld& combat) {
    try {
        const auto root = json::parse(bytes);
        if (root.at("schema_version").uint() != 1) return {ErrorCode::UnsupportedVersion};
        check(root.as<Object>().size() == 10);
        TacticsWorld w;
        w.active_ = root.at("active").as<bool>();
        w.next_hostile_ = root.at("next_hostile").uint();
        w.substep_ = small(root.at("substep"));
        w.player_suppression_ = within(root.at("player_suppression"));
        w.random_ = SplitMix64(root.at("random").uint());
        check(w.next_hostile_ >= TacticsWorld::first_hostile && w.substep_ < 1000 / Simulation::step_ms);
        for (const auto& v : root.at("minds").as<Array>()) {
            check(v.as<Object>().size() == 9);
            const AgentId id{v.at("id").uint()};
            InfectedMind m{enumeration(v.at("tactic"), InfectedTactic::Crawl), timer(v.at("timer")), timer(v.at("cooldown")),
                           within(v.at("base_speed"), 1000), within(v.at("trauma"), 600), within(v.at("confidence")),
                           read_optional(v.at("memory")), v.at("called").as<bool>()};
            check(simulation.agents().contains(id) && m.memory.has_value() == (m.confidence > 0));
            check(w.minds_.emplace(id, m).second);
        }
        for (const auto& v : root.at("hostiles").as<Array>()) {
            using enum HumanTactic;
            check(v.as<Object>().size() == 21);
            const AgentId id{v.at("id").uint()};
            Hostile h;
            h.position = read_point(v.at("position"));
            h.squad = small(v.at("squad"));
            h.caliber = enumeration(v.at("caliber"), Caliber::Rifle308);
            for (const auto& p : v.at("route").as<Array>()) h.route.push_back(read_point(p));
            h.magazines = small(v.at("magazines"));
            h.bandages = small(v.at("bandages"));
            h.heading = v.at("heading").number();
            h.tactic = enumeration(v.at("tactic"), SelfBandage);
            h.rounds = small(v.at("rounds"));
            h.waypoint = small(v.at("waypoint"));
            h.timer = timer(v.at("timer"));
            h.shot_delay = timer(v.at("shot_delay"));
            h.suppression = within(v.at("suppression"));
            h.shaken = within(v.at("shaken"), 2);
            h.confidence = within(v.at("confidence"));
            h.last_known = read_optional(v.at("last_known"));
            h.goal = read_optional(v.at("goal"));
            h.visible = v.at("visible").as<bool>();
            h.pinned = v.at("pinned").as<bool>();
            h.flanked = v.at("flanked").as<bool>();
            check(id.value >= TacticsWorld::first_hostile && id.value < w.next_hostile_);
            check(combat.patients().contains({id.value}));
            check(h.route.empty() ? h.waypoint == 0 : h.waypoint < h.route.size());
            check(h.rounds <= 30 && h.magazines <= 100 && h.bandages <= 100);
            check(h.last_known.has_value() == (h.confidence > 0));
            // Stages that count down or aim must have something to work with.
            check(h.tactic != SelfBandage || (h.timer && h.bandages));
            check(h.tactic != ReloadInCover || h.rounds || (h.timer && h.magazines));
            check(w.hostiles_.emplace(id, std::move(h)).second);
        }
        check(w.hostiles_.size() <= TacticsWorld::max_hostiles);
        for (const auto& v : root.at("covers").as<Array>()) {
            const auto& a = v.as<Array>();
            check(a.size() == 3);
            check(bool(w.active_) && bool(w.add_cover({{a[0].number(), a[1].number()}, a[2].number()})));
        }
        for (const auto& v : root.at("walls").as<Array>()) {
            const auto& a = v.as<Array>();
            check(a.size() == 2 && bool(w.add_wall({read_point(a[0]), read_point(a[1])})));
        }
        check(w.active_ || (w.minds_.empty() && w.hostiles_.empty()));
        destination = std::move(w);
        return {};
    } catch (const json::Error&) {
        return {ErrorCode::InvalidSave};
    }
}

} // namespace survival_core
