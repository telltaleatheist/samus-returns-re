// What the main menu does with the buttons and with touches of its parts. docs/menus.md, "The main menu's buttons".
#include <string>

#include "game/menus/main_menu.h"
#include "game/menus/main_menu_calls.h"
#include "game/menus/sprite.h"
#include "game/menus/widget_event.h"

namespace msr::game {

namespace {

constexpr const char* kAcceptSound = "gui/hud_ok.wav";   // of 0x00755A34
constexpr const char* kHelpSound = "gui/hud_rnl.wav";    // of 0x00755A3C

// FIX (A), in both: a part that the script didn't make is left out (docs/fixes.md, `main_menu_parts.cpp`).
void keep_colors(MenuButton& button) {
    const CDisplayObject* const parts[] = {button.m_base, button.m_icon, button.m_icon_b};
    for (int i = 0; i < 3; ++i)
        if (parts[i]) button.m14[i] = parts[i]->m_own.m_color;
}

// The button goes from the colors it has to those of a chosen one, or of another. @ 0x004D73C4
void press(MenuButton& button, bool on) {
    button.m0C = on;
    button.m0D = true;
    button.m10 = on ? 0.25f : 0.2f;
    keep_colors(button);
    const int from = on ? 0 : 1;
    button.m14[3] = button.m_colors.m_first[from];
    button.m14[4] = button.m_colors.m_second[from];
    if (button.m_icon_b) button.m14[5] = button.m_colors.m_third[from];
}

// The original's other half, for a button that takes its colors at once, comes with what calls it. @ 0x004DA80C
void let_go(MenuButton& button) {
    if (button.m0C) return;
    button.m0C = true;
    button.m0D = false;
    button.m10 = 0.25f;
    keep_colors(button);
}

// The states in which the large buttons are there, @ 0x004C7E80
bool has_big_buttons(int32_t state) {
    switch (state) {
        case 18: case 22: case 23: case 26: case 38: case 40: case 41: case 42: case 44: case 46: case 47: case 48: return true;
        default: return false;
    }
}

}  // namespace

bool CLowerScreenMenu::keeps(int32_t input) {
    if (!m_is_changing) return false;
    if (!m_is_leaving && m_kept_input == kKeptNone) m_kept_input = input;
    return true;
}

void CLowerScreenMenu::accept() {
    if (!keeps(kKeptAccept)) call_function(m_states[uint32_t(m_state)].m_accept, 0);
}

void CLowerScreenMenu::go_back() {
    if (!keeps(kKeptBack)) call_function(m_states[uint32_t(m_state)].m_back, 0);
}

// The amiibo's two texts of help.
void CLowerScreenMenu::ask_for_help(bool right) {
    if (keeps(right ? kKeptHelpRight : kKeptHelpLeft) || m_state != 28) return;
    press(right ? m_help_right : m_help_left, false);
    play_menu_sound(kHelpSound);
    m_message = right ? 3 : 2;
    go_to_state(29, true, false);
}

// Only the gallery goes that way, which isn't ported.
void CLowerScreenMenu::go_across(bool right) {
    if (m158 && m_state == 30) return;
    if (keeps(right ? kKeptRight : kKeptLeft)) return;
    if (m_state >= 30 && m_state <= 33) report_menu_call(right ? 0x4D17F0 : 0x4CBF0C);
}

void CLowerScreenMenu::go_along(bool down) {
    if (keeps(down ? kKeptDown : kKeptUp)) return;
    const std::string way = down ? " 0 1" : " 0 0";
    if (has_big_buttons(m_state)) {
        // To the next one that is there, around the end.
        for (uint32_t i = 0; i < 4; ++i) {
            if (m_chosen_big_button != &m_big_buttons[i]) continue;
            for (uint32_t n = 1; n < 4; ++n) {
                const uint32_t to = (i + (down ? n : 4 - n)) % 4;
                const CSprite* const base = m_big_buttons[to].m_base;
                if (base && base->m_own.m_enabled) return report_menu_call(0x4C41B8, std::to_string(to) + " 0" + way);
            }
            return;
        }
    } else if (m_state == 13) {
        for (uint32_t i = 0; i < 3; ++i)
            if (m_chosen_slot == &m_slots[i]) return report_menu_call(0x4AA400, std::to_string((i + (down ? 1 : 2)) % 3) + way);
    } else if (m_state == 37) {
        // The file to copy onto: past the one that is copied.
        const auto next = [down](uint8_t number) { return uint8_t(down ? number == 2 ? 0 : number + 1 : number == 0 ? 2 : number - 1); };
        uint8_t to = next(m154);
        if (m_chosen_slot == &m_slots[to]) to = next(to);
        report_menu_call(0x4CE860, std::to_string(to) + way);
    }
}

void CLowerScreenMenu::touch_big_button(uint32_t number) {
    if (keeps(kKeptBigButton + int32_t(number))) return;
    if (m_chosen_big_button == &m_big_buttons[number]) return call_function(m_states[uint32_t(m_state)].m_row[number], 0);
    report_menu_call(0x4C41B8, std::to_string(number) + " 0 0 1");
}

void CLowerScreenMenu::touch_copy() {
    if (keeps(kKeptCopy) || m_state != 18) return;
    press(m_copy, true);
    let_go(m_erase);
    play_menu_sound(kAcceptSound);
    go_to_state(36, true, false);
}

void CLowerScreenMenu::touch_erase() {
    if (keeps(kKeptErase) || m_state != 18) return;
    press(m_erase, true);
    let_go(m_copy);
    play_menu_sound(kAcceptSound);
    go_to_state(22, true, false);
}

void CLowerScreenMenu::scroll_text(bool down) {
    if (!keeps(down ? kKeptTextDown : kKeptTextUp) && m_state == 28) report_menu_call(down ? 0x4C81B0 : 0x4C20A0);
}

// From 0x004C89CC. What is done finds the input still kept.
void CLowerScreenMenu::do_kept_input() {
    switch (m_kept_input) {
        case kKeptNone: return;
        case kKeptAccept: return accept();
        case kKeptBack: return go_back();
        case kKeptHelpLeft: case kKeptHelpRight: return ask_for_help(m_kept_input == kKeptHelpRight);
        case kKeptRight: case kKeptLeft: return go_across(m_kept_input == kKeptRight);
        case kKeptUp: case kKeptDown: return go_along(m_kept_input == kKeptDown);
        case kKeptBigButton: case kKeptBigButton + 1: case kKeptBigButton + 2: case kKeptBigButton + 3:
            return touch_big_button(uint32_t(m_kept_input - kKeptBigButton));
        case kKeptFile: case kKeptFile + 1: case kKeptFile + 2: return report_menu_call(0x4CBA04);
        case kKeptCopy: return touch_copy();
        case kKeptErase: return touch_erase();
        case kKeptTextUp: case kKeptTextDown: return scroll_text(m_kept_input == kKeptTextDown);
        default: return;
    }
}

void CLowerScreenMenu::on_activated(WidgetEvent& event) { accept(), event.m_stopped = true; }
void CLowerScreenMenu::on_cancel(WidgetEvent& event) { go_back(), event.m_stopped = true; }
void CLowerScreenMenu::on_r_button(WidgetEvent& event) { ask_for_help(true), event.m_stopped = true; }
void CLowerScreenMenu::on_l_button(WidgetEvent& event) { ask_for_help(false), event.m_stopped = true; }
void CLowerScreenMenu::on_go_left(WidgetEvent& event) { go_across(false), event.m_stopped = true; }
void CLowerScreenMenu::on_go_right(WidgetEvent& event) { go_across(true), event.m_stopped = true; }
void CLowerScreenMenu::on_go_up(WidgetEvent& event) { go_along(false), event.m_stopped = true; }
void CLowerScreenMenu::on_go_down(WidgetEvent& event) { go_along(true), event.m_stopped = true; }

void CLowerScreenMenu::touched(MenuFunction function, WidgetEvent& event) {
    switch (function) {
        case 0x4C543C: accept(); break;
        case 0x4C54B8: go_back(); break;
        case 0x4CB2F4: touch_big_button(0); break;
        case 0x4CB39C: touch_big_button(1); break;
        case 0x4CB448: touch_big_button(2); break;
        case 0x4CB4F4: touch_big_button(3); break;
        case 0x4CB5A0: touch_copy(); break;
        case 0x4D1708: touch_erase(); break;
        case 0x4AF668: scroll_text(false); break;
        case 0x4C1004: scroll_text(true); break;
        case 0x4CBF0C: go_across(false); break;
        case 0x4D17F0: go_across(true); break;
        default: return report_menu_call(function);
    }
    event.m_stopped = true;
}

void MenuEventHandler::handle(WidgetEvent& event) { m_menu.touched(m_function, event); }

}  // namespace msr::game
