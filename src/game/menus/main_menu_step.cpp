// The main menu's step, and how it goes from one of its states to the next. docs/menus.md, "The main menu's step".
#include <cfloat>
#include <cstdio>
#include <iterator>

#include "crt/random.h"
#include "game/menus/main_menu.h"
#include "game/menus/main_menu_calls.h"
#include "game/menus/menu_manager.h"
#include "game/menus/menu_parts.h"
#include "game/menus/widget_requests.h"
#include "game/script/report.h"

namespace msr::game {

namespace {

constexpr float kStep = 0x1.111112p-5f;   // a 30th of a second, at 0x004E3F00
constexpr int32_t kFirstState = 11;
// Of the two models behind the menu, @ 0x00755AAC. Their entities: 0x00755A9C, 0x00755AA0
constexpr const char* kAnimations[] = {"menuinteract1", "menuinteract2", "menuinteract3", "menuinteract4"};

const char* any_animation() { return kAnimations[uint32_t(crt::random()) % std::size(kAnimations)]; }

void report_not_ported(MenuFunction function) {
    char address[16];
    std::snprintf(address, sizeof address, "0x%06X", unsigned(function));
    script::report(script::Report::kMenuNotPorted, address, {}, function);
}

}  // namespace

void MenuEventHandler::handle(WidgetEvent&) { report_not_ported(m_function); }

void CLowerScreenMenu::call_function(MenuFunction function, float seconds) {
    switch (function) {
        case 0x4AC264: case 0x4AD018: return;   // they do nothing in the original
        case 0x4A8F64: case 0x4E4170: return g_menus->set_focus(m_composition.get(), false);
        case 0x4C76E0: case 0x4C8990: return end_change();
        case 0x4A8F88: return enter_start();
        case 0x4AC268: return step_start(seconds);
        case 0x4C228C: return enter_title();
        case 0x4C5538: return step_title(seconds);
        case 0x4D5990: return change_title(seconds);
        default: return report_not_ported(function);
    }
}

void CLowerScreenMenu::begin() {
    if (m_came_from == kFromNone) m_is_program_start = true;
    else if (m_came_from == kFromAMode) m_is_program_start = false;
    m_state = m_state_before = m_next_state = kFirstState;
    m_is_changing = m145 = m_is_leaving = false;
    m_change_seconds = 0;
    m_change_wait = 0;
    m_kept_input = 0;
    mF50 = 0;
    m_state_seconds = 0;
    m_pulse_rises = false;
    mF5C = mF60 = 1;
    mF64 = mF68 = mF6C = mF70 = 0;
    mF74 = 0;
    mF78 = -1;
    mF7C = 0;
    mF80 = false;
    m_animation_seconds = FLT_MAX;
    mF84 = 0;
    mF88 = 1;
    mF8C = mF90 = 0;
    m155 = mF9D = false;
    m_message = 0;
    mFA4 = 0;
    mFA8 = -1;
    mFAC = mFAD = m157 = mFAE = m158 = m159 = false;
    m_reader_starts = m_reader_ends = m_reader_stops = false;
    m_reader_seconds = -1;
    mFC1 = mFC2 = false;
    mFC4 = 0;
    mFC8 = 0;
    fill_gallery_numbers(*this);
    if (!mF0) {
        mF0 = true;
        if (!m_is_on_redraw_list) redraw_later(*this);   // 0x001E3788
    }
    enter_start();
}

void CLowerScreenMenu::go_to_state(int32_t state, bool a145, bool at_once) {
    m_next_state = state;
    if (at_once) return enter_next_state();
    m145 = a145;
    m_is_changing = true;
    m_is_leaving = true;
    m_change_seconds = 0;
}

// Inline in 0x004E3B60 and 0x004E40A0.
void CLowerScreenMenu::enter_next_state() {
    call_function(m_states[uint32_t(m_state)].m_leave, 0);
    m_is_leaving = false;
    m_state_before = m_state;
    m_state = m_next_state;
    m_change_seconds = 0;
    m_change_wait = 0;
    call_function(m_states[uint32_t(m_state)].m_enter, 0);
}

// The change of the old state has the menu wait for a step before the new one comes; that of the new one ends the change.
void CLowerScreenMenu::end_change() {
    if (m_is_leaving) {
        m_change_wait = 2;
        return;
    }
    m_is_changing = false;
    if (m_kept_input) report_not_ported(0x4C8994);
    m_kept_input = 0;
}

// The part of 0x004E3B60 from 0x004E3BDC.
void CLowerScreenMenu::step_amiibo_reader(float seconds) {
    if (m_reader_ends) {
        if (!reader_rests()) return step_reader(seconds);
        m_reader_ends = false;
        m_reader_seconds = 1;
        return;
    }
    m_reader_seconds -= seconds;
    if (!m_reader_starts || !(m_reader_seconds < 0)) return;
    if (m_reader_stops) {
        stop_reader();
        m_reader_stops = false;
    }
    step_reader(seconds);
}

void CLowerScreenMenu::step_state(float seconds) {
    if (!m_is_changing) return call_function(m_states[uint32_t(m_state)].m_step, seconds);
    if (m_change_wait == 2) {
        m_change_wait = 1;
        return;
    }
    if (m_change_wait == 1) enter_next_state();
    const MenuState& state = m_states[uint32_t(m_state)];
    call_function(m145 == m_is_leaving ? state.m_change_b : state.m_change_a, seconds);
}

// From 0x004E3DCC: now and then the models behind the menu move, never twice the same way.
void CLowerScreenMenu::step_models(float seconds) {
    m_animation_seconds -= seconds;
    if (!(m_animation_seconds <= 0)) return;
    m_animation_seconds = 16.0f + float(uint32_t(crt::random()) & 0x7FFF) * 0x1.0002p-15f * 4.0f;
    StringId next(any_animation());
    while (next == m_animation) next = StringId(any_animation());
    m_animation = next;
    animate_model("LE_Samus", next);
    animate_model("LE_Ship", next);
}

void CLowerScreenMenu::step(float seconds) {
    // Only on the way to states 34 and 35 does it go by the time that has passed.
    const bool by_time = m_is_changing && m_is_leaving && m_state != 35 && (m_next_state == 34 || m_next_state == 35);
    if (!by_time) seconds = kStep;
    if (CDisplayObject* const circle = m_circle.get(); circle && circle->m_own.m_enabled) {
        circle->m_own.m_angle += seconds;
        circle->changed(kAngleChanged);
    }
    step_amiibo_reader(seconds);
    step_state(seconds);
    step_models(seconds);
    CDisplayObject::step(seconds);
}

}  // namespace msr::game
