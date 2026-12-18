#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "SurvivalInputConfig.h"
#include "SurvivalCharacterBase.generated.h"

class USurvivalCoreSubsystem;

UCLASS(Abstract, Blueprintable)
class SURVIVALGAME_API ASurvivalCharacterBase : public ACharacter
{
    GENERATED_BODY()

public:
    virtual void SetupPlayerInputComponent(UInputComponent* PlayerInputComponent) override;

    UFUNCTION(BlueprintPure, Category="Survival|Movement")
    double SoftMovementMultiplier() const;

protected:
    UPROPERTY(EditDefaultsOnly, Category="Survival|Input")
    TObjectPtr<USurvivalInputConfig> InputConfig;

    UPROPERTY(EditAnywhere, Category="Survival|Movement", meta=(ClampMin="1"))
    int64 RigId = 1;

    UPROPERTY(EditAnywhere, Category="Survival|Movement", meta=(ClampMin="0"))
    int64 ComfortableGrams = 10000;

    // Presentation and interaction intent only. Submit gameplay changes through the subsystem.
    UFUNCTION(BlueprintImplementableEvent, Category="Survival|Input")
    void OnSemanticButton(ESurvivalButton Button, bool bPressed);

private:
    USurvivalCoreSubsystem* Core() const;
    void HandleAxes(const FInputActionValue& Value, bool bGamepad, bool bLook);
    void HandleButton(const FInputActionValue& Value, bool bGamepad, ESurvivalButton Button, bool bPressed);
};
