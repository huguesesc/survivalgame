#pragma once

#include "CoreMinimal.h"

class UAudioComponent;
class USoundWaveProcedural;

/** Original synthesized effects. An asset at /Game/Audio/Survival/SW_<Name> replaces any of them. */
namespace SurvivalAudio
{
enum class ECue { Pistol, Rifle, DryFire, MagazineOut, MagazineIn, Bolt, Casing, StepHard, StepSoft, StepRock, Count };

void Play(const UObject* World, ECue Cue, const FVector& Location, float Gain, float Pitch = 1.f);

/** Endless bed built from one seamless loop. Call Feed regularly to keep it supplied. */
struct FBed
{
    TWeakObjectPtr<UAudioComponent> Voice;
    TWeakObjectPtr<USoundWaveProcedural> Wave;
    TArray<int16> Loop;

    /** The caller must keep the returned component referenced. */
    UAudioComponent* Start(const UObject* World, bool bCicadas);
    void Feed(float Gain);
};
}
