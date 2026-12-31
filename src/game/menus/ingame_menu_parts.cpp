// The pause menu's parts: its screen made by the script, and each part that the ported states need, found by name.
// docs/menus.md, "The pause menu".
#include <string>
#include <string_view>

#include "game/graphics/flat_items.h"
#include "game/menus/ingame_menu.h"
#include "game/menus/menu_looks.h"
#include "game/menus/menu_manager.h"
#include "game/menus/stage.h"
#include "game/menus/widget_call.h"

namespace msr::game {

namespace {

void one_color(CSprite* sprite, const Color& color) {
    if (!sprite) return;
    sprite->set_color(color);
    sprite->set_second_color(false);
}

}  // namespace

void CIngameMenu::on_start() {
    CDisplayObjectContainer::on_start();
    make_screen();
    make_windows();
    find_top();
    find_bottom();
    find_middle();
    find_background();
    find_hud();
    find_counters();
    find_weapons();
    find_others();
    find_pop_up();
    find_status();
    find_abilities();
    find_world_map();
    find_list();
    show_map_alone();
    show_seal_dna();
    mF0 = true;                                           // its step comes once a step of the game, whatever has changed
}

void CIngameMenu::make_screen() {
    CDisplayObject* const made = make_composition(String("IngameMenuComposition"), String("hud"), nullptr);
    CDisplayObjectContainer* const screen = made && is_a(*made, &CDisplayObjectContainer::s_class) ? static_cast<CDisplayObjectContainer*>(made) : nullptr;
    m_composition = screen;
    if (!screen) return;
    screen->set_focusable(false);
    screen->set_focus_number(-1);
    add(*screen);
}

// FIX (A): without the script's widget they are the menu's own.
void CIngameMenu::make_windows() {
    CDisplayObjectContainer* const windows = make_container(StringId("USSEF"), nullptr);
    m_windows = windows;
    place_on_top(windows, {.m_position = {0, 0}, .m_size = {1, 1}});
    CDisplayObjectContainer* const screen = m_composition.get();
    (screen ? screen : this)->add(*windows);
    m_message.make(*windows);
    m_tutorial.make(*windows);
    g_tutorial_window = &m_tutorial;
}

void CIngameMenu::find_top() {
    const CDisplayObjectContainer* const top = keep_part(m_top, m_composition.get(), "TopComposition");
    const CDisplayObjectContainer* const info = keep_part(m_top_info, top, "UpperButtonlessInfoComposition");
    keep_part(m_title, info, "LabelTitle");
    keep_part(m_top_left, info, "TopButtonlessLeftComposition");
    keep_part(m_top_right, info, "TopButtonlessRightComposition");
    keep_part(m_title_line, top, "LabelTitleAlt");
    keep_part(m_top_ornament_left, top, "StandardOrnamentTL");
    keep_part(m_top_ornament_right, top, "StandardOrnamentTR");
    find_button<CSprite>(m_abilities_button, top, "ButtonSelectAbilities");
    find_button<CSprite>(m_status_button, top, "ButtonSelectStatus");
    const CDisplayObjectContainer* const percent = keep_part(m_percent, m_composition.get(), "PercentComposition");
    keep_part(m_percent_text, percent, "PercentLabel");
    keep_part(m_pins_text, percent, "PlacedMarkersLabel");
}

void CIngameMenu::set_title(const char* text) {
    CLabel* const title = m_title.get();
    if (!title) return;
    title->set_text(String(text));
    title->show_now(false);
    place_top_corners(m_top_left.get(), m_top_right.get(), title->first_page_size().x);
}

void CIngameMenu::find_bottom() {
    const CDisplayObjectContainer* const bottom = keep_part(m_bottom, m_composition.get(), "BotComposition");
    find_button<CSprite>(m_back, bottom, "ButtonSelectBack");
    find_button<CSprite>(m_accept, bottom, "ButtonSelectAccept");
    static constexpr struct {
        const char *m_name, *m_selected, *m_normal;
    } kSmall[] = {{"ButtonWorldMap", "ButtonA_Selected_Alt", "ButtonA_Normal_Alt"}, {"ButtonAmiibo", "ButtonB_Selected", "ButtonB_Normal"},
                  {"ButtonPreferences", "ButtonA_Selected", "ButtonA_Normal"}, {"ButtonMarkersEditor", "ButtonB_Selected", "ButtonB_Normal"}, {"ButtonLegend", "ButtonB_Selected", "ButtonB_Normal"}};
    for (size_t i = 0; i < m_pause_buttons.size(); ++i) {
        const std::string name = kSmall[i].m_name;
        m_pause_buttons[i] = {.m_base = part_of<CSprite>(bottom, name + "Base"), .m_badge = part_of<CSprite>(bottom, name + "Icon"), .m_colors = kSmallButtonColors,
                              .m_selected_picture = kSmall[i].m_selected, .m_normal_picture = kSmall[i].m_normal};
        if (CSprite* const base = m_pause_buttons[i].m_base) base->set_focusable(true);
    }
    keep_part(m_button_ornament, bottom, "ButtonOrnament");
    keep_part(m_bottom_ornament_left, bottom, "StandardOrnamentBL");
    keep_part(m_bottom_ornament_right, bottom, "StandardOrnamentBR");
}

void CIngameMenu::find_middle() {
    const CDisplayObjectContainer* const middle = keep_part(m_middle, m_composition.get(), "MidComposition");
    if (CLabel* const info = keep_part(m_info, middle, "LabelInfo")) info->set_centered(true);
    for (int i = 0; i < 4; ++i) {
        const std::string name = "ButtonMenuBig" + std::to_string(i + 1);
        m_big_buttons[i] = {.m_base = part_of<CSprite>(middle, name + "Base"), .m_label = part_of<CLabel>(middle, name + "Label"), .m_colors = kBigButtonColors};
        if (CSprite* const base = m_big_buttons[i].m_base) base->set_focusable(true);
    }
    keep_part(m_highlight_top, middle, "SelectionHighlightTop");
    keep_part(m_highlight_bottom, middle, "SelectionHighlightBot");
    enable(false, m_highlight_top, m_highlight_bottom);
}

void CIngameMenu::find_background() {
    CDisplayObjectContainer* const screen = m_composition.get();
    if (auto* const background = part_of<CSprite>(screen, "Background")) background->set_second_color(false);
    if (CSprite* const circle = keep_part(m_circle, screen, "CircleBackground")) {
        circle->set_position({0, 0}, Edge::kMiddle, Edge::kMiddle);
        one_color(circle, {0, 0.4f, 0.6f, 0});
    }
    if (CSprite* const logo = keep_part(m_background_logo, screen, "BackgroundLogo")) {
        one_color(logo, {0, 0.5f, 0.66f, 1});
        logo->set_order(-20000, false);
    }
    CSprite* const fade = make_sprite(StringId("TopScreenFade"), String("WhiteSquare"));
    m_top_fade = fade;
    if (!fade) return;
    place_on_top(fade, {.m_position = {0, 0}, .m_size = {1, 1}, .m_enabled = false});
    one_color(fade, {0, 0, 0, 1});
    fade->m_beside = Beside::kItself;
    if (!screen) return;
    screen->add(*fade);
    auto* const skip = new CLabel;
    m_skip_text = skip;
    start_widget(*skip, StringId("PressStartToSkip"), nullptr);
    place_on_top(skip, {.m_position = {0.0625f, 0.375f}, .m_size = {0.875f, 0.25f}, .m_enabled = false});
    skip->set_stage(kStageDown);
    skip->set_color({0.8f, 0.9f, 1, 0});
    skip->set_font(String("digital_big"));
    skip->set_text(String("#GUI_PRESS_START_TO_SKIP"));
    skip->set_align(1);
    skip->set_centered(true);
    screen->add(*skip);
}

void CIngameMenu::find_hud() {
    const CDisplayObjectContainer* const screen = m_composition.get();
    static constexpr const char* kPanels[] = {"UpperComposition", "LowerComposition", "SideComposition"};
    for (size_t i = 0; i < m_of_play.size(); ++i) paint(keep_part(m_of_play[i], screen, kPanels[i]), {1, 1, 1, 0});
    const auto* const status = part_of<CDisplayObjectContainer>(part_of<CDisplayObjectContainer>(screen, "UpperComposition"), "StatusComposition");
    keep_part(m_energy.m_text, status, "EnergyCounter");
    keep_part(m_energy.m_flare, status, "EnergyFlare");
    keep_part(m_aeion.m_flare, status, "FlareSE");
    const auto* const bar = keep_part(m_aeion_parts, status, "SpecialEnergyBarComponents");
    keep_part(m_abilities, part_of<CDisplayObjectContainer>(screen, "UpperComposition"), "SpecialAbilitiesIconsComposition");
    const auto keep_strip = [bar](AeionBar::Strip& strip, const std::string& name) {
        static constexpr const char* kEnds[] = {"_Left", "_Middle", "_Right"};
        for (size_t i = 0; i < strip.size(); ++i) keep_part(strip[i], bar, name + kEnds[i]);
    };
    keep_strip(m_aeion_bar.m_now, "SEB_Current");
    keep_strip(m_aeion_bar.m_before, "SEB_Previous");
    keep_strip(m_aeion_bar.m_cost, "SEB_SPH");
    keep_part(m_aeion_bar.m_line, bar, "SEB_Max_Middle");
    keep_part(m_aeion_bar.m_frame, bar, "LineBarsLow_02");
    keep_part(m_aeion_bar.m_frame_end, bar, "LineBarsLow_03");
    for (size_t kind = 0; kind < m_ammo.size(); ++kind) {
        keep_part(m_ammo[kind].m_text, status, kAmmo[kind].m_counter);
        keep_part(m_ammo[kind].m_flare, status, kAmmo[kind].m_flare);
        keep_part(m_ammo[kind].m_icon, status, kAmmo[kind].m_icon);
    }
    find_tanks(status);
    const auto* const tanks = part_of<CDisplayObjectContainer>(status, "EnergyTanksContainerComposition");
    for (size_t i = 0; i < m_energy_tanks.size(); ++i) keep_part(m_energy_tanks[i], tanks, "Tank" + std::to_string(i + 1));
}

// Left out: what the original makes in code of the page of the controls, the map (0x0540) and the amiibo reader's among it.
void CIngameMenu::find_others() {
    const auto keep = [](std::vector<PartRef<CDisplayObject>>& kept, const CDisplayObjectContainer* in, std::initializer_list<const char*> names,
                         std::initializer_list<const char*> ends = {""}) {
        for (const char* const name : names)
            for (const char* const end : ends) keep_part(kept.emplace_back(), in, std::string(name) + end);
    };
    const CDisplayObjectContainer *const screen = m_composition.get(), *const top = m_top.get(), *const bottom = m_bottom.get(), *const middle = m_middle.get();
    keep(m_of_others, screen, {"PercentComposition", "PopUpBotComposition"});
    keep(m_of_others, top, {"LabelTitleAlt", "OrnamentRight", "OrnamentLeft", "StatusData", "StandardOrnamentTL", "StandardOrnamentTR", "AmiiboTitle"});
    keep(m_of_others, top, {"ButtonSelectAbilities", "ButtonSelectStatus", "ButtonSelectMapRight", "ButtonSelectMapLeft", "ButtonSelectAmiiboHelpLeft",
                            "ButtonSelectAmiiboHelpRight"}, {"Base", "IconA", "IconB"});
    keep(m_of_others, bottom, {"ButtonSelectMarkers", "ButtonWorldMap", "ButtonAmiibo", "ButtonPreferences", "ButtonMarkersEditor", "ButtonLegend"}, {"Base", "Icon"});
    keep(m_of_others, bottom, {"LabelInfoBig", "MenuTextIndicator", "TeleporterSelectButtons", "DescriptionOrnament01", "DescriptionOrnament02"});
    keep(m_of_others, bottom, {"ButtonSelectUp", "ButtonSelectDown"}, {"Base", "IconA", "IconB"});
    keep(m_of_middle, middle, {"AbilitiesCore", "StatusCore", "ControlsComposition"});
    keep(m_of_map, bottom, {"LabelTuto"});
    keep(m_of_map, middle, {"WorldMapComposition"});
    keep(m_of_markers, bottom, {"MarkerComposition", "MarkerCell", "NumMarkers", "NumMarkersFlare", "MarkersComposition", "DeleteComposition"});
    if (CDisplayObject* const reader = part_of<CDisplayObject>(screen, "AmiiboReader")) reader->set_enabled(false);
}

// Left out: the marks of the teleporters, which the map of the world shows. In the original 0x0014F5AC switches them off.
void CIngameMenu::find_world_map() {
    CDisplayObjectContainer* const map = keep_part(m_world_map, m_middle.get(), "WorldMapComposition");
    if (map) map->set_size({1, 1});
    for (size_t i = 0; i < kWorldMapAreas.size(); ++i) {
        const WorldMapArea& area = kWorldMapAreas[i];
        m_areas[i] = {.m_base = part_of<CSprite>(map, area.m_name), .m_colors = area.m_colors, .m_selected_picture = area.m_picture, .m_normal_picture = area.m_picture};
        CSprite* const shaft = keep_part(m_area_elevators[i], map, std::string(area.m_name) + "_elevator");
        if (!shaft) continue;                        // the file has a narrow one of one color
        const Vector2 corner = shaft->m_own.place_of_edge(Edge::kOrigin, Edge::kOrigin);
        shaft->set_position({corner.x - 0.003125f, corner.y}, Edge::kOrigin, Edge::kOrigin);
        shaft->set_size({0.009375f, shaft->m_own.m_size.y});
        shaft->set_picture(String("elevator04"));
        shaft->set_color({1, 1, 1, 1});
    }
    for (const WidgetNode* n = map ? map->m_children.m_first : nullptr; n; n = n->m_next)
        if (std::string_view(n->m_widget->m_name.c_str()).starts_with("LE_Teleporter_")) n->m_widget->set_enabled(false);
    keep_part(m_samus_on_map, map, "SamusWorldMap");
    CSprite* const light = make_sprite(StringId("ElevatorFX"), String("elevatorFX"));
    m_elevator_light = light;
    if (!light) return;
    place_on_top(light, {.m_position = {0, 0}, .m_size = {0.015625f, 0.020833f}});
    light->set_stage(kStageDown);
    light->set_color({1, 1, 1, 1});
    (map ? map : this)->add(*light);
}

}  // namespace msr::game
