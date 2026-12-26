#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "survival_core/slice.hpp"
#include "SurvivalCombatComponent.generated.h"

// Each enum mirrors the core order. SurvivalCombatComponent.cpp asserts the bounds.
UENUM(BlueprintType)
enum class ESurvivalJam : uint8 { None, FailureToFeed, Stovepipe, DoubleFeed };

UENUM(BlueprintType)
enum class ESurvivalHandlingStep : uint8
{
    None, CycleAction, RemoveMagazine, InsertMagazine, InsertRound, ChargeBolt, TapRack, StripAndClear
};

UENUM(BlueprintType)
enum class ESurvivalInfectedTactic : uint8 { Dormant, Investigate, Stalk, PackAlert, Lunge, Stagger, Crawl };

UENUM(BlueprintType)
enum class ESurvivalHumanTactic : uint8
{
    Patrol, Alert, TakeCover, SuppressiveFire, FlankLeft, FlankRight, ReloadInCover, Retreat, SelfBandage
};

/** The weapon in hand, for animation, sights and the inspect gesture. Says nothing about any shot (D-008). */
USTRUCT(BlueprintType)
struct SURVIVALGAME_API FSurvivalWeaponView
{
    GENERATED_BODY()

    /** Empty when no weapon is in hand. */
    UPROPERTY(BlueprintReadOnly, Category="Weapon")
    FString ItemId;

    UPROPERTY(BlueprintReadOnly, Category="Weapon")
    FString Definition;

    UPROPERTY(BlueprintReadOnly, Category="Weapon")
    int32 Rounds = 0;

    UPROPERTY(BlueprintReadOnly, Category="Weapon")
    int32 Capacity = 0;

    UPROPERTY(BlueprintReadOnly, Category="Weapon")
    bool bChambered = false;

    UPROPERTY(BlueprintReadOnly, Category="Weapon")
    ESurvivalJam Jam = ESurvivalJam::None;

    UPROPERTY(BlueprintReadOnly, Category="Weapon")
    ESurvivalHandlingStep Step = ESurvivalHandlingStep::None;

    /** 0 to 1 through the current step. Drives the montage position. */
    UPROPERTY(BlueprintReadOnly, Category="Weapon")
    double StepProgress = 0;

    UPROPERTY(BlueprintReadOnly, Category="Weapon")
    double Condition = 1;

    UPROPERTY(BlueprintReadOnly, Category="Weapon")
    double Fouling = 0;

    UPROPERTY(BlueprintReadOnly, Category="Weapon")
    double Magnification = 1;

    UPROPERTY(BlueprintReadOnly, Category="Weapon")
    double RecoilDegrees = 0;

    UPROPERTY(BlueprintReadOnly, Category="Weapon")
    double DispersionMrad = 0;

    UPROPERTY(BlueprintReadOnly, Category="Weapon")
    double WeightKg = 0;

    UPROPERTY(BlueprintReadOnly, Category="Weapon")
    bool bSuppressed = false;

    UPROPERTY(BlueprintReadOnly, Category="Weapon")
    bool bWeaponLight = false;
};

/** Pose and posture of one infected or hostile. Never its health. */
USTRUCT(BlueprintType)
struct SURVIVALGAME_API FSurvivalThreatCue
{
    GENERATED_BODY()

    /** Stable for the life of the agent. Use it to pair a pawn with a cue. */
    UPROPERTY(BlueprintReadOnly, Category="Threat")
    FString AgentId;

    UPROPERTY(BlueprintReadOnly, Category="Threat")
    bool bHuman = false;

    UPROPERTY(BlueprintReadOnly, Category="Threat")
    FVector2D PositionCm = FVector2D::ZeroVector;

    UPROPERTY(BlueprintReadOnly, Category="Threat")
    double YawDegrees = 0;

    /** Meaningful when bHuman is false. */
    UPROPERTY(BlueprintReadOnly, Category="Threat")
    ESurvivalInfectedTactic Infected = ESurvivalInfectedTactic::Dormant;

    /** Meaningful when bHuman is true. */
    UPROPERTY(BlueprintReadOnly, Category="Threat")
    ESurvivalHumanTactic Human = ESurvivalHumanTactic::Patrol;
};

/** What rounds passing the player do to sight and hearing. Tremor already reaches the bodycam. */
USTRUCT(BlueprintType)
struct SURVIVALGAME_API FSurvivalSuppressionView
{
    GENERATED_BODY()

    UPROPERTY(BlueprintReadOnly, Category="Senses")
    double LowPassHz = 20000;

    UPROPERTY(BlueprintReadOnly, Category="Senses")
    double Vignette = 0;
};

/** Read-only view of weapon handling and nearby threats. Holds no gameplay state (D-002). */
UCLASS(ClassGroup=(Survival), meta=(BlueprintSpawnableComponent))
class SURVIVALGAME_API USurvivalCombatComponent final : public UActorComponent
{
    GENERATED_BODY()

public:
    UFUNCTION(BlueprintPure, Category="Survival|Combat")
    FSurvivalWeaponView Weapon() const;

    UFUNCTION(BlueprintPure, Category="Survival|Combat")
    TArray<FSurvivalThreatCue> Threats(double RadiusMetres = 150) const;

    UFUNCTION(BlueprintPure, Category="Survival|Combat")
    FSurvivalSuppressionView Suppression() const;

private:
    const survival_core::SliceCoordinator* Slice() const;
};
