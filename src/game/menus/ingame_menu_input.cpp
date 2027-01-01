// What the pause menu does with the buttons. Left out: what only states do that aren't ported, and touches. docs/menus.md, "The pause menu".
#include "game/engine/game_steps.h"
#include "game/menus/ingame_menu.h"
#include "game/menus/main_menu_calls.h"
#include "game/menus/sprite.h"
#include "game/menus/widget_event.h"

namespace msr::game {

bool CIngameMenu::keeps(KeptInput input) {
    if (!m_is_changing) return false;
    if (!m_is_leaving && m_kept_input == kKeptNone) m_kept_input = input;
    return true;
}

void CIngameMenu::accept() {
    if (!keeps(kKeptAccept)) (this->*now().m_accept)();
}

void CIngameMenu::go_back() {
    if (!keeps(kKeptBack)) (this->*now().m_back)();
}

void CIngameMenu::answer_message(bool yes) {
    if (!m_message.m_is_open) return;
    if (!m_message.m_is_moving) return m_message.answer(yes);
    if (m_message.m_comes) m_kept_input = yes ? kKeptAccept : kKeptBack;
}

// To the first that is there of those that the original asks for, from each button in its own order. Which of two sounds: some ways
// around the end have that of the other way.
void CIngameMenu::go_along(bool down) {
    if (is_page_of_things() || keeps(down ? kKeptDown : kKeptUp)) return;   // there only the stick chooses
    if (m_state == kWorldMapPage) return go_along_areas(down ? kKeptDown : kKeptUp);
    if (m_state != kOptions && m_state != kSureToLeave && m_state != kRestartAtCheckpoint && m_state != kRestartAtSave && m_state != kAfterDeath) return;
    struct Way {
        int8_t to[3];                                 // from 0, -1: none
        int8_t with_down;                             // how many of them, from the first on, have the sound of down
    };
    static constexpr Way kWays[2][4] = {{{{3, 2, 1}, 0}, {{0, -1, -1}, 0}, {{1, -1, -1}, 0}, {{2, -1, -1}, 0}},
                                        {{{1, -1, -1}, 1}, {{2, 3, 0}, 1}, {{3, 0, 1}, 1}, {{0, 1, 2}, 0}}};
    for (uint32_t from = 0; from < 4; ++from) {
        if (m_chosen != &m_big_buttons[from]) continue;
        const Way& way = kWays[down][from];
        for (int i = 0; i < 3 && way.to[i] >= 0; ++i) {
            BigMenuButton& to = m_big_buttons[uint32_t(way.to[i])];
            if (to.m_base && to.m_base->m_own.m_enabled) return big_buttons().go_to(to, false, false, i < way.with_down);
        }
        return;
    }
}

void CIngameMenu::press_start() {
    if (m_is_changing && a_tank_flashes()) return;
    if (keeps(kKeptStart)) return;
    if (m_state == kPlay) open_pause();
    else if (m_state == kPause || m_state == kAbilitiesPage || m_state == kStatusPage) go_back();
    else if (m_state == kResting && m_play_follows) skip_cutscene();
}

// L and R go to the pages of what she has and from there back to the map.
void CIngameMenu::press_side(bool right) {
    if (keeps(right ? kKeptR : kKeptL)) return;
    constexpr const char* kSound = "gui/hud_rnl.wav";     // of 0x00755580
    if (m_state == kPause) {
        MenuButton& button = right ? m_status_button : m_abilities_button;
        const int32_t page = right ? kStatusPage : kAbilitiesPage;
        if (!right && button.m_is_on) return;
        button.press(false);
        play_menu_sound(kSound);
        go_to_state(page, true, false, true);
    } else if (m_state == (right ? kAbilitiesPage : kStatusPage)) {
        (right ? m_map_right_button : m_map_left_button).press(false);
        play_menu_sound(kSound);
        go_to_state(m_from_map ? kPlay : kPause, false, false, true);
    }
}

// What is done finds the input still kept.
void CIngameMenu::do_kept_input() {
    switch (m_kept_input) {
        case kKeptAccept: accept(); break;
        case kKeptBack: go_back(); break;
        case kKeptUp: case kKeptDown: case kKeptLeft: case kKeptRight:
            if (is_page_of_things()) go_along_items(KeptInput(m_kept_input));
            else if (m_state == kWorldMapPage) go_along_areas(KeptInput(m_kept_input));
            else if (m_kept_input == kKeptUp || m_kept_input == kKeptDown) go_along(m_kept_input == kKeptDown);
            break;
        case kKeptStart: press_start(); break;
        case kKeptL: press_side(false); break;
        case kKeptR: press_side(true); break;
        case kKeptButtonBefore: case kKeptNextButton:
            if (m_state == kPause) go_along_pause(m_kept_input == kKeptNextButton);
            break;
        default: break;
    }
    m_kept_input = kKeptNone;
}

void CIngameMenu::on_activated(WidgetEvent& event) { accept(), event.m_stopped = true; }
void CIngameMenu::on_cancel(WidgetEvent& event) { go_back(), event.m_stopped = true; }
void CIngameMenu::on_start_button(WidgetEvent& event) { press_start(), event.m_stopped = true; }
void CIngameMenu::on_r_button(WidgetEvent& event) { press_side(true), event.m_stopped = true; }
void CIngameMenu::on_l_button(WidgetEvent& event) { press_side(false), event.m_stopped = true; }
void CIngameMenu::on_go_left(WidgetEvent& event) {
    if (!is_page_of_things() && !keeps(kKeptLeft) && m_state == kWorldMapPage) go_along_areas(kKeptLeft);
    event.m_stopped = true;
}
void CIngameMenu::on_go_right(WidgetEvent& event) {
    if (!is_page_of_things() && !keeps(kKeptRight) && m_state == kWorldMapPage) go_along_areas(kKeptRight);
    event.m_stopped = true;
}
void CIngameMenu::on_left_stick_left(WidgetEvent& event) { go_along_items(kKeptLeft), event.m_stopped = true; }
void CIngameMenu::on_left_stick_right(WidgetEvent& event) { go_along_items(kKeptRight), event.m_stopped = true; }
void CIngameMenu::on_left_stick_up(WidgetEvent& event) { go_along_items(kKeptUp), event.m_stopped = true; }
void CIngameMenu::on_left_stick_down(WidgetEvent& event) { go_along_items(kKeptDown), event.m_stopped = true; }
void CIngameMenu::on_go_up(WidgetEvent& event) { go_along(false), event.m_stopped = true; }
void CIngameMenu::on_go_down(WidgetEvent& event) { go_along(true), event.m_stopped = true; }

}  // namespace msr::game
