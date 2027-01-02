#pragma once

#include <array>
#include <bitset>
#include <cstddef>
#include <optional>

namespace survival_core {

enum class InputDevice { KeyboardMouse, Gamepad };
enum class Action {
    MoveX, MoveY, LookX, LookY, Crouch, Sprint, Interact, ToggleInventory,
    QuickSlot1, QuickSlot2, QuickSlot3, QuickSlot4, ToggleFlashlight, ToggleTablet,
    PrimaryAction, SecondaryAction, LeanLeft, LeanRight, Freelook, Reload,
    EnterExitVehicle, QuickHeal, SaveSnapshot, TogglePerspective
};
inline constexpr std::size_t action_count = static_cast<std::size_t>(Action::TogglePerspective) + 1;

// Text entry swallows every shortcut. The inventory keeps only its own.
enum class UiFocus { Gameplay, Inventory, TextEntry };
bool accepts(UiFocus focus, Action action);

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

// Reduces repeated button events from both devices to edges and holds.
class InputState {
public:
    // True only for the first accepted press. Repeats while held are ignored.
    bool apply(InputDevice device, Action action, bool pressed, UiFocus focus);
    bool held(Action action) const;
    double lean() const { return double(held(Action::LeanRight)) - double(held(Action::LeanLeft)); }
    // Ignore current holds until each button is physically released.
    void suppress_held() { suppressed_ = down_[0] | down_[1]; }
private:
    std::array<std::bitset<action_count>, 2> down_{};
    std::bitset<action_count> suppressed_{};
};

struct LookTuning {
    double degrees_per_mouse_unit{2.5}, stick_degrees_per_second{150};
};
// Mouse input is already a displacement. Stick input is a rate and needs frame time.
double look_degrees(InputDevice device, double value, double frame_sec, LookTuning tuning = {});

} // namespace survival_core
