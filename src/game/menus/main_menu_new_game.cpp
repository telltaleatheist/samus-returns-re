// The main menu's way from an empty file to a new game: state 14, its message and the button to begin.
// docs/menus.md, "From an empty file to the game".
#include "crt/arm_float.h"
#include "game/base/string.h"
#include "game/engine/game_object.h"
#include "game/engine/game_steps.h"
#include "game/menus/main_menu.h"
#include "game/menus/main_menu_calls.h"
#include "game/menus/main_menu_looks.h"
#include "game/menus/menu_manager.h"
#include "game/script/script_host.h"
#include "game/sound/game_sounds.h"
#include "game/world/component.h"

namespace msr::game {

namespace {

constexpr float kOpenSeconds = 0.5f, kStorySeconds = 1.0f;
constexpr float kHugeWidth = 0.878125f;
// The open file's frame, for each of the three: its middle's and its bottom's height on the screen.
constexpr float kMiddleDown[3] = {0.2125f, 0.4625f, 0.7125f}, kBottomDown[3] = {0.216666f, 0.466666f, 0.716666f}, kOpenBottomDown = 0.716666f, kOpenHeight = 0.504166f;

// Its place across stays as it is.
void place_down(CDisplayObject* part, float down) {
    if (part) place(part, {part->m_own.place_of_edge(Edge::kNear, Edge::kNear).x, down});
}

}  // namespace

const char* CLowerScreenMenu::letter_of(const FileSlot& slot) { return &slot == &m_slots[0] ? "A" : &slot == &m_slots[1] ? "B" : "C"; }

// The original has it in the file's values, "ProfileID", for one with a game.
String CLowerScreenMenu::profile_of(const FileSlot& slot) { return String(&slot == &m_slots[1] ? "profile1" : &slot == &m_slots[2] ? "profile2" : "profile0"); }

void CLowerScreenMenu::start_button_lines() {
    for (CSprite* const line : {m_highlight_top.get(), m_highlight_bottom.get()}) {
        if (!line) continue;
        line->set_enabled(true);
        set_alpha(line, 0);
        place(line, {0.125f, line->m_own.place_of_edge(Edge::kNear, Edge::kNear).y});
        line->set_size({0.8375f, 0.066666f});
    }
}

// The original writes the enabling out one by one. @ 0x004D9A90
void CLowerScreenMenu::enter_new_file() {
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
    if (CLabel* const label = m_slot_label.get()) label->set_text(String("#GUI_MSG_NEW_FILE_CREATION"));   // of 0x00707AD0
    place_down(m_slot_label.get(), 0.175f);
    set_alpha(m_slot_label.get(), 0);
    set_alpha(m_buttons.get(), 0);
    BigMenuButton& play = m_big_buttons[0];
    enable(true, play);
    place_big_button(play, {0.25625f, 0.4f});
    if (play.m_label) play.m_label->set_text(String("#GUI_PLAY"));   // of 0x00707B14
    for (uint32_t i = 1; i < 4; ++i) enable(false, m_big_buttons[i]);
    for (const FileSlot& slot : m_slots)
        if (slot.m_container) slot.m_container->set_enabled(false);
    enable(true, m_circle, m_slot, m_huge_middle, m_huge_bottom);
    place_open_file(m_chosen_slot, false);
    enable(true, m_slot_number);
    if (CLabel* const label = m_slot_number.get()) label->set_text(String(letter_of(*m_chosen_slot)));
    enable(false, m_slot_energy);
    for (const auto& tank : m_slot_tanks) enable(false, tank);
    enable(false, m_slot_reserve_energy, m_slot_reserve_special, m_slot_reserve_missiles, m_slot_icon, m_slot_metroids, m_slot_difficulty,
           m_slot_completion, m_slot_time, m_slot_federation, m_slot_weave, m_fade);
    enable(true, m_slot_new_game, m_samus_icon);
    say_new_game(false);
    start_button_lines();
    m_accept.turn_off(true);
    m_back.turn_off(true);
    m_copy.turn_on(false);
    m_erase.turn_on(false);
    go_to_big_button(play, true, false, false);
    g_menus->set_focus(m_composition.get(), false);
}

// @ 0x004D662C
void CLowerScreenMenu::leave_new_file() {
    place_down(m_slot_label.get(), 0.25f);
    place_big_button(m_big_buttons[0], {0.20625f, 0.058333f});
    set_alpha(m_slot_label.get(), 1);
    g_menus->set_focus(m_composition.get(), false);
}

// Where a file's large button begins, or is once it is open. In 0x004D9A90 and 0x004CC6CC
void CLowerScreenMenu::place_open_file(const FileSlot* slot, bool open) {
    for (uint32_t i = 0; i < 3; ++i) {
        if (&m_slots[i] != slot) continue;
        const uint32_t at = open ? 0 : i;
        place(m_slot.get(), {kSlotAcross, kSlotDown[at]});
        place(m_huge_middle.get(), {kSlotAcross, kMiddleDown[at]});
        place(m_huge_bottom.get(), {kSlotAcross, open ? kOpenBottomDown : kBottomDown[i]});
    }
    if (open && m_huge_middle.get()) m_huge_middle.get()->set_size({kHugeWidth, kOpenHeight});
}

// The file moves to the top and its frame opens downward; then its text and the buttons come. The way back is the same
// the other way round. Whether it is over. @ 0x004D42D0, and in 0x004E0994
bool CLowerScreenMenu::open_file(float seconds, const FileSlot* slot, bool with_icon, LowerSigns signs) {
    m_change_seconds += seconds;
    const bool is_over = crt::ge_or_nan(m_change_seconds, kOpenSeconds);
    if (is_over) m_change_seconds = kOpenSeconds;
    const float shown = m_is_leaving ? 1.0f - m_change_seconds * 2.0f : m_change_seconds * 2.0f;
    const bool is_open = crt::ge_or_nan(shown, 0.5f);
    const float open = is_open ? 1.0f : shown * 2.0f, late = is_open ? (shown - 0.5f) * 2.0f : 0.0f;
    if (signs != LowerSigns::kStay && is_open && !m_is_leaving)
        for (MenuButton* const button : {&m_copy, &m_erase}) {
            const bool on = signs == LowerSigns::kOn;
            if (!on && button == &m_copy && chosen_is_damaged()) continue;
            on ? button->turn_on(false) : button->turn_off(false);
            button->step(seconds);
        }
    for (uint32_t i = 0; i < 3; ++i) {
        if (&m_slots[i] != slot) continue;
        if (i > 0) {
            place(m_samus_icon.get(), {0.00625f, interpolate(i == 1 ? 0.312499f : 0.562499f, 0.0625f, open)});
            place(m_slot.get(), {kSlotAcross, interpolate(kSlotDown[i], kSlotDown[0], open)});
            place(m_huge_middle.get(), {kSlotAcross, interpolate(kMiddleDown[i], kMiddleDown[0], open)});
        }
        if (i < 2) place(m_huge_bottom.get(), {kSlotAcross, interpolate(kBottomDown[i], kOpenBottomDown, open)});   // the third's is there
        if (m_huge_middle.get()) m_huge_middle.get()->set_size({kHugeWidth, interpolate(0.004166f, kOpenHeight, open)});
    }
    set_alpha(m_slot_label.get(), late);
    set_alpha(m_buttons.get(), late);
    if (with_icon) set_alpha(m_samus_icon.get(), late);
    if (m_is_leaving && m_next_state == 13) {
        enable(true, m_top_fade);
        set_alpha(m_top_fade.get(), 1.0f - open);
    }
    return is_over;
}

// @ 0x004E0994
void CLowerScreenMenu::open_new_file(float seconds) {
    if (m_is_leaving) step_big_button_screen(seconds);
    if (open_file(seconds, m_chosen_slot, false, LowerSigns::kStay)) end_change();
}

// The whole screen goes, and the upper one turns black, for the story's text. @ 0x004DFF3C, 0x004E2450
void CLowerScreenMenu::change_to_story(float seconds, uint32_t buttons) {
    m_change_seconds += seconds;
    const bool is_over = crt::ge_or_nan(m_change_seconds, kStorySeconds);
    if (is_over) m_change_seconds = kStorySeconds;
    const float shown = m_is_leaving ? 1.0f - m_change_seconds : m_change_seconds;
    step_big_button_screen(seconds, buttons);
    const float bars = crt::ge_or_nan(shown, 0.75f) ? (shown - 0.75f) * 4.0f : 0.0f;
    place(m_top.get(), {0, interpolate(-0.125f, 0, bars)});
    set_alpha(m_top.get(), bars);
    place(m_bottom.get(), {0, interpolate(1, 0.875f, bars)});
    set_alpha(m_bottom.get(), bars);
    place(m_middle.get(), {interpolate(-0.09375f, 0, bars), 0.125f});
    set_alpha(m_middle.get(), bars);
    if (crt::gt_or_nan(m_change_seconds, 0.5f)) {
        enable(true, m_top_fade);
        set_alpha(m_top_fade.get(), 1.0f - shown * 2.0f);
    }
    if (is_over) end_change();
}

// @ 0x004DD4F4
void CLowerScreenMenu::leave_new_file_for_files() {
    m_back.press(false);
    play_menu_sound("gui/hud_close.wav");   // of 0x00755A48
    go_to_state(13, false, false);
}

// @ 0x004E30A8
void CLowerScreenMenu::accept_new_file() {
    m_accept.press(false);
    press_play();
}

// @ 0x004E30C8
void CLowerScreenMenu::press_play() {
    play_menu_sound("gui/hud_play.wav");   // of 0x00755A30
    go_to_big_button(m_big_buttons[0], false, true, false);
    choose_menu_music(true, false);
    play_menu_tune("m_prologue99");
    play_menu_camera(kZoomCamera);
    m_begins_new_game = true;
    go_to_state(35, true, false);
}

// Without a game, but not by Play: one that is started over.
void CLowerScreenMenu::start_game() {
    report_menu_call(0x1510D8, "0 1");
    if (g_sounds) {
        g_sounds->silence_groups(1u << sound::kEffects, false);
        g_sounds->set_group_volume(sound::kEffects, 0, 0.4f);
    }
    call_51D388(false);
    report_menu_call(0x172CA4, "1 12");
    if (!g_game->find_mode(String("MAINMENU"))) return;
    for (uint32_t i = 0; i < 3; ++i) {
        const FileSlot& slot = m_slots[i];
        if (&slot != m_chosen_slot) continue;
        if (slot.m_file->m_is_there) {
            const bool is_read = g_game->read_profile_file(profile_of(slot));
            if (is_read) g_game->ask_for_mode(String("INGAME"));      // FIX (A): the original asks even if not, and waits for good
            if (!is_read || !g_game->go_on_from_save()) log_once("The game doesn't start: the file's save was there at the title, and can't be read now");
            continue;
        }
        if (m_begins_new_game) g_game->begin_profile(profile_of(slot));   // @ 0x0026CD54
        else g_game->start_over(profile_of(slot));
        script::call("Init.CreateAndInitNewGame", {slot.m_file->m_difficulty});
    }
}

}  // namespace msr::game
