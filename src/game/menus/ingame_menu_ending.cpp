// The pause menu's states 28 and 22: what a file has won once its game was finished for the first time, one message after the other, and then the title.
// docs/menus.md, "After the first finished game".
#include "game/menus/ingame_menu.h"
#include "game/menus/label.h"
#include "game/menus/menu_looks.h"
#include "game/menus/menu_manager.h"
#include "game/menus/panels_lock.h"

namespace msr::game {

namespace {

// The first two of the original's, from 0x0045A9B8. The others are for the first use of amiibo and of the markers. Both have the circle come and go with them, and go to state 1 when they are accepted.
constexpr const char* kMessages[] = {"#GUI_ENDING_HARD_MODE_UNLOCKED", "#GUI_ENDING_AMIIBO_GALLERY_AVAILABLE"};

}  // namespace

void CIngameMenu::find_pop_up() {
    CDisplayObjectContainer* const pop_up = keep_part(m_pop_up, m_composition.get(), "PopUpBotComposition");
    if (pop_up) pop_up->set_size({1, 1});
    if (CLabel* const message = keep_part(m_pop_up_message, pop_up, "PopUpMessage")) message->set_centered(true);
    find_button<CSprite>(m_pop_up_accept, pop_up, "ButtonSelectAccept", kPopUpButton);
}

void CIngameMenu::step_after_ending(float) {
    m_ending_message = 0;
    go_to_state(kEndingMessage, true, false, true);
}

void CIngameMenu::enter_ending_message() {
    enable_all(false, m_of_play);
    enable(false, m_top, m_bottom, m_middle, m_highlight_top, m_highlight_bottom, m_percent);
    enable(true, m_circle, m_top_fade, m_pop_up);
    if (CLabel* const message = m_pop_up_message.get()) message->set_text(String(kMessages[m_ending_message]));
    m_pop_up_accept.turn_off(true);
    g_menus->set_focus(this, false);
}

// The first goes to this state again, for the second.
void CIngameMenu::leave_ending_message() {
    g_menus->set_focus(this, false);
    const bool is_first = m_ending_message == 0;
    m_ending_message = 1;                            // by which state 1 knows that the title follows
    if (is_first && tells_of_amiibo()) {             // FIX (B): else the second is left out
        go_to_state(kEndingMessage, true, false, true);
    } else if (m_state != kResting) {
        go_to_state(kResting, false, false, true);
    }
}

void CIngameMenu::step_ending_message(float seconds) { m_pop_up_accept.step(seconds); }

void CIngameMenu::change_ending_message(float seconds) {
    const float shown = step_change(seconds);
    m_pop_up_accept.step(seconds);
    set_alpha(m_pop_up.get(), shown);
    set_alpha(m_circle.get(), shown);
    if (is_change_over()) end_change();
}

void CIngameMenu::accept_ending_message() {
    m_pop_up_accept.press(false);
    play_menu_sound("gui/hud_ok.wav");               // of 0x00755560
    go_to_state(kResting, true, false, true);
}

}  // namespace msr::game
