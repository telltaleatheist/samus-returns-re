// The pause menu's states 9 and 12: Samus with what she has, how much of it, and a text about the one that is chosen, or that is new. docs/menus.md, "What Samus has".
#include <cmath>
#include <cstdio>
#include <string>

#include "crt/arm_float.h"
#include "game/engine/game_object.h"
#include "game/engine/game_steps.h"
#include "game/input/input_devices.h"
#include "game/math/ease.h"
#include "game/menus/ingame_menu.h"
#include "game/menus/main_menu_calls.h"
#include "game/menus/menu_looks.h"
#include "game/menus/menu_manager.h"
#include "game/world/ability_component.h"
#include "game/world/entity_lists.h"
#include "game/world/inventory_component.h"
#include "game/world/life_component.h"
#include "game/world/special_energy_component.h"

namespace msr::game {

namespace {

// In the order of the original's record. An item without a name is always there.
struct StatusItem {
    const char* m_name;    // of its widgets, before "Base" and "Icon"
    const char* m_item;    // +0x1E00
    const char* m_text;    // +0x1E4C
    int8_t m_place;        // +0x1FC8, in a grid of four across and five down
};
constexpr StatusItem kStatusItems[] = {
    {"PowerBeam", "", "#GUI_STATUS_POWERBEAM", 0},
    {"ChargeBeam", "ITEM_WEAPON_CHARGE_BEAM", "#GUI_STATUS_CHARGEBEAM", 1},
    {"IceBeam", "ITEM_WEAPON_ICE_BEAM", "#GUI_STATUS_ICEBEAM", 4},
    {"WaveBeam", "ITEM_WEAPON_WAVE_BEAM", "#GUI_STATUS_WAVEBEAM", 5},
    {"GrappleBeam", "ITEM_WEAPON_GRAPPLE_BEAM", "#GUI_STATUS_GRAPPLEBEAM", 8},
    {"SpazerBeam", "ITEM_WEAPON_SPAZER_BEAM", "#GUI_STATUS_SPAZERBEAM", 9},
    {"PlasmaBeam", "ITEM_WEAPON_PLASMA_BEAM", "#GUI_STATUS_PLASMABEAM", 13},
    {"Missile", "", "#GUI_STATUS_MISSILE", 16},
    {"SuperMissile", "ITEM_WEAPON_SUPER_MISSILE_MAX", "#GUI_STATUS_SUPERMISSILE", 17},
    {"Bomb", "ITEM_WEAPON_BOMB", "#GUI_STATUS_BOMB", 2},
    {"PowerBomb", "ITEM_WEAPON_POWER_BOMB_MAX", "#GUI_STATUS_POWERBOMB", 3},
    {"VariaSuit", "ITEM_VARIA_SUIT", "#GUI_STATUS_VARIASUIT", 6},
    {"GravitySuit", "ITEM_GRAVITY_SUIT", "#GUI_STATUS_GRAVITYSUIT", 7},
    {"MorphBall", "ITEM_MORPH_BALL", "#GUI_STATUS_MORPHBALL_V2", 10},
    {"SpiderBall", "ITEM_SPIDER_BALL", "#GUI_STATUS_SPIDERBALL", 11},
    {"SpringBall", "ITEM_SPRING_BALL", "#GUI_STATUS_SPRINGBALL", 14},
    {"HighJumpBoots", "ITEM_HIGH_JUMP_BOOTS", "#GUI_STATUS_HIGHJUMPBOOTS", 15},
    {"SpaceJump", "ITEM_SPACE_JUMP", "#GUI_STATUS_SPACEJUMP", 18},
    {"ScrewAttack", "ITEM_SCREW_ATTACK", "#GUI_STATUS_SCREWATTACK", 19},
};
constexpr size_t kVaria = 11, kGravity = 12;
constexpr int32_t kAcross = 4, kDown = 5;

constexpr const char* kBackSound = "gui/hud_back.wav";    // of 0x00755564

int32_t rounded(float x) { return crt::to_s32(std::floor(x + 0.5f)); }

}  // namespace

float CIngameMenu::amount_she_has(const char* item) {
    const CEntity* const player = game_entities().m_player.get();
    const auto* const its = player ? static_cast<const CInventoryComponent*>(player->way(Way::kInventory)) : nullptr;
    return its ? its->amount(StringId(item)) : 0;         // FIX (A): without a player the original reads through null
}

void CIngameMenu::find_status() {
    static_assert(std::size(kStatusItems) == std::tuple_size_v<decltype(m_items)>);
    const CDisplayObjectContainer *const top = m_top.get(), *const bottom = m_bottom.get();
    find_button<CSprite>(m_map_left_button, top, "ButtonSelectMapLeft");
    keep_part(m_ornament_right, top, "OrnamentRight");
    const auto* const data = keep_part(m_status_data, top, "StatusData");
    static constexpr const char *kCounts[] = {"Energy", "SpecialEnergy", "Missiles", "SuperMissiles", "PowerBombs"}, *kTanks[] = {"ReserveTankE", "ReserveTankS", "ReserveTankM"};
    for (size_t i = 0; i < std::size(kCounts); ++i) {
        keep_part(m_count_icons[i], data, std::string("Icon") + kCounts[i]);
        keep_part(m_count_texts[i], data, std::string("Label") + kCounts[i]);
    }
    for (size_t i = 0; i < std::size(kTanks); ++i) keep_part(m_reserve_tanks[i], data, kTanks[i]);
    keep_part(m_long_text, bottom, "LabelInfoBig");
    keep_part(m_more_text, bottom, "MenuTextIndicator");
    keep_part(m_text_ornaments[0], bottom, "DescriptionOrnament01");
    keep_part(m_text_ornaments[1], bottom, "DescriptionOrnament02");
    static constexpr ButtonColors kOfText{kHintBase, kHintBase, kHintIcon};
    for (const auto& [button, name] : {std::pair{&m_text_up, "ButtonSelectUp"}, std::pair{&m_text_down, "ButtonSelectDown"}}) find_button<CSprite>(*button, bottom, name, kOfText);
    CDisplayObjectContainer* const core = keep_part(m_status_core, m_middle.get(), "StatusCore");
    if (core) core->set_size({1, 1});
    if (CSprite* const her = keep_part(m_samus_picture, core, "SamusBody")) her->set_color({0, 0.6f, 0.7f, 1});
    for (size_t i = 0; i < m_items.size(); ++i) {
        const std::string name = kStatusItems[i].m_name;
        m_items[i] = {.m_base = part_of<CSprite>(core, name + "Base"), .m_badge = part_of<CSprite>(core, name + "Icon"), .m_colors = kSmallButtonColors,
                      .m_selected_picture = "ButtonHexagonSmall_Selected", .m_normal_picture = "ButtonHexagonSmall_Normal"};
        if (CSprite* const base = m_items[i].m_base) base->set_focusable(true);
    }
}

BigMenuButtons CIngameMenu::items() {
    return {m_items, m_chosen, m_state_seconds, m_accepted, {nullptr, nullptr, m_state_seconds, m_accepted, m_lines_alpha, m_lines_width}, kNarrowButtonLines};
}

// Which of the two pages it is shows in one ornament, one sign and one title at the top, and in the middle.
void CIngameMenu::show_page(bool abilities) {
    enable_all(false, m_of_play);
    enable_all(false, m_of_map);
    enable_all(false, m_of_others);
    enable_all(false, m_of_middle);
    enable(false, m_top_info, m_title_line, m_top_ornament_left, m_top_ornament_right, m_bottom_ornament_left, m_bottom_ornament_right, m_info, m_highlight_top, m_highlight_bottom, m_percent,
           m_more_text);
    enable(true, m_top, m_bottom, m_button_ornament, m_long_text, m_text_ornaments[0], m_text_ornaments[1], m_middle, m_circle, m_top_fade);
    if (abilities) enable(true, m_ornament_left, m_title_line, m_top_ornament_right, m_abilities_core);
    else enable(true, m_ornament_right, m_status_data, m_top_ornament_left, m_status_core);
    for (const MenuButton* const button : {&m_abilities_button, &m_status_button, &m_accept, abilities ? &m_map_left_button : &m_map_right_button}) enable(false, *button);
    for (const MenuButton* const button : {abilities ? &m_map_right_button : &m_map_left_button, &m_back, &m_text_up, &m_text_down}) enable(true, *button);
    for (const BigMenuButton& button : m_pause_buttons) enable_small(false, button);
    for (const BigMenuButton& button : m_big_buttons) enable(false, button);
    place(m_button_ornament.get(), {0.5f, -0.025f});
    place(m_circle.get(), {0, -0.020833f}, Edge::kMiddle, Edge::kMiddle);
    g_menus->set_focus(this, false);
    m_more_seconds = 0;
    if (auto* const sign = static_cast<CSprite*>(m_back.m_icon_b)) sign->set_picture(String("IconBackingame"));   // of 0x007951CC
}

void CIngameMenu::enter_status() {
    show_page(false);
    m_back.turn_off(true);
    m_map_left_button.turn_off(true);
    show_items();
    m_chosen = m_item ? m_item : &m_items[0];
    m_item = m_chosen;
    items().go_to_item(*m_chosen, true);
    set_long_text(kStatusItems[m_chosen - m_items.data()].m_text, true);
    write_counts(false);
}

// What she hasn't is an empty place that can't be chosen.
void CIngameMenu::show_things(std::span<BigMenuButton> things, bool (*has)(size_t)) {
    for (size_t i = 0; i < things.size(); ++i) {
        BigMenuButton& thing = things[i];
        const bool is_there = has(i);
        if (!is_there) {
            thing.m_fading = 0;
            if (thing.m_base) thing.m_base->set_picture(String(thing.m_normal_picture));
            paint(thing.m_base, thing.m_colors[0]);
        }
        if (thing.m_base) thing.m_base->set_focusable(is_there);
        if (thing.m_badge) thing.m_badge->set_enabled(is_there);
    }
}

void CIngameMenu::show_items() {
    show_things(m_items, [](size_t i) { return !*kStatusItems[i].m_item || amount_she_has(kStatusItems[i].m_item) > 0; });
    const char* suit = "Samus_GravitySuit";
    if (!g_game->m_fusion) suit = amount_she_has(kStatusItems[kGravity].m_item) > 0 ? "Samus_Gravity" : amount_she_has(kStatusItems[kVaria].m_item) > 0 ? "Samus_Varia" : "Samus_power";
    if (CSprite* const her = m_samus_picture.get()) her->set_picture(String(suit));
    show_reserve_tanks();
}

// The page for a new item rounds her energy to the nearest, the other up.
void CIngameMenu::write_counts(bool whole_energy) {
    const auto write = [this](size_t which, bool there, int32_t has, int32_t most) {
        char text[32] = "";
        if (there) std::snprintf(text, sizeof text, "%d / %d", has, most);
        if (CLabel* const label = m_count_texts[which].get()) label->set_text(String(text));
        enable(there, m_count_icons[which]);
    };
    const CEntity* const player = game_entities().m_player.get();
    if (const CLifeComponent* const life = player ? life_of(*player) : nullptr)   // FIX (A): without one the original reads through null
        write(0, true, whole_energy ? rounded(life->m_life) : crt::to_s32(std::ceil(life->m_life - 0x1.4f8b58p-17f)), rounded(life->m_most));
    const CSpecialEnergyComponent* const aeion = aeion_of_player();
    write(1, aeion && can_use_aeion(), aeion ? rounded(aeion->amount()) : 0, aeion ? rounded(aeion->most()) : 0);
    static constexpr const char* kKinds[][2] = {{"ITEM_WEAPON_MISSILE_CURRENT", "ITEM_WEAPON_MISSILE_MAX"}, {"ITEM_WEAPON_SUPER_MISSILE_CURRENT", "ITEM_WEAPON_SUPER_MISSILE_MAX"},
                                                {"ITEM_WEAPON_POWER_BOMB_CURRENT", "ITEM_WEAPON_POWER_BOMB_MAX"}};
    for (size_t i = 0; i < std::size(kKinds); ++i) {
        const int32_t most = crt::to_s32(amount_she_has(kKinds[i][1]));
        write(2 + i, most >= 1, crt::to_s32(amount_she_has(kKinds[i][0])), most);
    }
}

// Left out: that it keeps what it found, by which the HUD fills them.
void CIngameMenu::show_reserve_tanks() {
    static const StringId kGame("GAME");
    static constexpr struct {
        const char *m_there, *m_full, *m_full_picture, *m_empty_picture;
    } kTanks[] = {{"ITEM_RESERVE_TANK_LIFE_ACTIVE", "ITEM_RESERVE_TANK_LIFE_FULL", "ReseveTank_E_full", "ReseveTank_E_Empty"},
                  {"ITEM_RESERVE_TANK_SPECIAL_ENERGY_ACTIVE", "ITEM_RESERVE_TANK_SPECIAL_ENERGY_FULL", "ReseveTank_S_full", "ReseveTank_S_Empty"},
                  {"ITEM_RESERVE_TANK_MISSILE_ACTIVE", "ITEM_RESERVE_TANK_MISSILE_FULL", "ReseveTank_M_full", "ReseveTank_M_Empty"}};
    for (size_t i = 0; i < std::size(kTanks); ++i) {
        bool there = false, full = false;
        g_game->m_board.get(kGame.hash(), StringId(kTanks[i].m_there), &there);
        if (there) g_game->m_board.get(kGame.hash(), StringId(kTanks[i].m_full), &full);
        CSprite* const tank = m_reserve_tanks[i].get();
        if (tank) tank->set_picture(String(full ? kTanks[i].m_full_picture : kTanks[i].m_empty_picture));
        enable(there, m_reserve_tanks[i]);
    }
}

// Left out: that the map goes to her again as play follows (0x00150980, 0x00492E30).
void CIngameMenu::leave_status() {
    place(m_button_ornament.get(), {0.5f, 0.016666f});
    place(m_circle.get(), {0, 0}, Edge::kMiddle, Edge::kMiddle);
    g_menus->set_focus(this, false);
    if (auto* const sign = static_cast<CSprite*>(m_back.m_icon_b)) sign->set_picture(String("IconBack"));   // of 0x007951B8
}

// The D-pad's up and down are asked for here and not heard of as events.
void CIngameMenu::step_page(float seconds) {
    const PadDevice* const pad = g_input_devices ? &g_input_devices->m_pad : nullptr;
    const bool up = pad && pad->was_pressed(kInputUp);
    if ((up || (pad && pad->was_pressed(kInputDown))) && !m_is_changing) turn_text_page(!up);
    const bool left = pad && pad->was_pressed(kInputLeft);   // whose events the stick has too
    if (left || (pad && pad->was_pressed(kInputRight))) go_by_one(!left);
    type_text(seconds);
    blink_more_text(seconds);
    for (MenuButton* const button : {&m_back, &m_text_up, &m_text_down}) button->step(seconds);
}

void CIngameMenu::step_status(float seconds) {
    step_page(seconds);
    BigMenuButtons all = items();
    for (BigMenuButton& item : m_items) all.step(item, seconds);
    m_map_left_button.step(seconds);
}

void CIngameMenu::change_page(float seconds, float from_across) {
    const float shown = step_change(seconds);
    (this->*now().m_step)(seconds);
    move_question(shown, from_across, true);
    if (is_change_over()) end_change();
}

void CIngameMenu::change_status_a(float seconds) { change_page(seconds, 0.09375f); }

void CIngameMenu::go_back_status() {
    m_back.press(false);
    play_menu_sound(kBackSound);
    go_to_state(kPlay, false, false, true);
}

// The first press shows the whole page of the text, the next one the page after it.
void CIngameMenu::accept_status() {
    const CLabel* const text = m_long_text.get();
    if (!text) return;
    const int32_t letters = crt::to_s32(std::floor(m_text_letters));
    letters < 0 || letters >= text->m_glyphs ? turn_text_page(true) : end_typing();
}

BigMenuButton* CIngameMenu::item_at(int32_t place) const {
    for (size_t i = 0; i < m_items.size(); ++i)
        if (kStatusItems[i].m_place == place) return m_items[i].m_base && m_items[i].m_base->m_focusable ? const_cast<BigMenuButton*>(&m_items[i]) : nullptr;
    return nullptr;
}

// First straight ahead, then along the lines beside that one, the nearest first, from one step ahead on for each line that it is away.
BigMenuButton* CIngameMenu::next_item(KeptInput way) const {
    const bool beside = way == kKeptLeft || way == kKeptRight, forward = way == kKeptRight || way == kKeptDown;
    const int32_t ahead = (beside ? 1 : kAcross) * (forward ? 1 : -1), across = beside ? kAcross : 1, lines = beside ? kDown : kAcross;
    const auto line_of = [&](int32_t place) { return beside ? place / kAcross : place % kAcross; };
    const auto along = [&](int32_t place, int32_t line) -> BigMenuButton* {
        for (; place >= 0 && place < kAcross * kDown && line_of(place) == line; place += ahead)
            if (BigMenuButton* const item = item_at(place)) return item;
        return nullptr;
    };
    const auto chosen = m_chosen - m_items.data();
    const int32_t from = chosen >= 0 && chosen < std::ssize(m_items) ? kStatusItems[chosen].m_place : 0, line = line_of(from);
    if (BigMenuButton* const item = along(from + ahead, line)) return item;
    for (int32_t away = 1; away < lines; ++away) {
        for (const int32_t side : {-1, 1}) {
            const int32_t beyond = line + side * away;
            if (beyond < 0 || beyond >= lines) continue;
            // The original's slips: it takes these for another line than the one it looks in, and so finds nothing there.
            if ((way == kKeptLeft && side > 0 && away > 2) || (way == kKeptUp && side < 0 && away == 3) || (way == kKeptDown && side > 0 && away == 1)) continue;
            if (BigMenuButton* const item = along(from + side * away * across + away * ahead, beyond)) return item;
        }
    }
    return nullptr;
}

// FIX (A): where the original finds nothing, the next in the order of reading for the right and the one before for the left, and by columns for down and up. With some sets of things the
// original's stick can't reach all of them, and there a touch does; so each can be reached (docs/menus.md).
BigMenuButton* CIngameMenu::item_beyond(KeptInput way) const {
    if (m_chosen < m_items.data() || m_chosen >= m_items.data() + m_items.size()) return nullptr;
    const bool by_columns = way == kKeptUp || way == kKeptDown, forward = way == kKeptRight || way == kKeptDown;
    const int32_t from = kStatusItems[m_chosen - m_items.data()].m_place, count = kAcross * kDown;
    int32_t at = by_columns ? from % kAcross * kDown + from / kAcross : from;
    while ((at += forward ? 1 : -1) >= 0 && at < count)
        if (BigMenuButton* const item = item_at(by_columns ? at % kDown * kAcross + at / kDown : at)) return item;
    return nullptr;
}

void CIngameMenu::go_along_items(KeptInput way) {
    if (keeps(way)) return;
    if (m_state == kAbilitiesPage) return go_to_ability(way);
    if (m_state != kStatusPage) return;
    if (BigMenuButton* const item = item_for(way)) choose_item(*item);
}

BigMenuButton* CIngameMenu::item_for(KeptInput way) const {
    BigMenuButton* const item = next_item(way);
    return item || !m_reaches_all ? item : item_beyond(way);
}

// FIX (B): with the D-pad alone, or a keyboard's arrows, nothing could be chosen: up and down turn the text's pages, and in the original left and right do nothing.
void CIngameMenu::go_by_one(bool forward) {
    if (m_is_changing || !m_reaches_all) return;
    if (m_state == kStatusPage) {
        if (BigMenuButton* const item = item_beyond(forward ? kKeptRight : kKeptLeft)) choose_item(*item);
    } else if (m_state == kAbilitiesPage && m_chosen) {
        const auto count = std::ssize(m_ability_buttons), step = std::ptrdiff_t(forward ? 1 : -1);
        for (auto at = m_chosen - m_ability_buttons.data() + step; at >= 0 && at < count; at += step)
            if (CSprite* const base = m_ability_buttons[size_t(at)].m_base; base && base->m_focusable) return choose_ability(m_ability_buttons[size_t(at)]);
    }
}

void CIngameMenu::choose_item(BigMenuButton& item) {
    m_item = &item;
    items().go_to_item(item, false);
    set_long_text(kStatusItems[&item - m_items.data()].m_text, false);
    play_menu_sound("gui/hud_habilities_select.wav");
}

// The new item is the one that is chosen, and stays so.
void CIngameMenu::enter_new_item() {
    m_message.give_item();
    settle_hud();
    show_page(false);
    m_back.turn_on(true);
    m_map_left_button.turn_on(true);
    show_items();
    m_ability = m_item = nullptr;
    ability_buttons().go_to_item(m_items[0], true);       // which also turns those off that aren't seen here
    for (size_t i = 0; i < m_items.size() && !m_item; ++i) {
        if (StringId(kStatusItems[i].m_item) != m_new_item) continue;
        m_item = &m_items[i];
        items().go_to_item(*m_item, true);
        set_long_text(kStatusItems[i].m_text, true);
    }
    if (!m_item) m_back.turn_off(true);                   // FIX (A): with nothing new to read about, the button would never come
    write_counts(true);
}

void CIngameMenu::set_long_text(const char* key, bool at_once) {
    CLabel* const text = m_long_text.get();
    if (!text) return;
    text->set_text(String(key));
    text->show_now(true);
    text->set_glyphs_shown(0);
    m_text_letters = 0;
    m_text_page = 0;
    m_text_pages = text->page_count();
    enable(false, m_more_text);
    stop_typing();
    m_text_up.turn_on(at_once);
    m_text_pages < 2 ? m_text_down.turn_on(at_once) : m_text_down.turn_off(at_once);
}

void CIngameMenu::turn_text_page(bool forward) {
    CLabel* const text = m_long_text.get();
    const int32_t last = forward ? m_text_pages - 1 : 0;
    if (!text || m_text_page == last) return;
    m_text_page += forward ? 1 : -1;
    text->set_page(m_text_page);
    text->place_items();
    text->set_glyphs_shown(0);
    m_text_letters = 0;
    enable(false, m_more_text);
    play_menu_sound("gui/hud_text.wav");
    (forward ? m_text_up : m_text_down).turn_off(false);
    (forward ? m_text_down : m_text_up).press(m_text_page == last);
}

void CIngameMenu::stop_typing() {
    if (m_typing_is_heard) stop_typing_sound();
    m_typing_is_heard = false;
}

void CIngameMenu::end_typing() {
    stop_typing();
    if (CLabel* const text = m_long_text.get()) text->set_glyphs_shown(text->m_glyphs);
    const bool is_last = m_text_page == m_text_pages - 1;
    enable(!is_last, m_more_text);
    m_text_letters = -1;
    if ((m_state == kNewAbilityPage || m_state == kNewItemPage) && is_last && m_back.m_is_on) m_back.turn_off(false);   // now that all was read
    m_more_seconds = 0;
}

void CIngameMenu::type_text(float seconds) {
    if (m_is_changing || m_text_letters < 0) return stop_typing();
    m_text_letters += seconds * 33.0f;
    const int32_t letters = crt::to_s32(std::floor(m_text_letters));
    CLabel* const text = m_long_text.get();
    if (!text || text->m_glyphs <= letters) return end_typing();
    if (!m_typing_is_heard) m_typing_is_heard = start_typing_sound();
    text->set_glyphs_shown(letters);
}

void CIngameMenu::blink_more_text(float seconds) {
    m_more_seconds += seconds;
    set_alpha(m_more_text.get(), interpolate(0, 1, ease(1.0f - back_and_forth(m_more_seconds * 3.0f))));
}

}  // namespace msr::game
