#include "SurvivalCharacterBase.h"
#include "EnhancedInputComponent.h"
#include "Engine/GameInstance.h"
#include "SurvivalCoreSubsystem.h"

namespace
{
survival_core::InputDevice SourceDevice(bool bGamepad)
{
    return bGamepad ? survival_core::InputDevice::Gamepad : survival_core::InputDevice::KeyboardMouse;
}

constexpr survival_core::Action ButtonActions[] = {
    survival_core::Action::Crouch, survival_core::Action::Sprint, survival_core::Action::Interact,
    survival_core::Action::ToggleInventory, survival_core::Action::QuickSlot1,
    survival_core::Action::QuickSlot2, survival_core::Action::QuickSlot3,
    survival_core::Action::QuickSlot4, survival_core::Action::ToggleFlashlight,
    survival_core::Action::ToggleTablet, survival_core::Action::PrimaryAction,
    survival_core::Action::SecondaryAction
};
static_assert(UE_ARRAY_COUNT(ButtonActions) == static_cast<int>(ESurvivalButton::SecondaryAction) + 1);
}

USurvivalCoreSubsystem* ASurvivalCharacterBase::Core() const
{
    UGameInstance* Instance = GetGameInstance();
    return Instance ? Instance->GetSubsystem<USurvivalCoreSubsystem>() : nullptr;
}

void ASurvivalCharacterBase::SetupPlayerInputComponent(UInputComponent* PlayerInputComponent)
{
    Super::SetupPlayerInputComponent(PlayerInputComponent);
    auto* Input = Cast<UEnhancedInputComponent>(PlayerInputComponent);
    if (!Input || !InputConfig) return;

    TSet<const UInputAction*> Bound;
    auto Accept = [&Bound](const UInputAction* Action, EInputActionValueType Type)
    {
        if (!Action || !ensure(Action->ValueType == Type && !Bound.Contains(Action))) return false;
        Bound.Add(Action);
        return true;
    };
    auto BindSet = [&](const FSurvivalInputSet& Set, bool bGamepad)
    {
        if (Accept(Set.Move.Get(), EInputActionValueType::Axis2D))
            Input->BindAction(Set.Move.Get(), ETriggerEvent::Triggered, this,
                              &ASurvivalCharacterBase::HandleAxes, bGamepad, false);
        if (Accept(Set.Look.Get(), EInputActionValueType::Axis2D))
            Input->BindAction(Set.Look.Get(), ETriggerEvent::Triggered, this,
                              &ASurvivalCharacterBase::HandleAxes, bGamepad, true);
        for (const auto& Pair : Set.Buttons)
        {
            const UInputAction* Action = Pair.Value.Get();
            if (!Accept(Action, EInputActionValueType::Boolean)) continue;
            Input->BindAction(Action, ETriggerEvent::Started, this,
                              &ASurvivalCharacterBase::HandleButton, bGamepad, Pair.Key, true);
            Input->BindAction(Action, ETriggerEvent::Completed, this,
                              &ASurvivalCharacterBase::HandleButton, bGamepad, Pair.Key, false);
            Input->BindAction(Action, ETriggerEvent::Canceled, this,
                              &ASurvivalCharacterBase::HandleButton, bGamepad, Pair.Key, false);
        }
    };
    BindSet(InputConfig->KeyboardMouse, false);
    BindSet(InputConfig->Gamepad, true);
}

double ASurvivalCharacterBase::SoftMovementMultiplier() const
{
    const auto* Host = Core();
    if (!Host || RigId <= 0 || ComfortableGrams < 0) return 1.0;
    return Host->MovementMultiplier({static_cast<uint64>(RigId)}, static_cast<uint64>(ComfortableGrams));
}

void ASurvivalCharacterBase::HandleAxes(const FInputActionValue& Value, bool bGamepad, bool bLook)
{
    auto* Host = Core();
    if (!Host) return;
    const auto Axes = Host->RouteAxes(SourceDevice(bGamepad), bLook, Value.Get<FVector2D>());
    if (bLook)
    {
        AddControllerYawInput(static_cast<float>(Axes.X));
        AddControllerPitchInput(static_cast<float>(Axes.Y));
    }
    else
    {
        const double Scale = SoftMovementMultiplier();
        AddMovementInput(GetActorRightVector(), static_cast<float>(Axes.X * Scale));
        AddMovementInput(GetActorForwardVector(), static_cast<float>(Axes.Y * Scale));
    }
}

void ASurvivalCharacterBase::HandleButton(const FInputActionValue&, bool bGamepad,
                                          ESurvivalButton Button, bool bPressed)
{
    auto* Host = Core();
    const uint8 Index = static_cast<uint8>(Button);
    if (!Host || Index >= UE_ARRAY_COUNT(ButtonActions)) return;
    const auto Event = Host->RouteButton(SourceDevice(bGamepad), ButtonActions[Index], bPressed);
    OnSemanticButton(Button, Event.value != 0.0);
}
