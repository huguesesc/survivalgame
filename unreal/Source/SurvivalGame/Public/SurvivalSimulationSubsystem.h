#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "survival_core/slice.hpp"
#include "SurvivalSoundCue.h"
#include "SurvivalSimulationSubsystem.generated.h"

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
    std::unique_ptr<survival_core::SliceCoordinator> Coordinator;
    survival_core::GuestReplica Replica;
    TMap<uint64, TWeakObjectPtr<AActor>> Interactables;
};
