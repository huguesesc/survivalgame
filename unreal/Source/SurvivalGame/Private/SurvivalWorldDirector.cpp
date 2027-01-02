#include "SurvivalWorldDirector.h"
#include "Components/AudioComponent.h"
#include "Components/DirectionalLightComponent.h"
#include "Components/SceneComponent.h"
#include "Components/ExponentialHeightFogComponent.h"
#include "Components/SkyLightComponent.h"
#include "Engine/DirectionalLight.h"
#include "Engine/ExponentialHeightFog.h"
#include "Engine/SkyLight.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "SurvivalSimulationSubsystem.h"

namespace
{
template<class T, class Component>
Component* PilotLight(UWorld* World, const TCHAR* Label)
{
    // Cooked worlds can strip editor labels. Prefer an explicit tag or name,
    // then use the level's first matching light.
    Component* Found = nullptr;
    for (TActorIterator<T> It(World); It; ++It)
    {
        auto* Candidate = It->template FindComponentByClass<Component>();
        if (!Candidate) continue;
        if (!Found) Found = Candidate;
        if (It->ActorHasTag(FName(Label)) || It->GetActorNameOrLabel() == Label)
        {
            Found = Candidate;
            break;
        }
    }
    if (Found) Found->SetMobility(EComponentMobility::Movable);
    return Found;
}
}

ASurvivalWorldDirector::ASurvivalWorldDirector()
{
    PrimaryActorTick.bCanEverTick = true;
    PrimaryActorTick.TickInterval = .05f;
    SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("Origin")));
    Moon = CreateDefaultSubobject<UDirectionalLightComponent>(TEXT("Moonlight"));
    Moon->SetupAttachment(GetRootComponent());
    Moon->SetMobility(EComponentMobility::Movable);
    Moon->SetLightColor({.33f,.49f,.85f});
    Moon->SetCastShadows(false);
    Moon->SetAtmosphereSunLight(false);
    Moon->SetIntensity(0.f);
}

void ASurvivalWorldDirector::BeginPlay()
{
    Super::BeginPlay();
    Sun = PilotLight<ADirectionalLight,UDirectionalLightComponent>(GetWorld(),TEXT("GemenosPilot_Sun"));
    if (Sun)
    {
        NoonIntensity = Sun->Intensity;
        NoonColor = Sun->GetLightColor();
    }
    Sky = PilotLight<ASkyLight,USkyLightComponent>(GetWorld(),TEXT("GemenosPilot_SkyLight"));
    Fog = PilotLight<AExponentialHeightFog,UExponentialHeightFogComponent>(GetWorld(),TEXT("GemenosPilot_HeightFog"));
    Beds.Add(Wind.Start(this,false));
    Beds.Add(Cicadas.Start(this,true));
}

void ASurvivalWorldDirector::Tick(float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);
    const auto* Host = GetWorld()->GetSubsystem<USurvivalSimulationSubsystem>();
    const auto* Live = Host ? Host->Slice() : nullptr;
    if (!Live) return;
    const auto& Session = Live->session();
    const double Hour = Session.simulation.clock().hour();
    const double Elevation = FMath::RadiansToDegrees(survival_core::solar_elevation(Hour));
    const auto& Weather = Session.weather.sample();
    const float Day = static_cast<float>(FMath::SmoothStep(-6.,5.,Elevation));
    const float High = static_cast<float>(FMath::SmoothStep(0.,42.,Elevation));
    const float Cloud = static_cast<float>(Weather.cloud);
    if (Sun)
    {
        // The atmosphere follows the actual sun below the horizon at dusk.
        Sun->SetWorldRotation(FRotator(-Elevation,Hour*15.-270.,0));
        const auto Warm = FMath::Lerp(FLinearColor::MakeFromColorTemperature(3100.f), NoonColor, High);
        Sun->SetLightColor(FMath::Lerp(FLinearColor(.29f,.42f,.74f),Warm,Day));
        Sun->SetIntensity(NoonIntensity * Day * (.42f + .58f*High) * (1.f-.78f*Cloud));
    }
    Moon->SetWorldRotation(FRotator(Elevation,Hour*15.-90.,0));
    Moon->SetIntensity(.17f*(1.f-Day)*(1.f-.54f*Cloud));
    if (Sky) Sky->SetIntensity(.10f + Day*(.56f + .26f*High + .24f*Cloud));
    if (Fog) Fog->SetFogDensity(static_cast<float>(.007+.012*Weather.cloud+.031*Weather.rain+.083*Weather.fog));
    Wind.Feed(.13f + .12f*Cloud);
    // Cicadas sing in dry daylight and stop for rain.
    Cicadas.Feed(.045f*Day*(1.f - FMath::Min(1.f,static_cast<float>(Weather.rain)*3.f)));
}
