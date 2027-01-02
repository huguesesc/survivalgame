#include "survival_core/inventory.hpp"
#include "save_fields.hpp"
#include <algorithm>

namespace survival_core {
namespace {
using namespace fields;

Object encode(Transfer t) {
    return {{"op","transfer"}, {"item",t.item.value}, {"from",t.from.value}, {"to",t.to.value}};
}
Object encode(Drop d) {
    return {{"op","drop"}, {"item",d.item.value}, {"from",d.from.value}, {"world",d.world.value}};
}
Object encode(Split s) {
    return {{"op","split"}, {"item",s.item.value}, {"count",s.count}};
}
Object encode(Merge m) {
    return {{"op","merge"}, {"source",m.source.value}, {"target",m.target.value}};
}
Object encode(Equip e) {
    return {{"op","equip"}, {"rig",e.rig.value}, {"slot",e.slot}, {"item",e.item.value}};
}
Object encode(Unequip e) {
    return {{"op","unequip"}, {"rig",e.rig.value}, {"slot",e.slot}};
}

Object encode(ConsumeOne c) {
    return {{"op","consume_one"}, {"item",c.item.value}};
}
Object capacity(CargoCapacity c) {
    return {{"grams",c.grams}, {"ml",c.ml}, {"slots",c.slots}};
}
Object encode(RegisterCargo c) {
    return {{"op","register_cargo"}, {"vehicle",c.vehicle.value}, {"trunk",c.trunk.value}, {"cab",c.cab.value},
            {"trunk_capacity",capacity(c.trunk_capacity)}, {"cab_capacity",capacity(c.cab_capacity)}};
}
Object encode(const Exchange& e) {
    Array take, wear, give;
    for (const auto& t : e.take) take.emplace_back(Object{{"item",t.item.value}, {"count",t.count}});
    for (const auto& w : e.wear) wear.emplace_back(Object{{"item",w.item.value}, {"delta",w.delta}});
    for (const auto& g : e.give)
        give.emplace_back(Object{{"definition",g.definition}, {"count",g.count}, {"condition",g.condition}});
    return {{"op","exchange"}, {"to",e.to.value}, {"take",std::move(take)}, {"wear",std::move(wear)},
            {"give",std::move(give)}};
}
Exchange decode_exchange(const Value& v) {
    Exchange e{{v.at("to").uint()}};
    for (const auto& t : v.at("take").as<Array>()) e.take.push_back({{t.at("item").uint()}, t.at("count").uint()});
    for (const auto& w : v.at("wear").as<Array>()) e.wear.push_back({{w.at("item").uint()}, w.at("delta").number()});
    for (const auto& g : v.at("give").as<Array>())
        e.give.push_back({g.at("definition").as<std::string>(), g.at("count").uint(), g.at("condition").number()});
    return e;
}
CargoCapacity decode_capacity(const Value& v) {
    return {v.at("grams").uint(), v.at("ml").uint(), v.at("slots").uint()};
}

InventoryCommand decode(const Value& v) {
    auto n = [&](const char* key) { return v.at(key).uint(); };
    const auto& op = v.at("op").as<std::string>();
    if (op == "transfer") return Transfer{{n("item")}, {n("from")}, {n("to")}};
    if (op == "drop") return Drop{{n("item")}, {n("from")}, {n("world")}};
    if (op == "split") return Split{{n("item")}, n("count")};
    if (op == "merge") return Merge{{n("source")}, {n("target")}};
    if (op == "equip") return Equip{{n("rig")}, small(v.at("slot")), {n("item")}};
    if (op == "unequip") return Unequip{{n("rig")}, small(v.at("slot"))};
    if (op == "consume_one") return ConsumeOne{{n("item")}};
    if (op == "register_cargo") return RegisterCargo{{n("vehicle")}, {n("trunk")}, {n("cab")},
        decode_capacity(v.at("trunk_capacity")), decode_capacity(v.at("cab_capacity"))};
    if (op == "exchange") return decode_exchange(v);
    throw json::Error("unknown inventory command");
}

// V0 stores just definitions, containers and items. Bootstrap a new audit epoch.
void migrate_v0(Value& root) {
    auto& object = std::get<Object>(root.data);
    check(object.size() == 4);
    Quantity highest = 0;
    for (const auto& item : root.at("items").as<Array>())
        highest = std::max(highest, item.at("id").uint());
    object["next_item_id"] = highest + 1;
    object["quick_slots"] = Array{};
    object["ledger"] = Array{};
    object["schema_version"] = 1;
}
} // namespace

std::string InventorySave::save(const InventoryWorld& world) {
    const auto& state = world.state_;
    Object defs;
    for (const auto& [key, d] : state.definitions)
        defs[key] = Object{{"weight_grams",d.weight_grams}, {"volume_ml",d.volume_ml},
                           {"stackable",d.stackable}, {"max_stack",d.max_stack}};
    Array containers, items, slots, ledger;
    for (const auto& [id, c] : state.containers) {
        Object record{{"id",id.value}, {"kind",code(c.kind)},
            {"max_weight_grams",c.max_weight_grams}, {"max_volume_ml",c.max_volume_ml},
            {"max_slots",c.max_slots}};
        if (c.vehicle) record["vehicle"] = c.vehicle.value;
        containers.emplace_back(std::move(record));
    }
    for (const auto& [id, i] : state.items) {
        Object record{{"id",id.value}, {"definition",i.definition},
            {"location",i.location.value}, {"count",i.count}, {"spoilage",i.spoilage},
            {"container_id",i.container_id ? Value(i.container_id->value) : Value(nullptr)}};
        if (i.condition != 1) record["condition"] = i.condition; // Absent in older saves.
        items.emplace_back(std::move(record));
    }
    for (const auto& [key, item] : state.quick_slots)
        slots.emplace_back(Object{{"rig",key.first.value}, {"slot",key.second}, {"item",item.value}});
    for (const auto& t : world.ledger_)
        ledger.emplace_back(Object{{"id",t.id.value}, {"expected_revision",t.expected_revision},
            {"command",std::visit([](const auto& c) { return encode(c); }, t.command)},
            {"outcome",code(t.outcome.error)}});
    return json::serialize(Object{{"schema_version",1}, {"definitions",std::move(defs)},
        {"containers",std::move(containers)}, {"items",std::move(items)},
        {"quick_slots",std::move(slots)}, {"next_item_id",world.next_.value},
        {"ledger",std::move(ledger)}});
}

Result InventorySave::load(std::string_view bytes, InventoryWorld& destination) {
    try {
        auto root = json::parse(bytes);
        auto version = root.at("schema_version").uint();
        if (version == 0) migrate_v0(root);
        else if (version != 1) return {ErrorCode::UnsupportedVersion};

        PhysicalInventory initial;
        for (const auto& [key, v] : root.at("definitions").as<Object>())
            initial.definitions.emplace(key, ItemDefinition{v.at("weight_grams").uint(),
                v.at("volume_ml").uint(), v.at("stackable").as<bool>(), v.at("max_stack").uint()});
        for (const auto& v : root.at("containers").as<Array>()) {
            Container c{enumeration(v.at("kind"), ContainerKind::VehicleCab),
                        v.at("max_weight_grams").uint(), v.at("max_volume_ml").uint(),
                        v.at("max_slots").uint()};
            if (v.as<Object>().contains("vehicle")) {
                c.vehicle = EntityId{v.at("vehicle").uint()};
                check(bool(c.vehicle));
            }
            check(initial.containers.emplace(ContainerId{v.at("id").uint()}, c).second);
        }
        for (const auto& v : root.at("items").as<Array>()) {
            ItemInstance item{v.at("definition").as<std::string>(),
                              {v.at("location").uint()}, v.at("count").uint()};
            if (v.as<Object>().contains("spoilage")) item.spoilage = v.at("spoilage").number();
            if (v.as<Object>().contains("condition")) item.condition = v.at("condition").number();
            const auto& nested = v.at("container_id");
            if (!nested.is_null()) item.container_id = ContainerId{nested.uint()};
            check(initial.items.emplace(ItemId{v.at("id").uint()}, std::move(item)).second);
        }
        for (const auto& v : root.at("quick_slots").as<Array>()) {
            auto key = std::pair{ContainerId{v.at("rig").uint()}, small(v.at("slot"))};
            check(initial.quick_slots.emplace(key, ItemId{v.at("item").uint()}).second);
        }
        InventoryWorld candidate;
        check(bool(InventoryWorld::create(std::move(initial), candidate)));
        ItemId next{root.at("next_item_id").uint()};
        check(!next || (candidate.next_ && next >= candidate.next_));
        candidate.next_ = next;
        for (const auto& v : root.at("ledger").as<Array>()) {
            InventoryTransaction t{{v.at("id").uint()}, v.at("expected_revision").uint(),
                decode(v.at("command")), {enumeration(v.at("outcome"), ErrorCode::Exhausted)}};
            check(t.id.value == candidate.ledger_.size() + 1);
            if (t.expected_revision != candidate.revision_)
                check(t.outcome.error == ErrorCode::Conflict);
            if (t.outcome) ++candidate.revision_;
            candidate.ledger_.push_back(t);
        }
        destination = std::move(candidate);
        return {};
    } catch (const json::Error&) {
        return {ErrorCode::InvalidSave};
    }
}

} // namespace survival_core
