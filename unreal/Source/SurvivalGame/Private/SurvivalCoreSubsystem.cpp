#include "SurvivalCoreSubsystem.h"
#include "InventoryViewModel.h"

namespace sc = survival_core;

struct FSurvivalSession
{
    sc::InventoryWorld Inventory;
    sc::Simulation Simulation;
    sc::CombatWorld Combat;
    sc::VehicleWorld Fleet{Inventory};
    sc::InputRouter Input;
};

namespace
{
constexpr sc::Result Unavailable{sc::ErrorCode::Conflict};
}

void USurvivalCoreSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
    Super::Initialize(Collection);
    const auto Result = StartSession({});
    checkf(Result, TEXT("Failed to initialize the empty solo session"));
}

void USurvivalCoreSubsystem::Deinitialize()
{
    Session.Reset();
    Super::Deinitialize();
}

bool USurvivalCoreSubsystem::IsReady() const
{
    // Reject off-thread calls even in builds without check() assertions.
    return IsInGameThread() && Session.IsValid();
}

sc::Result USurvivalCoreSubsystem::StartSession(sc::PhysicalInventory Initial)
{
    if (!IsInGameThread()) return Unavailable;
    auto Candidate = MakeShared<FSurvivalSession>();
    auto Result = sc::InventoryWorld::create(std::move(Initial), Candidate->Inventory);
    if (!Result) return Result;
    if (Candidate->Inventory.vehicle_count()) return {sc::ErrorCode::InvalidArgument};
    Session = MoveTemp(Candidate);
    return {};
}

sc::Result USurvivalCoreSubsystem::Submit(sc::InventoryCommand Command, uint64 ObservedRevision)
{
    if (!IsReady()) return Unavailable;
    // Only VehicleWorld can register matching fleet and inventory entries.
    if (std::holds_alternative<sc::RegisterCargo>(Command)) return {sc::ErrorCode::InvalidArgument};
    return Session->Inventory.submit(std::move(Command), ObservedRevision);
}

sc::Result USurvivalCoreSubsystem::Advance(double Seconds)
{
    if (!IsReady()) return Unavailable;
    auto Result = Session->Simulation.tick(Seconds);
    if (!Result) return Result;
    return Session->Combat.tick_seconds(Seconds);
}

sc::Result USurvivalCoreSubsystem::SetActor(sc::Actor Actor)
{
    return IsReady() ? Session->Simulation.set_actor(Actor) : Unavailable;
}

sc::Result USurvivalCoreSubsystem::AddPatient(sc::EntityId Patient)
{
    return IsReady() ? Session->Combat.add_patient(Patient) : Unavailable;
}

sc::Result USurvivalCoreSubsystem::Wound(sc::EntityId Patient, sc::BodyZone Zone, sc::Projectile Shot)
{
    return IsReady() ? Session->Combat.wound(Patient, Zone, Shot) : Unavailable;
}

sc::Result USurvivalCoreSubsystem::Treat(sc::Treat Command)
{
    return IsReady() ? Session->Combat.treat(Command, Session->Inventory) : Unavailable;
}

sc::Result USurvivalCoreSubsystem::AddVehicle(sc::EntityId Id, sc::Vehicle Vehicle)
{
    return IsReady() ? Session->Fleet.add_vehicle(Id, Vehicle) : Unavailable;
}

sc::Result USurvivalCoreSubsystem::DriveStep(sc::EntityId Id, double SpeedMps, double HeadingRadians)
{
    return IsReady() ? Session->Fleet.drive_step(Id, SpeedMps, HeadingRadians, Session->Simulation) : Unavailable;
}

sc::Result USurvivalCoreSubsystem::Refuel(sc::EntityId Id, sc::ItemId Fuel, uint64 ObservedRevision)
{
    return IsReady() ? Session->Fleet.refuel(Id, Fuel, ObservedRevision) : Unavailable;
}

UInventoryViewModel* USurvivalCoreSubsystem::InventoryView(int32 TabletPowerPct)
{
    if (!IsReady()) return nullptr;
    auto* View = NewObject<UInventoryViewModel>(this);
    View->Project(Session->Inventory.view(FMath::Clamp(TabletPowerPct, 0, 100)));
    return View;
}

double USurvivalCoreSubsystem::MovementMultiplier(sc::ContainerId Rig, uint64 ComfortableGrams) const
{
    if (!IsReady()) return 1.0;
    const auto Load = Session->Inventory.load(Rig);
    return Load ? Load->movement_multiplier(ComfortableGrams) : 1.0;
}

sc::ActionEvent USurvivalCoreSubsystem::RouteButton(sc::InputDevice Device, sc::Action Action, bool bPressed)
{
    if (!IsReady()) return {Action, 0.0};
    return Session->Input.button(Device, Action, bPressed);
}

FVector2D USurvivalCoreSubsystem::RouteAxes(sc::InputDevice Device, bool bLook, FVector2D Value)
{
    if (!IsReady()) return FVector2D::ZeroVector;
    const auto Pair = Session->Input.axes(Device, bLook, Value.X, Value.Y);
    return FVector2D(Pair[0].value, Pair[1].value);
}

std::optional<sc::ContextHint> USurvivalCoreSubsystem::Prompt(
    std::optional<sc::ActionEvent> Explicit, std::optional<sc::Action> Suggestion) const
{
    if (!IsReady()) return std::nullopt;
    return Session->Input.prompt(Explicit, Suggestion);
}

bool USurvivalCoreSubsystem::Capture(FSurvivalSave& OutSave) const
{
    if (!IsReady()) return false;
    OutSave = {sc::InventorySave::save(Session->Inventory),
               sc::SimulationSave::save(Session->Simulation),
               sc::CombatSave::save(Session->Combat, Session->Inventory),
               sc::VehicleSave::save(Session->Fleet)};
    return true;
}

sc::Result USurvivalCoreSubsystem::Restore(const FSurvivalSave& Save)
{
    if (!IsReady()) return Unavailable;
    auto Candidate = MakeShared<FSurvivalSession>();
    auto Result = sc::InventorySave::load(Save.Inventory, Candidate->Inventory);
    if (!Result) return Result;
    Result = sc::SimulationSave::load(Save.Simulation, Candidate->Simulation);
    if (!Result) return Result;
    Result = sc::CombatSave::load(Save.Combat, Candidate->Combat, Candidate->Inventory);
    if (!Result) return Result;
    Result = sc::VehicleSave::load(Save.Vehicles, Candidate->Fleet);
    if (!Result) return Result;
    Session = MoveTemp(Candidate);
    return {};
}
