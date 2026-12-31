// The pause menu's states 1, 25 and 6: play, the question whether to go on after Samus's death, and whether the player is sure to leave.
// docs/menus.md, "The question after Samus's death".
#include <span>

#include "game/engine/game_modes.h"
#include "game/engine/game_object.h"
#include "game/menus/ingame_menu.h"
#include "game/menus/main_menu_calls.h"
#include "game/menus/menu_looks.h"
#include "game/menus/menu_manager.h"
#include "game/script/script_host.h"
#include "game/sound/game_music.h"
#include "game/sound/game_sounds.h"
#include "game/world/surrounding_sounds.h"

namespace msr::game {

namespace {

constexpr float kChangeSeconds = 0.25f;
constexpr const char* kAcceptSound = "gui/hud_ok.wav";   // of 0x00755560
constexpr const char* kBackSound = "gui/hud_back.wav";   // of 0x00755564

// The mode that plays: the menu's +0x154.
IngameMode* playing() { return static_cast<IngameMode*>(g_game->find_mode(String("INGAME"))); }

// The line at the bottom's side: mirrored it is on the left.
void place_ornament(CSprite* ornament, bool on_left) {
    if (!ornament) return;
    ornament->set_position({on_left ? 0.0f : 0.5f, 0.016666f}, Edge::kOrigin, Edge::kOrigin);
    flip(ornament, on_left, ornament->m_flipped_down);
}

void place_button(const BigMenuButton& button, float down, float label_down) {
    place(button.m_base, {0.20625f, down});
    place(button.m_label, {0.24687499f, label_down});
}

void set_text(CLabel* label, const char* text) {
    if (label) label->set_text(String(text));
}

}  // namespace

BigMenuButtons CIngameMenu::big_buttons() {
    return {m_big_buttons, m_chosen, m_state_seconds, m_accepted,
            {m_highlight_top.get(), m_highlight_bottom.get(), m_state_seconds, m_accepted, m_lines_alpha, m_lines_width}, kWideButtonLines};
}

void CIngameMenu::enter_play() {
    switch (m_state_before) {
        case kPlay: case kSureToLeave: case kRestartAtCheckpoint: case kRestartAtSave: case kAfterDeath: case kRide: break;
        default: return show_play();
    }
    enable(true, m_background_logo);
    set_alpha(m_background_logo.get(), 1);
}

// Left out: the map and its hints, and what of the HUD is made anew.
void CIngameMenu::show_play() {
    for (const PartRef<CDisplayObject>& part : m_of_play) {
        enable(true, part);
        paint(part.get(), {1, 1, 1, 0});
    }
    show_map_alone();
    enable(false, m_highlight_top, m_highlight_bottom, m_top_fade);
    enable(true, m_circle, m_background_logo);
    set_alpha(m_circle.get(), 0);
    set_alpha(m_background_logo.get(), 1);
    m_state_seconds = 0;
    m_radar.reset();
    show_seal_dna();
    show_weapons(true);
}

// Of all that the states show nothing is left but the map's, and that isn't seen yet.
void CIngameMenu::show_map_alone() {
    enable(true, m_top, m_top_info, m_title, m_bottom, m_bottom_ornament_left, m_bottom_ornament_right, m_middle, m_elevator_light, m_samus_on_map);
    set_title("#GUI_WORLDMAP");
    for (CDisplayObjectContainer* const part : {m_top.get(), m_bottom.get(), m_middle.get()}) paint(part, {1, 1, 1, 0});
    place(m_middle.get(), {0, 0.125f});
    enable_all(false, m_of_others);
    enable_all(false, m_of_middle);
    enable_all(false, m_of_markers);
    enable_all(true, m_of_map);
    enable(false, m_back);
    enable(false, m_accept);
    enable(false, m_button_ornament, m_info);
    for (const BigMenuButton& button : m_big_buttons) enable(false, button);
    show_known_areas();
}

void CIngameMenu::leave_play() {
    m_fill_step = kNothingFills;
    end_tank_flashes();
    g_menus->set_focus(this, false);
}

void CIngameMenu::change_play_b(float seconds) {
    const float shown = step_change(seconds);
    enable(true, m_background_logo);
    set_alpha(m_background_logo.get(), shown);
    if (m_is_leaving) {
        m_tells_of_skip = false;
        step_skip_text(seconds);
    }
    if (!is_change_over()) return;
    if (m_is_leaving) {
        enable(false, m_background_logo, m_skip_text);
        set_alpha(m_skip_text.get(), 0);
    }
    end_change();
}

// It comes and goes in half a second.
void CIngameMenu::step_skip_text(float seconds) {
    CLabel* const text = m_skip_text.get();
    if (!text) return;
    const float alpha = text->m_own.m_color.a;
    if (m_tells_of_skip) {
        enable(true, m_skip_text);
        if (alpha < 1.0f) set_alpha(text, alpha + seconds * 2.0f);
    } else if (text->m_own.m_enabled) {
        if (alpha < 0) enable(false, m_skip_text);
        set_alpha(text, (alpha < 0 ? 0 : alpha) - seconds * 2.0f);
    }
}

// After a question: its answer.
void CIngameMenu::step_play(float seconds) {
    step_skip_text(seconds);
    if (m_state_before == kAfterDeath) go_on();
    if (m_state_before == kSureToLeave) return leave_game(true);
    if (m_state_before == kEndingMessage && m_ending_message == 1) return leave_game(false);
    if (m_state_before == kRestartAtCheckpoint || m_state_before == kRestartAtSave) return restart(m_state_before == kRestartAtSave);
    go_on_to_play();
}

void CIngameMenu::go_on() {
    end_music_of_play();
    show_play();
    m_state_before = kResting;
    if (IngameMode* const mode = playing()) mode->go_on();
}

void CIngameMenu::leave_game(bool by_player) {
    end_music_of_play();
    if (by_player) script::call("logiccallbacks.OnQuit", {""});
    g_game->ask_for_mode(String("MAINMENU"));
}

float CIngameMenu::step_change(float seconds) {
    m_change_seconds += seconds;
    if (is_change_over()) m_change_seconds = kChangeSeconds;
    const float share = m_change_seconds * 4.0f;
    return m_is_leaving ? 1.0f - share : share;
}

bool CIngameMenu::is_change_over() const { return m_change_seconds >= kChangeSeconds; }

void CIngameMenu::show_question(const Texts& texts) {
    enable_all(false, m_of_play);
    enable_all(false, m_of_map);
    enable_all(false, m_of_others);
    enable_all(false, m_of_middle);
    enable(true, m_top, m_top_info, m_title, m_bottom, m_bottom_ornament_right, m_middle, m_info, m_highlight_top, m_highlight_bottom, m_circle, m_top_fade);
    enable(true, m_accept);
    set_title(texts.title);
    set_text(m_info.get(), texts.info);
    set_text(m_big_buttons[0].m_label, texts.first);
    set_text(m_big_buttons[1].m_label, texts.second);
    for (uint32_t i = 0; i < 4; ++i) enable(i < 2, m_big_buttons[i]);
    place_button(m_big_buttons[0], 0.320833f, 0.362499f);
    place_button(m_big_buttons[1], 0.479166f, 0.520832f);
}

void CIngameMenu::put_big_buttons_back() {
    place_button(m_big_buttons[0], 0.058333f, 0.099998996f);
    place_button(m_big_buttons[1], 0.216666f, 0.258332f);
}

void CIngameMenu::enter_after_death() {
    show_question({"#GUI_GAME_OVER_TITLE", "#GUI_GAME_OVER_TEXT", "#GUI_CONTINUE", "#GUI_QUIT"});
    enable(false, m_back);
    enable(true, m_button_ornament);
    enable(false, m_bottom_ornament_left);
    place_ornament(m_button_ornament.get(), true);
    big_buttons().go_to(m_big_buttons[m_state_before == kSureToLeave ? 1 : 0], true, false, false);
    m_accept.turn_off(true);
    g_menus->set_focus(this, false);
}

void CIngameMenu::leave_after_death() {
    put_big_buttons_back();
    place_ornament(m_button_ornament.get(), false);
    g_menus->set_focus(this, false);
}

void CIngameMenu::accept_after_death() {
    m_accept.press(false);
    if (m_chosen == &m_big_buttons[0]) {
        play_menu_sound(kAcceptSound);
        big_buttons().go_to(m_big_buttons[0], false, true, false);
        rest();
    } else if (m_chosen == &m_big_buttons[1]) {
        play_menu_sound(kAcceptSound);
        big_buttons().go_to(m_big_buttons[1], false, true, false);
        end_surrounding_sound(true);
        silence_effects();
        go_to_state(kSureToLeave, true, false, true);
    }
}

void CIngameMenu::enter_sure_to_leave() { enter_yes_or_no({"#GUI_QUIT_TITLE", "#GUI_QUIT_CONFIRMATION", "#GUI_YES", "#GUI_NO"}); }

void CIngameMenu::enter_yes_or_no(const Texts& texts) {
    show_question(texts);
    enable(true, m_back);
    enable(false, m_button_ornament);
    enable(true, m_bottom_ornament_left);
    big_buttons().go_to(m_big_buttons[1], true, false, false);
    m_back.turn_off(true);
    m_accept.turn_off(true);
    g_menus->set_focus(this, false);
}

void CIngameMenu::accept_sure_to_leave() {
    m_accept.press(false);
    if (m_chosen == &m_big_buttons[0]) {
        play_menu_sound(kAcceptSound);
        big_buttons().go_to(m_big_buttons[0], false, true, false);
        rest();
    } else if (m_chosen == &m_big_buttons[1]) {
        play_menu_sound(kBackSound);
        big_buttons().go_to(m_big_buttons[1], false, true, false);
        go_to_question_before();
    }
}

void CIngameMenu::go_back_sure_to_leave() {
    m_back.press(false);
    play_menu_sound(kBackSound);
    go_to_question_before();
}

// The pause menu's options, or the question after her death.
void CIngameMenu::go_to_question_before() {
    if (m_state_before != kAfterDeath) return go_to_state(kOptions, false, false, true);
    end_surrounding_sound(true);
    silence_effects();
    go_to_state(kAfterDeath, false, false, true);
}

void CIngameMenu::leave_sure_to_leave() {
    IngameMode* const mode = playing();
    if (mode && m_next_state == kResting && m_state_before == kAfterDeath) mode->drop_end();
    put_big_buttons_back();
    g_menus->set_focus(this, false);
}

void CIngameMenu::step_buttons(float seconds, bool with_back) {
    BigMenuButtons buttons = big_buttons();
    for (BigMenuButton& button : m_big_buttons) buttons.step(button, seconds);
    if (with_back) m_back.step(seconds);
    m_accept.step(seconds);
    buttons.step_lines();
}

void CIngameMenu::step_after_death(float seconds) { step_buttons(seconds, false); }
void CIngameMenu::step_sure_to_leave(float seconds) { step_buttons(seconds, true); }

void CIngameMenu::move_bars(float shown) {
    place(m_top.get(), {0, interpolate(-0.125f, 0, shown)});
    set_alpha(m_top.get(), shown);
    place(m_bottom.get(), {0, interpolate(1, 0.875f, shown)});
    set_alpha(m_bottom.get(), shown);
}

// It comes from the side that it is on in the row of screens, and goes there.
void CIngameMenu::move_question(float shown, float from_across, bool with_circle) {
    move_bars(shown);
    set_alpha(m_middle.get(), shown);
    place(m_middle.get(), {interpolate(from_across, 0, shown), 0.125f});
    if (with_circle) set_alpha(m_circle.get(), shown);
}

// Once it is there the game's own picture is black.
void CIngameMenu::change_after_death_a(float seconds) {
    if (m_next_state == kResting) return change_after_death_b(seconds);
    const float shown = step_change(seconds);
    step_buttons(seconds, false);
    move_question(shown, 0.09375f, true);
    if (!is_change_over()) return;
    constexpr float kBlack[3] = {0, 0, 0};
    g_game->m_first_fade.fade_out(kChangeSeconds, 1, kBlack, true);
    end_change();
}

void CIngameMenu::change_after_death_b(float seconds) {
    const float shown = step_change(seconds);
    step_buttons(seconds, false);
    move_question(shown, -0.09375f, m_next_state == kResting);
    if (is_change_over()) end_change();
}

void CIngameMenu::change_sure_to_leave_a(float seconds) {
    const float shown = step_change(seconds);
    step_buttons(seconds, true);
    const bool to_play = m_next_state == kResting;
    if (to_play && m_state_before != kAfterDeath) {
        enable(true, m_top_fade);
        set_alpha(m_top_fade.get(), 0.8f + (1.0f - shown) * 0x1.999998p-3f);
    }
    move_question(shown, to_play ? -0.09375f : 0.09375f, to_play);
    if (is_change_over()) end_change();
}

}  // namespace msr::game
