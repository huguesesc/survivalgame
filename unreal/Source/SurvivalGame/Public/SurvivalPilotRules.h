#pragma once

// Host commands over the same physical inventory, patients and clock as the coordinator.
// Kept engine independent so the pilot loadout and transactions can run headlessly.
#include "survival_core/slice.hpp"
#include "survival_core/json.hpp"
#include <algorithm>
#include <numbers>

namespace SurvivalPilot
{
namespace sc = survival_core;

// Degrees above the horizon for the rendered sun. The equinox arc is too low for a bright
// late afternoon, so hold 22-25 degrees from 16:15 to 17:30 and rejoin the arc after sunset.
// Presentation only. Stealth and solar panels keep the core's own sun.
inline double SunPitch(double Hour)
{
    const auto Ramp = [Hour](double From, double To) { return std::clamp((Hour-From)/(To-From), 0., 1.); };
    return sc::solar_elevation(Hour)*180/std::numbers::pi + 4*Ramp(14,16) + 12.85*Ramp(16,17.5) - 16.85*Ramp(17.5,19.25);
}

inline sc::SliceSeed NewSeed()
{
    auto Seed = sc::starter_seed();
    auto& Gear = Seed.inventory;
    Gear.containers.at(sc::slice_rig).max_slots = 24;
    Gear.items.at({3}).count = 12;
    Gear.items[{7}] = {"ammo", {3}, 12};
    Gear.definitions["medkit"] = {320, 450, true, 6};
    Gear.items[{8}] = {"cloth", {2}, 2};
    Seed.medical.recovery = sc::RecoveryPolicy::RestWhenFedAndTreated;
    return Seed;
}

inline void Stock(sc::SliceSeed& Seed, sc::Placement& Place, std::string_view Kind)
{
    if (Place.kind == sc::InteractableKind::LootContainer || Place.kind == sc::InteractableKind::WaterStation ||
        Place.kind == sc::InteractableKind::Workbench) Place.reach_m = 3.2;
    if (Place.kind == sc::InteractableKind::WaterStation)
    {
        if (Place.stock.empty()) Place.stock = {{"water", 60}};
        return;
    }
    if (Place.kind != sc::InteractableKind::LootContainer || !Place.stock.empty() || Place.site) return;
    if (Kind == "weapon")
    {
        // A firearm is a real nested pouch. A plain stock entry cannot hold rounds.
        auto& Gear = Seed.inventory;
        const sc::ContainerId Magazine = sc::container_for(Place.id, 1);
        Gear.containers[Magazine] = sc::weapon_container;
        const auto Next = Gear.items.rbegin()->first.value + 1;
        Gear.items[{Next}] = {"carbine", sc::storage_of(Place), 1, Magazine};
        Gear.items[{Next + 1}] = {"ammo_556x45", Magazine, 15};
        Gear.items[{Next + 2}] = {"red_dot", Magazine, 1};
    }
    else if (Kind == "medical") Place.stock = {{"medkit", 1}, {"bandage", 2}, {"cloth", 2}};
    else if (Kind == "water") Place.stock = {{"water", 2}};
    else if (Kind == "ammo") Place.stock = {{"ammo", 12}, {"ammo_556x45", 15}};
    else Place.stock = {{"cooked_food", 2}, {"cloth", 1}};
}

inline sc::Result Initialize(sc::SliceSeed Seed, const std::vector<sc::EntityId>& Enemies,
                             std::unique_ptr<sc::Session>& Out, double Hour = 9.5)
{
    if (auto R = sc::build_session(std::move(Seed), Out); !R) return R;
    for (auto Id : Enemies)
        if (auto R = Out->combat.add_patient(Id); !R) return R;
    if (auto R = Out->simulation.configure_clock(24, Hour); !R) return R;
    return Out->weather.start(17, sc::WeatherState::Clear, Out->simulation);
}

inline bool Cleared(const sc::Session& Session, sc::EntityId Id)
{
    const auto& Patients = Session.combat.patients();
    const auto It = Patients.find(Id);
    if (It == Patients.end()) return false;
    const auto& State = It->second;
    return sc::downed(State) || State.zones[0].trauma >= 55 || State.zones[1].trauma >= 95;
}

inline double Health(const sc::Session& Session)
{
    const auto& State = Session.combat.patients().at(sc::slice_player);
    return sc::downed(State) ? 0 : std::min(100 - State.zones[1].trauma, State.blood_volume);
}

inline sc::Result Injure(sc::Session& Session, bool Bleed, double Damage)
{
    // One torso dressing must always be enough to stem a fresh bleed.
    const auto& Chest = Session.combat.patients().at(sc::slice_player).zones[1];
    const auto Source = Bleed && Chest.bleeding_per_second == 0 ? sc::WoundSource::Claw : sc::WoundSource::Blunt;
    return sc::wound_actor(Session.combat, Session.inventory, sc::slice_player, sc::BodyZone::Torso,
                           {35, Damage}, Source);
}

inline sc::Result Heal(sc::Session& Session, bool& UsedKit)
{
    auto& Inv = Session.inventory;
    const auto Bandage = sc::find_supply(Inv.physical(), sc::slice_rig, "bandage");
    const auto Kit = sc::find_supply(Inv.physical(), sc::slice_rig, "medkit");
    const double Hp = Health(Session);
    if (Hp <= 0 || Hp >= 100) return {sc::ErrorCode::Conflict};
    UsedKit = Kit && (Hp < 55 || !Bandage);
    const bool Bleeding = sc::health_readout(Session, sc::slice_player).bleeding;
    if (Bleeding)
    {
        if (UsedKit)
        {
            sc::Exchange Open{sc::slice_rig, {{Kit, 1}}, {}, {{"bandage", 1}}};
            if (auto R = Inv.submit(Open, Inv.revision()); !R) return R;
        }
        const auto Dressing = sc::find_supply(Inv.physical(), sc::slice_rig, "bandage");
        if (!Dressing) return {sc::ErrorCode::NotFound};
        if (auto R = Session.combat.treat({sc::slice_player, sc::BodyZone::Torso, sc::Treatment::Bandage,
                                           Dressing, Inv.revision()}, Inv); !R) return R;
    }
    else if (auto R = Inv.consume_one(UsedKit ? Kit : Bandage, UsedKit ? "medkit" : "bandage", Inv.revision()); !R)
        return R;
    // Pilot tuning: credit recovery immediately, without advancing weather or the clock.
    return Session.combat.recover(sc::slice_player, {UsedKit ? 1.0 : 0.6, true, true, 1});
}

inline sc::Result Craft(sc::Session& Session)
{
    auto& Inv = Session.inventory;
    sc::Exchange Job{sc::slice_rig};
    sc::Quantity Left = 2;
    for (const auto& [Id, Item] : Inv.physical().items)
    {
        if (Item.definition != "cloth" || !sc::contains(Inv.physical(), sc::slice_rig, Item.location)) continue;
        const auto Take = std::min(Left, Item.count);
        Job.take.push_back({Id, Take});
        Left -= Take;
        if (!Left) break;
    }
    if (Left) return {sc::ErrorCode::NotFound};
    Job.give.push_back({"bandage", 1});
    return Inv.submit(Job, Inv.revision());
}

inline sc::Result Repair(sc::Session& Session, sc::ItemId Weapon)
{
    if (!Weapon || Session.weapons.handling()) return {sc::ErrorCode::Conflict};
    auto& Inv = Session.inventory;
    sc::Exchange Service{sc::slice_rig, {}, {{Weapon, 1}}};
    if (auto R = Inv.submit(Service, Inv.revision()); !R) return R;
    Session.weapons.cleaned(Weapon);
    return {};
}

inline sc::Result Refill(sc::Session& Session, sc::ContainerId From)
{
    auto& Inv = Session.inventory;
    const auto Water = sc::find_supply(Inv.physical(), From, "water");
    if (!Water) return {sc::ErrorCode::Exhausted};
    return Inv.submit(sc::Exchange{sc::slice_rig, {{Water, 1}}, {}, {{"water", 1}}}, Inv.revision());
}

using FContents = std::map<std::string, sc::Quantity>;
inline sc::Result TakeCase(sc::Session& Session, sc::ContainerId From, FContents& Taken)
{
    auto& Inv = Session.inventory;
    sc::Exchange Move{sc::slice_rig};
    for (const auto& [Id, Item] : Inv.physical().items)
    {
        if (Item.location != From) continue;
        if (Item.container_id)
        {
            if (Item.definition != "carbine" || Session.weapons.handling()) return {sc::ErrorCode::Conflict};
            // Inventory transactions replace the item map. Keep a value across publication.
            const auto Gun = Id;
            if (auto R = Inv.transfer_item(Gun, From, sc::slice_rig); !R) return R;
            Taken["carbine"] = 1;
            return Inv.equip_quick_slot(sc::slice_rig, 1, Gun);
        }
        Taken[Item.definition] += Item.count;
        Move.take.push_back({Id, Item.count});
        Move.give.push_back({Item.definition, Item.count, Item.condition});
    }
    if (Move.take.empty()) return {sc::ErrorCode::Exhausted};
    return Inv.submit(std::move(Move), Inv.revision());
}

// Replace only the player records using the core's validated codecs. Other patients,
// breached doors, elapsed time, weapon wear and searched cases survive respawn.
inline bool Revive(sc::Session& Session)
{
    auto& Inv = Session.inventory;
    sc::CombatWorld Fresh;
    if (!Fresh.add_patient(sc::slice_player)) return false;
    namespace Json = sc::json;
    auto Records = Json::parse(sc::CombatSave::save(Session.combat, Inv)).as<Json::Object>();
    auto People = Records.at("patients").as<Json::Array>();
    const auto Healthy = Json::parse(sc::CombatSave::save(Fresh, Inv));
    for (auto& Person : People)
        if (Person.at("id").uint() == sc::slice_player.value)
            Person = Healthy.at("patients").as<Json::Array>().front();
    Records["patients"] = std::move(People);
    sc::PhysiologyWorld Rested(Inv);
    Session.weapons.cancel();
    return sc::CombatSave::load(Json::serialize(Records), Session.combat, Inv) &&
           sc::PhysiologySave::load(sc::PhysiologySave::save(Rested), Session.physiology);
}
}
