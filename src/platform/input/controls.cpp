#include "platform/input/controls.h"

#include <SDL3/SDL.h>

#include "platform/input/pc_input.h"

namespace msr {

// The face buttons lie on the keyboard as they do on the console, and go by position on a gamepad.
const std::array<ControlDefault, kControlCount> kControls = {{
    {"a", "L", "east"}, {"b", "K", "south"}, {"x", "I", "north"}, {"y", "J", "west"},
    {"l", "Q", "leftshoulder"}, {"r", "E", "rightshoulder"}, {"zl", "", ""}, {"zr", "", ""},
    {"start", "Return", "start"}, {"select", "Backspace", ""},
    {"up", "Up", "dpup"}, {"down", "Down", "dpdown"}, {"left", "Left", "dpleft"}, {"right", "Right", "dpright"},
    {"circle_up", "W", ""}, {"circle_down", "S", ""}, {"circle_left", "A", ""}, {"circle_right", "D", ""},
    {"second_up", "Keypad 8", ""}, {"second_down", "Keypad 2", ""}, {"second_left", "Keypad 4", ""}, {"second_right", "Keypad 6", ""},
    {"map", "M", "back"},
    {"ball", "U", "lefttrigger"}, {"super_missile", "O", "righttrigger"}, {"switch_beam", "F", "rightstick"}, {"grapple_beam", "G", ""},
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

bool is_gamepad_button(const std::string& name) {
    return gamepad_source(name) != kNoSource;
}

}  // namespace msr
