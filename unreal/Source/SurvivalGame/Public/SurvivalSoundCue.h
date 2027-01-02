#pragma once

#include "CoreMinimal.h"
#include "SurvivalSoundCue.generated.h"

/** Presentation data. The listener gain already includes distance and weather. */
USTRUCT(BlueprintType)
struct SURVIVALGAME_API FSurvivalSoundCue
{
    GENERATED_BODY()

    UPROPERTY(BlueprintReadOnly, Category="Audio")
    FName Cue;

    UPROPERTY(BlueprintReadOnly, Category="Audio")
    FVector2D OriginCm = FVector2D::ZeroVector;

    UPROPERTY(BlueprintReadOnly, Category="Audio")
    double AttenuationRadiusCm = 0;

    UPROPERTY(BlueprintReadOnly, Category="Audio")
    double Gain = 0;

    UPROPERTY(BlueprintReadOnly, Category="Audio")
    double LowPassHz = 0;

    UPROPERTY(BlueprintReadOnly, Category="Audio")
    bool bLooping = false;
};

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FSurvivalSoundReady, const FSurvivalSoundCue&, Sound);
