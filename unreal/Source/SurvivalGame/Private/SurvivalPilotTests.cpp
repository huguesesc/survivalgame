#include "SurvivalPilotRules.h"

#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"

namespace SurvivalPilot
{
static bool PilotScenario()
{
    auto Seed = NewSeed();
    constexpr const char* Kinds[] = {"weapon","medical","food","ammo","water"};
    for (unsigned I=0; I<45; ++I)
    {
        sc::Placement Box;
        Box.id = {10000+I};
        Stock(Seed,Box,Kinds[I%5]);
        Seed.placements.push_back(Box);
    }
    sc::Placement Site;
    Site.id = {11000};
    Site.kind = sc::InteractableKind::ShelterPower;
    Site.shelter.grid.workshop = true;
    Site.shelter.grid.solar_w = 500;
    Site.shelter.grid.capacity_wh = 1000;
    Seed.placements.push_back(Site);
    for (unsigned I=0; I<2; ++I)
    {
        sc::Placement Bench;
        Bench.id = {11100+I};
        Bench.site = Site.id;
        Bench.kind = sc::InteractableKind::Workbench;
        Seed.placements.push_back(Bench);
    }
    for (unsigned I=0; I<3; ++I)
    {
        sc::Placement Station;
        Station.id = {11200+I};
        Station.kind = sc::InteractableKind::WaterStation;
        Stock(Seed,Station,"");
        Seed.placements.push_back(Station);
    }
    std::vector<sc::EntityId> Patients;
    for (unsigned I=0; I<30; ++I) Patients.push_back({(1ULL<<36)+I});
    std::unique_ptr<sc::Session> Pending;
    if (!Initialize(Seed,Patients,Pending)) return false;
    auto& Session = *Pending;
    sc::PersistenceHooks Hooks;
    Hooks.load = [&Pending](std::unique_ptr<sc::Session>& Out)
    {
        Out = std::move(Pending);
        return sc::Result{};
    };
    std::unique_ptr<sc::SliceCoordinator> Live;
    if (!sc::SliceCoordinator::create(std::move(Seed),Hooks,Live) || !Live->load()) return false;
    const auto Press = [&](sc::Action Action)
    {
        const auto Result = Live->button(sc::InputDevice::KeyboardMouse,Action,true);
        return Live->button(sc::InputDevice::KeyboardMouse,Action,false) && Result;
    };
    if (Live->weapon().rounds != 12 || !Live->set_aim(Patients.front(),20,sc::BodyZone::Head) ||
        !Press(sc::Action::PrimaryAction) || !Cleared(Session,Patients.front()) || !Live->set_aim({},0)) return false;
    for (int I=0; I<11; ++I) if (!Press(sc::Action::PrimaryAction)) return false;
    if (Press(sc::Action::PrimaryAction) || !Press(sc::Action::Reload) || Press(sc::Action::PrimaryAction)) return false;
    for (int I=0; I<60; ++I) if (!Session.tick()) return false;
    if (Live->weapon().rounds != 12 || !Live->weapon().state.chambered) return false;

    for (unsigned I=0; I<5; ++I)
    {
        const auto Box = sc::container_for({10000+I});
        FContents Found;
        if (!TakeCase(Session,Box,Found) || Found.empty() || TakeCase(Session,Box,Found)) return false;
    }
    if (!Refill(Session,sc::container_for({11200})) || Live->weapon().rounds != 15 ||
        !Press(sc::Action::PrimaryAction) || !Repair(Session,Live->weapon().weapon) || !Craft(Session)) return false;
    bool Kit = false;
    if (!Injure(Session,true,16) || !Heal(Session,Kit) || Health(Session)!=100 || Kit) return false;
    for (int I=0; I<4; ++I) if (!Injure(Session,true,16)) return false;
    if (!Heal(Session,Kit) || !Kit || sc::health_readout(Session,sc::slice_player).bleeding) return false;
    for (int I=0; I<7; ++I) if (!Injure(Session,false,16)) return false;
    if (Health(Session)!=0 || !Revive(Session) || Health(Session)!=100 || !Cleared(Session,Patients.front())) return false;
    if (Session.inventory.load(sc::container_for({10000}))->slots) return false;
    for (int I=0; I<12000; ++I) if (!Session.tick()) return false;
    const auto& Vitals = Session.physiology.inspect();
    if (Session.simulation.clock().hour() < 19 || Vitals.hunger < .4 || Vitals.thirst < .6) return false;
    for (const auto* Name : {"water","cooked_food"})
    {
        const auto Supply = sc::find_supply(Session.inventory.physical(),sc::slice_rig,Name);
        if (!Live->use_item(Supply,Session.inventory.revision())) return false;
    }
    return Vitals.hunger < .1 && Vitals.thirst < .2;
}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSurvivalPilotSunTest, "Survival.Pilot.AfternoonSun",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FSurvivalPilotSunTest::RunTest(const FString&)
{
    for (double Hour=16.25; Hour<=17.5; Hour+=.25)
    {
        const double Pitch = SurvivalPilot::SunPitch(Hour);
        TestTrue(TEXT("Late afternoon sun stays at 22-25 degrees"),Pitch >= 22 && Pitch <= 25);
    }
    for (double Hour=12; Hour<23.75; Hour+=.25)
        TestTrue(TEXT("The sun only sinks after noon"),SurvivalPilot::SunPitch(Hour+.25) < SurvivalPilot::SunPitch(Hour));
    return TestTrue(TEXT("Night has fallen by the dusk notice"),SurvivalPilot::SunPitch(19.5) < -6);
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSurvivalPilotTest, "Survival.Pilot.TenMinuteRules",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FSurvivalPilotTest::RunTest(const FString&)
{
    return TestTrue(TEXT("Pilot loadout, combat, scavenging, recovery and time"),SurvivalPilot::PilotScenario());
}
#endif
