// Whether the HUD's panels are free again after a lock, and START opens the pause menu: for the tests in play that go by used_in_play.h.
#pragma once
#include "used_in_play.h"

namespace {

void press(Control which, bool on) {
    SDL_SetJoystickVirtualButton(pad, gamepad_source(ControlSettings{}.buttons[which][0]), on);
    SDL_UpdateJoysticks();
}
bool is_free() { return menu().m_state == CIngameMenu::kPlay && !menu().m_is_changing && !dynamic_cast<CInputComponent*>(who().way(Way::kInput))->is_input_ignored(); }
bool are_clear() {
    for (size_t i = 0; i < 3; ++i)
        if (menu().m_panel_light[i] != 1 || menu().m_of_play[i].get()->m_own.m_color.a != 1) return false;
    return menu().m_panel_light[kMapPanel] == 1 && !menu().m_is_locked;
}

// Until she is free, then START twice.
bool comes_out(uint32_t since, const char* what) {
    static uint32_t free = 0;
    static bool paused = false;
    if (!since) free = 0, paused = false;
    if (!free && is_free() && !menu().m_is_locked) free = since;
    if (!free) return false;
    const uint32_t then = since - free;
    if (then == 20) check(are_clear(), std::string(what) + ": the panels are clear again");
    press(kStart, (then >= 22 && then < 26) || (then >= 70 && then < 74));
    paused |= then < 70 && menu().m_state == CIngameMenu::kPause;
    if (then < 75 || menu().m_state != CIngameMenu::kPlay || menu().m_is_changing) return false;
    check(paused, std::string(what) + ": START opens the pause menu, and closes it");
    return true;
}

}  // namespace
