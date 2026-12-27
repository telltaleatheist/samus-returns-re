// The main menu's copying of a file: what it does (state 36), onto which file (37), and whether the one there may go (38, twice). docs/menus.md, "Copying a file".
#include "crt/arm_float.h"
#include "game/base/string.h"
#include "game/engine/game_object.h"
#include "game/menus/main_menu.h"
#include "game/menus/main_menu_calls.h"
#include "game/menus/main_menu_looks.h"
#include "game/menus/menu_manager.h"
#include "game/menus/sprite.h"

namespace msr::game {

namespace {

constexpr float kChangeSeconds = 0.25f, kOpenSeconds = 0.5f;
constexpr const char* kCloseSound = "gui/hud_close.wav";   // of 0x00755A48
constexpr const char* kOpenSound = "gui/hud_open.wav";     // of 0x00755A44

}  // namespace

// The help comes from the file's screen, or goes for the choice: its large button opens or closes. @ 0x004E1EE0
void CLowerScreenMenu::open_help_to_copy(float seconds) {
    step_message(seconds);
    if (open_file(seconds, m_chosen_slot, true, LowerSigns::kOff)) end_change();
}

// The original writes the enabling and the slots out one by one. @ 0x004DB400
void CLowerScreenMenu::enter_target_screen() {
    enable(true, m_top, m_top_info, m_top_title, m_bottom);
    enable(true, m_back);
    enable(true, m_accept);
    enable(false, m_button_ornament, m_info_big);
    enable(true, m_copy);
    enable(true, m_erase);
    enable(true, m_bottom_ornament_left, m_bottom_ornament_right);
    enable(false, m_description_ornaments[0], m_description_ornaments[1]);
    enable(true, m_middle);
    enable(false, m_label, m_slot_label);
    enable(true, m_buttons);
    set_alpha(m_buttons.get(), 0);
    for (const BigMenuButton& button : m_big_buttons) enable(false, button);
    enable(true, m_highlight_top, m_highlight_bottom);
    // The one that was there before the question, or else the first that isn't copied.
    const bool from_question = m_state_before == 38 && m154 < 3;
    const uint32_t number = from_question ? m154 : &m_slots[0] == m_chosen_slot ? 1 : 0;
    const FileSlot* const stays = from_question ? &target() : m_chosen_slot;
    for (const FileSlot& slot : m_slots) {
        if (slot.m_container) slot.m_container->set_enabled(true);
        if (&slot != stays) set_alpha(slot.m_container, 0);
    }
    choose_target(number);
    if (m_chosen_slot->m_background) m_chosen_slot->m_background->set_picture(String(m_chosen_slot->m_normal_picture));
    if (target().m_container) lines().place(*target().m_container, kSlotLines);
    enable(true, m_circle);
    enable(false, m_slot, m_huge_middle, m_huge_bottom, m_fade);
    enable(true, m_samus_icon);
    set_alpha(m_samus_icon.get(), 1);
    m_back.turn_off(true);
    m_accept.turn_off(true);
    g_menus->set_focus(m_composition.get(), false);
}

// @ 0x004D7D18, and the end of 0x004D1450
void CLowerScreenMenu::leave_for_files() {
    if (m_next_state == 13) choose_slot(target());
}

// @ 0x004DD1BC
void CLowerScreenMenu::step_target_screen(float seconds) {
    for (FileSlot& slot : m_slots)
        if (m_chosen_slot && &slot != m_chosen_slot) step_slot(slot, target(), seconds);
    step_message(seconds);
    step_lines(false, true, &target());
}

// @ 0x004E0220
void CLowerScreenMenu::change_target_screen(float seconds) {
    const int32_t other = m_is_leaving ? m_next_state : m_state_before;
    if (other == 38) {
        show_targets(seconds, target(), false);
        return step_target_screen(seconds);
    }
    if (other == 18) {
        step_target_screen(seconds);
        return show_targets(seconds, *m_chosen_slot, true);
    }
    if (other != 13) return;
    const bool was_over = crt::ge_or_nan(m_change_seconds, kChangeSeconds);
    m_change_seconds += seconds;
    const bool is_over = crt::ge_or_nan(m_change_seconds, kChangeSeconds);
    if (is_over) m_change_seconds = kChangeSeconds;
    const float shown = m_is_leaving ? 1.0f - m_change_seconds * 4.0f : m_change_seconds * 4.0f;
    place(m_top.get(), {0, interpolate(-0.125f, 0, shown)});
    set_alpha(m_top.get(), shown);
    place(m_bottom.get(), {0, interpolate(1, 0.875f, shown)});
    set_alpha(m_bottom.get(), shown);
    set_alpha(m_middle.get(), shown);
    place(m_middle.get(), {interpolate(0.09375f, 0, shown), 0.125f});
    enable(true, m_top_fade);
    set_alpha(m_top_fade.get(), 1.0f - shown);
    if (!is_over) return;
    if (!m_is_leaving) enable(false, m_top_fade);
    else if (m155) return;
    else if (!was_over) copy_file();
    if (!m155) end_change();
}

// @ 0x004DDCC0
void CLowerScreenMenu::go_back_from_targets() {
    m_back.press(false);
    play_menu_sound(kOpenSound);
    go_to_state(18, true, false);
}

// FIX (A): over a damaged save it asks, too; the original has it as empty. @ 0x004DDBE4, and in 0x004CBA04
void CLowerScreenMenu::accept_target() {
    const bool asks = target().m_file->m_is_there || target().m_file->m_is_damaged;
    m_accept.press(false);
    play_menu_sound(asks ? kOpenSound : kAcceptSound);
    go_to_state(asks ? 38 : 13, true, false);
}

// The first time the file that would go comes with it. @ 0x004D1DFC
void CLowerScreenMenu::enter_overwrite_question() {
    if (m_state_before == 38) {
        enter_question(String("#GUI_MSG_OVERWRITE_CONFIRMATION"));   // of 0x007960BC
    } else {
        enter_question_text(String("#GUI_MSG_OVERWRITE"), 0.175f);   // of 0x00707AEC
        show_yes_and_no();
        enable(true, m_slot, m_huge_middle, m_huge_bottom);
        place_open_file(&target(), false);
        show_file_on_top(target(), false);
        say_new_game(target().m_file->m_is_damaged);
        if (target().m_file->m_is_damaged) show_damage_on_top();
        m_accept.turn_off(true);
        m_back.turn_off(true);
        m_copy.turn_on(true);
        m_erase.turn_on(true);
    }
    go_to_big_button(m_big_buttons[1], true, false, false);
    g_menus->set_focus(m_composition.get(), false);
}

// @ 0x004DEA68
void CLowerScreenMenu::open_overwrite_question(float seconds) {
    step_big_button_screen(seconds, 2);
    if (m_state_before != 37 && m_next_state != 37) return open_question(seconds);
    if (open_file(seconds, &target(), false, LowerSigns::kOn)) end_change();
}

// @ 0x004DDFFC
void CLowerScreenMenu::change_overwrite_question(float seconds) {
    if (m_state_before != 38) return close_question(seconds);
    const bool was_over = crt::ge_or_nan(m_change_seconds, kOpenSeconds);
    if (!open_file(seconds, &target(), false, LowerSigns::kOff)) return;
    if (m_next_state == 13 && m_is_leaving) {
        if (m155) return;
        if (!was_over) copy_file();
    }
    if (!m155) end_change();
}

// @ 0x004E1194
void CLowerScreenMenu::press_yes_to_overwrite() {
    play_menu_sound(kAcceptSound);
    go_to_big_button(m_big_buttons[0], false, true, false);
    go_to_state(m_state_before == 38 ? 13 : 38, true, false);
}

// @ 0x004E1244
void CLowerScreenMenu::press_no_to_overwrite() {
    play_menu_sound(kCloseSound);
    go_to_big_button(m_big_buttons[1], false, true, false);
    go_to_state(37, false, false);
}

void CLowerScreenMenu::copy_file() {
    m155 = true;
    report_menu_call(0x172CA4, "0.5 12");
    for (uint32_t i = 0; i < 3; ++i)
        if (&m_slots[i] == m_chosen_slot && g_game->copy_file(profile_of(*m_chosen_slot), profile_of(target()))) file_is_copied(i, m154);
    m155 = false;   // FIX (A): where it can't be copied both files stay as they are, and the menu goes on
}

void CLowerScreenMenu::file_is_copied(uint32_t from, uint32_t to) {
    if (!m155) return;
    m155 = false;
    *m_slots[to].m_file = *m_slots[from].m_file;
    show_file(to, true);
}

}  // namespace msr::game
