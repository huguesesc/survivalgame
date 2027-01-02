#include "SurvivalSimulationSubsystem.h"
#include "CollisionQueryParams.h"
#include "Engine/HitResult.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "TimerManager.h"
#include "HAL/FileManager.h"
#include "Misc/Paths.h"
#include "Misc/FileHelper.h"
#include "Serialization/MemoryWriter.h"
#include "Serialization/MemoryReader.h"
#include "SurvivalGameModule.h"
#include "SurvivalInteractable.h"
#include "SurvivalInteractableActors.h"
#include "SurvivalInfectedEnemy.h"
#include "SurvivalCharacter.h"
#include "SurvivalPilotRules.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerStart.h"
#include "GameFramework/Controller.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/CommandLine.h"
#include "Misc/Crc.h"
#include "Misc/Parse.h"
#include "survival_persistence/atomic_save.hpp"

namespace sc = survival_core;

namespace
{
std::filesystem::path SlotPath(bool bStandalone, uint32 Layout)
{
    const FString Directory = FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir() / TEXT("SaveGames") / FString::Printf(TEXT("Pilot-%08x"), Layout));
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
    auto Seed = SurvivalPilot::NewSeed();
    if (InWorld.GetNetMode() != NM_Standalone)
        for (uint64 Rig = 10; Rig < 10 + sc::ReplicationAuthority::max_players - 1; ++Rig)
            Seed.inventory.containers.emplace(sc::ContainerId{Rig}, Seed.inventory.containers.at(sc::slice_rig));

    // The builder may omit StableId. Reserve explicit IDs first and derive the others
    // from authored transforms, independent of PIE prefixes and iterator order.
    TArray<USurvivalInteractableComponent*> Objects;
    TSet<uint64> Used;
    TArray<USurvivalInteractableComponent*> Shelters;
    uint32 Layout = 0;
    auto DerivedId = [&Used](AActor* Actor)
    {
        const FString Key = Actor->GetClass()->GetName() + Actor->GetActorLocation().ToString();
        uint64 Id = (1ULL << 36) + FCrc::StrCrc32(*Key);
        while (Used.Contains(Id)) ++Id;
        Used.Add(Id);
        return Id;
    };
    for (TActorIterator<AActor> It(&InWorld); It; ++It)
    {
        if (It->IsA<APlayerStart>()) Seed.spawn = SurvivalUnits::ToCore(It->GetActorLocation());
        auto* Object = It->FindComponentByClass<USurvivalInteractableComponent>();
        if (!Object) continue;
        Objects.Add(Object);
        if (Object->Kind == ESurvivalInteractableKind::ShelterPower) Shelters.Add(Object);
        const uint64 Id = Object->CoreId().value;
        if (Id >= sc::first_placement_id && Id < (1ULL<<62) && !Used.Contains(Id)) Used.Add(Id);
        else Object->StableId = 0;
    }
    for (auto* Object : Objects)
        if (!Object->StableId) Object->StableId = static_cast<int64>(DerivedId(Object->GetOwner()));

    for (auto* Object : Objects)
    {
        AActor* Actor = Object->GetOwner();
        auto Place = Object->ToPlacement();
        if (Place.kind == sc::InteractableKind::Workbench || Place.kind == sc::InteractableKind::Barricade)
        {
            double Best = TNumericLimits<double>::Max();
            for (auto* Shelter : Shelters)
            {
                if (Shelter->StableId == Object->ShelterId) { Place.site = Shelter->CoreId(); break; }
                const double Distance = Actor->GetDistanceTo(Shelter->GetOwner());
                if (Distance < Best) { Place.site = Shelter->CoreId(); Best = Distance; }
            }
            if (Shelters.IsEmpty())
            {
                sc::Placement Site;
                Site.kind = sc::InteractableKind::ShelterPower;
                Site.position = Place.position;
                Site.id = {DerivedId(Actor)};
                Seed.placements.push_back(Site);
                Place.site = Site.id;
            }
            Object->ShelterId = static_cast<int64>(Place.site.value);
        }
        const auto* Box = Cast<ASurvivalLootContainerActor>(Actor);
        const FString Kind = Box ? Box->KindName() : FString();
        SurvivalPilot::Stock(Seed,Place,TCHAR_TO_UTF8(*Kind));
        Interactables.Add(Place.id.value,Actor);
        Layout ^= FCrc::StrCrc32(*(Actor->GetClass()->GetName()+Kind+LexToString(Object->StableId)));
        Seed.placements.push_back(std::move(Place));
    }
    std::vector<sc::EntityId> Patients;
    for (TActorIterator<ASurvivalInfectedEnemy> It(&InWorld); It; ++It)
    {
        It->PatientId = DerivedId(*It);
        Patients.push_back({It->PatientId});
        Enemies.Add(*It);
        Layout ^= GetTypeHash(It->PatientId);
    }
    const auto Path = SlotPath(InWorld.GetNetMode() == NM_Standalone,Layout);
    PoseFolder = FString(Path.parent_path().c_str());
    sc::PersistenceHooks Hooks;
    Hooks.save = [this,Path](sc::Session& Live)
    {
        const auto Result = survival_persistence::save(Path, Live);
        if (Result) SavePoses();
        return Result;
    };
    // Use the coordinator's adoption boundary for both a configured morning session
    // and disk restores. Never cast away const on its public read-only view.
    Hooks.load = [this, Path](std::unique_ptr<sc::Session>& Out) -> sc::Result
    {
        if (Pending) Out = std::move(Pending);
        else if (auto R = survival_persistence::load(Path, Out); !R) return R;
        if (!Out || !Out->simulation.actor() || Out->simulation.actor()->id != sc::slice_player ||
            !Out->inventory.physical().definitions.contains("medkit") ||
            !Out->combat.patients().contains(sc::slice_player)) return {sc::ErrorCode::InvalidSave};
        const auto Rig = Out->inventory.container(sc::slice_rig);
        if (!Rig || Rig->kind != sc::ContainerKind::PlayerRig) return {sc::ErrorCode::InvalidSave};
        for (const auto& Weak : Enemies)
            if (Weak.IsValid() && !Out->combat.patients().contains({Weak->PatientId})) return {sc::ErrorCode::InvalidSave};
        Authority = Out.get();
        return {};
    };
    const bool bVerify = FParse::Param(FCommandLine::Get(),TEXT("AutoVerifyShots"));
    // One real minute is a game hour, so the shots run from 15:45 to about 16:13. Play still starts in the morning.
    if (!SurvivalPilot::Initialize(Seed,Patients,Pending,bVerify ? 15.75 : 9.5) ||
        !sc::SliceCoordinator::create(std::move(Seed),std::move(Hooks),Coordinator) || !Coordinator->load())
    {
        UE_LOG(LogSurvival, Error, TEXT("Cannot initialize pilot. Check level IDs, stock and shelter links."));
        Coordinator.reset();
        Authority = nullptr;
        return;
    }
    // Resume the current generation so the atomic writer never overwrites a newer save.
    if (InWorld.GetNetMode() == NM_Standalone && !bVerify)
    {
        InWorld.GetTimerManager().SetTimerForNextTick(this,&USurvivalSimulationSubsystem::Resume);
    }
}

void USurvivalSimulationSubsystem::Deinitialize()
{
    Authority = nullptr;
    Pending.reset();
    Enemies.Empty();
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
    if (IsDead()) return;
    Grace -= DeltaTime;
    auto* Player = Cast<ASurvivalCharacter>(UGameplayStatics::GetPlayerPawn(this,0));
    const bool Running = Player && CanSprint() && Live->sprinting() && Player->GetVelocity().Size2D() > 200;
    Energy = FMath::Clamp(Energy + (Running ? -9.f : 6.f)*DeltaTime,0.f,100.f);
    if (Energy <= 0) bExhausted = true;
    if (Energy >= 25) bExhausted = false;
    const auto& Needs = Live->session().physiology.inspect();
    if (Needs.hunger >= 1 || Needs.thirst >= 1)
    {
        NeedDamage += DeltaTime;
        if (NeedDamage >= 5) { NeedDamage = 0; (void)SurvivalPilot::Injure(*Authority,false,3); }
    }
    const double Before = Authority->simulation.clock().hour();
    const auto Report = Live->advance(DeltaTime);
    if (Before < 19.5 && Authority->simulation.clock().hour() >= 19.5 && !IsDead())
        OnNotice.Broadcast(TEXT("Dusk reached   /   [L] Flashlight"));
    if (!Report.result)
        UE_LOG(LogSurvival, Error, TEXT("Simulation step failed with core error %d"), static_cast<int32>(Report.result.error));
    const auto Listener = Live->session().simulation.actor()->position;
    const auto Weather = Live->session().simulation.weather_effects();
    for (const auto& Event : Live->take_audio())
    {
        const bool Shot = Event.kind == sc::AudioEventKind::ShotUnsuppressed ||
                          Event.kind == sc::AudioEventKind::ShotSuppressed;
        const bool Step = Event.kind == sc::AudioEventKind::Footstep;
        if (Player && (Shot || (Step && Running)))
        {
            const FVector Origin(SurvivalUnits::ToUnreal(Event.origin),Player->GetActorLocation().Z);
            for (const auto& Weak : Enemies)
                if (Weak.IsValid()) Weak->Hear(Origin, Shot ? 8500. : 3000.);
        }
        if (Player && Step) Player->PlayStep(Running);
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
    NotifyRestore();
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

void USurvivalSimulationSubsystem::NotifyRestore()
{
    Energy = 100;
    Grace = 2;
    NeedDamage = 0;
    bExhausted = false;
    OnSessionRestored.Broadcast();
    RestorePoses();
}

bool USurvivalSimulationSubsystem::SpendJump()
{
    if (!Slice() || IsDead() || Energy < 14 || bExhausted || Slice()->driving() ||
        Slice()->focus() != sc::UiFocus::Gameplay) return false;
    Energy -= 14;
    return true;
}

bool USurvivalSimulationSubsystem::IsDead() const
{
    return Authority && SurvivalPilot::Health(*Authority) <= 0;
}

bool USurvivalSimulationSubsystem::IsCleared(uint64 Patient) const
{
    return Authority && SurvivalPilot::Cleared(*Authority,{Patient});
}

void USurvivalSimulationSubsystem::Melee()
{
    if (Authority && !IsDead() && Grace <= 0)
    {
        (void)SurvivalPilot::Injure(*Authority,FMath::FRand() < .38f,16);
        Grace = .45f;
    }
}

void USurvivalSimulationSubsystem::Respawn(ASurvivalCharacter* Player)
{
    if (!Player || !IsDead() || !Slice()) return;
    TActorIterator<APlayerStart> Start(GetWorld());
    const FVector Origin = Start ? Start->GetActorLocation() : Player->SpawnPoint();
    const FRotator Facing = Start ? Start->GetActorRotation() : FRotator::ZeroRotator;
    if (!SurvivalPilot::Revive(*Authority)) return;
    if (Slice()->focus() != sc::UiFocus::Gameplay)
    {
        (void)Slice()->button({},sc::Action::ToggleInventory,true);
        (void)Slice()->button({},sc::Action::ToggleInventory,false);
    }
    (void)Slice()->observe({SurvivalUnits::ToCore(Origin),0,false});
    if (auto* Control = Player->GetController()) Control->SetControlRotation(Facing);
    Player->GetCharacterMovement()->StopMovementImmediately();
    Player->TeleportTo(Origin,Facing);
    Energy = 100;
    Grace = 5;
    NeedDamage = 0;
    bExhausted = false;
    OnNotice.Broadcast(TEXT("Back at Gémenos"));
}

void USurvivalSimulationSubsystem::QuickAction(int32 Slot)
{
    if (!Slice() || IsDead() || Slice()->focus() == sc::UiFocus::TextEntry) return;
    if (Slot == 1 || Slot == 2)
    {
        const auto& Inv = Authority->inventory;
        const auto Id = sc::find_supply(Inv.physical(),sc::slice_rig,Slot == 1 ? "cooked_food" : "water");
        if (!Id) OnNotice.Broadcast(Slot == 1 ? TEXT("No rations") : TEXT("No water"));
        else if (Slice()->use_item(Id,Inv.revision()))
            OnNotice.Broadcast(Slot == 1 ? TEXT("Ration eaten") : TEXT("Water consumed"));
        else OnNotice.Broadcast(TEXT("Cannot use that now"));
    }
    if (Slot == 3)
    {
        bool Kit = false;
        if (SurvivalPilot::Heal(*Authority,Kit)) OnNotice.Broadcast(Kit ? TEXT("Medkit applied") : TEXT("Bandage applied"));
        else OnNotice.Broadcast(SurvivalPilot::Health(*Authority) >= 100 ? TEXT("Full health") : TEXT("No medical supplies"));
    }
    if (Slot == 4) OnNotice.Broadcast(SurvivalPilot::Craft(*Authority) ? TEXT("Crafted a bandage") : TEXT("Need 2 cloth and pack space"));
}

void USurvivalSimulationSubsystem::CycleWeapon()
{
    if (!Slice() || IsDead() || Authority->weapons.handling()) return;
    const auto Current = Slice()->weapon().weapon;
    sc::ItemId First{}, Next{};
    for (const auto& [Id,Item] : Authority->inventory.physical().items)
    {
        if (Item.location != sc::slice_rig || !Item.container_id || !sc::weapon_model(Item.definition)) continue;
        if (!First) First = Id;
        if (Id > Current) { Next = Id; break; }
    }
    if (!Next) Next = First;
    if (Next && Next != Current)
        (void)Slice()->submit(sc::Equip{sc::slice_rig,1,Next},Authority->inventory.revision());
}

bool USurvivalSimulationSubsystem::TakeFirstWeaponCase()
{
    if (!Slice()) return false;
    for (const auto& Entry : Interactables)
    {
        const auto* Box = Cast<ASurvivalLootContainerActor>(Entry.Value.Get());
        SurvivalPilot::FContents Items;
        if (Box && Box->KindName() == TEXT("weapon") &&
            SurvivalPilot::TakeCase(*Authority,sc::container_for({Entry.Key}),Items)) return true;
    }
    return false;
}

sc::EntityId USurvivalSimulationSubsystem::Nearby(const FVector& Eye, const FVector& Aim, const AActor* Viewer) const
{
    sc::EntityId Best{};
    double Score = -.1;
    const auto* Live = Slice();
    if (!Live || IsDead()) return Best;
    const FCollisionQueryParams Query(SCENE_QUERY_STAT(PilotReach),false,Viewer);
    for (const auto& Entry : Interactables)
    {
        const AActor* Target = Entry.Value.Get();
        if (!Target || FVector::DistSquared(Eye,Target->GetActorLocation()) > 400.*400.) continue;
        const sc::EntityId Id{Entry.Key};
        if (!Live->interactions().in_reach(*Authority,Id)) continue;
        FVector Centre, Extent;
        Target->GetActorBounds(true,Centre,Extent);
        const auto Offset = Centre-Eye;
        const double Alignment = FVector::DotProduct(Aim,Offset.GetSafeNormal());
        const double Rank = Alignment - Offset.Size()*.0006;
        if (Alignment < .57 || Rank <= Score) continue;
        FHitResult Block;
        if (GetWorldRef().LineTraceSingleByChannel(Block,Eye,Centre,ECC_Visibility,Query) && Block.GetActor()!=Target)
            continue;
        Score = Rank;
        Best = Id;
    }
    return Best;
}

FString USurvivalSimulationSubsystem::Prompt() const
{
    if (!Slice() || IsDead()) return {};
    const auto Offer = Slice()->hud().offer;
    if (!Offer) return {};
    const AActor* Target = FindInteractable(Offer->target);
    if (const auto* Box = Cast<ASurvivalLootContainerActor>(Target))
    {
        const auto Load = Authority->inventory.load(sc::container_for(Offer->target));
        return Load && !Load->slots ? TEXT("Empty") : FString(TEXT("Search ")) + Box->Label();
    }
    switch (Offer->verb)
    {
        case sc::InteractionVerb::Drink: return TEXT("Refill Water");
        case sc::InteractionVerb::UseWorkbench: return TEXT("Service Weapon   /   [4] Craft Bandage");
        case sc::InteractionVerb::RefuelGenerator: return TEXT("Refuel Generator");
        case sc::InteractionVerb::OpenDoor: return TEXT("Open Door");
        case sc::InteractionVerb::CloseDoor: return TEXT("Close Door");
        case sc::InteractionVerb::TreatWounds: return TEXT("Treat Wounds");
        default: return TEXT("Interact");
    }
}

bool USurvivalSimulationSubsystem::TryInteraction()
{
    if (!Slice() || IsDead() || Slice()->driving()) return false;
    const auto Offer = Slice()->hud().offer;
    if (!Offer || !Slice()->interactions().in_reach(*Authority,Offer->target)) return false;
    const auto& Place = Slice()->interactions().placements().at(Offer->target);
    if (Place.kind == sc::InteractableKind::WaterStation)
    {
        OnNotice.Broadcast(SurvivalPilot::Refill(*Authority,sc::storage_of(Place)) ?
            TEXT("Refilled  +1 water") : TEXT("Station empty or pack full"));
        return true;
    }
    if (Place.kind == sc::InteractableKind::Workbench)
    {
        OnNotice.Broadcast(SurvivalPilot::Repair(*Authority,Slice()->weapon().weapon) ?
            TEXT("Weapon cleaned and repaired") : TEXT("Finish handling the weapon first"));
        return true;
    }
    auto* Box = Cast<ASurvivalLootContainerActor>(FindInteractable(Offer->target));
    if (!Box || Place.site || !Offer->availability) return false;
    SurvivalPilot::FContents Items;
    const auto Result = SurvivalPilot::TakeCase(*Authority,sc::storage_of(Place),Items);
    if (!Result)
    {
        OnNotice.Broadcast(Result.error == sc::ErrorCode::Exhausted ? TEXT("Already searched") :
            TEXT("Pack full or weapon busy"));
        return true;
    }
    TArray<FString> Parts;
    for (const auto& [Key, Count] : Items)
    {
        FString Name = UTF8_TO_TCHAR(Key.c_str());
        if (Key == "ammo_556x45") Name = TEXT("5.56 mm");
        if (Key == "ammo") Name = TEXT("9 mm");
        if (Key == "cooked_food") Name = TEXT("ration");
        if (Key == "carbine") Name = TEXT("carbine   [X] switch");
        Parts.Add(FString::Printf(TEXT("+%d %s"),static_cast<int32>(Count),*Name));
    }
    Box->RefreshLid();
    OnNotice.Broadcast(FString(TEXT("Looted   ")) + FString::Join(Parts,TEXT(", ")));
    return true;
}

void USurvivalSimulationSubsystem::Resume()
{
    auto* Live = Slice();
    if (!Live) return;
    const auto Result = Live->load();
    if (Result) NotifyRestore();
    else if (Result.error == sc::ErrorCode::NotFound)
        OnNotice.Broadcast(TEXT("Search the street and survive until 19:30"));
    else
        UE_LOG(LogSurvival,Warning,TEXT("Could not resume pilot (%d)"),static_cast<int32>(Result.error));
}

namespace
{
// Keep the latest two host poses beside the primary and backup core generations.
// Missing pose data is recoverable from the planar core position and authored spawns.
FString PosePath(const FString& Folder, uint64 Generation)
{
    return Folder / ((Generation & 1) ? TEXT("poses-1.bin") : TEXT("poses-0.bin"));
}
struct FPilotPose
{
    uint64 Id = 0;
    FVector Position = FVector::ZeroVector;
    FRotator Rotation = FRotator::ZeroRotator;
    void Serialize(FArchive& Ar) { Ar << Id << Position << Rotation; }
};
}

void USurvivalSimulationSubsystem::SavePoses() const
{
    const auto* Survivor = UGameplayStatics::GetPlayerPawn(this,0);
    if (!Survivor || !Authority) return;
    uint64 Generation = Authority->generation;
    float StaminaLeft = Energy;
    TArray<uint8> Bytes;
    FMemoryWriter Writer(Bytes);
    Writer << Generation << StaminaLeft;
    FPilotPose Self{sc::slice_player.value,Survivor->GetActorLocation(),Survivor->GetControlRotation()};
    Self.Serialize(Writer);
    for (const auto& Weak : Enemies)
    {
        if (!Weak.IsValid()) continue;
        FPilotPose Pose{Weak->PatientId,Weak->GetActorLocation(),Weak->GetActorRotation()};
        Pose.Serialize(Writer);
    }
    uint32 Checksum = FCrc::MemCrc32(Bytes.GetData(),Bytes.Num());
    Writer << Checksum;
    const FString File = PosePath(PoseFolder,Generation);
    const FString Temp = File + TEXT(".tmp");
    if (!FFileHelper::SaveArrayToFile(Bytes,*Temp) || !IFileManager::Get().Move(*File,*Temp,true))
        UE_LOG(LogSurvival,Warning,TEXT("Core saved but could not save world poses"));
}

void USurvivalSimulationSubsystem::RestorePoses()
{
    auto* Survivor = UGameplayStatics::GetPlayerPawn(this,0);
    if (!Survivor || !Authority) return;
    TArray<uint8> Bytes;
    if (!FFileHelper::LoadFileToArray(Bytes,*PosePath(PoseFolder,Authority->generation)) || Bytes.Num()<16) return;
    FMemoryReader Reader(Bytes);
    uint64 Generation = 0;
    float StaminaLeft = 0;
    Reader << Generation << StaminaLeft;
    if (Generation != Authority->generation || !(StaminaLeft >= 0 && StaminaLeft <= 100)) return;
    TMap<uint64,FPilotPose> Poses;
    for (int32 I=0; I<=Enemies.Num(); ++I)
    {
        FPilotPose Pose;
        Pose.Serialize(Reader);
        if (Reader.IsError() || Pose.Position.ContainsNaN() || Pose.Rotation.ContainsNaN()) return;
        Poses.Add(Pose.Id,Pose);
    }
    uint32 Checksum = 0;
    Reader << Checksum;
    if (Reader.IsError() || !Reader.AtEnd() || FCrc::MemCrc32(Bytes.GetData(),Bytes.Num()-4) != Checksum) return;
    const auto* Self = Poses.Find(sc::slice_player.value);
    if (!Self) return;
    Energy = StaminaLeft;
    bExhausted = Energy <= 0;
    Survivor->TeleportTo(Self->Position,FRotator(0,Self->Rotation.Yaw,0));
    if (auto* Control = Survivor->GetController()) Control->SetControlRotation(Self->Rotation);
    for (const auto& Weak : Enemies)
        if (Weak.IsValid())
            if (const auto* Pose = Poses.Find(Weak->PatientId))
                Weak->TeleportTo(Pose->Position,Pose->Rotation);
}
