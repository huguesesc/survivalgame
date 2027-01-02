#include "SurvivalInputConfig.h"
#include "InputCoreTypes.h"
#include "InputMappingContext.h"
#include "InputModifiers.h"
#include "InputTriggers.h"
#include <type_traits>

namespace
{
constexpr survival_core::Action ButtonActions[] = {
    survival_core::Action::Crouch, survival_core::Action::Sprint, survival_core::Action::Interact,
    survival_core::Action::ToggleInventory, survival_core::Action::QuickSlot1,
    survival_core::Action::QuickSlot2, survival_core::Action::QuickSlot3,
    survival_core::Action::QuickSlot4, survival_core::Action::ToggleFlashlight,
    survival_core::Action::ToggleTablet, survival_core::Action::PrimaryAction,
    survival_core::Action::SecondaryAction, survival_core::Action::LeanLeft,
    survival_core::Action::LeanRight, survival_core::Action::Freelook, survival_core::Action::Reload,
    survival_core::Action::EnterExitVehicle, survival_core::Action::QuickHeal,
    survival_core::Action::SaveSnapshot, survival_core::Action::TogglePerspective
};
static_assert(UE_ARRAY_COUNT(ButtonActions) == static_cast<int>(ESurvivalButton::TogglePerspective) + 1);

enum class EPress : uint8 { Plain, Tap, Hold };

UInputAction* NewAction(UObject* Outer, EInputActionValueType Type)
{
    auto* Action = NewObject<UInputAction>(Outer);
    Action->ValueType = Type;
    return Action;
}

template<class T>
void Map(FSurvivalInputSet& Set, T Button, const FKey& Key, EPress Press = EPress::Plain)
{
    auto& Action = [&]() -> TObjectPtr<UInputAction>&
    {
        if constexpr (std::is_same_v<T, EPilotCommand>) return Set.Pilot.FindOrAdd(Button);
        else return Set.Buttons.FindOrAdd(Button);
    }();
    if (!Action) Action = NewAction(Set.Context, EInputActionValueType::Boolean);
    FEnhancedActionKeyMapping& Mapping = Set.Context->MapKey(Action, Key);
    if (Press == EPress::Tap)
    {
        auto* Tap = NewObject<UInputTriggerTap>(Set.Context);
        Tap->TapReleaseTimeThreshold = 0.3f;
        Mapping.Triggers.Add(Tap);
    }
    else if (Press == EPress::Hold)
    {
        auto* Hold = NewObject<UInputTriggerHold>(Set.Context);
        Hold->HoldTimeThreshold = 0.3f;
        Mapping.Triggers.Add(Hold);
    }
}

void MapMoveKey(FSurvivalInputSet& Set, const FKey& Key, bool bForwardAxis, bool bNegative)
{
    FEnhancedActionKeyMapping& Mapping = Set.Context->MapKey(Set.Move, Key);
    if (bForwardAxis) Mapping.Modifiers.Add(NewObject<UInputModifierSwizzleAxis>(Set.Context));
    if (bNegative) Mapping.Modifiers.Add(NewObject<UInputModifierNegate>(Set.Context));
}

void Begin(FSurvivalInputSet& Set, UObject* Outer)
{
    Set.Context = NewObject<UInputMappingContext>(Outer);
    Set.Move = NewAction(Set.Context, EInputActionValueType::Axis2D);
    Set.Look = NewAction(Set.Context, EInputActionValueType::Axis2D);
}
}

survival_core::Action ToCoreAction(ESurvivalButton Button)
{
    const int32 Index = static_cast<int32>(Button);
    check(Index < UE_ARRAY_COUNT(ButtonActions));
    return ButtonActions[Index];
}

USurvivalInputConfig* USurvivalInputConfig::CreatePrototype(UObject* Outer)
{
    using enum ESurvivalButton;
    auto* Config = NewObject<USurvivalInputConfig>(Outer);

    FSurvivalInputSet& Keys = Config->KeyboardMouse;
    Begin(Keys, Config);
    MapMoveKey(Keys, EKeys::W, true, false);
    MapMoveKey(Keys, EKeys::S, true, true);
    MapMoveKey(Keys, EKeys::D, false, false);
    MapMoveKey(Keys, EKeys::A, false, true);
    Keys.Context->MapKey(Keys.Look, EKeys::Mouse2D);
    Map(Keys, EPilotCommand::Jump, EKeys::SpaceBar);
    Map(Keys, EPilotCommand::LoadSnapshot, EKeys::F9);
    Map(Keys, EPilotCommand::Respawn, EKeys::Enter);
    Map(Keys, EPilotCommand::CycleWeapon, EKeys::X);
    Map(Keys, Crouch, EKeys::C);
    Map(Keys, Sprint, EKeys::LeftShift);
    Map(Keys, Interact, EKeys::F);
    Map(Keys, ToggleInventory, EKeys::Tab);
    Map(Keys, ToggleInventory, EKeys::I);
    Map(Keys, QuickSlot1, EKeys::One);
    Map(Keys, QuickSlot2, EKeys::Two);
    Map(Keys, QuickSlot3, EKeys::Three);
    Map(Keys, QuickSlot4, EKeys::Four);
    Map(Keys, ToggleFlashlight, EKeys::L);
    Map(Keys, ToggleTablet, EKeys::T);
    Map(Keys, PrimaryAction, EKeys::LeftMouseButton);
    Map(Keys, SecondaryAction, EKeys::RightMouseButton);
    Map(Keys, LeanLeft, EKeys::Q);
    Map(Keys, LeanRight, EKeys::E);
    Map(Keys, Freelook, EKeys::LeftAlt);
    Map(Keys, Reload, EKeys::R);
    Map(Keys, EnterExitVehicle, EKeys::V);
    Map(Keys, QuickHeal, EKeys::H);
    Map(Keys, SaveSnapshot, EKeys::F5);
    Map(Keys, TogglePerspective, EKeys::P);

    FSurvivalInputSet& Pad = Config->Gamepad;
    Begin(Pad, Config);
    Pad.Context->MapKey(Pad.Move, EKeys::Gamepad_Left2D);
    Pad.Context->MapKey(Pad.Look, EKeys::Gamepad_Right2D);
    Map(Pad, Crouch, EKeys::Gamepad_FaceButton_Right);
    Map(Pad, Sprint, EKeys::Gamepad_LeftThumbstick);
    Map(Pad, Interact, EKeys::Gamepad_FaceButton_Left, EPress::Tap);
    Map(Pad, EnterExitVehicle, EKeys::Gamepad_FaceButton_Left, EPress::Hold);
    Map(Pad, ToggleInventory, EKeys::Gamepad_Special_Right, EPress::Tap);
    Map(Pad, EPilotCommand::LoadSnapshot, EKeys::Gamepad_Special_Right, EPress::Hold);
    Map(Pad, QuickSlot1, EKeys::Gamepad_DPad_Up);
    Map(Pad, QuickSlot2, EKeys::Gamepad_DPad_Right);
    Map(Pad, QuickSlot3, EKeys::Gamepad_DPad_Down);
    Map(Pad, QuickSlot4, EKeys::Gamepad_DPad_Left, EPress::Tap);
    Map(Pad, EPilotCommand::CycleWeapon, EKeys::Gamepad_DPad_Left, EPress::Hold);
    Map(Pad, ToggleFlashlight, EKeys::Gamepad_RightThumbstick, EPress::Tap);
    Map(Pad, Freelook, EKeys::Gamepad_RightThumbstick, EPress::Hold);
    Map(Pad, ToggleTablet, EKeys::Gamepad_Special_Left, EPress::Tap);
    Map(Pad, SaveSnapshot, EKeys::Gamepad_Special_Left, EPress::Hold);
    Map(Pad, PrimaryAction, EKeys::Gamepad_RightTrigger);
    Map(Pad, SecondaryAction, EKeys::Gamepad_LeftTrigger);
    Map(Pad, LeanLeft, EKeys::Gamepad_LeftShoulder);
    Map(Pad, LeanRight, EKeys::Gamepad_RightShoulder);
    Map(Pad, EPilotCommand::Jump, EKeys::Gamepad_FaceButton_Bottom, EPress::Tap);
    Map(Pad, Reload, EKeys::Gamepad_FaceButton_Top, EPress::Tap);
    Map(Pad, TogglePerspective, EKeys::Gamepad_FaceButton_Bottom, EPress::Hold);
    Map(Pad, QuickHeal, EKeys::Gamepad_FaceButton_Top, EPress::Hold);
    return Config;
}
