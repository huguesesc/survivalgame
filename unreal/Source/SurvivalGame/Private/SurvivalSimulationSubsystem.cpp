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
std::filesystem::path SlotPath(bool bStandalone)
{
    const FString Directory = FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir() / TEXT("SaveGames"));
    IFileManager::Get().MakeDirectory(*Directory, true);
    return std::filesystem::path(*(Directory / (bStandalone ? TEXT("slice.json") : TEXT("coop-trial.json"))));
}
}

bool USurvivalSimulationSubsystem::DoesSupportWorldType(const EWorldType::Type WorldType) const
{
    return WorldType == EWorldType::Game || WorldType == EWorldType::PIE;
}

void USurvivalSimulationSubsystem::OnWorldBeginPlay(UWorld& InWorld)
{
    Super::OnWorldBeginPlay(InWorld);
    if (InWorld.GetNetMode() == NM_Client) return;
    // shortcut: seeds actors loaded at begin play only, add late registration before using World Partition streaming
    sc::SliceSeed Seed = sc::starter_seed();
    Seed.weather_seed = 17;
    // Trial guest slots only on server worlds. Standalone inventory stays unchanged.
    if (InWorld.GetNetMode() != NM_Standalone)
        for (uint64 Rig = 10; Rig < 10 + sc::ReplicationAuthority::max_players - 1; ++Rig)
            Seed.inventory.containers.emplace(sc::ContainerId{Rig}, Seed.inventory.containers.at(sc::slice_rig));

    for (TActorIterator<AActor> It(&InWorld); It; ++It)
    {
        const auto* Component = It->FindComponentByClass<USurvivalInteractableComponent>();
        if (!Component) continue;
        if (Interactables.Contains(Component->CoreId().value))
            UE_LOG(LogSurvival, Error, TEXT("Duplicate StableId %lld on %s"), Component->StableId, *It->GetName());
        Interactables.Add(Component->CoreId().value, *It);
        Seed.placements.push_back(Component->ToPlacement());
    }
    const auto Path = SlotPath(InWorld.GetNetMode() == NM_Standalone);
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
    Replica = {};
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
    const auto Listener = Live->session().simulation.actor()->position;
    const auto Weather = Live->session().simulation.weather_effects();
    for (const auto& Event : Live->take_audio())
    {
        const auto Data = sc::route_audio(Event, Listener, Weather);
        FSurvivalSoundCue Sound;
        Sound.Cue = FName(UTF8_TO_TCHAR(Data.cue.c_str()));
        Sound.OriginCm = FVector2D(Data.x_cm, Data.y_cm);
        Sound.AttenuationRadiusCm = Data.radius_cm;
        Sound.Gain = Data.gain;
        Sound.LowPassHz = Data.low_pass_hz;
        Sound.bLooping = Data.looping;
        OnSoundReady.Broadcast(Sound);
    }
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

bool USurvivalSimulationSubsystem::JoinGuest(uint64 Guest, uint64 Rig, const FVector& SpawnCm)
{
    auto* Live = Slice();
    return Live && Live->coop().join({Guest}, {Rig}, SurvivalUnits::ToCore(SpawnCm));
}

bool USurvivalSimulationSubsystem::LeaveGuest(uint64 Guest)
{
    auto* Live = Slice();
    return Live && Live->coop().leave({Guest});
}

sc::CommandResult USurvivalSimulationSubsystem::ReceiveGuestCommand(uint64 Guest, const TArray<uint8>& Packet)
{
    auto* Live = Slice();
    if (!Live) return {sc::Verdict::UnknownPlayer};
    if (Packet.IsEmpty()) return {sc::Verdict::Refused, {sc::ErrorCode::InvalidArgument}};
    return Live->coop().receive({Guest}, std::string_view(reinterpret_cast<const char*>(Packet.GetData()),
                                                          static_cast<size_t>(Packet.Num())));
}

bool USurvivalSimulationSubsystem::BuildGuestSnapshot(uint64 Guest, TArray<uint8>& Packet, bool bReset)
{
    Packet.Reset();
    auto* Live = Slice();
    if (!Live) return false;
    const auto Bytes = Live->coop().snapshot({Guest}, bReset);
    if (!Bytes || Bytes->size() > MAX_int32) return false;
    Packet.Append(reinterpret_cast<const uint8*>(Bytes->data()), static_cast<int32>(Bytes->size()));
    return true;
}

bool USurvivalSimulationSubsystem::AcknowledgeGuest(uint64 Guest, uint64 Digest)
{
    auto* Live = Slice();
    return Live && Live->coop().acknowledge({Guest}, Digest);
}

bool USurvivalSimulationSubsystem::ApplyGuestSnapshot(uint64 Guest, const TArray<uint8>& Packet,
                                                      bool bReset, uint64& OutDigest)
{
    if (!IsInGameThread() || GetWorldRef().GetNetMode() != NM_Client || Packet.IsEmpty()) return false;
    const std::string_view Bytes(reinterpret_cast<const char*>(Packet.GetData()), static_cast<size_t>(Packet.Num()));
    const auto Digest = Replica.receive({Guest}, Bytes, bReset);
    if (!Digest) return false;
    OutDigest = *Digest;
    return true;
}

const sc::ReplicaState& USurvivalSimulationSubsystem::GuestView() const
{
    check(IsInGameThread());
    return Replica.state();
}
