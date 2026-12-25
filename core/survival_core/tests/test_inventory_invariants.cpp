#include "check.hpp"
#include "survival_core/inventory.hpp"
#include "survival_core/json.hpp"

#include <algorithm>
#include <limits>
#include <set>

using namespace survival_core;
namespace {
constexpr ContainerId rig{1}, pack{2}, pouch{3}, ground{4}, trunk{5}, other{6};
constexpr ItemId bag{1}, purse{2}, food{3}, snack{4}, tool{5};

PhysicalInventory fixture() {
    using enum ContainerKind;
    return {
        {{"bag",{150,100}}, {"purse",{70,20}}, {"food",{10,5,true,10}}, {"tool",{200,120}}},
        {{rig,{PlayerRig,500,300,4}}, {pack,{Backpack,400,200,4}}, {pouch,{Pouch,300,160,2}},
         {ground,{WorldContainer,10000,10000,32}}, {trunk,{VehicleTrunk,1000,1000,8}},
         {other,{PlayerRig,600,500,5}}},
        {{bag,{"bag",rig,1,pack}}, {purse,{"purse",pack,1,pouch}},
         {food,{"food",pouch,7}}, {snack,{"food",ground,3}}, {tool,{"tool",ground}}},
        {}
    };
}

InventoryWorld make(PhysicalInventory data = fixture()) {
    InventoryWorld w;
    CHECK(InventoryWorld::create(std::move(data), w));
    return w;
}

template<class F>
void rejected(InventoryWorld& w, ErrorCode error, F operation) {
    auto before = w.view(0);
    auto next = w.next_item_id();
    auto n = w.ledger().size();
    CHECK(operation().error == error);
    CHECK(w.ledger().size() == n + 1);
    CHECK(w.ledger().back().id.value == n + 1);
    CHECK(w.ledger().back().outcome.error == error);
    CHECK(before.physical == w.view(100).physical);
    CHECK(before.loads == w.view(100).loads);
    CHECK(before.revision == w.revision());
    CHECK(next == w.next_item_id());
}

void logistics() {
    using enum ErrorCode;
    auto w = make();
    CHECK(w.view(0).loads.at(rig) == Load{290,155,1});
    CHECK(w.view(0).loads.at(pack) == Load{140,55,1});
    CHECK(w.view(0).loads.at(rig).movement_multiplier(300) == 1);
    auto heavy = w.view(0).loads.at(rig).movement_multiplier(100);
    CHECK(heavy > 0.75 && heavy < 1);

    rejected(w, Cycle, [&]{ return w.transfer_item(bag,rig,pack); });
    rejected(w, Cycle, [&]{ return w.transfer_item(bag,rig,pouch); });
    rejected(w, InvalidArgument, [&]{ return w.drop_to_world(bag,rig,trunk); });
    rejected(w, NotFound, [&]{ return w.transfer_item({99},rig,trunk); });
    rejected(w, InvalidStack, [&]{ return w.split_stack(food,0); });
    rejected(w, InvalidStack, [&]{ return w.split_stack(food,7); });
    rejected(w, InvalidStack, [&]{ return w.merge_stack(food,food); });
    rejected(w, InvalidStack, [&]{ return w.merge_stack(tool,food); });
    CHECK(w.split_stack(food,2));
    CHECK(w.view(0).physical.items.at({6}).count == 2);
    CHECK(w.view(0).physical.items.at(food).count == 5);
    rejected(w, Capacity, [&]{ return w.split_stack(food,1); });
    CHECK(w.merge_stack({6},food));
    CHECK(w.merge_stack(snack,food));
    CHECK(w.view(0).physical.items.at(food).count == 10);
    CHECK(!w.view(0).physical.items.contains(snack));

    auto data = fixture();
    data.items.at(snack).count = 4;
    w = make(data);
    rejected(w, InvalidStack, [&]{ return w.merge_stack(snack,food); });
    // The item fits the pouch and pack. Only the outer rig is too small.
    for (bool weight : {true,false}) {
        auto limited = fixture();
        if (weight) limited.containers.at(rig).max_weight_grams = 489;
        else limited.containers.at(rig).max_volume_ml = 274;
        w = make(limited);
        rejected(w, Capacity, [&]{ return w.transfer_item(tool,ground,pouch); });
        CHECK(w.transfer_item(food,pouch,rig));
        CHECK(w.view(0).loads.at(rig).weight_grams == 290);
        auto cargo = fixture();
        if (weight) cargo.containers.at(trunk).max_weight_grams = 289;
        else cargo.containers.at(trunk).max_volume_ml = 154;
        w = make(cargo);
        CHECK(w.equip_quick_slot(rig,1,food));
        rejected(w, Capacity, [&]{ return w.transfer_item(bag,rig,trunk); });
    }
    data = fixture();
    data.containers.at(rig).max_weight_grams = 290;
    w = make(data);
    rejected(w, Capacity, [&]{ return w.merge_stack(snack,food); });
    CHECK(w.transfer_item(food,pouch,rig)); // shared ancestor stays at capacity
    data.definitions.at("food").weight_grams = std::numeric_limits<Quantity>::max();
    CHECK(!InventoryWorld::create(data,w));
    data = fixture();
    data.items.at(tool).container_id = pack;
    CHECK(!InventoryWorld::create(data,w));
    data = fixture();
    data.items.emplace(ItemId{UINT64_MAX}, ItemInstance{"food",ground});
    w = make(data);
    rejected(w, Exhausted, [&]{ return w.split_stack(food,1); });
}

void projection_and_conflicts() {
    using enum ErrorCode;
    auto w = make();
    auto parity = [&] {
        auto empty = w.view(0), full = w.view(100);
        CHECK(empty.tablet_power_pct == 0 && full.tablet_power_pct == 100);
        CHECK(empty.physical == full.physical && empty.loads == full.loads);
        CHECK(empty.revision == full.revision);
        full.physical.items.clear();
        CHECK(w.view(0).physical == empty.physical);
    };
    parity();
    rejected(w, InvalidSlot, [&]{ return w.equip_quick_slot(rig,0,food); });
    rejected(w, InvalidSlot, [&]{ return w.equip_quick_slot(rig,5,food); });
    rejected(w, InvalidSlot, [&]{ return w.equip_quick_slot(other,1,food); });
    rejected(w, InvalidSlot, [&]{ return w.equip_quick_slot(rig,1,tool); });
    CHECK(w.equip_quick_slot(rig,1,food));
    parity();
    rejected(w, InvalidSlot, [&]{ return w.equip_quick_slot(rig,2,food); });
    CHECK(w.unequip_quick_slot(rig,1));
    CHECK(w.equip_quick_slot(rig,4,food));
    InventoryWorld equipped;
    CHECK(InventorySave::load(InventorySave::save(w),equipped));
    CHECK(equipped.view(0).physical == w.view(100).physical);
    CHECK(equipped.view(0).physical.quick_slots.at({rig,4}) == food);
    auto observed = w.view(0).revision;
    CHECK(w.submit(Transfer{bag,rig,trunk},observed));
    CHECK(w.view(0).physical.quick_slots.empty());
    rejected(w, Conflict, [&]{ return w.submit(Transfer{bag,rig,ground},observed); });
    rejected(w, Conflict, [&]{ return w.submit(Transfer{tool,ground,rig},observed); });
    rejected(w, Conflict, [&]{ return w.transfer_item(bag,rig,ground); });
    CHECK(w.transfer_item(bag,trunk,rig));
    CHECK(w.equip_quick_slot(rig,2,food));
    CHECK(w.drop_to_world(bag,rig,ground));
    parity();
    CHECK(w.view(0).loads.at(ground).weight_grams == 520);
    CHECK(w.view(0).physical.quick_slots.empty());
    CHECK(std::get<Drop>(w.ledger().back().command).item == bag);
    CHECK(w.split_stack(food,1));
    CHECK(w.merge_stack({6},food));
    auto bytes = InventorySave::save(w);
    InventoryWorld loaded;
    CHECK(InventorySave::load(bytes,loaded));
    CHECK(InventorySave::save(loaded) == bytes && loaded.next_item_id().value == 7);
    CHECK(loaded.transfer_item(bag,ground,rig));
    CHECK(loaded.ledger().back().id.value == w.ledger().size()+1);
}

void json_tests() {
    using namespace json;
    auto doc = parse(R"( { "z": [true, null, false, -0, -9223372036854775808, 18446744073709551615], "a":"\uD83C\uDF32\n\t\b\f\r\"\/\\\u0000" } )");
    const std::string expected = R"({"a":"🌲\n\t\b\f\r\"/\\\u0000","z":[true,null,false,0,-9223372036854775808,18446744073709551615]})";
    CHECK(serialize(doc) == expected);
    for (auto v : {0.1, -0.0, 1.0, 1e20, 1.2345678901234567,
                   std::numeric_limits<double>::denorm_min(), std::numeric_limits<double>::max()}) {
        auto text = serialize(v);
        CHECK(parse(text).as<double>() == v);
        CHECK(serialize(parse(text)) == text);
    }
    for (auto bad : {"", "[", " [1,]", "0 x", "+1", "00", "-01", "1.", "1e", "1e+", "1e999",
                     "18446744073709551616", "-9223372036854775809", "NaN", "truefalse",
                     "\"\n\"", "\"\xc0\x80\"", "\"\xed\xa0\x80\"", "\"\xf4\x90\x80\x80\"",
                     R"("\z")", R"("\uD800")", R"("\uDC00")", R"("\uD800\u0001")",
                     R"({"x":0,"\u0078":1})", R"({"x":1,})", R"({"a" 0})"}) {
        try { (void)parse(bad); CHECK(false); } catch (const Error&) {}
    }
    try { (void)serialize(std::numeric_limits<double>::infinity()); CHECK(false); }
    catch (const Error&) {}
    try { (void)parse(std::string(130,'[') + "0" + std::string(130,']')); CHECK(false); }
    catch (const Error&) {}
    CHECK(SplitMix64(0).next() == 0xe220a8397b1dcdafULL);
}

void migration_and_corruption() {
    auto w = make();
    auto original = InventorySave::save(w);
    auto old = json::parse(original).as<json::Object>();
    old["schema_version"] = 0;
    for (auto key : {"ledger","quick_slots","next_item_id"}) old.erase(key);
    InventoryWorld migrated;
    CHECK(InventorySave::load(json::serialize(old),migrated));
    CHECK(InventorySave::save(migrated) == original);
    old["schema_version"] = 2;
    CHECK(InventorySave::load(json::serialize(old),w).error == ErrorCode::UnsupportedVersion);
    CHECK(!InventorySave::load(original.substr(0, original.size()/2),w));
    auto broken = json::parse(original).as<json::Object>();
    auto& items = std::get<json::Array>(broken.at("items").data);
    auto& first = std::get<json::Object>(items.front().data);
    first["location"] = pouch.value;
    CHECK(!InventorySave::load(json::serialize(broken),w)); // disconnected cycle
    first["location"] = rig.value;
    items.push_back(items.front());
    CHECK(!InventorySave::load(json::serialize(broken),w));
    CHECK(InventorySave::save(w) == original);
}

// Independent oracle walks *up* from each item to check ownership, cycles and
// every ancestor's mass/volume. No reuse of the production graph traversal.
Quantity audit(const InventoryViewSnapshot& view) {
    const auto& state = view.physical;
    std::map<ContainerId,ContainerId> parents;
    std::map<ContainerId,Load> expected;
    for (const auto& entry : state.containers) expected.try_emplace(entry.first);
    for (const auto& [id, item] : state.items)
        if (item.container_id) CHECK(parents.emplace(*item.container_id,item.location).second);
    Quantity grams = 0;
    for (const auto& [id, item] : state.items) {
        const auto& def = state.definitions.at(item.definition);
        grams += def.weight_grams * item.count;
        auto at = item.location;
        ++expected.at(at).slots;
        std::set<ContainerId> visited;
        while (true) {
            CHECK(visited.insert(at).second);
            expected.at(at).weight_grams += def.weight_grams * item.count;
            expected.at(at).volume_ml += def.volume_ml * item.count;
            if (!parents.contains(at)) break;
            at = parents.at(at);
        }
    }
    CHECK(view.loads == expected);
    for (const auto& [id, load] : expected) {
        auto c = state.containers.at(id);
        CHECK(load.weight_grams <= c.max_weight_grams && load.volume_ml <= c.max_volume_ml);
        CHECK(load.slots <= c.max_slots);
    }
    return grams;
}

void randomized_transfers() {
    auto expected = fixture();
    for (Quantity i = 6; i <= 20; ++i)
        expected.items.emplace(ItemId{i},ItemInstance{"food",ground,i % 10 + 1});
    auto w = make(expected);
    auto mass = audit(w.view(0));
    SplitMix64 random(0x5eed);
    int completed = 0;
    while (completed < 1000) {
        CHECK(w.ledger().size() < 10000);
        ItemId id{1 + random.next() % expected.items.size()};
        ContainerId to{1 + random.next() % expected.containers.size()};
        auto& item = expected.items.at(id);
        auto result = w.transfer_item(id,item.location,to);
        if (result) {
            item.location = to;
            ++completed;
        } else CHECK(result.error == ErrorCode::Conflict || result.error == ErrorCode::Capacity ||
                     result.error == ErrorCode::Cycle);
        auto view = w.view(0);
        CHECK(view.physical == expected);
        CHECK(audit(view) == mass);
        CHECK(view.revision == static_cast<Quantity>(completed));
    }
    CHECK(w.ledger().size() > 1000);
    const auto baseline = InventorySave::save(w);
    for (int i = 0; i < 25; ++i) {
        InventoryWorld restored;
        CHECK(InventorySave::load(InventorySave::save(w),restored));
        CHECK(InventorySave::save(restored) == baseline);
        CHECK(restored.view(0).physical == expected);
        CHECK(audit(restored.view(100)) == mass);
        w = std::move(restored);
    }
    std::cout << completed << " randomized transfers, " << w.ledger().size() - completed
              << " randomized rejections, " << mass << " g conserved, 25 canonical reloads\n";
}
} // namespace

int main() {
    json_tests();
    logistics();
    projection_and_conflicts();
    migration_and_corruption();
    randomized_transfers();
}
