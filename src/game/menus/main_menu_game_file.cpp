// The main menu's screen for a file that has a game in it, state 18: go on, a new game, or the options. docs/menus.md, "A file with a game".
#include <bit>
#include <initializer_list>
#include <tuple>
#include <utility>

#include "crt/arm_float.h"
#include "game/base/string.h"
#include "game/engine/game_object.h"
#include "game/engine/game_steps.h"
#include "game/engine/saving.h"
#include "game/menus/main_menu.h"
#include "game/menus/main_menu_calls.h"
#include "game/menus/main_menu_looks.h"
#include "game/menus/menu_manager.h"
#include "game/world/component.h"

namespace msr::game {

namespace {

constexpr float kChangeSeconds = 0.25f, kGameSeconds = 1.0f;
constexpr int32_t kNewImageMessage = 14;

// What was won and not yet looked at: another way to play, or something in the options.
bool has_new_way_to_play(const FileSummary& file) { return file.m_is_completed && (!file.m_hard_seen || (file.m_fusion_unlocked && !file.m_fusion_seen)); }
bool has_new_option(const FileSummary& file) {
    return (file.m_amiibo_unlocked && !file.m_amiibo_seen) || new_gallery_image(file) >= 0 || (file.m_is_completed && !file.m_credits_seen);
}

}  // namespace

// The original writes the enabling out one by one, once for the files' screen and once for the later ones. @ 0x004CC6CC
void CLowerScreenMenu::enter_game_file() {
    const bool from_files = m_state_before == 13 || m_state_before == 37, from_later = m_state_before == 23 || (m_state_before >= 40 && m_state_before <= 42);
    const FileSummary& file = *m_chosen_slot->m_file;
    constexpr const char* kTexts[] = {"#GUI_CONTINUE", "#GUI_NEW_GAME", "#GUI_OPTIONS"};   // of 0x00707A78, 0x00707AFC, 0x00707B0C
    constexpr float kDown[] = {0.229166f, 0.38749897f, 0.545832f};
    for (size_t i = 0; i < 3; ++i) {
        enable(true, m_big_buttons[i]);
        place_big_button(m_big_buttons[i], {0.25625f, kDown[i]});
        if (m_big_buttons[i].m_label) m_big_buttons[i].m_label->set_text(String(kTexts[i]));
    }
    enable(false, m_big_buttons[3]);
    put_badge(m_big_buttons[1], has_new_way_to_play(file));
    if (has_new_option(file)) put_badge(m_big_buttons[2], true);
    enable(false, m_fade);
    enable(true, m_samus_icon);
    start_button_lines();
    if (from_files || from_later) {
        show_open_file(from_files);
        if (from_files) set_alpha(m_buttons.get(), 0);
        place(m_samus_icon.get(), {0.00625f, 0.0625f});
        place_open_file(m_chosen_slot, !from_files);
    } else {
        enable(false, m_slot_label);
        set_alpha(m_buttons.get(), 0);
    }
    m_accept.turn_off(true);
    m_back.turn_off(true);
    if (!from_files) {
        if (!file.m_is_damaged) m_copy.turn_off(false);
        m_erase.turn_off(false);
    }
    go_to_big_button(m_big_buttons[m_state_before == 23 ? 2 : from_later ? 1 : 0], true, false, false);
    say_new_game(file.m_is_damaged);
    if (file.m_is_damaged) show_damaged_file();
    g_menus->set_focus(m_composition.get(), false);
    if (m_state_before != 13) return;
    m155 = true;
    g_game->read_profile_file(profile_of(*m_chosen_slot));
    m155 = false;   // the original's thread takes a while, and the menu waits for it. @ 0x001501FC
}

// The file's large button with its data, and the bars around it. In 0x004CC6CC and 0x004D8170
void CLowerScreenMenu::show_open_file(bool all_reserves) {
    enable(true, m_top, m_top_info, m_top_title);
    if (CLabel* const title = m_top_title.get()) {
        title->set_text(String("#GUI_SAMUS_DATA_TITLE"));   // of 0x00707B3C
        title->show_now(false);
        place_top_corners(title->first_page_size().x);
    }
    enable(true, m_bottom);
    for (const MenuButton* const button : {&m_back, &m_accept, &m_copy, &m_erase}) enable(true, *button);
    enable(false, m_button_ornament, m_info_big);
    enable(true, m_bottom_ornament_left, m_bottom_ornament_right);
    enable(false, m_description_ornaments[0], m_description_ornaments[1]);
    enable(true, m_middle);
    enable(false, m_label, m_slot_label);
    for (const FileSlot& slot : m_slots)
        if (slot.m_container) slot.m_container->set_enabled(false);
    enable(true, m_circle, m_slot, m_huge_middle, m_huge_bottom);
    show_file_on_top(*m_chosen_slot, all_reserves);
}

bool CLowerScreenMenu::chosen_is_damaged() const { return m_chosen_slot && m_chosen_slot->m_file && m_chosen_slot->m_file->m_is_damaged; }

// FIX (A): such a file can only be erased. The original shows it as empty.
void CLowerScreenMenu::show_damaged_file() {
    for (const BigMenuButton& button : m_big_buttons) enable(false, button);
    enable(false, m_highlight_top, m_highlight_bottom);
    show_damage_on_top();
}

void CLowerScreenMenu::show_damage_on_top() {
    for (CDisplayObject* const part : slot_data())
        if (part) part->set_enabled(false);
    enable(true, m_slot_new_game);
    set_alpha(m_slot_new_game.get(), 1);
}

// What stands on the large button of a file without a game: that a new one can begin, or that its save is damaged.
void CLowerScreenMenu::say_new_game(bool is_damaged) {
    CLabel* const label = m_slot_new_game.get();
    if (!label || is_damaged == !m_new_game_text.empty()) return;
    if (is_damaged) m_new_game_text = label->m_given;
    label->set_text(is_damaged ? g_damaged_save_text : std::exchange(m_new_game_text, {}));
}

// Its parts that a file without a game doesn't have.
std::vector<CDisplayObject*> CLowerScreenMenu::slot_data() const {
    std::vector<CDisplayObject*> parts{m_slot_energy.get()};
    for (const PartRef<CSprite>& tank : m_slot_tanks) parts.push_back(tank.get());
    for (CDisplayObject* const part : std::initializer_list<CDisplayObject*>{m_slot_reserve_energy.get(), m_slot_reserve_special.get(), m_slot_reserve_missiles.get(), m_slot_icon.get(), m_slot_metroids.get(),
                                                                              m_slot_difficulty.get(), m_slot_completion.get(), m_slot_time.get(), m_slot_federation.get(), m_slot_weave.get()})
        parts.push_back(part);
    return parts;
}

// A file's data on the large button.
void CLowerScreenMenu::show_file_on_top(const FileSlot& slot, bool all_reserves) {
    const FileSummary& file = *slot.m_file;
    const auto say = [](const PartRef<CLabel>& label, const String& text) {
        enable(true, label);
        if (CLabel* const there = label.get()) there->set_text(text);
    };
    const auto picture = [](const PartRef<CSprite>& sprite, const char* name) {
        if (CSprite* const there = sprite.get()) there->set_picture(String(name));
    };
    say(m_slot_number, String(letter_of(slot)));
    say(m_slot_energy, slot.m80);
    for (size_t i = 0; i < m_slot_tanks.size(); ++i) {
        enable(int32_t(slot.m94[i]) > 0, m_slot_tanks[i]);
        picture(m_slot_tanks[i], slot.m94[i] == 1 ? kEmptyTank : kFullTank);
    }
    const auto reserve = [&](const PartRef<CSprite>& sprite, bool there, bool full, const char* full_picture, const char* empty_picture) {
        if (full || all_reserves) picture(sprite, full ? full_picture : empty_picture);
        enable(there, sprite);
    };
    reserve(m_slot_reserve_energy, file.m_has_energy_tank, file.m_energy_tank_is_full, "ReseveTank_E_full_BN", "ReseveTank_E_Empty_BN");      // of 0x00795EA0, 0x00795E8C
    reserve(m_slot_reserve_special, file.m_has_special_tank, file.m_special_tank_is_full, "ReseveTank_S_full_BN", "ReseveTank_S_Empty_BN");    // of 0x00795EC8, 0x00795EB4
    reserve(m_slot_reserve_missiles, file.m_has_missile_tank, file.m_missile_tank_is_full, "ReseveTank_M_full_BN", "ReseveTank_M_Empty_BN");   // of 0x00795EF0, 0x00795EDC
    enable(true, m_slot_icon);
    say(m_slot_metroids, slot.mBC[0]);
    say(m_slot_difficulty, String(name_of_difficulty(file.m_difficulty)));
    say(m_slot_completion, slot.mBC[2]);
    say(m_slot_time, slot.mBC[1]);
    enable(false, m_slot_new_game);
    enable(file.m_is_completed, m_slot_federation, m_slot_weave);
}

// @ 0x004CA0DC
void CLowerScreenMenu::leave_game_file() {
    constexpr float kDown[] = {0.058333f, 0.216666f, 0.37499902f};
    for (size_t i = 0; i < 3; ++i) place_big_button(m_big_buttons[i], {0.20625f, kDown[i]});
    for (size_t i = 0; i < 3; ++i) put_badge(m_big_buttons[i], false);
    place(m_middle.get(), {0, 0.125f});
    g_menus->set_focus(m_composition.get(), false);
}

// @ 0x004D1D54
void CLowerScreenMenu::step_game_file(float seconds) {
    step_big_button_screen(seconds, 3);
}

// From the files, or back to them. The profile must be read before the screen is there. @ 0x004DDF60
void CLowerScreenMenu::open_game_file(float seconds) {
    const bool is_over = open_file(seconds, m_chosen_slot, !m_is_leaving && m_state_before == 37, LowerSigns::kOff);
    step_game_file(seconds);
    if (is_over && (m_is_leaving || !m155)) end_change();
}

// The screen's bars and its middle come in from the edges, or go there.
void CLowerScreenMenu::move_top_and_bottom(float shown) {
    place(m_top.get(), {0, interpolate(-0.125f, 0, shown)});
    set_alpha(m_top.get(), shown);
    place(m_bottom.get(), {0, interpolate(1, 0.875f, shown)});
    set_alpha(m_bottom.get(), shown);
}

void CLowerScreenMenu::move_bars(float shown, float middle_from) {
    move_top_and_bottom(shown);
    place(m_middle.get(), {interpolate(middle_from, 0, shown), 0.125f});
    set_alpha(m_middle.get(), shown);
}

// @ 0x004DD578
void CLowerScreenMenu::change_game_file(float seconds) {
    const int32_t other = m_is_leaving ? m_next_state : m_state_before;
    const bool to_game = m_next_state == 34;
    const float whole = to_game ? kGameSeconds : kChangeSeconds;
    m_change_seconds += seconds;
    const bool is_over = crt::ge_or_nan(m_change_seconds, whole);
    if (is_over) m_change_seconds = whole;
    const float done = to_game ? m_change_seconds : m_change_seconds * 4.0f, shown = m_is_leaving ? 1.0f - done : done;
    // To what is done with the file, only the buttons change.
    const bool file_stays = !to_game && (other == 22 || other == 36 || (other >= 39 && other <= 42));
    if (m_is_leaving || file_stays) step_game_file(seconds);
    if (file_stays) {
        set_alpha(m_buttons.get(), shown);
    } else {
        const bool is_late = crt::ge_or_nan(shown, 0.75f);
        const float bars = !to_game ? shown : is_late ? (shown - 0.75f) * 4.0f : 0.0f;
        move_bars(bars);
        if (to_game) {
            set_alpha(m_circle.get(), bars);
            enable(true, m_background_logo);
            set_alpha(m_background_logo.get(), 1.0f - (is_late ? 1.0f : shown * 1.3333334f));
            if (crt::gt_or_nan(m_change_seconds, 0.5f)) {
                enable(true, m_top_fade);
                set_alpha(m_top_fade.get(), 1.0f - shown * 2.0f);
            }
        }
    }
    if (is_over) end_change();
}

// @ 0x004D4108
void CLowerScreenMenu::leave_game_file_for_files() {
    m_back.press(false);
    m_erase.turn_on(false);
    m_copy.turn_on(false);
    play_menu_sound("gui/hud_close.wav");   // of 0x00755A48
    go_to_state(13, false, false);
}

// The original has the three buttons' functions written out in it. @ 0x004D3E94
void CLowerScreenMenu::accept_game_file() {
    if (chosen_is_damaged()) return;   // FIX (A)
    m_accept.press(false);
    if (m_chosen_big_button == &m_big_buttons[0]) press_continue();
    else if (m_chosen_big_button == &m_big_buttons[1]) press_new_game();
    else if (m_chosen_big_button == &m_big_buttons[2]) press_options();
}

// Reads the three files anew, and shows them so if the chosen one isn't what it was.
bool CLowerScreenMenu::save_is_as_shown() {
    if (!saving().has_folder()) return true;
    const FileSummary& file = *m_chosen_slot->m_file;
    const auto what = [&file] { return std::tuple(file.m_is_there, std::bit_cast<uint32_t>(file.m_seconds), std::bit_cast<uint32_t>(file.m_energy), std::bit_cast<uint32_t>(file.m_percent)); };
    const auto shown = what();
    read_save_summaries();
    if (what() == shown) return true;
    for (uint32_t i = 0; i < m_slots.size(); ++i) show_file(i, true);
    return false;
}

// @ 0x004E0EA8
void CLowerScreenMenu::press_continue() {
    if (!save_is_as_shown()) {   // FIX (A): the original starts the game even so
        log_once("The file isn't as the title showed it any more, so the game doesn't start: the title shows it as it is now");
        return leave_game_file_for_files();
    }
    play_menu_sound("gui/hud_play.wav");   // of 0x00755A30
    go_to_big_button(m_big_buttons[0], false, true, false);
    choose_menu_music(true, false, false);
    play_menu_camera(kZoomCamera);
    go_to_state(34, true, false);
}

// @ 0x004E0F90
void CLowerScreenMenu::press_new_game() {
    if (!can_go_to(39, true, false)) return;
    play_menu_sound(kAcceptSound);
    go_to_big_button(m_big_buttons[1], false, true, false);
    m_back.turn_on(false);
    m_erase.turn_on(false);
    m_copy.turn_on(false);
    go_to_state(39, true, false);
}

// The first time that there is something new in the gallery, a message says so. @ 0x004E1058
void CLowerScreenMenu::press_options() {
    const bool tells = !m157 && new_gallery_image(*m_chosen_slot->m_file) >= 0;
    if (tells ? !can_show_message(kNewImageMessage) : !can_go_to(23, true, false)) return;
    play_menu_sound(kAcceptSound);
    go_to_big_button(m_big_buttons[2], false, true, false);
    if (tells) m157 = true, m_message = kNewImageMessage;
    go_to_state(tells ? 29 : 23, true, false);
}

}  // namespace msr::game
