// The main menu's ways to play for a file whose game was finished, state 42, and its message in the middle, state 29. docs/menus.md, "The ways to play".
#include "crt/arm_float.h"
#include "game/base/string.h"
#include "game/engine/game_object.h"
#include "game/menus/main_menu.h"
#include "game/menus/main_menu_calls.h"
#include "game/menus/main_menu_looks.h"
#include "game/menus/menu_manager.h"
#include "game/menus/panels_lock.h"

namespace msr::game {

namespace {

constexpr float kChangeSeconds = 0.25f;
constexpr int32_t kAmiibo = 28, kMessage = 29;       // states
constexpr int32_t kWelcome = 1, kWelcomeAgain = 12;  // messages, on the way to what the amiibo do
constexpr float kDown[] = {0.229166f, 0.38749897f, 0.545832f};

}  // namespace

// What is there for the first time has a mark, and counts as seen from then on, also in the file. Without Fusion Mode the third button is
// a smaller one with the sign of the amiibo. @ 0x004D8170
void CLowerScreenMenu::enter_ways_to_play() {
    const bool from_message = m_state_before == kAmiibo || m_state_before == kMessage;
    FileSummary& file = *m_chosen_slot->m_file;
    BigMenuButton &normal = m_big_buttons[0], &hard = m_big_buttons[1], &fusion = m_big_buttons[2];
    const auto say = [](BigMenuButton& button, const char* text) {
        if (button.m_label) button.m_label->set_text(String(text));
    };
    const bool has_third = file.m_fusion_unlocked || title_has_amiibo();   // FIX (B): else it would lead nowhere
    const float lower = has_third ? 0.0f : (kDown[1] - kDown[0]) / 2;
    enable(true, normal);
    place_big_button(normal, {0.25625f, kDown[0] + lower});
    say(normal, "#GUI_NORMAL");   // of 0x00707B04
    enable(true, hard);
    place_big_button(hard, {0.25625f, kDown[1] + lower});
    say(hard, "#GUI_HARD");       // of 0x00707A9C
    const bool hard_is_new = file.m_is_completed && !file.m_hard_seen, fusion_is_new = file.m_fusion_unlocked && !file.m_fusion_seen;
    put_badge(hard, hard_is_new);
    enable(true, fusion);
    if (file.m_fusion_unlocked) {
        place_big_button(fusion, {0.25625f, kDown[2]});
        say(fusion, "#GUI_FUSION");   // of 0x00707A8C
        put_badge(fusion, fusion_is_new);
    } else {
        say(fusion, "");
        if (fusion.m_badge) {
            fusion.m_badge->set_picture(String("Icon_AmiiboBigSmall"));   // of 0x00795F40
            fusion.m_badge->set_size({0.25625f, 0.079166666f});
        }
        fusion.m_badge_at = {0.0375f, 0.041666668f};
        put_badge(fusion, true);
        fusion.m_normal_picture = "ButtonAmiibo_Normal";       // @ 0x00795F2C
        fusion.m_selected_picture = "ButtonAmiibo_Selected";   // @ 0x00795F18
        if (fusion.m_base) fusion.m_base->set_size({0.33125f, 0.175f});
        place_big_button(fusion, {0.38125f, kDown[2]});
    }
    if (!has_third) enable(false, fusion);
    enable(false, m_big_buttons[3]);
    if (hard_is_new) file.m_hard_seen = true, g_game->set_in_profile("HardModeButtonSeen");
    if (fusion_is_new) file.m_fusion_seen = true, g_game->set_in_profile("FusionModeButtonSeen");
    if (hard_is_new || fusion_is_new) g_game->save_profile();
    enable(false, m_fade);
    enable(true, m_samus_icon);
    start_button_lines();
    if (from_message) {
        show_open_file(false);
        place(m_samus_icon.get(), {0.00625f, 0.0625f});
        place_open_file(m_chosen_slot, true);
        m_copy.turn_on(true);
        m_erase.turn_on(true);
    } else {
        enable(false, m_slot_label);
        set_alpha(m_buttons.get(), 0);
    }
    m_accept.turn_off(true);
    m_back.turn_off(true);
    go_to_big_button(m_big_buttons[from_message || m_state_before == 46 ? 2 : m_state_before == 44 ? 1 : 0], true, false, false);
    g_menus->set_focus(m_composition.get(), false);
}

// The third button is like the others again. @ 0x004D57C4
void CLowerScreenMenu::leave_ways_to_play() {
    BigMenuButton& fusion = m_big_buttons[2];
    place_big_button(m_big_buttons[0], {0.20625f, 0.058333f});
    place_big_button(m_big_buttons[1], {0.20625f, 0.216666f});
    put_badge(m_big_buttons[1], false);
    if (fusion.m_badge) fusion.m_badge->set_picture(String("New"));   // of 0x00795F04
    put_badge(fusion, false);
    fusion.m_badge_at = {0.540625f, 0.025f};
    if (fusion.m_badge) fusion.m_badge->set_size({0.01875f, 0.079166666f});
    fusion.m_normal_picture = BigMenuButton{}.m_normal_picture;
    fusion.m_selected_picture = BigMenuButton{}.m_selected_picture;
    if (fusion.m_base) fusion.m_base->set_size({0.584375f, 0.175f});
    place_big_button(fusion, {0.20625f, 0.37499902f});
    place(m_middle.get(), {0, 0.125f});
    g_menus->set_focus(m_composition.get(), false);
}

// @ 0x004DC6AC
void CLowerScreenMenu::step_ways_to_play(float seconds) {
    for (uint32_t i = 0; i < 3; ++i) step_big_button(m_big_buttons[i], seconds);
    m_back.step(seconds);
    m_accept.step(seconds);
    step_lines(true, true, nullptr);
}

// @ 0x004E07C8
void CLowerScreenMenu::open_ways_to_play(float seconds) {
    m_change_seconds += seconds;
    const bool is_over = crt::ge_or_nan(m_change_seconds, kChangeSeconds);
    if (is_over) m_change_seconds = kChangeSeconds;
    step_ways_to_play(seconds);
    set_alpha(m_buttons.get(), m_is_leaving ? 1.0f - m_change_seconds * 4.0f : m_change_seconds * 4.0f);
    if (is_over) end_change();
}

// From and to the message in the middle the whole screen comes and goes. @ 0x004DFACC
void CLowerScreenMenu::change_ways_to_play(float seconds) {
    const int32_t other = m_is_leaving ? m_next_state : m_state_before;
    m_change_seconds += seconds;
    const bool is_over = crt::ge_or_nan(m_change_seconds, kChangeSeconds);
    if (is_over) m_change_seconds = kChangeSeconds;
    const float shown = m_is_leaving ? 1.0f - m_change_seconds * 4.0f : m_change_seconds * 4.0f;
    step_ways_to_play(seconds);
    if (other == kAmiibo || other == kMessage) {
        move_bars(shown);
        set_alpha(m_circle.get(), shown);
    } else {
        m_back.step(seconds);   // once more, as in the original
        set_alpha(m_buttons.get(), shown);
    }
    if (is_over) end_change();
}

// The original has the three buttons' functions written out in it. @ 0x004DD278
void CLowerScreenMenu::accept_way_to_play() {
    m_accept.press(false);
    for (uint32_t i = 0; i < 3; ++i)
        if (m_chosen_big_button == &m_big_buttons[i]) return press_way_to_play(i);
}

// Normal asks at once, the others say first what they are. @ 0x004E1F84, 0x004E2014, 0x004E20B8
void CLowerScreenMenu::press_way_to_play(uint32_t number) {
    const FileSummary& file = *m_chosen_slot->m_file;
    const bool to_amiibo = number == 2 && !file.m_fusion_unlocked;
    const int32_t message = file.m_amiibo_tutorial_played ? kWelcomeAgain : kWelcome;
    if (to_amiibo && !can_show_message(message)) return;
    play_menu_sound(kAcceptSound);
    go_to_big_button(m_big_buttons[number], false, true, false);
    if (number > 0) m_back.turn_on(false);
    if (to_amiibo) mFAD = true, m_message = message;
    go_to_state(to_amiibo ? kMessage : number == 0 ? 41 : number == 1 ? 43 : 45, true, false);
}

// Four of them have three texts each, by what an amiibo gave.
String CLowerScreenMenu::text_of_message() const {
    constexpr const char* kGifts[4][3] = {
        {"#GUI_AMIIBO_RESERVE_TANK_ENERGY_UNLOCKED", "#GUI_AMIIBO_RESERVE_TANK_SPECIAL_ENERGY_UNLOCKED", "#GUI_AMIIBO_RESERVE_TANK_MISSILE_UNLOCKED"},
        {"#GUI_AMIIBO_RESERVE_TANK_ENERGY_ALREADY_UNLOCKED", "#GUI_AMIIBO_RESERVE_TANK_SPECIAL_ENERGY_ALREADY_UNLOCKED", "#GUI_AMIIBO_RESERVE_TANK_MISSILE_ALREADY_UNLOCKED"},
        {"#GUI_AMIIBO_ART_GALLERY_3_UNLOCKED", "#GUI_AMIIBO_ART_GALLERY_1_UNLOCKED", "#GUI_AMIIBO_ART_GALLERY_2_UNLOCKED"},
        {"#GUI_AMIIBO_ART_GALLERY_3_ALREADY_UNLOCKED", "#GUI_AMIIBO_ART_GALLERY_1_ALREADY_UNLOCKED", "#GUI_AMIIBO_ART_GALLERY_2_ALREADY_UNLOCKED"},
    };   // of 0x00795FCC to 0x007960A8
    if (m_message < 15 || m_message > 18) return m_messages[size_t(m_message)].m_text;
    return String(mFA8 >= 0 && mFA8 < 3 ? kGifts[m_message - 15][mFA8] : "");
}

// @ 0x004BF5E0
void CLowerScreenMenu::enter_pop_up() {
    enable(false, m_top, m_bottom, m_middle, m_fade, m_samus_icon, m_highlight_top, m_highlight_bottom);
    enable(true, m_pop_up);
    if (CLabel* const label = m_pop_up_message.get()) label->set_text(text_of_message());
    if (m_messages[size_t(m_message)].m_keeps_circle_coming) set_alpha(m_circle.get(), 1);
    m_pop_up_accept.turn_off(true);
    g_menus->set_focus(m_composition.get(), false);
}

// @ 0x004AF6B8
void CLowerScreenMenu::leave_pop_up() {
    enable(false, m_pop_up);
    g_menus->set_focus(m_composition.get(), false);
}

// @ 0x004D1978, 0x004CC24C
void CLowerScreenMenu::change_pop_up(float seconds) {
    m_change_seconds += seconds;
    const bool is_over = crt::ge_or_nan(m_change_seconds, kChangeSeconds);
    if (is_over) m_change_seconds = kChangeSeconds;
    const float shown = m_is_leaving ? 1.0f - m_change_seconds * 4.0f : m_change_seconds * 4.0f;
    m_pop_up_accept.step(seconds);
    set_alpha(m_pop_up.get(), shown);
    const MenuMessage& message = m_messages[size_t(m_message)];
    if (!(m_is_leaving ? message.m_keeps_circle_going : message.m_keeps_circle_coming)) set_alpha(m_circle.get(), shown);
    if (is_over) end_change();
}

// One that would lead to the ways to play leads to the options when it was asked for there. @ 0x004C21B8
void CLowerScreenMenu::accept_pop_up() {
    m_pop_up_accept.press(false);
    play_menu_sound(kAcceptSound);
    const MenuMessage& message = m_messages[size_t(m_message)];
    if (message.m_next_state != 42) return go_to_state(message.m_next_state, message.m1C, false);
    go_to_state(mFAD ? 42 : 23, false, false);
}

}  // namespace msr::game
