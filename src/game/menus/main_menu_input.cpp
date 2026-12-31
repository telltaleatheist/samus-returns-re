// What the main menu does with the buttons and with touches of its parts. docs/menus.md, "The main menu's buttons".
#include <cfloat>

#include "game/menus/main_menu.h"
#include "game/menus/main_menu_calls.h"
#include "game/menus/main_menu_looks.h"
#include "game/menus/sprite.h"
#include "game/menus/widget_event.h"

namespace msr::game {

namespace {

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

// Only the gallery goes that way, from its last page on to the first, too, but for the images of the areas.
void CLowerScreenMenu::go_across(bool right) {
    constexpr int32_t kImages = 30, kMusic = 33;
    const bool by_areas = m_state == kImages;
    if (m_gallery_is_busy && by_areas) return;
    if (keeps(right ? kKeptRight : kKeptLeft) || m_state < kImages || m_state > kMusic) return;
    const bool at_end = m_image == (right ? m_image_count - 1 : 0);
    if (m_goes_to_image) {
        if (m_kept_input != kKeptNone || m_gallery_part != 1 || (by_areas && (at_end || has_quarters_to_open()))) return;   // 1: it comes out of the black
        m_kept_input = right ? kKeptRight : kKeptLeft;
    } else if (at_end && by_areas) {
        return make_gallery_busy(has_quarters_to_open(), false, right);
    }
    m_image_before = m_image;
    m_image = at_end ? (right ? 0 : m_image_count - 1) : m_image + (right ? 1 : -1);
    if (m_goes_to_image) return;
    m_goes_to_image = true;
    if (by_areas) make_gallery_busy(has_quarters_to_open(), false, right);
}

void CLowerScreenMenu::go_along(bool down) {
    if (keeps(down ? kKeptDown : kKeptUp)) return;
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
        go_to_target(to, false, down);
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
        const bool has_save = slot->m_file->m_is_there || slot->m_file->m_is_damaged;   // FIX (A): the original shows a damaged one as empty, and a new game takes its place
        go_to_state(has_save ? 18 : 14, true, false);
        if (!m_is_changing) return;   // can_go_to: the state isn't ported
        go_to_slot(*slot, true, false);
        play_menu_sound(kOpenSound);
        choose_menu_music(false, false);
        play_menu_camera(kEnterCamera);
        animate_model("LE_Baby", StringId("relaxout"));   // of 0x00755A98, 0x00755AA4
        switch_model("LE_Baby", slot->m_file->m_is_completed);
        m_animation_seconds = FLT_MAX;
    } else if (slot != current) {
        if (slot != m_chosen_slot) go_to_target(uint32_t(number), false, true);
    } else {
        accept_target();
    }
}

void CLowerScreenMenu::touch_copy() {
    if (keeps(kKeptCopy) || m_state != 18 || chosen_is_damaged() || !can_go_to(36, true, false)) return;
    m_copy.press(true);
    m_erase.turn_on(false);
    play_menu_sound(kAcceptSound);
    go_to_state(36, true, false);
}

void CLowerScreenMenu::touch_erase() {
    if (keeps(kKeptErase) || m_state != 18 || !can_go_to(22, true, false)) return;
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

// In a file's screen, or on the way to it, where a touch is kept too.
bool CLowerScreenMenu::is_at_game_file() const { return (m_is_changing ? m_next_state : m_state) == 18; }

void CLowerScreenMenu::on_x(WidgetEvent& event) {
    if (is_at_game_file()) touch_copy(), event.m_stopped = true;
}

void CLowerScreenMenu::on_y(WidgetEvent& event) {
    if (is_at_game_file()) touch_erase(), event.m_stopped = true;
}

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
