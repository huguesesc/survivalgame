#include "survival_core/ai_director.hpp"
#include "save_fields.hpp"

#include <cmath>

namespace survival_core {
namespace {
using namespace fields;

Value point(Vec2 p) { return Array{p.x, p.y}; }
Vec2 read_point(const Value& v, double extent) {
    const auto& a = v.as<Array>();
    check(a.size() == 2);
    const Vec2 p{a[0].number(), a[1].number()};
    check(std::abs(p.x) <= extent && std::abs(p.y) <= extent);
    return p;
}
int read_cell(const Value& v) {
    const double n = v.number();
    check(std::abs(n) <= 2000 && n == std::floor(n));
    return static_cast<int>(n);
}
} // namespace

std::string DirectorSave::save(const DirectorWorld& w) {
    Array clusters, agents, heat;
    for (const auto& [id, c] : w.clusters_)
        clusters.emplace_back(Object{{"id",id}, {"position",point(c.position)}, {"goal",point(c.goal)},
                                     {"count",c.count}, {"interest",c.interest}});
    for (const auto& [id, cooldown] : w.agents_)
        agents.emplace_back(Object{{"id",id.value}, {"cooldown",cooldown}});
    for (const auto& [cell, value] : w.heat_) heat.emplace_back(Array{cell.first, cell.second, value});
    return json::serialize(Object{{"schema_version",1}, {"active",w.active_}, {"extent",w.extent_},
        {"clusters",std::move(clusters)}, {"agents",std::move(agents)}, {"heat",std::move(heat)},
        {"next_cluster",w.next_cluster_}, {"next_agent",w.next_agent_}, {"initial",w.initial_},
        {"down",w.down_}, {"substep",w.substep_}, {"random",w.random_.state()}});
}

Result DirectorSave::load(std::string_view bytes, DirectorWorld& destination,
                          const Simulation& simulation, const CombatWorld& combat) {
    try {
        const auto root = json::parse(bytes);
        if (root.at("schema_version").uint() != 1) return {ErrorCode::UnsupportedVersion};
        check(root.as<Object>().size() == 12);
        DirectorWorld w;
        w.active_ = root.at("active").as<bool>();
        w.extent_ = root.at("extent").number();
        check(w.extent_ >= 0 && w.extent_ <= 100000);
        w.next_cluster_ = root.at("next_cluster").uint();
        w.next_agent_ = root.at("next_agent").uint();
        w.initial_ = small(root.at("initial"));
        w.down_ = small(root.at("down"));
        w.substep_ = small(root.at("substep"));
        w.random_ = SplitMix64(root.at("random").uint());
        check(w.next_agent_ >= DirectorWorld::first_agent && w.substep_ < 1000 / Simulation::step_ms);
        for (const auto& v : root.at("clusters").as<Array>()) {
            check(v.as<Object>().size() == 5);
            const Cluster c{read_point(v.at("position"), w.extent_), read_point(v.at("goal"), w.extent_),
                            small(v.at("count")), v.at("interest").number()};
            const auto id = v.at("id").uint();
            check(id && id < w.next_cluster_ && c.count && c.interest >= 0 && c.interest <= 1);
            check(w.clusters_.emplace(id, c).second);
        }
        for (const auto& v : root.at("agents").as<Array>()) {
            check(v.as<Object>().size() == 2);
            const AgentId id{v.at("id").uint()};
            check(id.value >= DirectorWorld::first_agent && id.value < w.next_agent_);
            check(simulation.agents().contains(id) && combat.patients().contains({id.value}));
            check(w.agents_.emplace(id, small(v.at("cooldown"))).second);
        }
        for (const auto& v : root.at("heat").as<Array>()) {
            const auto& a = v.as<Array>();
            check(a.size() == 3);
            const double value = a[2].number();
            check(value >= 0 && value <= DirectorWorld::max_heat);
            check(w.heat_.emplace(std::pair{read_cell(a[0]), read_cell(a[1])}, value).second);
        }
        check(w.agents_.size() <= DirectorWorld::max_active);
        check(w.active_ || (w.clusters_.empty() && w.agents_.empty()));
        check(std::uint64_t{w.alive()} + w.down_ == w.initial_); // Nobody appears or vanishes.
        destination = std::move(w);
        return {};
    } catch (const json::Error&) {
        return {ErrorCode::InvalidSave};
    }
}

} // namespace survival_core
