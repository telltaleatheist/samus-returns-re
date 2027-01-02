// The pause menu's states 8 and 11: her Aeion abilities, with a text about the one that is chosen, or that is new. docs/menus.md, "Her Aeion abilities".
#include "game/engine/game_object.h"
#include "game/menus/ingame_menu.h"
#include "game/menus/main_menu_calls.h"
#include "game/menus/menu_looks.h"
#include "game/menus/menu_manager.h"
#include "game/script/script_host.h"

namespace msr::game {

namespace {

// Six colors as all small buttons have them, and the four of an ability's own.
struct AbilityColors {
    Color m_all[10];
    constexpr AbilityColors(const Color& off, const Color& on, const Color& faint, const Color& pressed) : m_all{} {
        for (int i = 0; i < 6; ++i) m_all[i] = kSmallButtonColors[i];
        m_all[6] = off, m_all[7] = on, m_all[8] = faint, m_all[9] = pressed;
    }
};
constexpr Color kOff{0.23f, 0.3f, 0.37f, 1};
constexpr AbilityColors kPulse{kOff, {0, 0.7f, 1, 1}, {0, 0.35f, 0.5f, 1}, {1, 1.25f, 1.5f, 1}};     // @ 0x00794744
constexpr AbilityColors kShield{kOff, {0, 1, 0, 1}, {0, 0.5f, 0, 1}, {1, 1.5f, 1, 1}};               // @ 0x00794794
constexpr AbilityColors kWave{kOff, {1, 0.6f, 0, 1}, {0.5f, 0.3f, 0, 1}, {1.5f, 1.25f, 1, 1}};       // @ 0x007947E4
constexpr AbilityColors kPhase{kOff, {1, 0.3f, 1, 1}, {0.5f, 0.15f, 0.5f, 1}, {1.5f, 1.25f, 1.5f, 1}};   // @ 0x00794834

// In a cross, as the D-pad chooses them in play.
struct AbilityItem {
    const char *m_name, *m_item, *m_text;
    CIngameMenu::KeptInput m_way;
    const AbilityColors& m_colors;
};
constexpr AbilityItem kAbilityItems[] = {
    {"ScanningPulse", "ITEM_SPECIAL_ENERGY_SCANNING_PULSE", "#GUI_SPECIALABILITIES_SCANNINGPULSE", CIngameMenu::kKeptUp, kPulse},
    {"EnergyShield", "ITEM_SPECIAL_ENERGY_ENERGY_SHIELD", "#GUI_SPECIALABILITIES_ENERGYSHIELD", CIngameMenu::kKeptLeft, kShield},
    {"EnergyWave", "ITEM_SPECIAL_ENERGY_ENERGY_WAVE", "#GUI_SPECIALABILITIES_ENERGYWAVE", CIngameMenu::kKeptRight, kWave},
    {"PhaseDisplacement", "ITEM_SPECIAL_ENERGY_PHASE_DISPLACEMENT", "#GUI_SPECIALABILITIES_PHASEDISPLACEMENT", CIngameMenu::kKeptDown, kPhase},
};

}  // namespace

void CIngameMenu::find_abilities() {
    find_button<CSprite>(m_map_right_button, m_top.get(), "ButtonSelectMapRight");
    keep_part(m_ornament_left, m_top.get(), "OrnamentLeft");
    CDisplayObjectContainer* const core = keep_part(m_abilities_core, m_middle.get(), "AbilitiesCore");
    if (core) core->set_size({1, 1});
    for (size_t i = 0; i < m_ability_buttons.size(); ++i) {
        const std::string name = kAbilityItems[i].m_name;
        m_ability_buttons[i] = {.m_base = part_of<CSprite>(core, name + "Base"), .m_badge = part_of<CSprite>(core, name + "Icon"), .m_colors = kAbilityItems[i].m_colors.m_all,
                                .m_selected_picture = "ButtonHexagon_Selected", .m_normal_picture = "ButtonHexagon_Normal"};
    }
}

BigMenuButtons CIngameMenu::ability_buttons() {
    return {m_ability_buttons, m_chosen, m_state_seconds, m_accepted, {nullptr, nullptr, m_state_seconds, m_accepted, m_lines_alpha, m_lines_width}, kNarrowButtonLines};
}

void CIngameMenu::show_abilities_page() {
    show_page(true);
    if (CLabel* const title = m_title_line.get()) title->set_text(String("#GUI_SPECIAL_ABILITIES_TITLE"));
    m_chosen = nullptr;
    show_things(m_ability_buttons, [](size_t i) { return amount_she_has(kAbilityItems[i].m_item) > 0; });
}

void CIngameMenu::choose_at_once(BigMenuButton& ability) {
    m_ability = &ability;
    ability_buttons().go_to_item(ability, true);
    set_long_text(kAbilityItems[&ability - m_ability_buttons.data()].m_text, true);
}

void CIngameMenu::enter_abilities() {
    show_abilities_page();
    m_back.turn_off(true);
    m_map_right_button.turn_off(true);
    if (m_ability) choose_at_once(*m_ability);
    else if (amount_she_has(kAbilityItems[0].m_item) > 0) choose_at_once(m_ability_buttons[0]);
}

void CIngameMenu::choose_ability(BigMenuButton& ability) {
    set_long_text(kAbilityItems[&ability - m_ability_buttons.data()].m_text, false);
    play_menu_sound("gui/hud_habilities_select.wav");
    m_ability = &ability;
    ability_buttons().go_to_item(ability, false);
}

void CIngameMenu::go_to_ability(KeptInput way) {
    for (size_t i = 0; i < m_ability_buttons.size(); ++i) {
        BigMenuButton& ability = m_ability_buttons[i];
        if (kAbilityItems[i].m_way == way && &ability != m_chosen && ability.m_base && ability.m_base->m_focusable) return choose_ability(ability);
    }
}

void CIngameMenu::step_abilities(float seconds) {
    step_page(seconds);
    BigMenuButtons all = ability_buttons();
    for (BigMenuButton& ability : m_ability_buttons) all.step(ability, seconds);
    m_map_right_button.step(seconds);
}

void CIngameMenu::change_abilities_a(float seconds) { change_page(seconds, -0.09375f); }

// From here on the states for what is new. Play waits as under the opened menu.
void CIngameMenu::show_new_item(bool ability) {
    auto* const mode = static_cast<IngameMode*>(g_game->find_mode(String("INGAME")));
    if (!mode) return;                                    // FIX (A): the original reads through null
    m_is_in_play = false;
    play_menu_sound("gui/hud_start.wav");                 // of 0x00755568
    mode->open_map_menu();
    go_to_state(ability ? kNewAbilityPage : kNewItemPage, true, false, true);
}

// The new ability is the one that is chosen, and stays so.
void CIngameMenu::enter_new_ability() {
    m_minimap.pause_wave();
    show_abilities_page();
    m_back.turn_on(true);
    m_map_right_button.turn_on(true);
    m_ability = nullptr;
    for (size_t i = 0; i < m_ability_buttons.size() && !m_ability; ++i)
        if (StringId(kAbilityItems[i].m_item) == m_new_item) choose_at_once(m_ability_buttons[i]);
    if (!m_ability) m_back.turn_off(true);                // FIX (A): with nothing new to read about, the button would never come
}

void CIngameMenu::leave_new_ability() {
    leave_status();
    script::call("guicallbacks.OnItemSpecialAbilitiesExit");
}

void CIngameMenu::leave_new_item() {
    leave_status();
    script::call("guicallbacks.OnStateItemStatusExit");
}

void CIngameMenu::go_back_from_new() {
    if (!m_back.m_is_on) go_back_status();
}

}  // namespace msr::game
