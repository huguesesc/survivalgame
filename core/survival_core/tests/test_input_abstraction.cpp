#include "check.hpp"
#include "survival_core/input.hpp"

#include <cmath>

using namespace survival_core;

int main() {
    using enum Action;
    using enum InputDevice;
    InputRouter input;
    CHECK(input.active_device() == KeyboardMouse);
    CHECK(!input.prompt({},{}));
    for (auto action : {Crouch, Sprint, Interact, ToggleInventory, QuickSlot1, QuickSlot2,
                        QuickSlot3, QuickSlot4, ToggleFlashlight, ToggleTablet,
                        PrimaryAction, SecondaryAction, LeanLeft, LeanRight,
                        Freelook, Reload, EnterExitVehicle, QuickHeal, SaveSnapshot, TogglePerspective}) {
        auto key = input.button(KeyboardMouse,action,true);
        CHECK(key == ActionEvent{action,1});
        CHECK(input.active_device() == KeyboardMouse);
        auto pad = input.button(Gamepad,action,true);
        CHECK(pad == key);
        CHECK(input.active_device() == Gamepad);
        CHECK(input.button(KeyboardMouse,action,false) == input.button(Gamepad,action,false));
        CHECK(input.active_device() == Gamepad);
        CHECK(input.prompt(pad,Interact)->suggestion == action);
        CHECK(input.prompt(pad,ToggleTablet)->suggestion == action);
    }
    for (bool look : {true,false}) {
        auto horizontal = input.axes(KeyboardMouse,look,1,0);
        auto vertical = input.axes(KeyboardMouse,look,0,-1);
        CHECK(horizontal[0] == ActionEvent{look ? LookX : MoveX,1});
        CHECK(vertical[1] == ActionEvent{look ? LookY : MoveY,-1});
        CHECK(horizontal == input.axes(Gamepad,look,1,0));
        CHECK(vertical == input.axes(Gamepad,look,0,-1));
    }
    auto command = input.button(KeyboardMouse,ToggleInventory,true);
    auto drift = input.axes(Gamepad,false,0.12,0.15,0.2);
    CHECK(drift[0].value == 0 && drift[1].value == 0);
    CHECK(input.active_device() == KeyboardMouse);
    CHECK(input.prompt(command,ToggleTablet)->suggestion == ToggleInventory);
    CHECK(input.prompt({},Interact)->glyphs == KeyboardMouse);
    CHECK(input.prompt({},Interact)->suggestion == Interact);
    auto stick = input.axes(Gamepad,false,0.36,-0.48,0.2);
    CHECK(std::abs(stick[0].value - 0.3) < 1e-12);
    CHECK(std::abs(stick[1].value + 0.4) < 1e-12);
    CHECK(input.prompt({},Interact)->glyphs == Gamepad);
    auto corner = input.axes(Gamepad,true,1,1);
    CHECK(std::abs(std::hypot(corner[0].value,corner[1].value)-1) < 1e-12);
    CHECK(input.axes(KeyboardMouse,true,0.01,0)[0].value == 0.01);
    CHECK(input.active_device() == KeyboardMouse);

    // Repeated Enhanced Input events become one edge, shared across devices.
    using enum UiFocus;
    InputState state;
    CHECK(state.apply(KeyboardMouse,Sprint,true,Gameplay));
    CHECK(!state.apply(KeyboardMouse,Sprint,true,Gameplay) && state.held(Sprint));
    CHECK(!state.apply(Gamepad,Sprint,true,Gameplay));
    CHECK(!state.apply(KeyboardMouse,Sprint,false,Gameplay) && state.held(Sprint));
    CHECK(!state.apply(Gamepad,Sprint,false,Gameplay) && !state.held(Sprint));
    CHECK(state.apply(Gamepad,LeanLeft,true,Gameplay) && state.lean() == -1);
    CHECK(state.apply(KeyboardMouse,LeanRight,true,Gameplay) && state.lean() == 0);
    // A focus change ignores held buttons until release, so menus cannot leak or flicker.
    CHECK(state.apply(KeyboardMouse,ToggleInventory,true,Gameplay));
    state.suppress_held();
    CHECK(!state.held(LeanLeft) && !state.held(LeanRight));
    CHECK(!state.apply(KeyboardMouse,ToggleInventory,true,Inventory));
    CHECK(!state.apply(KeyboardMouse,ToggleInventory,false,Inventory));
    CHECK(!state.apply(KeyboardMouse,ToggleInventory,true,TextEntry));
    CHECK(!state.apply(KeyboardMouse,ToggleInventory,true,Inventory)); // Typed key stays inert.
    CHECK(!state.apply(KeyboardMouse,ToggleInventory,false,Inventory));
    CHECK(state.apply(KeyboardMouse,ToggleInventory,true,Inventory));
    CHECK(!state.apply(KeyboardMouse,PrimaryAction,true,Inventory) && !state.held(PrimaryAction));
    CHECK(accepts(Gameplay,TogglePerspective) && !accepts(Inventory,TogglePerspective) && !accepts(TextEntry,TogglePerspective));
    CHECK(!state.apply(KeyboardMouse,static_cast<Action>(99),true,Gameplay));

    CHECK(look_degrees(KeyboardMouse,2,0.5) == look_degrees(KeyboardMouse,2,0.001));
    CHECK(std::abs(look_degrees(Gamepad,1,1./30) - 2*look_degrees(Gamepad,1,1./60)) < 1e-12);
    CHECK(look_degrees(Gamepad,NAN,0.01) == 0);
}
