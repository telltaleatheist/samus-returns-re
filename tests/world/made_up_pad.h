// A gamepad that is only made up, and what a test presses on it by the control's name.
#pragma once
#include "by_keys.h"

#include "platform/input/controls.h"

namespace {

SDL_Joystick* made_up_pad() {
    SDL_SetHint(SDL_HINT_JOYSTICK_HIDAPI, "0"), SDL_SetHint(SDL_HINT_JOYSTICK_MFI, "0"), SDL_SetHint(SDL_HINT_JOYSTICK_IOKIT, "0");   // none of the ones on the desk
    SDL_SetHint(SDL_HINT_JOYSTICK_ALLOW_BACKGROUND_EVENTS, "1");
    SDL_VirtualJoystickDesc what;
    SDL_INIT_INTERFACE(&what);
    what.type = SDL_JOYSTICK_TYPE_GAMEPAD, what.naxes = SDL_GAMEPAD_AXIS_COUNT, what.nbuttons = SDL_GAMEPAD_BUTTON_COUNT;
    const bool ready = SDL_InitSubSystem(SDL_INIT_GAMEPAD) && keyboard->start();
    SDL_Joystick* const its = ready ? SDL_OpenJoystick(SDL_AttachVirtualJoystick(&what)) : nullptr;
    check(its, "SDL has a made-up gamepad");
    if (its)
        for (const auto trigger : {SDL_GAMEPAD_AXIS_LEFT_TRIGGER, SDL_GAMEPAD_AXIS_RIGHT_TRIGGER}) SDL_SetJoystickVirtualAxis(its, trigger, SDL_JOYSTICK_AXIS_MIN);
    return its;
}

// A control of the gamepad by its name, or "key " and that of a key.
void press(const std::string& control, bool down) {
    static SDL_Joystick* const pad = made_up_pad();
    if (control.starts_with("key ")) {
        SDL_Event key{};
        key.type = down ? SDL_EVENT_KEY_DOWN : SDL_EVENT_KEY_UP;
        key.key.scancode = SDL_GetScancodeFromName(control.c_str() + 4), key.key.down = down;
        return keyboard->handle_event(key);
    }
    if (!pad) return;
    if (control == "stick up" || control == "stick down") {
        SDL_SetJoystickVirtualAxis(pad, SDL_GAMEPAD_AXIS_LEFTY, Sint16(!down ? 0 : control == "stick up" ? -32767 : 32767));
    } else {
        const size_t at = size_t(std::find_if(kControls.begin(), kControls.end(), [&](const ControlDefault& each) { return control == each.name; }) - kControls.begin());
        SDL_SetJoystickVirtualButton(pad, gamepad_source(ControlSettings{}.buttons[at][0]), down);
    }
    SDL_UpdateJoysticks();
}

}  // namespace
