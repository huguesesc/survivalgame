#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "SurvivalInteractable.h"
#include "SurvivalInteractableActors.generated.h"

class UBoxComponent;
class UStaticMeshComponent;
namespace survival_core { class SliceCoordinator; }

/** Shows core state on a placeholder mesh. Re-reading state each tick also covers restored saves. */
UCLASS(Abstract, Blueprintable)
class SURVIVALGAME_API ASurvivalInteractableActor : public AActor, public ISurvivalInteractable
{
    GENERATED_BODY()

public:
    ASurvivalInteractableActor();
    virtual void BeginPlay() override;

    virtual USurvivalInteractableComponent* GetInteractableComponent_Implementation() const override { return Interactable; }
    virtual void PresentInteraction_Implementation(ESurvivalInteractionVerb Verb) override {}

protected:
    survival_core::SliceCoordinator* Slice() const;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Survival")
    TObjectPtr<USceneComponent> Pivot;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Survival")
    TObjectPtr<UStaticMeshComponent> Mesh;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Survival")
    TObjectPtr<USurvivalInteractableComponent> Interactable;
};

UCLASS()
class SURVIVALGAME_API ASurvivalLootContainerActor : public ASurvivalInteractableActor
{
    GENERATED_BODY()

public:
    ASurvivalLootContainerActor();
    virtual void BeginPlay() override;
    FString KindName() const;
    FString Label() const;
    void RefreshLid();
private:
    UPROPERTY() TObjectPtr<UStaticMeshComponent> Lid;
    FLinearColor Tint = FLinearColor::White;
    FLinearColor LidTint = FLinearColor::White;
    double Height = 0;
};

UCLASS()
class SURVIVALGAME_API ASurvivalDoorActor : public ASurvivalInteractableActor
{
    GENERATED_BODY()

public:
    ASurvivalDoorActor();
    virtual void Tick(float DeltaSeconds) override;

protected:
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Survival")
    TObjectPtr<USceneComponent> Hinge;

    UPROPERTY(EditAnywhere, Category="Survival")
    float OpenYaw = 95;
};

UCLASS()
class SURVIVALGAME_API ASurvivalBarricadeActor : public ASurvivalInteractableActor
{
    GENERATED_BODY()

public:
    ASurvivalBarricadeActor();
    virtual void Tick(float DeltaSeconds) override;
};

/** Generator, battery and interior volume of one shelter. Its StableId identifies the shelter. */
UCLASS()
class SURVIVALGAME_API ASurvivalShelterPowerActor : public ASurvivalInteractableActor
{
    GENERATED_BODY()

public:
    ASurvivalShelterPowerActor();
    virtual void Tick(float DeltaSeconds) override;

protected:
    /** The core also requires the player within 5 m of this actor. */
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Survival")
    TObjectPtr<UBoxComponent> Interior;

private:
    bool bPlayerInside = false;
};

UCLASS()
class SURVIVALGAME_API ASurvivalWorkbenchActor : public ASurvivalInteractableActor
{
    GENERATED_BODY()

public:
    ASurvivalWorkbenchActor();
};

/** Follows the fleet pose. The core has no level geometry, so vehicles do not collide with walls yet. */
UCLASS()
class SURVIVALGAME_API ASurvivalVehicleActor : public ASurvivalInteractableActor
{
    GENERATED_BODY()

public:
    ASurvivalVehicleActor();
    virtual void Tick(float DeltaSeconds) override;
};

UCLASS()
class SURVIVALGAME_API ASurvivalWaterStationActor : public ASurvivalInteractableActor
{
    GENERATED_BODY()

public:
    ASurvivalWaterStationActor();
};

UCLASS()
class SURVIVALGAME_API ASurvivalMedicalStationActor : public ASurvivalInteractableActor
{
    GENERATED_BODY()

public:
    ASurvivalMedicalStationActor();
};
