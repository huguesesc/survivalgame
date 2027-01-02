#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "survival_core/slice.hpp"
#include "SurvivalSoundCue.h"
#include "SurvivalSimulationSubsystem.generated.h"

class ASurvivalInfectedEnemy;
class ASurvivalCharacter;
DECLARE_MULTICAST_DELEGATE_OneParam(FSurvivalNotice, const FString&);

namespace SurvivalUnits
{
// Core metres share UE's X and Y axes, so headings match UE yaw without a sign change.
constexpr double CmPerMetre = 100.0;
inline survival_core::Vec2 ToCore(const FVector& Cm) { return {Cm.X / CmPerMetre, Cm.Y / CmPerMetre}; }
inline FVector2D ToUnreal(survival_core::Vec2 Metres) { return FVector2D(Metres.x * CmPerMetre, Metres.y * CmPerMetre); }
}

/** Owns the local authority and disk slot or a read-only client replica (D-002). */
UCLASS()
class SURVIVALGAME_API USurvivalSimulationSubsystem final : public UTickableWorldSubsystem
{
    GENERATED_BODY()

public:
    virtual void OnWorldBeginPlay(UWorld& InWorld) override;
    virtual void Deinitialize() override;
    virtual void Tick(float DeltaTime) override;
    virtual TStatId GetStatId() const override;

    float Stamina() const { return Energy; }
    bool CanSprint() const { return !bExhausted; }
    bool SpendJump();
    bool IsDead() const;
    bool IsCleared(uint64 Patient) const;
    void Melee();
    void Respawn(ASurvivalCharacter* Player);
    void QuickAction(int32 Slot);
    void CycleWeapon();
    FString Prompt() const;
    bool TryInteraction();
    /** Equips a carbine from any level weapon case for -AutoVerifyShots. */
    bool TakeFirstWeaponCase();
    survival_core::EntityId Nearby(const FVector& Eye, const FVector& Aim, const AActor* Viewer) const;
    FSurvivalNotice OnNotice;

    /** Command boundary. Null before begin play, after a failed setup or off the game thread. */
    survival_core::SliceCoordinator* Slice() const;

    UFUNCTION(BlueprintPure, Category="Survival|Session")
    bool IsReady() const { return Slice() != nullptr; }

    UFUNCTION(BlueprintCallable, Category="Survival|Session")
    bool SaveSnapshot();

    UFUNCTION(BlueprintCallable, Category="Survival|Session")
    bool LoadSnapshot();

    // Trusted transport adapter only. The authenticated identity comes from the connection.
    bool JoinGuest(uint64 Guest, uint64 Rig, const FVector& SpawnCm);
    bool LeaveGuest(uint64 Guest);
    survival_core::CommandResult ReceiveGuestCommand(uint64 Guest, const TArray<uint8>& Packet);
    bool BuildGuestSnapshot(uint64 Guest, TArray<uint8>& Packet, bool bReset = false);
    bool AcknowledgeGuest(uint64 Guest, uint64 Digest);

    bool ApplyGuestSnapshot(uint64 Guest, const TArray<uint8>& Packet, bool bReset, uint64& OutDigest);
    const survival_core::ReplicaState& GuestView() const;

    UPROPERTY(BlueprintAssignable, Category="Survival|Audio")
    FSurvivalSoundReady OnSoundReady;

    /** Zero empties electronic telemetry. The inventory is unaffected (D-021). */
    UFUNCTION(BlueprintCallable, Category="Survival|Tablet")
    void SetTabletPower(int32 Percent);

    AActor* FindInteractable(survival_core::EntityId Id) const;

    /** Core poses are planar. Finds static ground near a reference height. */
    FVector GroundAt(survival_core::Vec2 Position, double ReferenceZ) const;

    /** Broadcast after a successful load. Actors must re-read their pose. */
    FSimpleMulticastDelegate OnSessionRestored;

protected:
    virtual bool DoesSupportWorldType(const EWorldType::Type WorldType) const override;

private:
    void NotifyRestore();
    void Resume();
    void SavePoses() const;
    void RestorePoses();
    FString PoseFolder;
    // Non-owning host command access, rebound only on validated session adoption.
    survival_core::Session* Authority = nullptr;
    std::unique_ptr<survival_core::Session> Pending;
    std::unique_ptr<survival_core::SliceCoordinator> Coordinator;
    TArray<TWeakObjectPtr<ASurvivalInfectedEnemy>> Enemies;
    float Energy = 100;
    float Grace = 0;
    float NeedDamage = 0;
    bool bExhausted = false;
    survival_core::GuestReplica Replica;
    TMap<uint64, TWeakObjectPtr<AActor>> Interactables;
};
