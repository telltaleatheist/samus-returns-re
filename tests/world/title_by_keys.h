// The menu at the title by keys, for a test in play: which state it rests in, which large button is chosen, and the way to one of them.
#pragma once
#include "both_screens.h"

#include "game/engine/game_modes.h"
#include "game/menus/label.h"
#include "game/menus/main_menu.h"
#include "game/menus/sprite.h"
#include "game/text/texts.h"

namespace {

constexpr SDL_Scancode kAccepts = SDL_SCANCODE_L, kGoesBack = SDL_SCANCODE_K, kPadUp = SDL_SCANCODE_UP, kPadDown = SDL_SCANCODE_DOWN;

bool is_mode(const char* name) { return g_game->m_mode && g_game->m_mode->m_name == name; }
CLowerScreenMenu& menu() { return static_cast<CLowerScreenMenu&>(*static_cast<MainMenuMode&>(*g_game->find_mode(String("MAINMENU"))).m_menu.get()); }
bool is_title() { return is_mode("MAINMENU") && static_cast<MainMenuMode&>(*g_game->find_mode(String("MAINMENU"))).m_menu.get(); }
bool rests_in(int32_t state) { return is_title() && menu().m_state == state && !menu().m_is_changing; }
int chosen() { return int(menu().m_chosen_big_button - menu().m_big_buttons.data()); }
bool says(const CLabel* label, const char* key) { return label && label->m_text == text::g_texts->find(StringId(key)); }

void push(SDL_Scancode key, bool down) {
    SDL_Event event{};
    event.type = down ? SDL_EVENT_KEY_DOWN : SDL_EVENT_KEY_UP;
    event.key.scancode = key, event.key.down = down;
    keyboard->handle_event(event);
}
void let_all_go() {
    for (const SDL_Scancode each : {kAccepts, kGoesBack, kPadUp, kPadDown}) push(each, false);
}

// The key for two of every 24 steps.
void taps(SDL_Scancode key, uint32_t since) { push(key, since % 24 == 12 || since % 24 == 13); }

// To that button of the screen by the pad, and then on. Asked in every step.
void takes_button(int number, uint32_t since) {
    if (chosen() == number) return taps(kAccepts, since);
    push(kAccepts, false);
    taps(chosen() < number ? kPadDown : kPadUp, since);
}

}  // namespace
