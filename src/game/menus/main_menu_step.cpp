// The main menu's step, and how it goes from one of its states to the next. docs/menus.md, "The main menu's step".
#include <cfloat>
#include <iterator>
#include <vector>

#include "crt/random.h"
#include "game/menus/main_menu.h"
#include "game/menus/main_menu_calls.h"
#include "game/menus/menu_manager.h"
#include "game/menus/menu_parts.h"
#include "game/menus/widget_requests.h"

namespace msr::game {

namespace {

constexpr float kStep = 0x1.111112p-5f;   // a 30th of a second, at 0x004E3F00
constexpr int32_t kFirstState = 11;
// Of the two models behind the menu, @ 0x00755AAC. Their entities: 0x00755A9C, 0x00755AA0
constexpr const char* kAnimations[] = {"menuinteract1", "menuinteract2", "menuinteract3", "menuinteract4"};

const char* any_animation() { return kAnimations[uint32_t(crt::random()) % std::size(kAnimations)]; }

}  // namespace

CLowerScreenMenu::Function CLowerScreenMenu::find_function(MenuFunction function) {
    using Menu = CLowerScreenMenu;
    switch (function) {
        case 0x4AC264: case 0x4AD018: case 0x4AE43C: case 0x4AE438: case 0x4C8358:
        case 0x4D2F60: case 0x4D2F64: case 0x4D2F68: case 0x4D2F6C: return [](Menu&, float) {};   // they do nothing in the original
        case 0x4A8F64: case 0x4E4170: return [](Menu& m, float) { g_menus->set_focus(m.m_composition.get(), false); };
        case 0x4C76E0: case 0x4C8990: case 0x4DD264: case 0x4D1DF4:
        case 0x4D816C: case 0x4D1DF8: case 0x4C5438: return [](Menu& m, float) { m.end_change(); };
        case 0x4A8F88: return [](Menu& m, float) { m.enter_start(); };
        case 0x4AC268: return [](Menu& m, float seconds) { m.step_start(seconds); };
        case 0x4C228C: return [](Menu& m, float) { m.enter_title(); };
        case 0x4C105C: return [](Menu& m, float) { m.leave_title(); };
        case 0x4C5538: return [](Menu& m, float seconds) { m.step_title(seconds); };
        case 0x4D5990: return [](Menu& m, float seconds) { m.change_title(seconds); };
        case 0x4D3518: return [](Menu& m, float seconds) { m.change_title_and_files(seconds); };
        case 0x4C82E0: return [](Menu& m, float) { m.accept_title(); };
        case 0x4C29EC: return [](Menu& m, float) { m.enter_file_screen(); };
        case 0x4C112C: return [](Menu& m, float) { m.leave_file_screen(); };
        case 0x4C5B38: return [](Menu& m, float seconds) { m.step_file_screen(seconds); };
        case 0x4C86B0: return [](Menu& m, float) { m.leave_files_for_title(); };
        case 0x4CB9E0: return [](Menu& m, float) { m.accept_file(); };
        case 0x4D6730: return [](Menu& m, float seconds) { m.change_file_screen_and_title(seconds); };
        case 0x4D3AEC: return [](Menu& m, float seconds) { m.change_file_screen(seconds); };
        case 0x4D9A90: return [](Menu& m, float) { m.enter_new_file(); };
        case 0x4D662C: return [](Menu& m, float) { m.leave_new_file(); };
        case 0x4DD144: return [](Menu& m, float seconds) { m.step_big_button_screen(seconds); };
        case 0x4E0994: return [](Menu& m, float seconds) { m.open_new_file(seconds); };
        case 0x4DFF3C: return [](Menu& m, float seconds) { m.change_to_story(seconds, 1); };
        case 0x4DD4F4: return [](Menu& m, float) { m.leave_new_file_for_files(); };
        case 0x4E30A8: return [](Menu& m, float) { m.accept_new_file(); };
        case 0x4E30C8: return [](Menu& m, float) { m.press_play(); };
        case 0x4CC6CC: return [](Menu& m, float) { m.enter_game_file(); };
        case 0x4CA0DC: return [](Menu& m, float) { m.leave_game_file(); };
        case 0x4D1D54: return [](Menu& m, float seconds) { m.step_game_file(seconds); };
        case 0x4DDF60: return [](Menu& m, float seconds) { m.open_game_file(seconds); };
        case 0x4DD578: return [](Menu& m, float seconds) { m.change_game_file(seconds); };
        case 0x4D4108: return [](Menu& m, float) { m.leave_game_file_for_files(); };
        case 0x4D3E94: return [](Menu& m, float) { m.accept_game_file(); };
        case 0x4E0EA8: return [](Menu& m, float) { m.press_continue(); };
        case 0x4E0F90: return [](Menu& m, float) { m.press_new_game(); };
        case 0x4E1058: return [](Menu& m, float) { m.press_options(); };
        case 0x4DD268: return [](Menu& m, float) { m.enter_message(String("#GUI_MSG_NEW_GAME_WARNING")); };   // of 0x00707AE8
        case 0x4D1494: return [](Menu& m, float) { m.leave_message(); };
        case 0x4DDD80: return [](Menu& m, float seconds) { m.step_message(seconds); };
        case 0x4DEC60: return [](Menu& m, float seconds) { m.open_message(seconds); };
        case 0x4DE0D4: return [](Menu& m, float seconds) { m.change_message(seconds); };
        case 0x4D7DE8: return [](Menu& m, float) { m.accept_message(40); };
        case 0x4DDD44: return [](Menu& m, float) { m.enter_question(String("#GUI_MSG_NEW_GAME")); };   // of 0x00707AD4
        case 0x4D2E94: case 0x4DE318: return [](Menu& m, float) { m.leave_question(); };
        case 0x4D7D58: case 0x4DFEA4: case 0x4DFF38: return [](Menu& m, float seconds) { m.step_big_button_screen(seconds, 2); };
        case 0x4DF474: case 0x4E3240: case 0x4E33D8: return [](Menu& m, float seconds) { m.open_question(seconds); };
        case 0x4DEB60: return [](Menu& m, float seconds) { m.close_question(seconds); };
        case 0x4DF29C: case 0x4E0930: case 0x4E0968: return [](Menu& m, float) { m.accept_question(); };
        case 0x4DBDB0: case 0x4E0988: return [](Menu& m, float) { m.go_back_from_question(18); };
        case 0x4E0954: return [](Menu& m, float) { m.go_back_from_question(m.m_state_before == 42 ? 42 : 18); };
        case 0x4E33E0: return [](Menu& m, float) { m.press_yes_to_new_game(); };
        case 0x4E1C30: case 0x4E3B40: return [](Menu& m, float) { m.press_no(18); };
        case 0x4DF3FC: return [](Menu& m, float) { m.enter_erase_question(); };
        case 0x4DE568: return [](Menu& m, float) { m.leave_erase_question(); };
        case 0x4E26D8: return [](Menu& m, float seconds) { m.change_erase_question(seconds); };
        case 0x4E39B8: return [](Menu& m, float) { m.press_yes_to_erase(); };
        case 0x4DE558: return [](Menu& m, float) { m.enter_message(String("#GUI_MSG_COPY_HELP")); };   // of 0x00707ABC
        case 0x4DDF5C: return [](Menu& m, float) { m.leave_message(); };
        case 0x4DF3A8: return [](Menu& m, float seconds) { m.step_message(seconds); };
        case 0x4E26D4: return [](Menu& m, float seconds) { m.open_message(seconds); };
        case 0x4E1EE0: return [](Menu& m, float seconds) { m.open_help_to_copy(seconds); };
        case 0x4DFEA8: return [](Menu& m, float) { m.accept_message(37); };
        case 0x4DFEB4: return [](Menu& m, float) { m.go_back_from_question(18); };
        case 0x4DB400: return [](Menu& m, float) { m.enter_target_screen(); };
        case 0x4D7D18: return [](Menu& m, float) { m.leave_for_files(); };
        case 0x4DD1BC: return [](Menu& m, float seconds) { m.step_target_screen(seconds); };
        case 0x4E1578: return [](Menu& m, float seconds) { m.show_targets(seconds, *m.m_chosen_slot, true); };
        case 0x4E0220: return [](Menu& m, float seconds) { m.change_target_screen(seconds); };
        case 0x4DDCC0: return [](Menu& m, float) { m.go_back_from_targets(); };
        case 0x4DDBE4: return [](Menu& m, float) { m.accept_target(); };
        case 0x4D1DFC: return [](Menu& m, float) { m.enter_overwrite_question(); };
        case 0x4D1450: return [](Menu& m, float) { m.leave_question(), m.leave_for_files(); };
        case 0x4D4F98: return [](Menu& m, float seconds) { m.step_big_button_screen(seconds, 2); };
        case 0x4DEA68: return [](Menu& m, float seconds) { m.open_overwrite_question(seconds); };
        case 0x4DDFFC: return [](Menu& m, float seconds) { m.change_overwrite_question(seconds); };
        case 0x4D7C94: return [](Menu& m, float) { m.go_back_from_question(37); };
        case 0x4D7B58: return [](Menu& m, float) { m.accept_question(); };
        case 0x4E1194: return [](Menu& m, float) { m.press_yes_to_overwrite(); };
        case 0x4E1244: return [](Menu& m, float) { m.press_no_to_overwrite(); };
        case 0x4DF32C: return [](Menu& m, float) { m.enter_new_game_question(); };
        case 0x4E2450: return [](Menu& m, float seconds) { m.change_to_story(seconds, 2); };
        case 0x4E3814: return [](Menu& m, float) { m.press_yes_to_start_over(0); };
        case 0x4E39A4: return [](Menu& m, float) { m.press_no(m.m_state_before == 42 ? 42 : 18); };
        case 0x4D8170: return [](Menu& m, float) { m.enter_ways_to_play(); };
        case 0x4D57C4: return [](Menu& m, float) { m.leave_ways_to_play(); };
        case 0x4DC6AC: return [](Menu& m, float seconds) { m.step_ways_to_play(seconds); };
        case 0x4E07C8: return [](Menu& m, float seconds) { m.open_ways_to_play(seconds); };
        case 0x4DFACC: return [](Menu& m, float seconds) { m.change_ways_to_play(seconds); };
        case 0x4DD46C: return [](Menu& m, float) { m.go_back_from_question(18); };
        case 0x4DD278: return [](Menu& m, float) { m.accept_way_to_play(); };
        case 0x4E1F84: return [](Menu& m, float) { m.press_way_to_play(0); };
        case 0x4E2014: return [](Menu& m, float) { m.press_way_to_play(1); };
        case 0x4E20B8: return [](Menu& m, float) { m.press_way_to_play(2); };
        case 0x4E07B8: return [](Menu& m, float) { m.enter_message(String("#GUI_MSG_HARD_MODE")); };   // of 0x00707ACC
        case 0x4E12D8: return [](Menu& m, float) { m.enter_message(String("#GUI_MSG_FUSION_MODE")); };   // of 0x00707AC8
        case 0x4DFAC8: case 0x4E113C: return [](Menu& m, float) { m.leave_message(); };
        case 0x4E1140: case 0x4E1CD8: return [](Menu& m, float seconds) { m.step_message(seconds); };
        case 0x4E34C8: case 0x4E3670: return [](Menu& m, float seconds) { m.open_message(seconds); };
        case 0x4E33DC: case 0x4E366C: return [](Menu& m, float seconds) { m.change_message(seconds); };
        case 0x4E12E8: return [](Menu& m, float) { m.accept_message(44); };
        case 0x4E1F78: return [](Menu& m, float) { m.accept_message(46); };
        case 0x4DDDD4: return [](Menu& m, float) { m.enter_question(String("#GUI_MSG_NEW_GAME_CONFIRMATION_HARD")); };   // of 0x00707AE0
        case 0x4DF2C0: return [](Menu& m, float) { m.enter_question(String("#GUI_MSG_NEW_GAME_CONFIRMATION_FUSION")); };   // of 0x00707ADC
        case 0x4DD4F0: case 0x4DE310: return [](Menu& m, float) { m.leave_question(); };
        case 0x4DE314: case 0x4DFEA0: return [](Menu& m, float seconds) { m.step_big_button_screen(seconds, 2); };
        case 0x4E1D2C: case 0x4E323C: return [](Menu& m, float seconds) { m.open_question(seconds); };
        case 0x4E12F4: case 0x4E21CC: return [](Menu& m, float seconds) { m.change_to_story(seconds, 2); };
        case 0x4DF320: case 0x4E0924: return [](Menu& m, float) { m.go_back_from_question(42); };
        case 0x4DF2FC: case 0x4E0900: return [](Menu& m, float) { m.accept_question(); };
        case 0x4E34CC: return [](Menu& m, float) { m.press_yes_to_start_over(1); };
        case 0x4E3674: return [](Menu& m, float) { m.press_yes_to_start_over(2); };
        case 0x4E3660: case 0x4E3808: return [](Menu& m, float) { m.press_no(42); };
        case 0x4BF5E0: return [](Menu& m, float) { m.enter_pop_up(); };
        case 0x4AF6B8: return [](Menu& m, float) { m.leave_pop_up(); };
        case 0x4C1054: return [](Menu& m, float seconds) { m.m_pop_up_accept.step(seconds); };
        case 0x4D1978: case 0x4CC24C: return [](Menu& m, float seconds) { m.change_pop_up(seconds); };
        case 0x4C21B8: return [](Menu& m, float) { m.accept_pop_up(); };
        case 0x4AED80: return [](Menu& m, float) { m.enter_file_options(); };
        case 0x4AD42C: return [](Menu& m, float) { m.leave_file_options(); };
        case 0x4BF370: return [](Menu& m, float seconds) { m.step_file_options(seconds); };
        case 0x4CB064: return [](Menu& m, float seconds) { m.open_from_file_options(seconds); };
        case 0x4C9684: return [](Menu& m, float seconds) { m.change_file_options(seconds); };
        case 0x4C0F80: return [](Menu& m, float) { m.go_back_from_options(18); };
        case 0x4C0DDC: return [](Menu& m, float) { m.accept_file_option(); };
        case 0x4D94BC: return [](Menu& m, float) { m.press_file_option(0); };
        case 0x4D954C: return [](Menu& m, float) { m.press_file_option(1); };
        case 0x4D95E0: return [](Menu& m, float) { m.press_file_option(2); };
        case 0x4D9710: return [](Menu& m, float) { m.press_file_option(3); };
        case 0x4AE0FC: return [](Menu& m, float) { m.enter_credits(); };
        case 0x4ACF64: return [](Menu& m, float) { m.leave_credits(); };
        case 0x4D0E20: return [](Menu& m, float seconds) { m.m_back.step(seconds); };
        case 0x4CA4D8: return [](Menu& m, float seconds) { m.open_credits(seconds); };
        case 0x4C8EE0: return [](Menu& m, float) { m.end_change(); };
        case 0x4BFFB8: return [](Menu& m, float) { m.go_back_from_options(23); };
        case 0x4AE440: return [](Menu& m, float) { m.enter_gallery(); };
        case 0x4AD01C: return [](Menu& m, float) { m.leave_gallery(); };
        case 0x4DA8C8: return [](Menu& m, float seconds) { m.step_file_options(seconds); };
        case 0x4CA6E4: return [](Menu& m, float seconds) { m.change_gallery(seconds); };
        case 0x4C8EE4: return [](Menu& m, float seconds) { m.open_gallery(seconds); };
        case 0x4C0D58: return [](Menu& m, float) { m.go_back_from_options(23); };
        case 0x4C0B68: return [](Menu& m, float) { m.accept_in_gallery(); };
        case 0x4D7EC0: return [](Menu& m, float) { m.press_in_gallery(0); };
        case 0x4D7F50: return [](Menu& m, float) { m.press_in_gallery(1); };
        case 0x4D7FE4: return [](Menu& m, float) { m.press_in_gallery(2); };
        case 0x4D8078: return [](Menu& m, float) { m.press_in_gallery(3); };
        case 0x4C1740: return [](Menu& m, float) { m.enter_images(); };
        case 0x4BFD98: return [](Menu& m, float) { m.leave_images(); };
        case 0x4C46D4: return [](Menu& m, float seconds) { m.step_images(seconds); };
        case 0x4D4AF8: return [](Menu& m, float seconds) { m.change_images(seconds); };
        case 0x4C7594: return [](Menu& m, float) { m.go_back_from_images(); };
        case 0x4C779C: case 0x4C1BC4: case 0x4AC328: return [](Menu& m, float) { m.enter_extras(); };
        case 0x4C5374: case 0x4BFEEC: return [](Menu& m, float) { m.leave_extra_pictures(); };
        case 0x4A9400: return [](Menu& m, float) { m.leave_music(); };
        case 0x4C93E8: case 0x4C4EA0: case 0x4AD18C: return [](Menu& m, float seconds) { m.step_extras(seconds); };
        case 0x4DC45C: case 0x4D4D48: case 0x4C7BF0: return [](Menu& m, float seconds) { m.change_images(seconds); };
        case 0x4CAFC4: case 0x4C7640: case 0x4AEC7C: return [](Menu& m, float) { m.go_back_from_extras(); };
        case 0x4A94C0: return [](Menu& m, float) { m.start_game(); };
        case 0x4C91B8: return [](Menu& m, float) { m.enter_story(); };
        case 0x4C76E4: return [](Menu& m, float) { m.leave_story(); };
        case 0x4CA968: return [](Menu& m, float seconds) { m.step_story(seconds); };
        case 0x4DBE48: return [](Menu& m, float seconds) { m.change_story_and_game(seconds); };
        case 0x4D15B8: return [](Menu& m, float) { m.accept_story(); };
        default: return nullptr;
    }
}

void CLowerScreenMenu::call_function(MenuFunction function, float seconds) {
    if (const Function ported = find_function(function)) return ported(*this, seconds);
    report_menu_call(function);
}

bool CLowerScreenMenu::can_go_to(int32_t state, bool a145, bool at_once) {
    if (!s_stays_out_of_unported_states) return true;
    const MenuState &from = m_states[uint32_t(m_state)], &to = m_states[uint32_t(state)];
    std::vector<MenuFunction> needed{from.m_leave, to.m_enter, to.m_step};
    if (!at_once) needed.insert(needed.end(), {a145 ? from.m_change_b : from.m_change_a, a145 ? to.m_change_a : to.m_change_b});
    for (const MenuFunction function : needed) {
        if (find_function(function)) continue;
        report_menu_call(function);
        return false;
    }
    return true;
}

bool CLowerScreenMenu::can_show_message(int32_t message) {
    if (!s_stays_out_of_unported_states) return true;
    const MenuState& after = m_states[uint32_t(m_messages[size_t(message)].m_next_state)];
    if (find_function(after.m_enter)) return can_go_to(29, true, false);
    report_menu_call(after.m_enter);
    return false;
}

void CLowerScreenMenu::begin() {
    if (m_came_from == kFromNone) m_is_program_start = true;
    else if (m_came_from == kFromAMode) m_is_program_start = false;
    m_state = m_state_before = m_next_state = kFirstState;
    m_is_changing = m145 = m_is_leaving = false;
    m_change_seconds = 0;
    m_change_wait = 0;
    m_kept_input = 0;
    m_chosen_slot = nullptr;
    m_state_seconds = 0;
    m_state_flag = false;
    m_lines_alpha = m_lines_width = 1;
    m_chosen_big_button = nullptr;
    m_page = m_page_part = m_gallery_part = 0;
    m_image = 0;
    m_image_before = -1;
    m_image_count = 0;
    m_goes_to_image = false;
    m_animation_seconds = FLT_MAX;
    mF84 = 0;
    mF88 = 1;
    m_letters_typed = m_indicator_seconds = 0;
    m155 = mF9D = false;
    m_message = 0;
    mFA4 = 0;
    mFA8 = -1;
    mFAC = mFAD = m157 = mFAE = m_gallery_is_busy = m159 = false;
    m_reader_starts = m_reader_ends = m_reader_stops = false;
    m_reader_seconds = -1;
    mFC1 = mFC2 = false;
    mFC4 = 0;
    mFC8 = 0;
    for (GalleryQuarter& quarter : m_quarters) quarter.m_opening = {};
    m_completion = {};
    m_last_image = {};
    if (!mF0) {
        mF0 = true;
        if (!m_is_on_redraw_list) redraw_later(*this);   // 0x001E3788
    }
    enter_start();
}

void CLowerScreenMenu::go_to_state(int32_t state, bool a145, bool at_once) {
    if (!can_go_to(state, a145, at_once)) return;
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
    do_kept_input();
    m_kept_input = kKeptNone;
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
    animate_model("LE_Samus", next, false);
    animate_model("LE_Ship", next, false);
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
