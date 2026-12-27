// The pause menu's parts: its screen made by the script, and each part that the ported states need, found by name.
// docs/menus.md, "The pause menu".
#include <string>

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
    find_others();
    show_map_alone();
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
    if (screen) screen->add(*fade);
}

void CIngameMenu::find_hud() {
    const CDisplayObjectContainer* const screen = m_composition.get();
    static constexpr const char* kPanels[] = {"UpperComposition", "LowerComposition", "SideComposition"};
    for (size_t i = 0; i < m_of_play.size(); ++i) paint(keep_part(m_of_play[i], screen, kPanels[i]), {1, 1, 1, 0});
    const auto* const status = part_of<CDisplayObjectContainer>(part_of<CDisplayObjectContainer>(screen, "UpperComposition"), "StatusComposition");
    keep_part(m_energy.m_text, status, "EnergyCounter");
    keep_part(m_energy.m_flare, status, "EnergyFlare");
    keep_part(m_aeion.m_flare, status, "FlareSE");
    const auto* const bar = part_of<CDisplayObjectContainer>(status, "SpecialEnergyBarComponents");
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
    const auto* const tanks = part_of<CDisplayObjectContainer>(status, "EnergyTanksContainerComposition");
    for (size_t i = 0; i < m_energy_tanks.size(); ++i) keep_part(m_energy_tanks[i], tanks, "Tank" + std::to_string(i + 1));
}

// Left out: what the original makes in code, the list of controls (0x2014), the map (0x0540) and the amiibo reader's among it.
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
    keep(m_of_others, middle, {"AbilitiesCore", "StatusCore", "ControlsComposition"});
    keep(m_of_map, bottom, {"LabelTuto"});
    keep(m_of_map, middle, {"WorldMapComposition"});
    keep(m_of_markers, bottom, {"MarkerComposition", "MarkerCell", "NumMarkers", "NumMarkersFlare", "MarkersComposition", "DeleteComposition"});
    if (CDisplayObject* const reader = part_of<CDisplayObject>(screen, "AmiiboReader")) reader->set_enabled(false);
}

}  // namespace msr::game
