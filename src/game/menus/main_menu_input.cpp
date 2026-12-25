// What the main menu does with the buttons and with touches of its parts. docs/menus.md, "The main menu's buttons".
#include <cfloat>
#include <string>

#include "crt/arm_float.h"
#include "game/menus/main_menu.h"
#include "game/menus/main_menu_calls.h"
#include "game/menus/main_menu_looks.h"
#include "game/menus/sprite.h"
#include "game/menus/widget_event.h"

namespace msr::game {

namespace {

constexpr const char* kAcceptSound = "gui/hud_ok.wav";   // of 0x00755A34
constexpr const char* kOpenSound = "gui/hud_open.wav";   // of 0x00755A44
constexpr const char* kHelpSound = "gui/hud_rnl.wav";    // of 0x00755A3C

// The states in which the large buttons are there, @ 0x004C7E80
bool has_big_buttons(int32_t state) {
    switch (state) {
        case 18: case 22: case 23: case 26: case 38: case 40: case 41: case 42: case 44: case 46: case 47: case 48: return true;
        default: return false;
    }
}

}  // namespace

void MenuButton::keep_colors() {
    const CDisplayObject* const parts[] = {m_base, m_icon, m_icon_b};
    for (int i = 0; i < 3; ++i)
        if (parts[i]) m_from[i] = parts[i]->m_own.m_color;
}

void MenuButton::paint(int look) {
    msr::game::paint(m_base, m_colors.m_first[look]);
    msr::game::paint(m_icon, m_colors.m_second[look]);
    if (m_icon_b) msr::game::paint(m_icon_b, m_colors.m_third[look]);
}

// `share` of the three colors in `with`, the rest of that look's.
void MenuButton::mix(int look, const Color* with, float share) {
    msr::game::paint(m_base, msr::game::mix(m_colors.m_first[look], with[0], share));
    msr::game::paint(m_icon, msr::game::mix(m_colors.m_second[look], with[1], share));
    if (m_icon_b) msr::game::paint(m_icon_b, msr::game::mix(m_colors.m_third[look], with[2], share));
}

void MenuButton::press(bool on) {
    m_is_on = on;
    m_is_pressed = true;
    m_seconds_left = on ? 0.25f : 0.2f;
    keep_colors();
    const int look = on ? 0 : 1;
    m_from[3] = m_colors.m_first[look];
    m_from[4] = m_colors.m_second[look];
    if (m_icon_b) m_from[5] = m_colors.m_third[look];
}

void MenuButton::turn_on(bool at_once) {
    if (!at_once && m_is_on) return;
    m_is_on = true;
    m_is_pressed = false;
    m_seconds_left = at_once ? -1.0f : 0.25f;
    at_once ? paint(0) : keep_colors();
}

void MenuButton::turn_off(bool at_once) {
    if (!at_once && !m_is_on) return;
    m_is_on = m_is_pressed = false;
    m_seconds_left = at_once ? -1.0f : 0.25f;
    at_once ? paint(1) : keep_colors();
}

// A pressed one goes to its third look within a tenth of a second, and from there to where it was sent.
void MenuButton::step(float seconds) {
    if (!(m_seconds_left > 0)) return;
    m_seconds_left -= seconds;
    if (!m_is_pressed) return mix(m_is_on ? 0 : 1, m_from, m_seconds_left * 4.0f);
    const float second_part = m_is_on ? 0.15f : 0.1f;
    if (crt::gt_or_nan(m_seconds_left, second_part)) return mix(2, m_from, (m_seconds_left - second_part) * 10.0f);
    const float share = m_seconds_left * (m_is_on ? 6.666666f : 10.0f);
    const Color* const to = m_from + 3;
    msr::game::paint(m_base, msr::game::mix(to[0], m_colors.m_first[2], share));
    msr::game::paint(m_icon, msr::game::mix(to[1], m_colors.m_second[2], share));
    if (m_icon_b) msr::game::paint(m_icon_b, msr::game::mix(to[2], m_colors.m_third[2], share));
}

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
    (right ? m_help_right : m_help_left).press(false);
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
                if (base && base->m_own.m_enabled) return go_to_big_button(m_big_buttons[to], false, false, down);
            }
            return;
        }
    } else if (m_state == 13) {
        for (uint32_t i = 0; i < 3; ++i)
            if (m_chosen_slot == &m_slots[i]) return go_to_slot(m_slots[(i + (down ? 1 : 2)) % 3], false, down);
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
    go_to_big_button(m_big_buttons[number], false, false, true);
}

// The first touch of a file has it chosen, the second accepts it, as A does. In state 37 it is the one to copy onto.
void CLowerScreenMenu::touch_slot(const CTypedObject* touched) {
    const auto number_of = [&] {
        for (uint32_t i = 0; i < 3; ++i)
            if (m_slots[i].m_background == touched) return int32_t(i);
        return -1;
    };
    if (m_is_changing) {
        if (const int32_t number = number_of(); number >= 0) keeps(kKeptFile + number);
        return;
    }
    if (m_state != 13 && m_state != 37) return;
    FileSlot* const current = m_state == 13 ? m_chosen_slot : &m_slots[m154];
    const int32_t number = touched ? number_of() : m_kept_input >= kKeptFile && m_kept_input < kKeptFile + 3 ? m_kept_input - kKeptFile : -1;
    FileSlot* const slot = number >= 0 ? &m_slots[uint32_t(number)] : touched ? nullptr : current;
    if (!slot) return;   // FIX (A): the original goes on with none
    if (m_state == 13) {
        if (slot != current) return go_to_slot(*slot, false, true);
        go_to_state(slot->m_file->m_is_there ? 18 : 14, true, false);
        if (!m_is_changing) return;   // can_go_to: the state isn't ported
        go_to_slot(*slot, true, false);
        play_menu_sound(kOpenSound);
        choose_menu_music(false, false);
        play_menu_camera(kEnterCamera);
        animate_model("LE_Baby", StringId("relaxout"));   // of 0x00755A98, 0x00755AA4
        switch_model("LE_Baby", slot->m_file->m_is_completed);
        m_animation_seconds = FLT_MAX;
    } else if (slot != current) {
        if (slot != m_chosen_slot) report_menu_call(0x4CE6EC, std::to_string(number) + " 0 1");
    } else {
        m_accept.press(false);
        play_menu_sound(slot->m_file->m_is_there ? kOpenSound : kAcceptSound);
        go_to_state(slot->m_file->m_is_there ? 38 : 13, true, false);
    }
}

void CLowerScreenMenu::touch_copy() {
    if (keeps(kKeptCopy) || m_state != 18) return;
    m_copy.press(true);
    m_erase.turn_on(false);
    play_menu_sound(kAcceptSound);
    go_to_state(36, true, false);
}

void CLowerScreenMenu::touch_erase() {
    if (keeps(kKeptErase) || m_state != 18) return;
    m_erase.press(true);
    m_copy.turn_on(false);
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
        case kKeptFile: case kKeptFile + 1: case kKeptFile + 2: return touch_slot(nullptr);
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
        case 0x4CBA04: touch_slot(event.m_widget.get()); break;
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

void MenuEventHandler::handle(WidgetEvent& event) { m_menu->touched(m_function, event); }

}  // namespace msr::game
