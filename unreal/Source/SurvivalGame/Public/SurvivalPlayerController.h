#pragma once

#include "CoreMinimal.h"
#include "GameFramework/PlayerController.h"
#include "SurvivalInputConfig.h"
#include "SurvivalInteractable.h"
#include "SurvivalPlayerController.generated.h"

class ASurvivalCharacter;
class ASurvivalInfectedEnemy;
class USurvivalInventoryViewModel;
class USurvivalSimulationSubsystem;
struct FSurvivalFrameProbe;
namespace survival_core { class SliceCoordinator; }

/** Sends both devices through one semantic path (D-003) and hosts the inventory ViewModel. */
UCLASS(Blueprintable)
class SURVIVALGAME_API ASurvivalPlayerController : public APlayerController
{
    GENERATED_BODY()

public:
    virtual void PlayerTick(float DeltaTime) override;

    UFUNCTION(BlueprintPure, Category="Survival|Inventory")
    USurvivalInventoryViewModel* GetInventoryViewModel() const { return InventoryViewModel; }

protected:
    virtual void BeginPlay() override;
    virtual void SetupInputComponent() override;

    /** Leave empty to use the trial layout. */
    UPROPERTY(EditDefaultsOnly, Category="Survival|Input")
    TObjectPtr<USurvivalInputConfig> InputConfig;

    UPROPERTY(EditAnywhere, Category="Survival|Input", meta=(ClampMin="0"))
    double DegreesPerMouseUnit = 2.5;

    UPROPERTY(EditAnywhere, Category="Survival|Input", meta=(ClampMin="0"))
    double StickDegreesPerSecond = 150;

    UFUNCTION(BlueprintImplementableEvent, Category="Survival|Inventory")
    void OnInventoryVisibilityChanged(bool bVisible);

    /** Context prompt only. Combat outcomes have no HUD event (D-008). */
    UFUNCTION(BlueprintImplementableEvent, Category="Survival|Interaction")
    void OnPromptChanged(ESurvivalInteractionVerb Verb, bool bAvailable, bool bGamepadGlyphs);

private:
    void HandlePilot(const FInputActionValue& Value, EPilotCommand Command, bool bPressed);
    void VerifyFrame();
    void StageShot(ASurvivalCharacter& Survivor, survival_core::SliceCoordinator& Live);
    void StageInfected(ASurvivalCharacter& Survivor);
    void StageCamera(const FVector& Location, const FRotator& Facing);
    void FinishVerification(const FString& Folder);
    TSet<EPilotCommand> HeldCommands;
    TSet<int32> HeldButtons;
    double VerifyStart = 0;
    double PreviousTime = 0;
    int32 VerifyStage = 0;
    bool bVerifyShots = false;
    bool bPendingShot = false;
    bool bInfectedStaged = false;
    TWeakObjectPtr<ASurvivalInfectedEnemy> Subject;
    FVector SubjectSpot = FVector::ZeroVector;
    bool bSkipCaptureFrame = false;
    int32 RawFrameCount = 0; // Every frame, including the warm-up.
    double RawFrameSeconds = 0;
    TArray<double> FrameTimes;
    TSharedPtr<FSurvivalFrameProbe> FrameProbe;
    FVector Village = FVector::ZeroVector;
    FRotator Street = FRotator::ZeroRotator;
    void HandleAxes(const FInputActionValue& Value, bool bGamepad, bool bLook);
    void HandleButton(const FInputActionValue& Value, bool bGamepad, ESurvivalButton Button, bool bPressed);
    void SyncInventory(const survival_core::SliceCoordinator& Slice, float DeltaTime);
    void SyncPrompt(const survival_core::SliceCoordinator& Slice);
    USurvivalSimulationSubsystem* Host() const;
    survival_core::SliceCoordinator* Slice() const;

    UPROPERTY(Transient)
    TObjectPtr<USurvivalInventoryViewModel> InventoryViewModel;

    bool bInventoryVisible = false;
    float RefreshDelay = 0;
    uint8 PromptState = 0;
};
