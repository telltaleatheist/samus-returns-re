// The pause menu's step, and how it goes from one of its states to the next. docs/menus.md, "The pause menu".
#include "game/menus/ingame_menu.h"

#include <algorithm>
#include <initializer_list>
#include <string>

#include "game/menus/hud.h"
#include "game/menus/menu_looks.h"
#include "game/menus/menu_manager.h"
#include "game/menus/stage.h"
#include "game/menus/widget_requests.h"
#include "game/reflection/declare.h"
#include "game/script/script_host.h"
#include "game/world/component.h"
#include "game/world/level_loading.h"

namespace msr::game {

constinit CClass CIngameMenu::s_class = a_class<CIngameMenu, CDisplayObjectContainer>("CIngameMenu");

CIngameMenu::~CIngameMenu() {
    if (g_tutorial_window == &m_tutorial) g_tutorial_window = nullptr;
    if (CDisplayObject* const made = m_composition.get()) delete_widget(*made);
}

const IngameMenuState* CIngameMenu::find_state(int32_t number) {
    using M = CIngameMenu;
    static constexpr IngameMenuState play{&M::enter_play, &M::leave_play, &M::step_play, &M::change_play_a, &M::change_play_b,
                                          &M::ignore, &M::ignore};
    static constexpr IngameMenuState hud{&M::enter_hud, &M::leave_hud, &M::step_hud, &M::change_hud, &M::change_hud_and_pause, &M::decline_message, &M::accept_message};
    static constexpr IngameMenuState sure_to_leave{&M::enter_sure_to_leave, &M::leave_sure_to_leave, &M::step_sure_to_leave, &M::change_sure_to_leave_a,
                                                   &M::change_sure_to_leave_b, &M::go_back_sure_to_leave, &M::accept_sure_to_leave};
    static constexpr IngameMenuState restart_at_checkpoint{&M::enter_restart_at_checkpoint, &M::leave_sure_to_leave, &M::step_sure_to_leave, &M::change_sure_to_leave_a,
                                                           &M::change_sure_to_leave_b, &M::go_back_sure_to_leave, &M::accept_sure_to_leave};
    static constexpr IngameMenuState restart_at_save{&M::enter_restart_at_save, &M::leave_sure_to_leave, &M::step_sure_to_leave, &M::change_sure_to_leave_a,
                                                     &M::change_sure_to_leave_b, &M::go_back_sure_to_leave, &M::accept_sure_to_leave};
    static constexpr IngameMenuState pause{&M::enter_pause, &M::leave_pause, &M::step_pause, &M::change_pause, &M::change_pause, &M::go_back_pause, &M::accept_pause};
    static constexpr IngameMenuState status{&M::enter_status, &M::leave_status, &M::step_status, &M::change_status_a, &M::change_status_b, &M::go_back_status, &M::accept_status};
    static constexpr IngameMenuState abilities{&M::enter_abilities, &M::leave_status, &M::step_abilities, &M::change_abilities_a, &M::change_status_b, &M::go_back_status, &M::accept_status};
    static constexpr IngameMenuState new_ability{&M::enter_new_ability, &M::leave_new_ability, &M::step_abilities, &M::change_abilities_a, &M::change_status_b, &M::go_back_from_new,
                                                 &M::accept_status};
    static constexpr IngameMenuState new_item{&M::enter_new_item, &M::leave_new_item, &M::step_status, &M::change_status_a, &M::change_status_b, &M::go_back_from_new, &M::accept_status};
    static constexpr IngameMenuState options{&M::enter_options, &M::leave_options, &M::step_options, &M::change_options_a, &M::change_options_b, &M::go_back_options,
                                             &M::accept_options};
    static constexpr IngameMenuState after_death{&M::enter_after_death, &M::leave_after_death, &M::step_after_death, &M::change_after_death_a,
                                                 &M::change_after_death_b, &M::ignore, &M::accept_after_death};
    static constexpr IngameMenuState ride{&M::enter_ride, &M::leave_ride, &M::step_ride, &M::change_ride, &M::change_ride, &M::decline_message, &M::accept_message};
    static constexpr IngameMenuState world_map{&M::enter_world_map, &M::leave_world_map, &M::step_world_map, &M::change_world_map_a, &M::change_world_map_b, &M::go_back_world_map, &M::accept_world_map};
    static constexpr IngameMenuState legend{&M::enter_legend, &M::leave_legend, &M::step_legend, &M::change_legend_a, &M::change_world_map_b, &M::go_back_world_map, &M::ignore};
    static constexpr IngameMenuState ending_message{&M::enter_ending_message, &M::leave_ending_message, &M::step_ending_message, &M::change_ending_message, &M::change_ending_message, &M::ignore,
                                                    &M::accept_ending_message};
    static constexpr IngameMenuState after_ending{&M::does_nothing, &M::does_nothing, &M::step_after_ending, &M::change_at_once, &M::change_at_once, &M::ignore, &M::ignore};
    switch (number) {
        case kResting: return &play;
        case kPlay: return &hud;
        case kOptions: return &options;
        case kSureToLeave: return &sure_to_leave;
        case kPause: return &pause;
        case kAbilitiesPage: return &abilities;
        case kStatusPage: return &status;
        case kWorldMapPage: return &world_map;
        case kNewAbilityPage: return &new_ability;
        case kNewItemPage: return &new_item;
        case kLegendPage: return &legend;
        case kRestartAtCheckpoint: return &restart_at_checkpoint;
        case kRestartAtSave: return &restart_at_save;
        case kEndingMessage: return &ending_message;
        case kAfterDeath: return &after_death;
        case kRide: return &ride;
        case kAfterEnding: return &after_ending;
        default: return nullptr;
    }
}

// FIX (A), here and in on_left: without the script's widget the original reads through null.
void CIngameMenu::on_entered(const WidgetEvent& event) {
    CDisplayObjectContainer::on_entered(event);
    if (event.m_phase == EventPhase::kAtWidget) enable(true, m_composition);
}

void CIngameMenu::on_left(const WidgetEvent& event) {
    CDisplayObjectContainer::on_left(event);
    if (event.m_phase == EventPhase::kAtWidget) enable(false, m_composition);
}

void CIngameMenu::go_to_state(int32_t number, bool by_a, bool at_once, bool waits_longer) {
    if (!find_state(number)) return log_once("The pause menu was asked for its state " + std::to_string(number) + ", which isn't ported");
    m_next_state = number;
    if (at_once) {
        m_waits_longer = false;
        return enter_next_state();
    }
    m_goes_by_a = by_a;
    m_is_changing = m_is_leaving = true;
    m_change_seconds = 0;
    m_waits_longer = waits_longer;
}

// Inline in 0x0049E630 and 0x0049DFDC.
void CIngameMenu::enter_next_state() {
    (this->*now().m_leave)();
    m_is_leaving = false;
    m_state_before = m_state;
    m_state = m_next_state;
    m_change_seconds = 0;
    m_change_wait = 0;
    (this->*now().m_enter)();
}

void CIngameMenu::rest() {
    if (m_state != kResting) go_to_state(kResting, false, false, true);
}

void CIngameMenu::color_top(const Color& color) {
    enable(true, m_top_fade);
    paint(m_top_fade.get(), color);
}

// The change of the old state has the menu wait before the new one comes; that of the new one ends the change.
void CIngameMenu::end_change() {
    if (m_is_leaving) {
        m_change_wait = m_waits_longer ? 2 : 1;
        return;
    }
    m_is_changing = false;
    do_kept_input();
}

void CIngameMenu::step_state(float seconds) {
    if (!m_is_changing) return (this->*now().m_step)(seconds);
    if (m_change_wait == 2) {
        m_change_wait = 1;
        return;
    }
    if (m_change_wait == 1) enter_next_state();
    (this->*(m_goes_by_a == m_is_leaving ? now().m_change_b : now().m_change_a))(seconds);
}

// FIX (A): in play what isn't ported of the HUD, and the map, would show what their files begin with.
void CIngameMenu::hide_rest() {
    const CDisplayObjectContainer* const screen = m_composition.get();
    if (!m_rests_unseen || !screen) return;
    const auto is_unseen = [&](uint32_t name) { return name == "IngameMinimap"_name || (m_ground_unseen && (name == "Background"_name || name == "BackgroundLogo"_name)); };
    const bool asks = m_state != kResting && m_state != kPlay;
    for (const WidgetNode* n = screen->m_children.m_first; n; n = n->m_next)
        if (n->m_widget != m_top_fade.get() && n->m_widget != m_windows.get() && n->m_widget != m_skip_text.get()) n->m_widget->set_visible(std::ranges::any_of(m_of_play, [n](const auto& panel) { return panel.get() == n->m_widget; }) || (asks && !is_unseen(n->m_widget->m_name.hash())));
}

void CIngameMenu::hide_parts_of_hud() {
    const auto keep = [](const CDisplayObjectContainer* in, std::initializer_list<uint32_t> names) {
        for (const WidgetNode* n = in ? in->m_children.m_first : nullptr; n; n = n->m_next)
            n->m_widget->set_visible(std::find(names.begin(), names.end(), n->m_widget->m_name.hash()) != names.end());
    };
    const auto* const upper = part_of<CDisplayObjectContainer>(m_composition.get(), "UpperComposition");
    keep(part_of<CDisplayObjectContainer>(m_composition.get(), "SideComposition"), {"SamusWeapons"_name, "MorphWeapons"_name});
    keep(part_of<CDisplayObjectContainer>(m_composition.get(), "LowerComposition"), {"LowerInfoComposition"_name});
    keep(upper, {"StatusComposition"_name, "SpecialAbilitiesIconsComposition"_name});
    keep(part_of<CDisplayObjectContainer>(upper, "StatusComposition"), {"EnergyCounter"_name, "EnergyFlare"_name, "EnergyTanksContainerComposition"_name, "SpecialEnergyBarComponents"_name, "FlareSE"_name,
        "SGC_Missile"_name, "MissilesFlare"_name, "SGI_Missile"_name, "MissilesSelection"_name, "SGC_SuperMissile"_name, "SuperMissilesFlare"_name, "SGI_SuperMissile"_name,
        "SuperMissilesSelection"_name, "SGC_PowerBomb"_name, "PowerBombsFlare"_name, "SGI_PowerBomb"_name, "PowerBombsSelection"_name,
        "ReserveTankE"_name, "ReserveTankS"_name, "ReserveTankM"_name, "FlareReserveTankE"_name, "FlareReserveTankA"_name, "FlareReserveTankM"_name});
}

// Not by the time that has passed. Left out: the amiibo reader, as in the main menu.
void CIngameMenu::step(float) {
    constexpr float kStep = 0x1.111112p-5f;   // a 30th of a second, at 0x0049E298
    if (CSprite* const circle = m_circle.get(); circle && circle->m_own.m_enabled && m_state != kPlay && m_state != kResting) {
        circle->m_own.m_angle += kStep;
        circle->changed(kAngleChanged);
    }
    step_state(kStep);
    if (g_dress_pause_menu) g_dress_pause_menu(*this);
    hide_rest();
    CDisplayObject::step(kStep);
    m_minimap.step(kStep, section_of_level());
    if (!g_menus || (!g_menus->m_pauses_game && !g_menus->m_pauses_game_too)) m_minimap.step_lights(kStep);
}

void make_ingame_menu(ObjectRef& menu) {
    auto* const made = new CIngameMenu;
    NamedValues values;
    values.set(StringId("X"), 0.0f);
    values.set(StringId("Y"), 0.0f);
    values.set(StringId("Enabled"), false);
    values.set(StringId("Focusable"), true);
    values.set(StringId("FocusIdx"), 0);
    start_widget(*made, StringId("IngameMenuRoot"), &values);
    menu = ObjectRef(made);
    if (g_game) g_game->m_menu_of_play = menu;
    g_menus->m_root->add_first(*made);
    made->set_stage(kStageDown);
    made->set_enabled(true);
    g_menus->set_focus(made, false);
}

void make_menu_of_play(ObjectRef& menu) {
    take_away_menu_of_play(menu);
    if (!g_menus || !g_menus->m_root) return;
    make_ingame_menu(menu);
    CIngameMenu& made = *static_cast<CIngameMenu*>(menu.get());
    made.m_rests_unseen = true;
    made.hide_rest();
    made.hide_parts_of_hud();
    if (auto* const hud = find_part<CHUD>(made, StringId("IngameMenuComposition"))) hud->m_menu = &made;
}

void take_away_menu_of_play(ObjectRef& menu) {
    if (auto* const there = static_cast<CIngameMenu*>(menu.get())) {
        delete_widget(*there);
        script::g_script_host->unload("hud");                      // so that the scripts' calls for the HUD do nothing until the next menu
    }
    menu.clear();
    if (g_game) g_game->m_menu_of_play.clear();
}

void rest_menu_of_play(const ObjectRef& menu) {
    if (auto* const there = static_cast<CIngameMenu*>(menu.get())) there->rest();
}

void play_with_hud_again(const ObjectRef& menu) {
    if (auto* const there = static_cast<CIngameMenu*>(menu.get())) there->play_with_hud();
}

static CIngameMenu* menu_of_play() { return g_game ? static_cast<CIngameMenu*>(g_game->m_menu_of_play.get()) : nullptr; }

void lock_panels(const LitPanels& stay_lit) {
    if (CIngameMenu* const menu = menu_of_play()) menu->lock_panels(stay_lit);
}

void unlock_panels() {
    if (CIngameMenu* const menu = menu_of_play()) menu->unlock_panels();
}

void unlock_panels_for_abilities() {
    if (CIngameMenu* const menu = menu_of_play()) menu->unlock_for_abilities();
}

bool panels_are_locked() {
    const CIngameMenu* const menu = menu_of_play();
    return menu && menu->m_is_locked;
}

void let_abilities_unlock(bool let) {
    if (CIngameMenu* const menu = menu_of_play()) menu->m_abilities_dont_unlock = !let;
}

void cover_upper_screen(const ObjectRef& menu, const Color& color) {
    if (auto* const there = static_cast<CIngameMenu*>(menu.get())) there->color_top(color);
}

bool ask_whether_to_go_on(const ObjectRef& menu) {
    auto* const there = static_cast<CIngameMenu*>(menu.get());
    if (there) there->go_to_state(CIngameMenu::kAfterDeath, true, false, true);
    return there;
}

}  // namespace msr::game
