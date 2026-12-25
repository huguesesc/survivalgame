#include "SurvivalSimulationSubsystem.h"
#include "CollisionQueryParams.h"
#include "Engine/HitResult.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "HAL/FileManager.h"
#include "Misc/Paths.h"
#include "SurvivalGameModule.h"
#include "SurvivalInteractable.h"
#include "survival_persistence/atomic_save.hpp"

namespace sc = survival_core;

namespace
{
std::filesystem::path SlotPath()
{
    const FString Directory = FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir() / TEXT("SaveGames"));
    IFileManager::Get().MakeDirectory(*Directory, true);
    return std::filesystem::path(*(Directory / TEXT("slice.json")));
}
}

bool USurvivalSimulationSubsystem::DoesSupportWorldType(const EWorldType::Type WorldType) const
{
    return WorldType == EWorldType::Game || WorldType == EWorldType::PIE;
}

void USurvivalSimulationSubsystem::OnWorldBeginPlay(UWorld& InWorld)
{
    Super::OnWorldBeginPlay(InWorld);
    // shortcut: seeds actors loaded at begin play only, add late registration before using World Partition streaming
    sc::SliceSeed Seed = sc::starter_seed();
    for (TActorIterator<AActor> It(&InWorld); It; ++It)
    {
        const auto* Component = It->FindComponentByClass<USurvivalInteractableComponent>();
        if (!Component) continue;
        if (Interactables.Contains(Component->CoreId().value))
            UE_LOG(LogSurvival, Error, TEXT("Duplicate StableId %lld on %s"), Component->StableId, *It->GetName());
        Interactables.Add(Component->CoreId().value, *It);
        Seed.placements.push_back(Component->ToPlacement());
    }
    const auto Path = SlotPath();
    sc::PersistenceHooks Hooks;
    Hooks.save = [Path](sc::Session& Live) { return survival_persistence::save(Path, Live); };
    Hooks.load = [Path](std::unique_ptr<sc::Session>& Out) { return survival_persistence::load(Path, Out); };
    if (const auto Result = sc::SliceCoordinator::create(std::move(Seed), std::move(Hooks), Coordinator); !Result)
        UE_LOG(LogSurvival, Error, TEXT("Session setup failed with core error %d. Check StableId and shelter links."),
               static_cast<int32>(Result.error));
}

void USurvivalSimulationSubsystem::Deinitialize()
{
    Coordinator.reset();
    Interactables.Empty();
    Super::Deinitialize();
}

void USurvivalSimulationSubsystem::Tick(float DeltaTime)
{
    Super::Tick(DeltaTime);
    auto* Live = Slice();
    if (!Live) return;
    const auto Report = Live->advance(DeltaTime);
    if (!Report.result)
        UE_LOG(LogSurvival, Error, TEXT("Simulation step failed with core error %d"), static_cast<int32>(Report.result.error));
    if (Report.dropped_seconds > 0)
        UE_LOG(LogSurvival, Warning, TEXT("Dropped %.2f s of simulation after a hitch"), Report.dropped_seconds);
}

TStatId USurvivalSimulationSubsystem::GetStatId() const
{
    RETURN_QUICK_DECLARE_CYCLE_STAT(USurvivalSimulationSubsystem, STATGROUP_Tickables);
}

sc::SliceCoordinator* USurvivalSimulationSubsystem::Slice() const
{
    return IsInGameThread() ? Coordinator.get() : nullptr;
}

bool USurvivalSimulationSubsystem::SaveSnapshot()
{
    auto* Live = Slice();
    return Live && Live->save();
}

bool USurvivalSimulationSubsystem::LoadSnapshot()
{
    auto* Live = Slice();
    if (!Live) return false;
    if (const auto Result = Live->load(); !Result)
    {
        UE_LOG(LogSurvival, Warning, TEXT("Load failed with core error %d. The live session is unchanged."),
               static_cast<int32>(Result.error));
        return false;
    }
    OnSessionRestored.Broadcast();
    return true;
}

void USurvivalSimulationSubsystem::SetTabletPower(int32 Percent)
{
    if (auto* Live = Slice()) Live->set_tablet_power(static_cast<unsigned>(FMath::Max(0, Percent)));
}

AActor* USurvivalSimulationSubsystem::FindInteractable(sc::EntityId Id) const
{
    const auto* Found = Interactables.Find(Id.value);
    return Found ? Found->Get() : nullptr;
}

FVector USurvivalSimulationSubsystem::GroundAt(sc::Vec2 Position, double ReferenceZ) const
{
    const FVector2D Flat = SurvivalUnits::ToUnreal(Position);
    FHitResult Ground;
    const bool bFound = GetWorldRef().LineTraceSingleByObjectType(
        Ground, FVector(Flat, ReferenceZ + 150), FVector(Flat, ReferenceZ - 5000),
        FCollisionObjectQueryParams(ECC_WorldStatic));
    return FVector(Flat, bFound ? Ground.ImpactPoint.Z : ReferenceZ);
}
