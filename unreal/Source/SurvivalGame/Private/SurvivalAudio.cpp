#include "SurvivalAudio.h"
#include "Components/AudioComponent.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/PackageName.h"
#include "Sound/SoundAttenuation.h"
#include "Sound/SoundWaveProcedural.h"

namespace SurvivalAudio
{
namespace
{
constexpr int32 Rate = 32000;

struct FRecipe { const TCHAR* Name; float Seconds; float Near; float Range; };
// Order follows ECue. Distances in centimetres.
constexpr FRecipe Recipes[] = {
    {TEXT("Pistol"), .95f, 900, 16000}, {TEXT("Rifle"), 1.35f, 1200, 24000}, {TEXT("DryFire"), .07f, 150, 900},
    {TEXT("MagazineOut"), .2f, 150, 1200}, {TEXT("MagazineIn"), .17f, 150, 1200}, {TEXT("Bolt"), .26f, 150, 1400},
    {TEXT("Casing"), .32f, 120, 900}, {TEXT("StepHard"), .13f, 200, 1800}, {TEXT("StepSoft"), .19f, 200, 1500},
    {TEXT("StepRock"), .21f, 200, 1900}};
static_assert(UE_ARRAY_COUNT(Recipes) == static_cast<int32>(ECue::Count));

/** One-pole filter. */
struct FPole
{
    float State = 0;
    float Low(float In, float Hz)
    {
        State += (1.f - FMath::Exp(-2.f * UE_PI * Hz / Rate)) * (In - State);
        return State;
    }
    float High(float In, float Hz) { return In - Low(In, Hz); }
};

float Ring(float T, float Hz, float Decay) { return T < 0 ? 0 : FMath::Sin(2.f*UE_PI*Hz*T) * FMath::Exp(-Decay*T); }
float Fall(float T, float Decay) { return T < 0 ? 0 : FMath::Exp(-Decay*T); }
int16 Pack(float Value) { return static_cast<int16>(31000.f * FMath::Tanh(Value)); }

TArray<int16> Render(ECue Cue)
{
    const int32 Count = FMath::RoundToInt(Recipes[static_cast<int32>(Cue)].Seconds * Rate);
    TArray<int16> Out;
    Out.SetNumUninitialized(Count);
    FRandomStream Random(900 + static_cast<int32>(Cue));
    FPole Crack, Body, Body2, Air, Grain;
    float Phase = 0;
    for (int32 I = 0; I < Count; ++I)
    {
        const float T = static_cast<float>(I) / Rate;
        const float Noise = Random.FRandRange(-1.f, 1.f);
        float V = 0;
        switch (Cue)
        {
            case ECue::Pistol:
            case ECue::Rifle:
            {
                const bool Big = Cue == ECue::Rifle;
                // A sharp crack, filtered blast, falling low punch, then slapback from the hillside.
                V = 1.9f * Crack.High(Noise, Big ? 2600 : 3300) * Fall(T, Big ? 120 : 165);
                V += (Big ? 2.6f : 2.1f) * Body.Low(Noise, Big ? 1500 : 2100) * Fall(T, Big ? 24 : 38);
                Phase += 2.f*UE_PI * ((Big ? 44.f : 62.f) + (Big ? 110.f : 130.f) * Fall(T, 32)) / Rate;
                V += (Big ? 1.7f : 1.25f) * FMath::Sin(Phase) * Fall(T, Big ? 13 : 20);
                const float Echo = .5f*Fall(T-.115f, 13) + .34f*Fall(T-.23f, 9) + .2f*Fall(T-.39f, 6) + .22f*Fall(T, 5);
                V += (Big ? 1.5f : 1.05f) * Air.Low(Body2.Low(Noise, 900), 900) * Echo;
                break;
            }
            case ECue::DryFire:
                V = .8f*Ring(T, 2900, 190) + .5f*Ring(T, 1350, 120) + .5f*Crack.High(Noise, 3000)*Fall(T, 330);
                break;
            case ECue::MagazineOut:
                V = .5f*Ring(T, 2100, 130) + .7f*Body.Low(Noise, 2600)*Fall(T, 70) +
                    .55f*Crack.High(Noise, 1800)*Fall(T-.05f, 36)*.5f + .45f*Ring(T-.11f, 640, 60);
                break;
            case ECue::MagazineIn:
                V = .5f*Body.Low(Noise, 1700)*Fall(T, 90) + 1.1f*Ring(T-.055f, 310, 62) +
                    .6f*Ring(T-.055f, 1750, 110) + .9f*Crack.High(Noise, 2200)*Fall(T-.055f, 150);
                break;
            case ECue::Bolt:
                V = .7f*Crack.High(Noise, 1900)*Fall(T, 55) + .4f*Ring(T, 1500, 80) +
                    1.2f*Crack.High(Noise, 1500)*Fall(T-.13f, 75) + .8f*Ring(T-.13f, 520, 48) + .5f*Ring(T-.13f, 2450, 70);
                break;
            case ECue::Casing:
                for (const float Hop : {0.f, .09f, .15f, .19f})
                    V += (.42f - Hop) * (Ring(T-Hop, 5200 + 2400*Hop, 48) + .6f*Ring(T-Hop, 7900, 64));
                break;
            case ECue::StepHard:
                V = 1.3f*Body.Low(Noise, 520)*Fall(T, 60) + .28f*Crack.High(Noise, 2400)*Fall(T, 130) +
                    .3f*Crack.High(Noise, 2000)*Fall(T-.045f, 85);
                break;
            case ECue::StepSoft:
                V = 1.5f*Body.Low(Noise, 300)*Fall(T, 42) +
                    .5f*Air.Low(Grain.High(Noise, 900), 3200)*FMath::Sin(UE_PI*FMath::Min(1.f, T/.17f));
                break;
            case ECue::StepRock:
                // Loose grains. A sparse gate on the noise separates the clicks.
                V = .9f*Body.Low(Noise, 620)*Fall(T, 55) +
                    (Random.FRand() > .986f ? 1.5f : .16f)*Grain.High(Noise, 1500)*Fall(T, 17);
                break;
            default: break;
        }
        // Ramp the last 12 ms to silence so nothing clicks.
        Out[I] = Pack(V * FMath::Min(1.f, (Count - I) / (.012f*Rate)));
    }
    return Out;
}

USoundWaveProcedural* NewWave(float Seconds)
{
    auto* Wave = NewObject<USoundWaveProcedural>();
    Wave->SetSampleRate(Rate);
    Wave->NumChannels = 1;
    Wave->Duration = Seconds;
    return Wave;
}

void Queue(USoundWaveProcedural* Wave, const TArray<int16>& Samples)
{
    Wave->QueueAudio(reinterpret_cast<const uint8*>(Samples.GetData()), Samples.Num() * 2);
}
}

void Play(const UObject* World, ECue Cue, const FVector& Location, float Gain, float Pitch)
{
    const int32 Index = static_cast<int32>(Cue);
    const FRecipe& Recipe = Recipes[Index];
    const float Varied = Pitch * FMath::FRandRange(.95f, 1.05f);
    auto* Spatial = NewObject<USoundAttenuation>();
    Spatial->Attenuation.bAttenuate = true;
    Spatial->Attenuation.bSpatialize = true;
    Spatial->Attenuation.AttenuationShapeExtents = FVector(Recipe.Near, 0, 0);
    Spatial->Attenuation.FalloffDistance = Recipe.Range;

    const FString Package = FString(TEXT("/Game/Audio/Survival/SW_")) + Recipe.Name;
    static TMap<int32, bool> Recorded;
    if (!Recorded.Contains(Index)) Recorded.Add(Index, FPackageName::DoesPackageExist(Package));
    if (Recorded[Index])
        if (auto* Asset = LoadObject<USoundBase>(nullptr, *(Package + TEXT(".SW_") + Recipe.Name)))
        {
            UGameplayStatics::PlaySoundAtLocation(World, Asset, Location, FRotator::ZeroRotator, Gain, Varied, 0.f, Spatial);
            return;
        }

    static TArray<int16> Rendered[static_cast<int32>(ECue::Count)];
    if (Rendered[Index].IsEmpty()) Rendered[Index] = Render(Cue);
    auto* Wave = NewWave(Recipe.Seconds);
    Queue(Wave, Rendered[Index]);
    // A procedural source never ends by itself. The fade outlasts the sound, then releases the voice.
    if (auto* Voice = UGameplayStatics::SpawnSoundAtLocation(World, Wave, Location, FRotator::ZeroRotator, Gain, Varied, 0.f, Spatial))
        Voice->FadeOut(Recipe.Seconds * 1.35f, 0.f);
}

UAudioComponent* FBed::Start(const UObject* World, bool bCicadas)
{
    constexpr int32 Count = Rate * 8;
    constexpr int32 Blend = Rate;
    TArray<float> Raw;
    Raw.SetNumUninitialized(Count + Blend);
    FRandomStream Random(bCicadas ? 41 : 17);
    FPole Low, Lower, Band;
    for (int32 I = 0; I < Raw.Num(); ++I)
    {
        const float T = static_cast<float>(I) / Rate;
        const float Noise = Random.FRandRange(-1.f, 1.f);
        if (bCicadas)
        {
            // Two distant choruses pulse at different rates under a slow swell.
            const float Pulse = .5f + .5f*FMath::Sin(2.f*UE_PI*38.f*T);
            const float Other = .5f + .5f*FMath::Sin(2.f*UE_PI*29.f*T + 1.f);
            const float Swell = .65f + .35f*FMath::Sin(2.f*UE_PI*.25f*T);
            const float Hiss = Low.Low(Band.High(Noise, 4200), 6800);
            Raw[I] = Swell * (Hiss*(.55f*Pulse*Pulse + .35f*Other) + .05f*FMath::Sin(2.f*UE_PI*5100.f*T)*Pulse*Pulse);
        }
        else
        {
            const float Gust = .6f + .25f*FMath::Sin(2.f*UE_PI*.125f*T) + .15f*FMath::Sin(2.f*UE_PI*.375f*T + 2.f);
            Raw[I] = 3.4f * Gust * Lower.Low(Low.Low(Noise, 260.f + 240.f*Gust), 700);
        }
    }
    Loop.SetNumUninitialized(Count);
    for (int32 I = 0; I < Count; ++I)
    {
        // Equal-power crossfade of the spare second into the start makes the loop seamless.
        const float Mix = FMath::Min(1.f, static_cast<float>(I) / Blend);
        const float Tail = I < Blend ? Raw[Count + I] * FMath::Sqrt(1.f - Mix) : 0.f;
        Loop[I] = Pack(Raw[I]*FMath::Sqrt(Mix) + Tail);
    }
    auto* Source = NewWave(INDEFINITELY_LOOPING_DURATION);
    Queue(Source, Loop);
    Wave = Source;
    auto* Started = UGameplayStatics::SpawnSound2D(World, Source, 1.f, 1.f, 0.f, nullptr, false, false);
    if (Started) Started->SetVolumeMultiplier(.001f);
    Voice = Started;
    return Started;
}

void FBed::Feed(float Gain)
{
    if (!Voice.IsValid() || !Wave.IsValid()) return;
    Voice->SetVolumeMultiplier(FMath::Max(.001f, Gain));
    if (Wave->GetAvailableAudioByteCount() < Loop.Num()) Queue(Wave.Get(), Loop); // Half a loop left.
}
}
