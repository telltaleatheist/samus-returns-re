// The main menu's messages and questions about a file, states 22, 39 to 41 and 43 to 46: whether it is to be erased, or a new game to take the place of the one in it. docs/menus.md, "A new game over a file", "The ways to play", "Erasing a file".
#include "crt/arm_float.h"
#include "game/base/string.h"
#include "game/engine/game_object.h"
#include "game/menus/main_menu.h"
#include "game/menus/main_menu_calls.h"
#include "game/menus/main_menu_looks.h"
#include "game/menus/menu_manager.h"

namespace msr::game {

namespace {

constexpr float kChangeSeconds = 0.25f;
constexpr const char* kBackSound = "gui/hud_back.wav";   // of 0x00755A38
constexpr const char* kCloseSound = "gui/hud_close.wav";   // of 0x00755A48
constexpr const char* kEraseSound = "gui/hud_erase.wav";   // of 0x00755A4C

void place_label(CLabel* label, float down) {
    if (label) place(label, {label->m_own.place_of_edge(Edge::kNear, Edge::kNear).x, down});
}
void set_height(CLabel* label, float height) {
    if (label) label->set_size({label->m_own.m_size.x, height});
}

}  // namespace

// The bars stay, the file's buttons go, and a text comes in their place. What 0x004D2F70 and 0x004D5160 have in common.
void CLowerScreenMenu::enter_question_text(const String& text, float down) {
    enable(true, m_top, m_top_info, m_top_title, m_bottom);
    enable(true, m_back);
    enable(true, m_accept);
    enable(false, m_button_ornament, m_info_big);
    enable(true, m_copy);
    enable(true, m_erase);
    enable(true, m_bottom_ornament_left, m_bottom_ornament_right);
    enable(false, m_description_ornaments[0], m_description_ornaments[1]);
    enable(true, m_middle);
    enable(false, m_label);
    enable(true, m_slot_label);
    if (CLabel* const label = m_slot_label.get()) label->set_text(text);
    place_label(m_slot_label.get(), down);
    set_alpha(m_slot_label.get(), 0);
    set_alpha(m_buttons.get(), 0);
    for (const FileSlot& slot : m_slots)
        if (slot.m_container) slot.m_container->set_enabled(false);
    enable(true, m_circle);
    enable(false, m_fade);
    enable(true, m_samus_icon);
    start_button_lines();
}

// A text alone, that A goes on from. @ 0x004D2F70
void CLowerScreenMenu::enter_message(const String& text) {
    enter_question_text(text, 0.275f);
    set_height(m_slot_label.get(), 0.375f);
    for (const BigMenuButton& button : m_big_buttons) enable(false, button);
}

// @ 0x004D1498
void CLowerScreenMenu::leave_message() {
    leave_question();
    set_height(m_slot_label.get(), 0.25f);
    g_menus->set_focus(m_composition.get(), false);
}

// A text with Yes and No, No chosen. @ 0x004D5160
void CLowerScreenMenu::enter_question(const String& text) {
    enter_question_text(text, 0.175f);
    if (CLabel* const label = m_slot_label.get()) label->set_centered(true);
    show_yes_and_no();
    m_accept.turn_off(false);
    m_back.turn_off(false);
    go_to_big_button(m_big_buttons[1], true, false, false);
    g_menus->set_focus(m_composition.get(), false);
}

void CLowerScreenMenu::show_yes_and_no() {
    constexpr const char* kTexts[] = {"#GUI_YES", "#GUI_NO"};   // of 0x00707BAC, 0x00707B00
    constexpr float kDown[] = {0.38749897f, 0.545832f};
    for (size_t i = 0; i < 2; ++i) {
        enable(true, m_big_buttons[i]);
        place_big_button(m_big_buttons[i], {0.25625f, kDown[i]});
        if (m_big_buttons[i].m_label) m_big_buttons[i].m_label->set_text(String(kTexts[i]));
        enable(false, m_big_buttons[i + 2]);
    }
}

// @ 0x004D2E98
void CLowerScreenMenu::leave_question() {
    place_label(m_slot_label.get(), 0.25f);
    place_big_button(m_big_buttons[0], {0.20625f, 0.058333f});
    place_big_button(m_big_buttons[1], {0.20625f, 0.216666f});
}

// It comes, or goes; `buttons`: the large ones, too. Whether it is over. In 0x004DEC60, 0x004DE0D4, 0x004DF478 and 0x004DEB64
bool CLowerScreenMenu::fade_question(float seconds, bool goes, uint32_t stepped, bool buttons) {
    m_change_seconds += seconds;
    const bool is_over = crt::ge_or_nan(m_change_seconds, kChangeSeconds);
    if (is_over) m_change_seconds = kChangeSeconds;
    const float shown = goes ? 1.0f - m_change_seconds * 4.0f : m_change_seconds * 4.0f;
    stepped ? step_big_button_screen(seconds, stepped) : step_message(seconds);
    set_alpha(m_slot_label.get(), shown);
    if (buttons) set_alpha(m_buttons.get(), shown);
    return is_over;
}

// @ 0x004DDD80
void CLowerScreenMenu::step_message(float seconds) {
    for (MenuButton* const button : {&m_back, &m_accept, &m_copy, &m_erase}) button->step(seconds);
}

// @ 0x004DEC60
void CLowerScreenMenu::open_message(float seconds) {
    if (fade_question(seconds, m_is_leaving, 0, false)) end_change();
}

// @ 0x004DE0D4
void CLowerScreenMenu::change_message(float seconds) {
    if (!fade_question(seconds, m_is_leaving, 0, true)) return;
    if (m_is_leaving) m_back.turn_off(false);
    end_change();
}

// @ 0x004DF478
void CLowerScreenMenu::open_question(float seconds) {
    if (fade_question(seconds, m_is_leaving, 2, true)) end_change();
}

// Only on the way out of it. @ 0x004DEB64
void CLowerScreenMenu::close_question(float seconds) {
    if (fade_question(seconds, true, 2, true)) end_change();
}

// @ 0x004D7DF4
void CLowerScreenMenu::accept_message(int32_t next_state) {
    m_accept.press(false);
    play_menu_sound(next_state == 37 ? kCloseSound : kAcceptSound);
    go_to_state(next_state, true, false);
}

// By the button that is chosen. @ 0x004DBD28
void CLowerScreenMenu::accept_question() {
    m_accept.press(false);
    for (uint32_t i = 0; i < 2; ++i)
        if (m_chosen_big_button == &m_big_buttons[i]) return call_function(m_states[uint32_t(m_state)].m_row[i], 0);
}

// The original has them as three functions, one for each way to play, which ask the same. @ 0x004DF32C
void CLowerScreenMenu::enter_new_game_question() {
    enter_question(String(m_state_before == 42 ? "#GUI_MSG_NEW_GAME_CONFIRMATION_NORMAL" : "#GUI_MSG_NEW_GAME_CONFIRMATION"));   // of 0x00707AE4, 0x00707AD8
}

// @ 0x004DBDBC, and by itself at 0x004DBDB0
void CLowerScreenMenu::go_back_from_question(int32_t next_state) {
    m_back.press(false);
    play_menu_sound(kBackSound);
    go_to_state(next_state, false, false);
}

// @ 0x004E1C3C
void CLowerScreenMenu::press_no(int32_t next_state) {
    play_menu_sound(kBackSound);
    go_to_big_button(m_big_buttons[1], false, true, false);
    go_to_state(next_state, false, false);
}

// Once the game was completed the way to play is asked for next. @ 0x004E33E0
void CLowerScreenMenu::press_yes_to_new_game() {
    const int32_t next_state = m_chosen_slot->m_file->m_is_completed ? 42 : 41;
    if (!can_go_to(next_state, true, false)) return;
    play_menu_sound(kAcceptSound);
    go_to_big_button(m_big_buttons[0], false, true, false);
    go_to_state(next_state, true, false);
}

// From here on the file counts as one without a game. The original has it once for each way to play. @ 0x004E3814, 0x004E34CC, 0x004E3674
void CLowerScreenMenu::press_yes_to_start_over(int32_t difficulty) {
    m_chosen_slot->m_file->m_difficulty = difficulty;
    m_chosen_slot->m_file->m_is_there = false;
    m_begins_new_game = false;
    play_menu_sound("gui/hud_play.wav");   // of 0x00755A30
    choose_menu_music(true, false, false);
    play_menu_tune("m_prologue99");
    play_menu_camera(kZoomCamera);
    go_to_big_button(m_big_buttons[0], false, true, false);
    go_to_state(35, true, false);
}

// The state asks twice, and goes from the first time to the second as from another. @ 0x004DF3FC
void CLowerScreenMenu::enter_erase_question() {
    enter_question(String(m_state_before == 22 ? "#GUI_MSG_ERASE_THIS_DATA_CONFIRMATION" : "#GUI_MSG_ERASE_THIS_DATA"));   // of 0x00707AC4, 0x00707AC0
}

// @ 0x004DE568
void CLowerScreenMenu::leave_erase_question() {
    leave_question();
    if (m_next_state == 13)
        for (CDisplayObject* const part : slot_data()) set_alpha(part, 1);
    g_menus->set_focus(m_composition.get(), false);
}

// The erased file closes, and what it had goes with it; the menu waits until it is gone. @ 0x004E26D8
void CLowerScreenMenu::change_erase_question(float seconds) {
    step_big_button_screen(seconds, 2);
    if (m_next_state == 22) return close_question(seconds);
    const bool is_over = open_file(seconds, m_chosen_slot, false, LowerSigns::kOn);
    const float shown = m_is_leaving ? 1.0f - m_change_seconds * 2.0f : m_change_seconds * 2.0f;
    const bool is_open = crt::ge_or_nan(shown, 0.5f);
    enable(true, m_slot_new_game);
    set_alpha(m_slot_new_game.get(), 1.0f - (is_open ? 1.0f : shown * 2.0f));
    for (CDisplayObject* const part : slot_data()) set_alpha(part, is_open ? (shown - 0.5f) * 2.0f : 0.0f);
    if (is_over && !m155) end_change();
}

// @ 0x004E39B8
void CLowerScreenMenu::press_yes_to_erase() {
    const bool is_second = m_state_before == 22;
    for (uint32_t i = 0; is_second && i < 3; ++i) {
        if (&m_slots[i] != m_chosen_slot) continue;
        m155 = true;
        if (g_game->erase_file(profile_of(m_slots[i]))) file_is_erased(i);
        m155 = false;   // FIX (A): one that can't be erased stays as it is, and the menu goes on
    }
    play_menu_sound(is_second ? kEraseSound : kAcceptSound);
    go_to_big_button(m_big_buttons[0], false, true, false);
    go_to_state(is_second ? 13 : 22, true, false);
}

void CLowerScreenMenu::file_is_erased(uint32_t number) {
    if (!m155) return;
    m155 = false;
    FileSlot& slot = m_slots[number];
    FileSummary& file = *slot.m_file;
    file.m_is_there = file.m_is_damaged = false;
    file.m_difficulty = 0;
    slot.m80 = slot.mBC[0] = slot.mBC[1] = String("");
    slot.m94 = {};
    say_new_game(false);
    show_file(number);
}

}  // namespace msr::game
