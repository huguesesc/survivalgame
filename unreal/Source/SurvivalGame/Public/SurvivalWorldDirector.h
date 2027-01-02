#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "SurvivalAudio.h"
#include "SurvivalWorldDirector.generated.h"

class UAudioComponent;
class UDirectionalLightComponent;
class USkyLightComponent;
class UExponentialHeightFogComponent;

UCLASS()
class SURVIVALGAME_API ASurvivalWorldDirector : public AActor
{
    GENERATED_BODY()

public:
    ASurvivalWorldDirector();
    virtual void BeginPlay() override;
    virtual void Tick(float DeltaSeconds) override;
private:
    UPROPERTY() TObjectPtr<UDirectionalLightComponent> Sun;
    SurvivalAudio::FBed Wind, Cicadas;
    UPROPERTY() TArray<TObjectPtr<UAudioComponent>> Beds;
    float NoonIntensity = 0;
    FLinearColor NoonColor = FLinearColor::White;
    UPROPERTY() TObjectPtr<UDirectionalLightComponent> Moon;
    UPROPERTY() TObjectPtr<USkyLightComponent> Sky;
    UPROPERTY() TObjectPtr<UExponentialHeightFogComponent> Fog;
};
