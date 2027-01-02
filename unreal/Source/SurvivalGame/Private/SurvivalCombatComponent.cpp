#include "SurvivalCombatComponent.h"
#include "Engine/World.h"
#include "SurvivalSimulationSubsystem.h"

namespace sc = survival_core;

static_assert(static_cast<int>(ESurvivalJam::DoubleFeed) == static_cast<int>(sc::Jam::DoubleFeed));
static_assert(static_cast<int>(ESurvivalHandlingStep::StripAndClear) == static_cast<int>(sc::HandlingStep::StripAndClear));
static_assert(static_cast<int>(ESurvivalInfectedTactic::Crawl) == static_cast<int>(sc::InfectedTactic::Crawl));
static_assert(static_cast<int>(ESurvivalHumanTactic::SelfBandage) == static_cast<int>(sc::HumanTactic::SelfBandage));

const sc::SliceCoordinator* USurvivalCombatComponent::Slice() const
{
    const UWorld* World = GetWorld();
    const auto* Simulation = World ? World->GetSubsystem<USurvivalSimulationSubsystem>() : nullptr;
    return Simulation ? Simulation->Slice() : nullptr;
}

FSurvivalWeaponView USurvivalCombatComponent::Weapon() const
{
    FSurvivalWeaponView Out;
    const auto* Live = Slice();
    if (!Live) return Out;
    const auto View = Live->weapon();
    if (!View.weapon) return Out;
    Out.ItemId = LexToString(static_cast<uint64>(View.weapon.value));
    Out.Definition = UTF8_TO_TCHAR(View.definition.c_str());
    Out.Rounds = static_cast<int32>(View.rounds);
    Out.Capacity = static_cast<int32>(View.stats.capacity);
    Out.bChambered = View.state.chambered;
    Out.Jam = static_cast<ESurvivalJam>(View.state.jam);
    Out.Step = static_cast<ESurvivalHandlingStep>(View.step);
    Out.StepProgress = View.progress;
    Out.Condition = View.condition;
    Out.Fouling = View.state.fouling;
    Out.Magnification = View.stats.magnification;
    Out.RecoilDegrees = View.stats.recoil_degrees;
    Out.DispersionMrad = View.stats.dispersion_mrad;
    Out.WeightKg = static_cast<double>(View.stats.weight_grams) / 1000;
    Out.bSuppressed = View.stats.suppressed;
    Out.bWeaponLight = View.stats.light;
    return Out;
}

TArray<FSurvivalThreatCue> USurvivalCombatComponent::Threats(double RadiusMetres) const
{
    TArray<FSurvivalThreatCue> Out;
    const auto* Live = Slice();
    if (!Live) return Out;
    for (const auto& Cue : Live->threats(RadiusMetres))
    {
        FSurvivalThreatCue& Row = Out.AddDefaulted_GetRef();
        Row.AgentId = LexToString(static_cast<uint64>(Cue.id.value));
        Row.bHuman = Cue.human;
        Row.PositionCm = SurvivalUnits::ToUnreal(Cue.position);
        Row.YawDegrees = FMath::RadiansToDegrees(Cue.heading);
        Row.Infected = static_cast<ESurvivalInfectedTactic>(Cue.infected);
        Row.Human = static_cast<ESurvivalHumanTactic>(Cue.tactic);
    }
    return Out;
}

FSurvivalSuppressionView USurvivalCombatComponent::Suppression() const
{
    FSurvivalSuppressionView Out;
    if (const auto* Live = Slice())
    {
        const auto Feel = Live->suppression();
        Out.LowPassHz = Feel.low_pass_hz;
        Out.Vignette = Feel.vignette;
    }
    return Out;
}
