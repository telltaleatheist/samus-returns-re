// The pause menu's state 10: the map of the world, with the areas where she has been. The one that is chosen has its map shown afterwards. docs/menus.md, "The map of the world".
#include <string>

#include "game/engine/game_object.h"
#include "game/math/ease.h"
#include "game/menus/ingame_menu.h"
#include "game/menus/main_menu_calls.h"
#include "game/menus/menu_looks.h"
#include "game/menus/menu_manager.h"
#include "game/menus/world_map_areas.h"
#include "game/minimap/minimap.h"

namespace msr::game {

namespace {

constexpr const char* kAcceptSound = "gui/hud_ok.wav";    // of 0x00755560
constexpr const char* kBackSound = "gui/hud_back.wav";    // of 0x00755564

}  // namespace

void CIngameMenu::place_her_on_map(const WorldMapArea& area) { place(m_samus_on_map.get(), {area.m_samus.x - 0.025f, area.m_samus.y - 0.025f}); }

void CIngameMenu::glow_her_on_map(float seconds) {
    m_on_map_seconds += seconds;
    paint(m_samus_on_map.get(), mix({1, 1, 1, 1}, {1.25f, 1.25f, 1.25f, 1.5f}, ease(back_and_forth(m_on_map_seconds * 1.5f))));
}

// The area whose map is shown is the one that is chosen first. Left out: the map of the level goes away (its +0x540).
void CIngameMenu::enter_world_map() {
    enable_all(false, m_of_play);
    enable_all(false, m_of_others);
    enable_all(false, m_of_middle);
    enable_all(false, m_of_markers);
    enable_all(true, m_of_map);
    enable(true, m_top, m_top_info, m_title, m_bottom, m_bottom_ornament_left, m_bottom_ornament_right, m_middle, m_circle, m_top_fade, m_percent, m_samus_on_map);
    enable(false, m_button_ornament, m_info, m_highlight_top, m_highlight_bottom, m_elevator_light);
    enable(true, m_back);
    enable(true, m_accept);
    for (const BigMenuButton& button : m_big_buttons) enable(false, button);
    set_title("#GUI_WORLDMAP");
    place(m_middle.get(), {0, 0.125f});
    place(m_percent.get(), {0.015625f, 0.083333f});
    m_back.turn_off(true);
    m_accept.turn_off(true);
    g_menus->set_focus(this, false);
    if (m_state_before == kPause) {
        m_area = nullptr;
        const StringId* const shown = g_minimap ? g_minimap->area() : nullptr;
        enable(is_second_surface_known(), m_area_elevators[0]);
        for (size_t i = 0; i < m_areas.size(); ++i) {
            const bool known = is_known(kWorldMapAreas[i]);
            enable(known, m_areas[i]);
            if (i) enable(known, m_area_elevators[i]);
            if (shown && m_areas[i].m_base && *shown == StringId(kWorldMapAreas[i].m_name)) choose_area(m_areas[i], true);
        }
    }
    if (const WorldMapArea* const hers = world_map_area(m_her_map)) place_her_on_map(*hers);
    if (m_area) say_what_was_found(m_area->m_base ? &m_area->m_base->m_name : nullptr);
    name_chosen_area();
    m_state_seconds = -1;
    m_area_was_chosen = false;
    m_on_map_seconds = 0;
}

// FIX (A), here and wherever the chosen area is asked for: on a level without a map none is chosen, and the original reads through null.
void CIngameMenu::name_chosen_area() {
    if (!m_area) return;
    if (auto* const line = dynamic_cast<CLabel*>(m_of_map.front().get())) line->set_text(String(kWorldMapAreas[size_t(m_area - m_areas.data())].m_text));
}

// Left out: the place that the map of the level goes to (0x007555DC and on). Ours shows all of it that she knows.
void CIngameMenu::leave_world_map() {
    g_menus->set_focus(this, false);
    place(m_percent.get(), {0.015625f, 0.145833f});
    if (!m_area_was_chosen || !m_area || !m_area->m_base || !g_minimap || !g_minimap->m_shown) return;
    const StringId& chosen = m_area->m_base->m_name;
    g_minimap->show(String(""), chosen == m_her_map ? GameObject::blackboard_section_of(g_game->m_scenario) : chosen, {});
}

// Left out: the marks of the teleporters, which take the color of their area.
void CIngameMenu::choose_area(BigMenuButton& area, bool at_once) {
    m_area = &area;
    if (at_once) areas().go_to(area, true, false, false);
    else areas().go_to_item(area, false);
    m_accept.turn_off(at_once);
}

// Each way leads to one area or none, and to none that she doesn't know.
void CIngameMenu::go_along_areas(KeptInput way) {
    static constexpr int8_t kUp[] = {-1, 0, 1, 2, 3, 4, 5, 8, 0}, kDown[] = {1, 2, 3, 4, 5, 6, -1, 6, 7}, kLeft[] = {8, 0, -1, 2, 5, 6, 7, 8, -1}, kRight[] = {1, -1, 3, -1, 3, 4, 5, 6, 7};
    if (!m_area) return;
    const int8_t to = (way == kKeptUp ? kUp : way == kKeptDown ? kDown : way == kKeptLeft ? kLeft : kRight)[m_area - m_areas.data()];
    if (to < 0) return;
    BigMenuButton& next = m_areas[size_t(to)];
    if (!next.m_base || !next.m_base->m_own.m_enabled) return;
    choose_area(next, false);
    play_menu_sound("gui/hud_map_select.wav");
    say_what_was_found(&next.m_base->m_name);
    name_chosen_area();
}

void CIngameMenu::step_world_map(float seconds) {
    m_back.step(seconds);
    m_accept.step(seconds);
    glow_her_on_map(seconds);
    BigMenuButtons all = areas();
    for (BigMenuButton& area : m_areas)
        if (area.m_base && area.m_base->m_own.m_enabled) all.step_area(area, seconds);
}

void CIngameMenu::change_world_map_a(float seconds) {
    const float shown = step_change(seconds);
    step_world_map(seconds);
    move_bars(shown);
    for (CDisplayObject* const part : {static_cast<CDisplayObject*>(m_middle.get()), static_cast<CDisplayObject*>(m_circle.get()), static_cast<CDisplayObject*>(m_percent.get())}) set_alpha(part, shown);
    if (is_change_over()) end_change();
}

void CIngameMenu::go_back_world_map() {
    m_back.press(false);
    play_menu_sound(kBackSound);
    go_to_state(m_from_map ? kPlay : kPause, false, false, true);
}

void CIngameMenu::accept_world_map() {
    m_accept.press(false);
    play_menu_sound(kAcceptSound);
    go_to_state(m_from_map ? kPlay : kPause, false, false, true);
    m_area_was_chosen = true;
}

}  // namespace msr::game
