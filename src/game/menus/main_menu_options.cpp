// The main menu's options of a file, state 23, and what is seen on the way to the credits, state 27. docs/menus.md, "The options of a file".
#include "crt/arm_float.h"
#include "game/base/string.h"
#include "game/engine/game_modes.h"
#include "game/engine/game_object.h"
#include "game/menus/ingame_menu.h"
#include "game/menus/main_menu.h"
#include "game/menus/main_menu_calls.h"
#include "game/menus/main_menu_looks.h"
#include "game/menus/menu_manager.h"

namespace msr::game {

namespace {

constexpr float kChangeSeconds = 0.25f, kCreditsSeconds = 0.5f;
constexpr float kAcross = 0.20625f, kApart = 0.158333f;
constexpr int32_t kControls = 24, kGallery = 26, kCredits = 27, kAmiibo = 28, kMessage = 29;   // states
constexpr int32_t kWelcome = 1;               // a message, on the way to what the amiibo do
constexpr uint32_t kPictures = 9;             // of Samus, at the credits' end

bool has_new_in_gallery(const FileSummary& file) {
    return new_gallery_image(file) >= 0 || (file.m_metroid_2_unlocked && !file.m_metroid_2_seen) || (file.m_concept_art_unlocked && !file.m_concept_art_seen) || (file.m_music_unlocked && !file.m_music_seen);
}

// Each time the next of those that the player has seen, one after the other. None: as before.
uint32_t next_picture(uint32_t unlocked, uint32_t last) {
    unlocked &= (1u << kPictures) - 1;        // FIX (A): the original would look for ever if there were only higher bits
    if (!unlocked) return last;
    uint32_t next = last < kPictures ? (last + 1) % kPictures : 0;
    while (!(unlocked >> next & 1)) next = (next + 1) % kPictures;
    return next;
}

template <class Mode>
Mode& mode(const char* name) { return static_cast<Mode&>(*g_game->find_mode(String(name))); }

}  // namespace

// The upper bar with its title and the lower one with the button to go back, both still outside. In 0x004AED80 and 0x004AE0FC
void CLowerScreenMenu::show_bars(const char* title, bool with_accept) {
    show_top_and_bottom(title, with_accept);
    enable(false, m_samus_icon);
    enable(with_accept, m_highlight_top, m_highlight_bottom);
    enable(true, m_circle);
}

void CLowerScreenMenu::show_top_and_bottom(const char* title, bool with_accept) {
    enable(true, m_top, m_top_info, m_top_title);
    place(m_top.get(), {0, -0.125f});
    if (CLabel* const label = m_top_title.get()) {
        label->set_text(String(title));
        label->show_now(false);
        place_top_corners(label->first_page_size().x);
    }
    enable(true, m_bottom);
    place(m_bottom.get(), {0, 1});
    enable(true, m_back);
    enable(with_accept, m_accept);
    enable(!with_accept, m_button_ornament);
    enable(false, m_info_big);
    enable(false, m_copy);
    enable(false, m_erase);
    enable(true, m_bottom_ornament_left);
    enable(with_accept, m_bottom_ornament_right);
    enable(false, m_description_ornaments[0], m_description_ornaments[1]);
    enable(with_accept, m_middle);
    enable(false, m_fade);
}

// The buttons for the amiibo and the credits are there only once there is something behind them. What is there for the first time has a
// mark, and counts as seen from then on, also in the file; the gallery's stays until its new images are looked at. @ 0x004AED80
void CLowerScreenMenu::enter_file_options() {
    FileSummary& file = *m_chosen_slot->m_file;
    show_bars("#GUI_OPTIONS_TITLE", true);    // of 0x00707B10
    set_alpha(m_middle.get(), 0);
    enable(false, m_label, m_slot_label);
    enable(false, m_controls);
    float down = file.m_amiibo_unlocked ? (file.m_is_completed ? 0.058333f : 0.1375f) : file.m_is_completed ? 0.1375f : 0.2f;
    const auto put = [&](size_t number, const char* text) {
        BigMenuButton& button = m_big_buttons[number];
        if (number > 0) down += kApart;
        enable(true, button);
        if (button.m_label) button.m_label->set_text(String(text));
        place_big_button(button, {kAcross, down});
    };
    put(0, "#GUI_CONTROLS");                  // of 0x00707A7C
    put(1, "#GUI_GALLERY");                   // of 0x00707A94
    if (has_new_in_gallery(file)) put_badge(m_big_buttons[1], true);
    size_t used = 2;
    bool is_noted = false;
    const auto note = [&](BigMenuButton& button, bool& seen, const char* setting) {
        if (seen) return;
        put_badge(button, true);
        seen = is_noted = true;
        g_game->set_in_profile(setting);
    };
    if (file.m_amiibo_unlocked) {
        put(used, "#GUI_AMIIBO");             // of 0x00707A0C
        note(m_big_buttons[used++], file.m_amiibo_seen, "AmiiboButtonSeen");
    }
    if (file.m_is_completed) {
        put(used, "#GUI_CREDITS");            // of 0x00707A84
        note(m_big_buttons[used++], file.m_credits_seen, "CreditsButtonSeen");
    }
    if (is_noted) g_game->save_profile();     // here the original's menu waits for that, by +0x155
    for (; used < m_big_buttons.size(); ++used) enable(false, m_big_buttons[used]);
    for (const FileSlot& slot : m_slots)
        if (slot.m_container) slot.m_container->set_enabled(false);
    enable(false, m_slot, m_huge_middle, m_huge_bottom);
    m_accept.turn_off(true);
    m_back.turn_off(true);
    size_t chosen = 0;
    switch (m_state_before) {
        case kGallery: chosen = 1; break;
        case kCredits: chosen = file.m_amiibo_unlocked ? 3 : 2; break;
        case kAmiibo: chosen = 2; break;
        case kMessage: chosen = m145 ? 0 : 2; break;
        default: break;
    }
    go_to_big_button(m_big_buttons[chosen], true, false, false);
    g_menus->set_focus(m_composition.get(), false);
}

// Where the four are in other states.
void CLowerScreenMenu::reset_big_buttons() {
    constexpr float kDown[] = {0.058333f, 0.216666f, 0.37499902f, 0.533332f};
    for (size_t i = 0; i < m_big_buttons.size(); ++i) {
        place_big_button(m_big_buttons[i], {kAcross, kDown[i]});
        put_badge(m_big_buttons[i], false);
    }
}

// To the credits, it is here that they are asked for. @ 0x004AD42C
void CLowerScreenMenu::leave_file_options() {
    reset_big_buttons();
    g_menus->set_focus(m_composition.get(), false);
    if (m_next_state != kCredits) return;
    if (m_chosen_slot) {
        const FileSummary& file = *m_chosen_slot->m_file;
        auto& credits = mode<CreditsMode>("CREDITS");
        auto& title = mode<MainMenuMode>("MAINMENU");
        credits.mDD = file.m_is_completed;
        credits.m_shows_picture = credits.m_can_be_skipped = true;
        int32_t& last = title.m_last_pictures[size_t(&file - title.m_files)];
        last = int32_t(next_picture(file.m_suits_unlocked, uint32_t(last)));
        credits.m_picture = uint16_t(last);
    }
    g_game->ask_for_mode(String("CREDITS"));
}

// @ 0x004BF370
void CLowerScreenMenu::step_file_options(float seconds) {
    for (BigMenuButton& button : m_big_buttons) step_big_button(button, seconds);
    m_back.step(seconds);
    m_accept.step(seconds);
    step_lines(true, true, nullptr);
}

// From and to what is behind the buttons: the middle goes to the right. @ 0x004CB064
void CLowerScreenMenu::open_from_file_options(float seconds) {
    m_change_seconds += seconds;
    const bool is_over = crt::ge_or_nan(m_change_seconds, kChangeSeconds);
    if (is_over) m_change_seconds = kChangeSeconds;
    step_file_options(seconds);
    move_bars(m_is_leaving ? 1.0f - m_change_seconds * 4.0f : m_change_seconds * 4.0f, 0.09375f);
    if (is_over && !m155) end_change();
}

// From and to the file. To the credits all goes dark after a finished game, as they are another place then. @ 0x004C9684
void CLowerScreenMenu::change_file_options(float seconds) {
    step_file_options(seconds);
    const bool to_credits = m_next_state == kCredits && m_is_leaving, goes_dark = to_credits && m_chosen_slot->m_file->m_is_completed;
    const float whole = goes_dark ? kCreditsSeconds : kChangeSeconds;
    m_change_seconds += seconds;
    const bool is_over = crt::ge_or_nan(m_change_seconds, whole);
    if (is_over) m_change_seconds = whole;
    const auto uncover = [this](float shown) {
        enable(true, m_top_fade);
        set_alpha(m_top_fade.get(), 1.0f - shown);
    };
    if (goes_dark) {
        const float shown = 1.0f - m_change_seconds * 2.0f;
        const bool is_early = crt::ge_or_nan(shown, 0.5f);
        const float bars = is_early ? (shown - 0.5f) * 2.0f : 0.0f;
        move_bars(bars);
        set_alpha(m_background_logo.get(), 1.0f - (is_early ? 1.0f : shown * 2.0f));
        set_alpha(m_circle.get(), bars);
        uncover(shown);
        if (is_over && !m155) end_change();
        return;
    }
    const int32_t before = m_state_before;
    const float shown = m_is_leaving ? 1.0f - m_change_seconds * 4.0f : m_change_seconds * 4.0f;
    move_bars(shown);
    if (to_credits || (before == kCredits && !m_is_leaving)) uncover(shown);
    else if (m_is_leaving ? m_next_state == kAmiibo || m_next_state == kMessage : before == kAmiibo || before == kMessage) set_alpha(m_circle.get(), shown);
    if (is_over) end_change();
}

// The original has the four buttons' functions written out in it. @ 0x004C0DDC
void CLowerScreenMenu::accept_file_option() {
    m_accept.press(false);
    for (uint32_t i = 0; i < m_big_buttons.size(); ++i)
        if (m_chosen_big_button == &m_big_buttons[i]) return press_file_option(i);
}

// FIX (B): the first opens our page where keys and gamepads are set up, in place of state 24, the list of the console's buttons.
// @ 0x004D94BC, 0x004D954C, 0x004D95E0, 0x004D9710
void CLowerScreenMenu::press_file_option(uint32_t number) {
    if (number == 0 && g_open_controls_page) {
        play_menu_sound(kAcceptSound);
        return g_open_controls_page();
    }
    const FileSummary& file = *m_chosen_slot->m_file;
    const bool to_amiibo = number == 2 && file.m_amiibo_unlocked, tells = to_amiibo && !file.m_amiibo_tutorial_played;
    const int32_t next = number == 0 ? kControls : number == 1 ? kGallery : !to_amiibo ? kCredits : tells ? kMessage : kAmiibo;
    if (tells ? !can_show_message(kWelcome) : !can_go_to(next, true, false)) return;
    play_menu_sound(kAcceptSound);
    go_to_big_button(m_big_buttons[number], false, true, false);
    if (tells) m_message = kWelcome;
    if (to_amiibo) mFAD = false;
    go_to_state(next, true, false);
}

// @ 0x004C0F80 to state 18, 0x004BFFB8 to state 23
void CLowerScreenMenu::go_back_from_options(int32_t next_state) {
    m_back.press(false);
    play_menu_sound("gui/hud_back.wav");      // of 0x00755A38
    go_to_state(next_state, false, false);
}

// What is seen while the names go by over the menu, which stays under them: only a file whose game isn't finished would show them so, and it
// has no button for them. @ 0x004AE0FC
void CLowerScreenMenu::enter_credits() {
    show_bars("#GUI_CREDITS_TITLE", false);   // of 0x00707A88
    enable(false, m_gallery);
    m_back.turn_off(true);
    g_menus->set_focus(m_composition.get(), false);
}

// @ 0x004ACF64
void CLowerScreenMenu::leave_credits() {
    g_game->ask_for_mode(String("MAINMENU"));
    g_menus->set_focus(m_composition.get(), false);
}

// @ 0x004CA4D8
void CLowerScreenMenu::open_credits(float seconds) {
    m_change_seconds += seconds;
    const bool is_over = crt::ge_or_nan(m_change_seconds, kChangeSeconds);
    if (is_over) m_change_seconds = kChangeSeconds;
    if (m_is_leaving) step_file_options(seconds);
    const float shown = m_is_leaving ? 1.0f - m_change_seconds * 4.0f : m_change_seconds * 4.0f;
    move_top_and_bottom(shown);
    if (is_over) end_change();
}

}  // namespace msr::game
