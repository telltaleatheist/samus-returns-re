// The pause menu's state 26, an elevator's ride: the map of the world, with Samus where she is and a light that runs along the elevator's shaft.
// docs/menus.md, "An elevator's ride".
#include "game/engine/game_object.h"
#include "game/math/ease.h"
#include "game/menus/ingame_menu.h"
#include "game/menus/menu_looks.h"

namespace msr::game {

namespace {

constexpr float kAside = -0.003125f, kAbove = -0.004166f, kBelow = 0.016666f;   // where the light starts at the top of a shaft and at its bottom
constexpr Color kWhite{1, 1, 1, 1};

Vector2 corner_of(const CDisplayObject& part) { return part.m_own.place_of_edge(Edge::kOrigin, Edge::kOrigin); }

struct Shaft {
    explicit Shaft(const CSprite& elevator) : m_length(elevator.m_own.m_size.y - kBelow), m_height(elevator.m_own.m_size.y) {
        const Vector2 corner = corner_of(elevator);
        m_top = {corner.x + kAside, corner.y + kAbove};
        m_bottom = {corner.x + kAside, corner.y + m_length};
    }
    float m_length, m_height;
    Vector2 m_top, m_bottom;
};

}  // namespace

BigMenuButtons CIngameMenu::areas() {
    return {m_areas, m_chosen, m_state_seconds, m_accepted, {nullptr, nullptr, m_state_seconds, m_accepted, m_lines_alpha, m_lines_width}, kWideButtonLines};
}

void CIngameMenu::show_known_areas() {
    enable(is_second_surface_known(), m_area_elevators[0]);
    for (size_t i = 0; i < m_areas.size(); ++i) {
        const bool known = is_known(kWorldMapAreas[i]);
        enable(known, m_areas[i]);
        if (i) enable(known, m_area_elevators[i]);
    }
}

void CIngameMenu::set_elevator(const char* name, bool goes_down) {
    keep_part(m_elevator, m_world_map.get(), name);
    m_elevator_goes_down = goes_down;
}

void CIngameMenu::show_ride(bool by_a) { go_to_state(kRide, by_a, false, true); }

void CIngameMenu::end_ride() {
    if (m_state == kRide) go_to_state(kPlay, true, false, true);
}

// Left out: the map of the level goes away (its +0x548). The area is asked for by the level that is there, as the map isn't ported. FIX (A): without its elevator's sprite the original reads through null.
void CIngameMenu::enter_ride() {
    if (CLabel* const title = m_title.get()) place_top_corners(m_top_left.get(), m_top_right.get(), title->first_page_size().x);
    m_area = nullptr;
    const StringId section = g_game ? GameObject::blackboard_section_of(g_game->m_scenario) : StringId();
    for (size_t i = 0; i < m_areas.size(); ++i) {
        const WorldMapArea& area = kWorldMapAreas[i];
        if (!m_areas[i].m_base || section != StringId(area.m_levels)) continue;
        place(m_samus_on_map.get(), {area.m_samus.x - 0.025f, area.m_samus.y - 0.025f});
        for (const PartRef<CDisplayObject>& part : m_of_map)
            if (auto* const label = dynamic_cast<CLabel*>(part.get())) label->set_text(String(area.m_text));
        m_area = &m_areas[i];
        areas().go_to(*m_area, true, false, false);
    }
    m_state_seconds = -1;
    m_on_map_seconds = 0;
    CSprite* const elevator = m_elevator.get();
    if (!elevator) return;
    m_elevator_was_shown = elevator->m_own.m_enabled;
    elevator->set_enabled(true);
    elevator->set_picture(String("elevatorGlow"));
    const Shaft shaft(*elevator);
    place(m_elevator_light.get(), m_elevator_goes_down ? shaft.m_top : shaft.m_bottom);
}

void CIngameMenu::leave_ride() {
    CSprite* const elevator = m_elevator.get();
    if (!elevator) return;
    elevator->set_color(kWhite);
    elevator->set_picture(String("elevator04"));
    elevator->set_enabled(m_elevator_was_shown);
    m_elevator = nullptr;
}

// The light goes along the shaft in 29 steps, and starts over; both are brightest in the middle.
void CIngameMenu::step_elevator() {
    CSprite *const elevator = m_elevator.get(), *const light = m_elevator_light.get();
    if (!elevator || !light) return;
    const Shaft shaft(*elevator);
    const float pace = shaft.m_height * 0.034482751f;
    Vector2 at = corner_of(*light);
    if (m_elevator_goes_down) {
        at.y += pace;
        if (at.y > shaft.m_bottom.y + 1e-5f) at = shaft.m_top;
    } else {
        at.y -= pace;
        if (at.y < shaft.m_top.y - 1e-5f) at = shaft.m_bottom;
    }
    place(light, at);
    const auto held = [](float x) { return x > 0 ? x < 1 ? x : 1.0f : 0.0f; };
    const float share = held(held(corner_of(*light).y - shaft.m_top.y) / shaft.m_length);
    const float bright = ease(share <= 0.5f ? share * 2.0f : 1.0f - (share - 0.5f) * 2.0f);
    paint(elevator, {bright + 1.0f, bright + 1.0f, bright + 1.0f, 1});
    paint(light, {1, 1, 1, 0.25f + bright * 0.75f});
}

void CIngameMenu::step_ride(float seconds) {
    step_message(seconds);
    step_elevator();
    m_on_map_seconds += seconds;
    paint(m_samus_on_map.get(), mix(kWhite, {1.25f, 1.25f, 1.25f, 1.5f}, ease(back_and_forth(m_on_map_seconds * 1.5f))));
    BigMenuButtons all = areas();
    for (BigMenuButton& area : m_areas)
        if (area.m_base && area.m_base->m_own.m_enabled) all.step_area(area, seconds);
}

void CIngameMenu::change_ride(float seconds) {
    const float shown = step_change(seconds);
    step_ride(seconds);
    place(m_top.get(), {0, interpolate(-0.125f, 0, shown)});
    set_alpha(m_top.get(), shown);
    place(m_bottom.get(), {0, interpolate(1, 0.875f, shown)});
    set_alpha(m_bottom.get(), shown);
    set_alpha(m_middle.get(), shown);
    set_alpha(m_circle.get(), shown);
    if (is_change_over()) end_change();
}

}  // namespace msr::game
