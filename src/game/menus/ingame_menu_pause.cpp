// The pause menu as START opens it: state 7 with its five buttons, state 3, the options, and the questions 19 and 20 before a restart. docs/menus.md, "What START opens".
#include <cstdio>
#include <string>

#include "crt/arm_float.h"
#include "game/engine/fades.h"
#include "game/engine/game_modes.h"
#include "game/engine/game_object.h"
#include "game/engine/game_steps.h"
#include "game/input/input_devices.h"
#include "game/menus/ingame_menu.h"
#include "game/menus/main_menu_calls.h"
#include "game/menus/menu_looks.h"
#include "game/menus/menu_manager.h"
#include "game/menus/world_map_areas.h"
#include "game/minimap/minimap.h"
#include "game/sound/game_music.h"
#include "game/text/texts.h"
#include "game/world/action_tags.h"
#include "game/world/entity_lists.h"
#include "game/world/inventory_component.h"
#include "game/world/level_loading.h"
#include "game/world/life_component.h"

namespace msr::game {

namespace {

constexpr const char* kAcceptSound = "gui/hud_ok.wav";    // of 0x00755560
constexpr const char* kBackSound = "gui/hud_back.wav";    // of 0x00755564
constexpr const char* kStartSound = "gui/hud_start.wav";  // of 0x00755568
constexpr const char* kBackSign = "IconBack";             // of 0x007951B8
constexpr const char* kBackToGameSign = "IconBackingame"; // of 0x007951CC

IngameMode* playing() { return static_cast<IngameMode*>(g_game->find_mode(String("INGAME"))); }

template <class T>
void set_text(T* part, const char* text) {
    if (part) part->set_text(String(text));
}

bool has_scan_pulse() {
    static const StringId kScanPulse("ITEM_SPECIAL_ENERGY_SCANNING_PULSE");
    const CEntity* const player = game_entities().m_player.get();
    const auto* const items = player ? static_cast<const CInventoryComponent*>(player->way(Way::kInventory)) : nullptr;
    return items && items->amount(kScanPulse) > 0;    // FIX (A): without a player the original reads through null
}

}  // namespace

void CIngameMenu::open_pause() {
    if (m_is_locked) return;
    IngameMode* const mode = playing();
    if (!mode || !mode->can_open_menu() || m_fill_step != kNothingFills) return;
    m_is_in_play = m_from_map = false;
    play_menu_sound(kStartSound);
    mode->open_map_menu();
    go_to_state(kPause, true, false, true);
}

// FIX (B), ours, for the whole map's buttons: out of play by the way that START goes, but past the pause menu at once, and the page leads back to play. Within the pause menu as its own buttons do.
bool CIngameMenu::open_page_of_map(StateNumber page) {
    if (m_state == kPause && !m_is_changing) {
        if (page == kStatusPage) return press_side(true), true;
        play_menu_sound(kAcceptSound);
        choose_pause_button(kPauseWorldMap, false, true, false);
        return go_to_state(page, true, false, true), true;
    }
    if (m_state != kPlay || m_is_locked || m_fill_step != kNothingFills) return false;
    if (!comes_back_to_map()) {               // otherwise the menu's mode is still on
        IngameMode* const mode = playing();
        if (m_is_changing || !mode || !mode->can_open_menu()) return false;
        mode->open_map_menu();
    }
    m_is_in_play = false;
    m_from_map = true;
    stop_alarm();
    play_menu_sound(kAcceptSound);
    go_to_state(kPause, true, true, true);
    go_to_state(page, true, true, true);
    set_alpha(m_top_fade.get(), 0.8f);        // as leaving play has it in the end
    m_is_changing = m_goes_by_a = true;       // it comes as it does from the pause menu
    g_game->change_mode();                   // as at the end of START's own step: play has no step more, in which she could die
    return true;
}

BigMenuButtons CIngameMenu::pause_buttons() {
    return {m_pause_buttons, m_chosen, m_state_seconds, m_accepted, {nullptr, nullptr, m_state_seconds, m_accepted, m_lines_alpha, m_lines_width}, kNarrowButtonLines};
}

// The amiibo's stays dark until its page is unlocked.
void CIngameMenu::choose_pause_button(PauseButton which, bool at_once, bool accepted, bool up) {
    BigMenuButton& button = m_pause_buttons[which];
    pause_buttons().go_to_small(button, at_once, accepted, up);
    const BigMenuButton& amiibo = m_pause_buttons[kPauseAmiibo];
    if (!at_once || m_amiibo_is_unlocked || &button == &amiibo) return;
    const float gray = amiibo.m_colors[1].r;
    paint(amiibo.m_base, {gray, gray, gray, 0});
    constexpr float kDark = 0x1.54fdf4p-1f;               // at 0x0048A41C
    const Color& icon = amiibo.m_colors[6];
    paint(amiibo.m_badge, {icon.r * kDark, icon.g * kDark, icon.b * kDark, icon.a * kDark});
}

// Without a map it is the level's own name. An area that isn't one of the nine leaves the line as it was.
void CIngameMenu::name_area() {
    if (!m_title_line.get()) return;
    const StringId* const shown = g_minimap ? g_minimap->area() : nullptr;
    if (!shown) {
        std::string level = g_game->m_scenario.c_str();
        for (char& letter : level)
            if (letter >= 'a' && letter <= 'z') letter -= 'a' - 'A';
        set_text(m_title_line.get(), ("#SCENARIO_" + level).c_str());
    } else if (const WorldMapArea* const area = world_map_area(*shown)) {
        set_text(m_title_line.get(), (std::string(area->m_text) + "_TITLE").c_str());
    }
}

void CIngameMenu::say_what_was_found(const StringId* shown) {
    static const StringId kGame("GAME");
    const MinimapScenario* const map = shown && g_minimap ? g_minimap->find(*shown) : nullptr;
    if (!map) return;                                     // FIX (A): for a chosen area that has no map the original reads through null
    int32_t found = 0;
    g_game->m_board.get(kGame.hash(), StringId((std::string(shown->c_str()) + "_PROGRESS").c_str()), &found);
    const WorldMapArea* const area = world_map_area(*shown);
    char text[16];
    std::snprintf(text, sizeof text, "%.1f%%", crt::to_f64(float(found) / float(area ? area->m_items : 0) * 100.0f));
    set_text(m_percent_text.get(), text::number_in(text::g_texts->language(), text).c_str());
    std::snprintf(text, sizeof text, "%d", int(MinimapScenario::kPins) - map->count_free_pins());
    set_text(m_pins_text.get(), text);
}

// Left out: the map and its hints.
void CIngameMenu::enter_pause() {
    static const StringId kUnlocked("AMIIBO_MENU_UNLOCKED"), kGame("GAME");
    enable_all(false, m_of_play);
    enable_all(false, m_of_others);
    enable_all(false, m_of_markers);
    enable(false, m_of_map.front());
    enable(false, m_top_info, m_button_ornament, m_middle, m_highlight_top, m_highlight_bottom, m_circle);
    enable(true, m_top, m_title_line, m_top_ornament_left, m_top_ornament_right, m_bottom, m_bottom_ornament_left, m_bottom_ornament_right, m_top_fade, m_percent);
    for (const MenuButton* const button : {&m_back, &m_accept, &m_abilities_button, &m_status_button}) enable(true, *button);
    for (const BigMenuButton& button : m_pause_buttons) enable_small(true, button);
    set_title("#GUI_MARKERS_EDITOR_TITLE");
    g_menus->set_focus(this, false);
    if (m_state_before == kPlay) {
        m_chosen_in_pause = kPauseWorldMap;
        m_minimap.pause_wave();
        if (const StringId* const shown = g_minimap ? g_minimap->area() : nullptr) m_her_map = *shown;
        m_ability = m_item = nullptr;
    }
    m_amiibo_is_unlocked = false;
    g_game->m_board.get(kGame.hash(), kUnlocked, &m_amiibo_is_unlocked);
    if (g_gifts_now) {   // FIX (B): only the bags have a page
        const GiftsNow gifts = g_gifts_now();
        m_amiibo_is_unlocked = gifts.are_there && (m_amiibo_is_unlocked || gifts.has_any);
    }
    choose_pause_button(m_chosen_in_pause, true, false, false);
    m_back.turn_off(true);
    m_accept.turn_off(true);
    m_status_button.turn_off(true);
    has_scan_pulse() ? m_abilities_button.turn_off(true) : m_abilities_button.turn_on(true);
    say_what_was_found(g_minimap ? g_minimap->area() : nullptr);
    name_area();
    if (auto* const sign = static_cast<CSprite*>(m_back.m_icon_b)) sign->set_picture(String(kBackToGameSign));
}

// The map may be that of another area, which was chosen on the map of the world.
void CIngameMenu::show_her_map() {
    if (m_next_state == kPlay && g_minimap && g_minimap->m_shown) g_minimap->show(String(""), GameObject::blackboard_section_of(g_game->m_scenario), {});
    if (m_next_state == kPlay) m_minimap.resume_wave();
}

// Left out: what becomes of the touch that a widget has hold of (0x00449CF8).
void CIngameMenu::leave_pause() {
    g_menus->set_focus(this, false);
    if (m_chosen) m_chosen_in_pause = PauseButton(m_chosen - m_pause_buttons.data());
    show_her_map();
    if (auto* const sign = static_cast<CSprite*>(m_back.m_icon_b)) sign->set_picture(String(kBackSign));
}

// The D-pad's left and right are asked for here and not heard of as events. Left out: the map's cursor and its way (0x0049D7E4, 0x0047AD90).
void CIngameMenu::step_pause(float seconds) {
    const PadDevice* const pad = g_input_devices ? &g_input_devices->m_pad : nullptr;
    if (pad && pad->was_pressed(kInputLeft)) go_along_pause(false);
    else if (pad && pad->was_pressed(kInputRight)) go_along_pause(true);
    for (MenuButton* const button : {&m_back, &m_accept, &m_abilities_button, &m_status_button}) button->step(seconds);
    BigMenuButtons buttons = pause_buttons();
    for (BigMenuButton& button : m_pause_buttons)
        if (&button != &m_pause_buttons[kPauseAmiibo] || m_amiibo_is_unlocked) buttons.step(button, seconds);
}

// Around in the order of their record but for the options, which come last.
void CIngameMenu::go_along_pause(bool forward) {
    if (m_is_changing) {
        const KeptInput as_event = forward ? kKeptRight : kKeptLeft;
        if (!m_is_leaving && (m_kept_input == kKeptNone || m_kept_input == as_event)) m_kept_input = forward ? kKeptNextButton : kKeptButtonBefore;
        return;
    }
    static constexpr PauseButton kOrder[] = {kPauseWorldMap, kPauseAmiibo, kPauseMarkers, kPauseLegend, kPauseOptions};
    constexpr int kCount = std::size(kOrder);
    int at = 0;
    while (at < kCount && m_chosen != &m_pause_buttons[kOrder[at]]) ++at;
    if (at == kCount) return;
    do at = (at + (forward ? 1 : kCount - 1)) % kCount;
    while (kOrder[at] == kPauseAmiibo && !m_amiibo_is_unlocked);
    choose_pause_button(kOrder[at], false, false, forward);
}

// The bars above and below come from beyond the edges.
void CIngameMenu::change_pause(float seconds) {
    const float shown = step_change(seconds);
    step_pause(seconds);
    move_bars(shown);
    set_alpha(m_percent.get(), shown);
    if (is_change_over()) end_change();
}

// FIX (B): the button for the pins opens our map with its cursor, in place of state 17, where they are dragged over the lower screen.
void CIngameMenu::accept_pause() {
    m_accept.press(false);
    play_menu_sound(kAcceptSound);
    static constexpr int32_t kPages[] = {kWorldMapPage, kAmiiboPage, kOptions, kMarkersPage, kLegendPage};   // left out: the message of state 22 before the second and the fourth
    const auto which = m_chosen - m_pause_buttons.data();
    if (which < 0 || which >= std::ssize(m_pause_buttons)) return;
    if (kPages[which] == kMarkersPage) {
        if (!g_open_pins_page) return log_once("The pause menu was asked for the map's pins, and this run has no map for them");
        return g_open_pins_page();
    }
    if (kPages[which] == kAmiiboPage && g_open_gift_page && g_open_gift_page()) return;
    if (find_state(kPages[which])) choose_pause_button(PauseButton(which), false, true, false);
    go_to_state(kPages[which], true, false, true);
}

void CIngameMenu::go_back_pause() {
    m_back.press(false);
    play_menu_sound(kBackSound);
    go_to_state(kPlay, false, false, true);
}

void CIngameMenu::enter_options() {
    enable_all(false, m_of_play);
    enable_all(false, m_of_others);
    enable_all(false, m_of_middle);
    enable_all(false, m_of_markers);
    enable_all(false, m_of_map);
    enable(true, m_top, m_top_info, m_title, m_bottom, m_bottom_ornament_left, m_bottom_ornament_right, m_middle, m_highlight_top, m_highlight_bottom, m_circle, m_top_fade);
    enable(false, m_button_ornament, m_info);
    enable(true, m_back);
    enable(true, m_accept);
    set_title("#GUI_SYSTEM_TITLE");
    static constexpr const char* kTexts[] = {"#GUI_CONTROLS", "#GUI_RESTART_FROM_CHECKPOINT", "#GUI_RESTART_FROM_SAVE_STATION", "#GUI_QUIT"};
    for (size_t i = 0; i < m_big_buttons.size(); ++i) {
        enable(true, m_big_buttons[i]);
        set_text(m_big_buttons[i].m_label, kTexts[i]);
    }
    const size_t chosen = m_state_before == kRestartAtCheckpoint ? 1 : m_state_before == kRestartAtSave ? 2 : m_state_before == kSureToLeave ? 3 : 0;
    big_buttons().go_to(m_big_buttons[chosen], true, false, false);
    m_back.turn_off(true);
    m_accept.turn_off(true);
    g_menus->set_focus(this, false);
}

void CIngameMenu::leave_options() {
    static constexpr float kDown[] = {0.058333f, 0.216666f, 0.37499902f, 0.533332f}, kLabelDown[] = {0.099998996f, 0.258332f, 0.41666502f, 0.574998f};
    for (size_t i = 0; i < m_big_buttons.size(); ++i) {
        place(m_big_buttons[i].m_base, {0.20625f, kDown[i]});
        place(m_big_buttons[i].m_label, {0.24687499f, kLabelDown[i]});
    }
    g_menus->set_focus(this, false);
}

void CIngameMenu::step_options(float seconds) { step_buttons(seconds, true); }

// To and from the questions, and to and from the menu before.
void CIngameMenu::change_options(float seconds, float from_across, bool with_circle) {
    const float shown = step_change(seconds);
    if (m_is_leaving) step_buttons(seconds, true);
    move_question(shown, from_across, with_circle);
    if (is_change_over()) end_change();
}

void CIngameMenu::change_options_a(float seconds) { change_options(seconds, 0.09375f, true); }
void CIngameMenu::change_options_b(float seconds) { change_options(seconds, -0.09375f, false); }

// FIX (B): the first opens our page where keys and gamepads are set up, in place of state 5, the list of the console's buttons.
void CIngameMenu::accept_options() {
    m_accept.press(false);
    static constexpr int32_t kQuestions[] = {kControlsPage, kRestartAtCheckpoint, kRestartAtSave, kSureToLeave};
    for (size_t i = 0; i < m_big_buttons.size(); ++i) {
        if (m_chosen != &m_big_buttons[i]) continue;
        play_menu_sound(kAcceptSound);
        if (i == 0) {
            if (!g_open_controls_page) return log_once("The pause menu was asked for the controls, and this run has no page for them");
            return g_open_controls_page();
        }
        big_buttons().go_to(m_big_buttons[i], false, true, false);
        return go_to_state(kQuestions[i], true, false, true);
    }
}

void CIngameMenu::go_back_options() {
    m_back.press(false);
    play_menu_sound(kBackSound);
    go_to_state(kPause, false, false, true);
}

void CIngameMenu::enter_restart_at_checkpoint() {
    enter_yes_or_no({"#GUI_RESTART_FROM_CHECKPOINT_TITLE", "#GUI_RESTART_FROM_CHECKPOINT_DESC", "#GUI_YES", "#GUI_NO"});
}

void CIngameMenu::enter_restart_at_save() {
    enter_yes_or_no({"#GUI_RESTART_FROM_SAVE_STATION_TITLE", "#GUI_RESTART_FROM_SAVE_STATION_DESC", "#GUI_YES", "#GUI_NO"});
}

void CIngameMenu::restart(bool at_save) {
    end_music_of_play();
    g_game->ask_for_mode(String("INGAME"));
    enable(false, m_top_fade);
    go_to_state(kResting, true, true, true);
    at_save ? g_game->restart_from_save() : g_game->restart_from_checkpoint();
}

std::function<void()> g_open_controls_page;
std::function<void()> g_open_pins_page;
std::function<bool()> g_open_gift_page;
std::function<GiftsNow()> g_gifts_now;
std::function<void(CIngameMenu&)> g_dress_pause_menu;
bool tells_of_amiibo() { return !g_gifts_now || g_gifts_now().are_won; }
bool title_has_amiibo() { return !g_gifts_now; }

// Not while the game is paused, a cutscene plays or the picture fades, nor while she is dead or does what START may not break into. Left out: the tutorials' queue
// (of the object at *0x0076F220).
bool IngameMode::can_open_menu() const {
    if (is_paused() || transition_camera_is_there()) return false;
    const ScreenFade& fade = g_game->m_first_fade;
    if (fade.m_fade_in_waits || fade.m_rectangle->m_is_fading || fade.m_is_out) return false;
    if (const CEntity* const player = game_entities().m_player.get()) {
        const CComponent* const input = player->way(Way::kInput);
        const CLifeComponent* const life = life_of(*player);
        if ((input && !input->enabled()) || (life && life->is_dead()) || action_has(*player, "Ignore Start Button")) return false;
    }
    return !cutscene_is_playing();
}

void IngameMode::open_map_menu() {
    if (auto* const menu = static_cast<MapMenuMode*>(g_game->find_mode(String("MAP_MENU")))) {
        menu->m_closes_menus = true;
        menu->m_leave_function.set("menu_root.OnIngameMenuClosed");
        g_game->ask_for_mode(String("MAP_MENU"));
    }
    g_menus->bring_up_to_date(false);
}

}  // namespace msr::game
