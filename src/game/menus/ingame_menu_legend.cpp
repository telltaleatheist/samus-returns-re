// The pause menu's state 18, the legend: the map's signs, each with what it is once she knows it. docs/menus.md, "The legend".
#include <algorithm>
#include <cmath>
#include <iterator>
#include <string>
#include <string_view>

#include "game/engine/game_object.h"
#include "game/input/input_devices.h"
#include "game/math/interpolate.h"
#include "game/menus/ingame_menu.h"
#include "game/menus/menu_looks.h"
#include "game/menus/menu_manager.h"
#include "game/menus/stage.h"
#include "game/reflection/class.h"

namespace msr::game {

namespace {

// @ 0x007957BC, 0x00795550
constexpr struct {
    const char *m_picture, *m_text;
} kSigns[] = {
    {"Samus2020_Small", "#GUI_LEGEND_SAMUS"},
    {"item_energytank", "#GUI_LEGEND_ENERGY_TANK"},
    {"item_missiletank", "#GUI_LEGEND_MISSILE_POD"},
    {"item_supermissiletank", "#GUI_LEGEND_SUPER_MISSILE_POD"},
    {"item_powerbombtank", "#GUI_LEGEND_POWER_BOMB_TANK"},
    {"item_senergytank", "#GUI_LEGEND_SPECIAL_ENERGY_TANK"},
    {"itemsphere", "#GUI_LEGEND_ITEM_SPHERE"},
    {"itemenabled", "#GUI_LEGEND_POWERUP_SCANNED"},
    {"itemdisabled", "#GUI_LEGEND_POWERUP_ACQUIRED"},
    {"energyrecharge", "#GUI_LEGEND_ENERGY_RECHARGE_STATION"},
    {"ammorecharge", "#GUI_LEGEND_AMMO_RECHARGE_STATION"},
    {"savestation", "#GUI_LEGEND_SAVE_STATION"},
    {"teleporter", "#GUI_LEGEND_ACTIVE_TELEPORT_STATION"},
    {"teleporteroff", "#GUI_LEGEND_INACTIVE_TELEPORT_STATION"},
    {"systemmechdna", "#GUI_LEGEND_ACTIVE_METROID_DNA_DATA_RECEIVER"},
    {"systemmechdnaoff", "#GUI_LEGEND_INACTIVE_METROID_DNA_DATA_RECEIVER"},
    {"spenergybestowalstatue", "#GUI_LEGEND_SPECIAL_ABILITY_BESTOWAL_ARTIFACT"},
    {"spenergycloud", "#GUI_LEGEND_SPECIAL_ENERGY_RECHARGE_ORB"},
    {"item_ship", "#GUI_LEGEND_SAMUS_STARSHIP"},
    {"doorpowerright", "#GUI_LEGEND_POWER_BEAM_DOOR"},
    {"doorclosedright", "#GUI_LEGEND_INACTIVE_CLOSED_DOOR"},
    {"doorchargeright", "#GUI_LEGEND_CHARGE_BEAM_DOOR"},
    {"doormissileright", "#GUI_LEGEND_MISSILE_DOOR"},
    {"doorsupermissileright", "#GUI_LEGEND_SUPER_MISSILE_DOOR"},
    {"doorpowerbombright", "#GUI_LEGEND_POWER_BOMB_DOOR"},
    {"doorwaveright", "#GUI_LEGEND_WAVE_BEAM_DOOR"},
    {"doorspazerright", "#GUI_LEGEND_SPAZER_BEAM_DOOR"},
    {"doorplasmaright", "#GUI_LEGEND_PLASMA_BEAM_DOOR"},
    {"husk", "#GUI_LEGEND_METROID_HUSK"},
    {"Metroid_A", "#GUI_LEGEND_METROID"},
    {"Metroid_B", "#GUI_LEGEND_DEFEATED_METROID"},
};
static_assert(std::size(kSigns) == kLegendSigns);

constexpr float kRow = 0.083333f, kGap = 0.020833f, kStep = kRow + kGap;   // of the screen: how high a row is, how far from the next one, and both
constexpr Color kLine{0.5f, 0.9f, 1, 0.5f};           // of the lines above and below them
constexpr size_t kFitting = 6;                        // so many rows are seen at once

CSprite* add_sprite(CDisplayObjectContainer& to, const std::string& name, const char* picture, const Vector2& at, const Vector2& size, const Color& color) {
    CSprite* const made = make_sprite(StringId(name.c_str()), String(picture));
    if (!made) return nullptr;
    place(made, at);
    made->set_focus_number(-1);
    made->set_focusable(false);
    made->m_can_be_dragged = false;
    made->set_autosize(false);
    made->set_size(size);
    made->set_color(color);
    to.add(*made);
    return made;
}

}  // namespace

int legend_number_of(const StringId& sign) {
    // One that is in heat or in poison looks otherwise, and the legend has doors by their right half.
    std::string picture = sign.c_str();
    for (const char* const look : {"heat", "hspec", "poison"})
        if (picture.ends_with(look)) picture.resize(picture.size() - std::string_view(look).size());
    if (picture.starts_with("door") && picture.ends_with("left")) picture.replace(picture.size() - 4, 4, "right");
    for (size_t i = 0; i < kLegendSigns; ++i)
        if (picture == kSigns[i].m_picture) return int(i);
    return -1;
}

const char* legend_text_of(const StringId& sign) {
    const int number = legend_number_of(sign);
    return number < 0 ? nullptr : legend_text_at(number);
}

const char* legend_text_at(int number) {
    static const StringId kLegend("Legend");
    const auto& its = kSigns[size_t(number)];
    int32_t kept = 0;
    g_game->m_board.get(kLegend.hash(), StringId(its.m_picture), &kept);
    return kept == 2 || number == 0 || its.m_picture == std::string_view("item_ship") ? its.m_text : kUnknownSign;
}

// In 0x0045648C.
void CIngameMenu::find_list() {
    CDisplayObjectContainer* const middle = m_middle.get();
    if (!middle) return;
    CDisplayObjectContainer& list = *make_container(StringId("ListComposition"), nullptr);
    m_list = &list;
    m_of_middle.emplace_back() = &list;
    middle->add_first(list);
    place(&list, {0, 0});
    list.set_focus_number(-1);
    list.set_focusable(false);
    list.m_can_be_dragged = true;
    list.set_autosize(false);
    list.set_size({1, 1});
    float row = 0.0625f, line = 0.070833f, sign = 0.0875f;       // each goes down by itself
    for (size_t i = 0; i < kLegendSigns; ++i, row += kStep, line += kStep, sign += kStep) {
        const std::string number = std::to_string(i);
        m_list_rows[i] = add_sprite(list, "ListItemBase" + number, "Legend_window", {0.040625f, row}, {0.91875f, kRow}, {1, 1, 1, 1});
        if (m_list_rows[i]) m_list_rows[i]->set_second_color(false);
        auto* const text = new CLabel;
        m_list_texts[i] = text;
        start_widget(*text, StringId(("ListItemLabel" + number).c_str()), nullptr);
        place(text, {0.09375f, line});
        text->set_focus_number(-1);
        text->set_focusable(false);
        text->m_can_be_dragged = false;
        text->set_autosize(false);
        text->set_size({0.8125f, kRow});
        text->set_color({0.68f, 0.83f, 0.93f, 1});
        text->set_font(String("digital_medium"));
        list.add(*text);
        m_list_icons[i] = add_sprite(list, "ListItemIcon" + number, "Samus2020_Small", {0.0625f, sign}, {0.025f, 0.033333f}, {1, 1, 1, 1});
    }
    CSprite* const above = add_sprite(list, "ListBoundaryTop", "Legend_window_Line", {0.040625f, 0.041666f}, {0.91875f, 0.05f}, kLine);
    CSprite* const below = add_sprite(list, "ListBoundaryBot", "Legend_window_Line", {0, 0}, {0.91875f, 0.05f}, kLine);
    m_list_start = above;
    m_list_end = below;
    for (CSprite* const line : {above, below})
        if (line) line->set_blending(CSprite::Blending::kAdditive);
}

// A sign that was on the map is there, and has its text once she knows it. She herself and her ship are always known. Left out: the map of the level behind it, and its signs for where the list
// goes on, which are seen while it is moved.
void CIngameMenu::enter_legend() {
    static const StringId kLegend("Legend");
    enable_all(false, m_of_play);
    enable_all(false, m_of_others);
    enable_all(false, m_of_middle);
    enable_all(false, m_of_markers);
    enable_all(false, m_of_map);
    enable(true, m_top, m_top_info, m_title, m_bottom, m_button_ornament, m_bottom_ornament_left, m_middle, m_list, m_circle, m_top_fade);
    enable(false, m_bottom_ornament_right, m_info, m_highlight_top, m_highlight_bottom, m_percent);
    enable(true, m_back);
    enable(false, m_accept);
    for (const BigMenuButton& button : m_big_buttons) enable(false, button);
    set_title("#GUI_LEGEND");
    m_list_speed = 0;
    m_back.turn_off(true);
    g_menus->set_focus(this, false);
    size_t count = 0;
    for (size_t i = 0; i < kLegendSigns; ++i) {
        const std::string_view picture = kSigns[i].m_picture;
        int32_t kept = 0;
        g_game->m_board.get(kLegend.hash(), StringId(kSigns[i].m_picture), &kept);
        const bool known = kept == 2 || i == 0 || picture == "item_ship";
        if (kept != 1 && !known) continue;
        if (m_list_rows[count]) m_list_rows[count]->set_enabled(true);
        if (CLabel* const text = m_list_texts[count]) {
            text->set_enabled(true);
            text->set_text(String(known ? kSigns[i].m_text : kUnknownSign));
        }
        if (CSprite* const icon = m_list_icons[count]) {
            icon->set_enabled(true);
            icon->set_picture(String(kSigns[i].m_picture));
            const float light = picture == "itemenabled" || picture == "itemdisabled" ? 1.6f : 1.0f;
            icon->set_color({light, light, light, 1});
            const bool is_door = picture.starts_with("door");
            icon->set_size({is_door ? 0.0125f : 0.025f, 0.033333f});
            place(icon, {is_door ? 0.06875f : 0.0625f, icon->m_own.place_of_edge(Edge::kOrigin, Edge::kOrigin).y});
        }
        ++count;
    }
    const auto rows = float(count);
    const float gaps = float(count - 1) * kGap;       // there is always one
    if (CDisplayObjectContainer* const list = m_list.get()) list->set_size({list->m_own.m_size.x, 0.125f + rows * kRow + gaps});
    place(m_list_end.get(), {0.040625f, 0.0625f + rows * kRow + gaps - 0.025f});
    for (size_t i = count; i < kLegendSigns; ++i)
        for (CDisplayObject* const part : {static_cast<CDisplayObject*>(m_list_rows[i]), static_cast<CDisplayObject*>(m_list_texts[i]), static_cast<CDisplayObject*>(m_list_icons[i])})
            if (part) part->set_enabled(false);
    m_list_scrolls = count > kFitting;
    if (CDisplayObjectContainer* const list = m_list.get()) list->set_focusable(m_list_scrolls);
    place(m_list.get(), {0, 0});
    place(m_middle.get(), {0, 0.125f});
}

// Left out: what becomes of the touch that a widget has hold of (0x00449CF8).
void CIngameMenu::leave_legend() {
    g_menus->set_focus(this, false);
    m_list_speed = 0;
}

void CIngameMenu::step_legend(float seconds) {
    m_back.step(seconds);
    if (m_list_scrolls) scroll_list(seconds);
    if (m_ground_unseen) fade_under_bars();
}

// The bars have no ground of their own, and over our view a row would lie across their texts and buttons.
void CIngameMenu::fade_under_bars() {
    constexpr float kTop = -0.02f, kBottom = 0.772f, kFade = 0.02f;    // from the list's own place at rest: between the bars' lines
    const CDisplayObjectContainer* const list = m_list.get();
    if (!list) return;
    const float down = list->m_own.place_of_edge(Edge::kOrigin, Edge::kOrigin).y;
    const auto share_of = [&](const CDisplayObject* part) {
        const float top = down + part->m_own.place_of_edge(Edge::kOrigin, Edge::kOrigin).y, inside = std::min(top - kTop, kBottom - top - part->m_own.m_size.y);
        return std::clamp(1 + inside / kFade, 0.0f, 1.0f);
    };
    for (size_t i = 0; i < kLegendSigns; ++i) {
        if (!m_list_rows[i] || !m_list_rows[i]->m_own.m_enabled) continue;
        const float share = share_of(m_list_rows[i]);
        for (CDisplayObject* const part : {static_cast<CDisplayObject*>(m_list_rows[i]), static_cast<CDisplayObject*>(m_list_texts[i]), static_cast<CDisplayObject*>(m_list_icons[i])}) set_alpha(part, share);
    }
    for (CSprite* const line : {m_list_start.get(), m_list_end.get()})
        if (line) set_alpha(line, share_of(line) * kLine.a);
}

// By the stick or the D-pad, and it glides on for a moment. Left out: while it is touched it goes with the finger.
void CIngameMenu::scroll_list(float seconds) {
    constexpr float kLeast = 0.001f, kFast = 0.1f;
    CDisplayObjectContainer* const list = m_list.get();
    const PadDevice* const pad = g_input_devices ? &g_input_devices->m_pad : nullptr;
    if (!list || !pad) return;
    const float stick = pad->value(kInputStickY);
    const float push = std::fabs(stick) > 0.25f ? stick : pad->value(kInputUp) > 0 ? 1.0f : pad->value(kInputDown) > 0 ? -1.0f : 0.0f;
    if (push != 0) m_list_speed = push * 1.25f * seconds;
    if (std::fabs(m_list_speed) <= kLeast) return void(m_list_speed = 0);
    const float sense = m_list_speed > 0 ? 1.0f : -1.0f, fast = std::fabs(m_list_speed);
    const float left = fast - seconds * (fast >= kFast ? 0.5f : interpolate(0.01f, 0.5f, fast * 10.0f));
    m_list_speed = left > 0 ? left * sense : 0;
    float down = list->m_own.place_of_edge(Edge::kOrigin, Edge::kOrigin).y + m_list_speed;
    if (down >= 0) down = m_list_speed = 0;
    const float last = 0.75f - list->m_own.m_size.y;
    if (down <= last) down = last, m_list_speed = 0;
    place(list, {0, down});
}

void CIngameMenu::change_legend_a(float seconds) {
    const float shown = step_change(seconds);
    step_legend(seconds);
    move_bars(shown);
    set_alpha(m_middle.get(), shown);
    set_alpha(m_circle.get(), shown);
    if (is_change_over()) end_change();
}

}  // namespace msr::game
