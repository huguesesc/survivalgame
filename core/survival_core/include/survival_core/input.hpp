#pragma once

#include <array>
#include <optional>

namespace survival_core {

enum class InputDevice { KeyboardMouse, Gamepad };
enum class Action {
    MoveX, MoveY, LookX, LookY, Crouch, Sprint, Interact, ToggleInventory,
    QuickSlot1, QuickSlot2, QuickSlot3, QuickSlot4, ToggleFlashlight, ToggleTablet,
    PrimaryAction, SecondaryAction
};

struct ActionEvent {
    Action action;
    double value;
    bool operator==(const ActionEvent&) const = default;
};

struct ContextHint {
    Action suggestion;
    InputDevice glyphs;
};

// Adapters supply semantic button events and paired axes. No physical bindings
// or gameplay state live here. A prompt cannot generate a command.
class InputRouter {
public:
    InputDevice active_device() const { return active_; }
    ActionEvent button(InputDevice device, Action action, bool pressed);
    std::array<ActionEvent, 2> axes(InputDevice device, bool look, double x, double y,
                                    double deadzone = 0.18);
    std::optional<ContextHint> prompt(std::optional<ActionEvent> explicit_action,
                                      std::optional<Action> suggestion) const;
private:
    InputDevice active_{InputDevice::KeyboardMouse};
};

} // namespace survival_core
