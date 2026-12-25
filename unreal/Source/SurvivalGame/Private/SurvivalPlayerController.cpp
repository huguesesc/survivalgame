#include "SurvivalPlayerController.h"
#include "Engine/LocalPlayer.h"
#include "Engine/World.h"
#include "EnhancedInputComponent.h"
#include "EnhancedInputSubsystems.h"
#include "InputMappingContext.h"
#include "SurvivalBodycamComponent.h"
#include "SurvivalCharacter.h"
#include "SurvivalInventoryViewModel.h"
#include "SurvivalSimulationSubsystem.h"

namespace sc = survival_core;

namespace
{
sc::InputDevice SourceDevice(bool bGamepad)
{
    return bGamepad ? sc::InputDevice::Gamepad : sc::InputDevice::KeyboardMouse;
}
}

USurvivalSimulationSubsystem* ASurvivalPlayerController::Host() const
{
    const UWorld* World = GetWorld();
    return World ? World->GetSubsystem<USurvivalSimulationSubsystem>() : nullptr;
}

sc::SliceCoordinator* ASurvivalPlayerController::Slice() const
{
    if (!IsLocalController()) return nullptr;
    const auto* Simulation = Host();
    return Simulation ? Simulation->Slice() : nullptr;
}

void ASurvivalPlayerController::BeginPlay()
{
    Super::BeginPlay();
    if (!IsLocalController()) return;
    InventoryViewModel = NewObject<USurvivalInventoryViewModel>(this);
    InventoryViewModel->Bind(Host());
    SetInputMode(FInputModeGameOnly());
    auto* Local = GetLocalPlayer();
    auto* Input = Local ? Local->GetSubsystem<UEnhancedInputLocalPlayerSubsystem>() : nullptr;
    if (!Input || !InputConfig) return;
    // Both contexts stay active so either device works at any time (Q040 is still open).
    for (const auto* Set : {&InputConfig->KeyboardMouse, &InputConfig->Gamepad})
        if (Set->Context) Input->AddMappingContext(Set->Context, 0);
}

void ASurvivalPlayerController::SetupInputComponent()
{
    Super::SetupInputComponent();
    if (!InputConfig) InputConfig = USurvivalInputConfig::CreatePrototype(this);
    auto* Input = Cast<UEnhancedInputComponent>(InputComponent);
    if (!ensure(Input)) return;

    // One action asset per device is what identifies the source. Reject shared or mistyped assets.
    TSet<const UInputAction*> Bound;
    auto Accept = [&Bound](const UInputAction* Action, EInputActionValueType Type)
    {
        if (!Action || !ensure(Action->ValueType == Type && !Bound.Contains(Action))) return false;
        Bound.Add(Action);
        return true;
    };
    auto BindSet = [&](const FSurvivalInputSet& Set, bool bGamepad)
    {
        for (const bool bLook : {false, true})
        {
            const UInputAction* Axis = bLook ? Set.Look.Get() : Set.Move.Get();
            if (!Accept(Axis, EInputActionValueType::Axis2D)) continue;
            // Completed delivers the zero that releases vehicle controls.
            for (const auto Event : {ETriggerEvent::Triggered, ETriggerEvent::Completed})
                Input->BindAction(Axis, Event, this, &ASurvivalPlayerController::HandleAxes, bGamepad, bLook);
        }
        for (const auto& Pair : Set.Buttons)
        {
            const UInputAction* Action = Pair.Value.Get();
            if (!Accept(Action, EInputActionValueType::Boolean)) continue;
            // Triggered respects tap and hold triggers. InputState reduces its repeats to one press.
            Input->BindAction(Action, ETriggerEvent::Triggered, this,
                              &ASurvivalPlayerController::HandleButton, bGamepad, Pair.Key, true);
            Input->BindAction(Action, ETriggerEvent::Completed, this,
                              &ASurvivalPlayerController::HandleButton, bGamepad, Pair.Key, false);
            Input->BindAction(Action, ETriggerEvent::Canceled, this,
                              &ASurvivalPlayerController::HandleButton, bGamepad, Pair.Key, false);
        }
    };
    BindSet(InputConfig->KeyboardMouse, false);
    BindSet(InputConfig->Gamepad, true);
}

void ASurvivalPlayerController::HandleAxes(const FInputActionValue& Value, bool bGamepad, bool bLook)
{
    auto* Live = Slice();
    if (!Live) return;
    const FVector2D Raw = Value.Get<FVector2D>();
    const auto Device = SourceDevice(bGamepad);
    const auto Events = Live->axes(Device, bLook, Raw.X, Raw.Y);
    auto* Survivor = GetPawn<ASurvivalCharacter>();
    if (!bLook)
    {
        if (Survivor) Survivor->ApplyMove(FVector2D(Events[0].value, Events[1].value));
        return;
    }
    const sc::LookTuning Tuning{DegreesPerMouseUnit, StickDegreesPerSecond};
    const double Frame = GetWorld()->GetDeltaSeconds();
    const double Yaw = sc::look_degrees(Device, Events[0].value, Frame, Tuning);
    const double Pitch = sc::look_degrees(Device, Events[1].value, Frame, Tuning);
    if (Survivor && Live->input().held(sc::Action::Freelook)) Survivor->GetBodycam()->AddFreelook(Yaw, Pitch);
    // Set degrees directly. AddYawInput would apply the project's legacy input scales.
    else if (!IsLookInputIgnored()) SetControlRotation(GetControlRotation() + FRotator(Pitch, Yaw, 0));
}

void ASurvivalPlayerController::HandleButton(const FInputActionValue&, bool bGamepad,
                                             ESurvivalButton Button, bool bPressed)
{
    auto* Live = Slice();
    if (!Live) return;
    const auto Action = ToCoreAction(Button);
    const bool bNewInteraction = bPressed && Action == sc::Action::Interact && !Live->input().held(Action);
    const auto Offer = bNewInteraction ? Live->hud().offer : std::nullopt;
    const auto Result = Live->button(SourceDevice(bGamepad), Action, bPressed);
    if (!Offer || !Result) return;
    AActor* Target = Host()->FindInteractable(Offer->target);
    if (Target && Target->Implements<USurvivalInteractable>())
        ISurvivalInteractable::Execute_PresentInteraction(Target, static_cast<ESurvivalInteractionVerb>(Offer->verb));
}

void ASurvivalPlayerController::PlayerTick(float DeltaTime)
{
    Super::PlayerTick(DeltaTime);
    if (const auto* Live = Slice())
    {
        SyncInventory(*Live, DeltaTime);
        SyncPrompt(*Live);
    }
}

void ASurvivalPlayerController::SyncInventory(const sc::SliceCoordinator& Live, float DeltaTime)
{
    if (!InventoryViewModel) return;
    const bool bVisible = Live.focus() != sc::UiFocus::Gameplay;
    const bool bChanged = bVisible != bInventoryVisible;
    RefreshDelay -= DeltaTime;
    if (bVisible && (bChanged || RefreshDelay <= 0))
    {
        InventoryViewModel->Refresh();
        RefreshDelay = 0.1f;
    }
    if (!bChanged) return;
    bInventoryVisible = bVisible;
    if (bVisible) SetInputMode(FInputModeGameAndUI().SetHideCursorDuringCapture(false));
    else SetInputMode(FInputModeGameOnly());
    SetShowMouseCursor(bVisible && Live.hud().glyphs == sc::InputDevice::KeyboardMouse);
    OnInventoryVisibilityChanged(bVisible);
}

void ASurvivalPlayerController::SyncPrompt(const sc::SliceCoordinator& Live)
{
    const auto Hud = Live.hud();
    const auto Verb = Hud.offer ? static_cast<ESurvivalInteractionVerb>(Hud.offer->verb) : ESurvivalInteractionVerb::None;
    const bool bAvailable = Hud.offer && Hud.offer->availability;
    const bool bGamepadGlyphs = Hud.glyphs == sc::InputDevice::Gamepad;
    const uint8 State = static_cast<uint8>(static_cast<uint8>(Verb) << 2 | (bAvailable ? 2 : 0) | (bGamepadGlyphs ? 1 : 0));
    if (State == PromptState) return;
    PromptState = State;
    OnPromptChanged(Verb, bAvailable, bGamepadGlyphs);
}
