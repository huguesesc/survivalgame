#include "survival_core/input.hpp"

#include <algorithm>
#include <cmath>

namespace survival_core {

ActionEvent InputRouter::button(InputDevice device, Action action, bool pressed) {
    if (pressed) active_ = device;
    return {action, pressed ? 1.0 : 0.0};
}

std::array<ActionEvent, 2> InputRouter::axes(InputDevice device, bool look, double x, double y,
                                             double deadzone) {
    if (!std::isfinite(x) || !std::isfinite(y)) x = y = 0;
    if (device == InputDevice::Gamepad) {
        const double magnitude = std::hypot(x, y);
        if (!(deadzone >= 0 && deadzone < 1) || magnitude <= deadzone) x = y = 0;
        else {
            const double scale = (std::min(magnitude, 1.0) - deadzone) / (1 - deadzone);
            x = x / magnitude * scale;
            y = y / magnitude * scale;
        }
    }
    if (x != 0 || y != 0) active_ = device;
    return {{{look ? Action::LookX : Action::MoveX, x},
             {look ? Action::LookY : Action::MoveY, y}}};
}

std::optional<ContextHint> InputRouter::prompt(std::optional<ActionEvent> explicit_action,
                                               std::optional<Action> suggestion) const {
    if (explicit_action) return ContextHint{explicit_action->action, active_};
    if (suggestion) return ContextHint{*suggestion, active_};
    return std::nullopt;
}

bool accepts(UiFocus focus, Action action) {
    if (focus == UiFocus::Gameplay) return true;
    return focus == UiFocus::Inventory &&
        (action == Action::ToggleInventory || action == Action::ToggleTablet ||
         action == Action::QuickHeal || action == Action::SaveSnapshot);
}

bool InputState::apply(InputDevice device, Action action, bool pressed, UiFocus focus) {
    const auto bit = static_cast<std::size_t>(action);
    const auto source = static_cast<std::size_t>(device);
    if (bit >= action_count || source >= down_.size()) return false;
    const bool was_down = down_[0][bit] || down_[1][bit];
    down_[source][bit] = pressed;
    if (!pressed) {
        if (!down_[0][bit] && !down_[1][bit]) suppressed_.reset(bit);
        return false;
    }
    if (was_down) return false;
    suppressed_[bit] = !accepts(focus, action);
    return !suppressed_[bit];
}

bool InputState::held(Action action) const {
    const auto bit = static_cast<std::size_t>(action);
    return bit < action_count && (down_[0][bit] || down_[1][bit]) && !suppressed_[bit];
}

double look_degrees(InputDevice device, double value, double frame_sec, LookTuning tuning) {
    const double scale = device == InputDevice::Gamepad
        ? tuning.stick_degrees_per_second * std::clamp(frame_sec, 0.0, 0.1)
        : tuning.degrees_per_mouse_unit;
    const double degrees = value * scale;
    return std::isfinite(degrees) ? degrees : 0;
}

} // namespace survival_core
