#include "platform/input/controls.h"

#include <SDL3/SDL.h>

#include "platform/input/pc_input.h"
#include "rekit/controls.h"

namespace msr {

// The face buttons lie on the keyboard as they do on the console, and go by position on a gamepad.
const std::array<ControlDefault, kControlCount> kControls = {{
    {"a", "L", "east", false}, {"b", "K", "south", false}, {"x", "I", "north", false}, {"y", "J", "west", false},
    {"l", "Q", "leftshoulder", false}, {"r", "E", "rightshoulder", false}, {"zl", "", "", true}, {"zr", "", "", true},
    {"start", "Return", "start", true}, {"select", "Backspace", "", true},
    {"up", "Up", "dpup", false}, {"down", "Down", "dpdown", false}, {"left", "Left", "dpleft", false}, {"right", "Right", "dpright", false},
    {"circle_up", "W", "", false}, {"circle_down", "S", "", false}, {"circle_left", "A", "", false}, {"circle_right", "D", "", false},
    {"second_up", "Keypad 8", "", false}, {"second_down", "Keypad 2", "", false}, {"second_left", "Keypad 4", "", false}, {"second_right", "Keypad 6", "", false},
    {"map", "M", "back", true},
    {"ball", "U", "lefttrigger", true}, {"super_missile", "O", "righttrigger", false}, {"switch_beam", "F", "rightstick", true}, {"grapple_beam", "G", "", true},
    {"map_to_samus", "H", "leftstick", true},
}};

ControlSettings::ControlSettings() {
    for (int i = 0; i < kControlCount; ++i) {
        if (kControls[i].key[0])
            keys[i] = {kControls[i].key};
        if (kControls[i].button[0])
            buttons[i] = {kControls[i].button};
    }
}

ControlSettings ControlSettings::on_gamepad(const std::string& guid) const {
    ControlSettings all = *this;
    const auto own = gamepads.find(guid);
    if (own == gamepads.end())
        return all;
    for (const auto& [control, names] : own->second.buttons)
        all.buttons[static_cast<size_t>(control)] = names;
    if (!own->second.circle_pad.empty())
        all.circle_pad = own->second.circle_pad;
    return all;
}

bool is_key(const std::string& name) {
    return SDL_GetScancodeFromName(name.c_str()) != SDL_SCANCODE_UNKNOWN;
}

bool read_gamepad_input(const std::string& text, GamepadInput* out) {
    rekit::PadInput two;
    if (is_gamepad_button(text))
        *out = {"", text};
    else if (rekit::read_pad_input(text, &two))
        *out = {two.held, two.pressed};
    else
        return false;
    return true;
}

bool may_be_two(Control control) { return control < kCircleUp || control > kSecondRight; }

bool is_gamepad_button(const std::string& name) {
    return gamepad_source(name) != kNoSource;
}

}  // namespace msr
