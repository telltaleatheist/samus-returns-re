// Ridley's test level gone through by a made-up gamepad and by keys: what the tests of the gift bags share.
#pragma once
#include "ridley_in_play.h"
#include "both_screens.h"

#include "game/menus/ingame_menu.h"
#include "platform/input/controls.h"
#include "upgrades/gift_bags.h"
#include "upgrades/gift_page.h"

namespace {

using Bags = std::vector<std::pair<Gift, int>>;

const CIngameMenu& menu() { return *static_cast<const CIngameMenu*>(g_game->m_menu_of_play.get()); }
const GiftPage& page() { return *g_gift_page; }
bool is_in(int32_t state) { return menu().m_state == state && !menu().m_is_changing; }
bool plays_on() { return is_in(CIngameMenu::kPlay) && g_game->m_mode->m_name == "INGAME"; }
[[maybe_unused]] bool second_is_chosen() { return menu().m_chosen == &menu().m_pause_buttons[CIngameMenu::kPauseAmiibo]; }

bool are_held(const Bags& wanted) {
    std::array<int, kGifts> all{};
    for (const auto& [gift, number] : wanted) all[size_t(gift)] = number;
    return g_gift_bags->book().held == all;
}
bool is_listed(const std::vector<Gift>& wanted, size_t chosen, const char* says) { return page().is_open() && page().kinds() == wanted && page().chosen() == chosen && page().says() == says; }

SDL_Joystick* made_up_pad() {
    SDL_SetHint(SDL_HINT_JOYSTICK_HIDAPI, "0"), SDL_SetHint(SDL_HINT_JOYSTICK_MFI, "0");   // none of the ones on the desk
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

// One after the other, each as the menu has come to rest; and whether all of it is done, and at rest again.
bool presses(uint32_t since, const std::vector<const char*>& controls) {
    static size_t at = 0;
    static uint32_t last = 0;
    if (since == 0) at = 0, last = 0, press("a", false);
    if (at && since == last + 2) press(controls[at - 1], false);
    if (since < last + 12 || menu().m_is_changing) return false;
    if (at == controls.size()) return true;
    press(controls[at++], true), last = since;
    return false;
}

void puts_bags(const Bags& bags) {
    GiftBook book = g_gift_bags->book();
    book.held = {}, book.looked_at = {};
    for (const auto& [gift, number] : bags) book.of(gift) = number;
    write_gifts(g_game->m_board, book);
}

}  // namespace
