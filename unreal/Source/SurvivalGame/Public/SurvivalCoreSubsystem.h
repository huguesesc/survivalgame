#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "SurvivalCoreSubsystem.generated.h"

/**
 * Future per-session adapter for a proposed engine-independent C++20 core/survival_core/ library implementing D-002 separation.
 * Keyboard/mouse and controller adapters submit the same commands. Only the authority
 * validates commands and advances simulation. UI consumes read-only snapshots and events.
 * A separate persistence adapter saves and restores versioned state using stable IDs.
 */
UCLASS()
class SURVIVALGAME_API USurvivalCoreSubsystem final : public UGameInstanceSubsystem
{
    GENERATED_BODY()

public:
    virtual void Initialize(FSubsystemCollectionBase& Collection) override;
    virtual void Deinitialize() override;
};
