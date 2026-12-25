#include "game/menus/main_menu.h"

#include "game/graphics/shader_list.h"
#include "game/menus/menu_manager.h"
#include "game/menus/menu_parts.h"
#include "game/menus/widget_requests.h"
#include "game/reflection/declare.h"
#include "game/resource/resource_manager.h"
#include "game/script/script_host.h"

namespace msr::game {

constinit CClass CLowerScreenMenu::s_class = a_class<CLowerScreenMenu, CDisplayObjectContainer>("CLowerScreenMenu");
void CLowerScreenMenu::declare(Declare<CLowerScreenMenu>&) {}

CLowerScreenMenu::CLowerScreenMenu() {
    static constexpr const char* kTextures[] = {"gui/textures/texturehud.bctex", "gui/textures/texturehudopaque.bctex",
                                                "gui/textures/texturehudmainmenu.bctex"};
    if (!g_shader_list) return;   // nothing is drawn, as in the tests
    // 0x004AC2A0
    for (size_t i = 0; i < m_textures.size(); ++i)
        m_textures[i] = g_shader_list->resources().load(StringId(kTextures[i]), resource::Group::Graphics, resource::kTexture);
}

CLowerScreenMenu::~CLowerScreenMenu() {
    for (resource::Resource* const texture : m_textures)
        if (texture) g_shader_list->resources().give_back(texture);
    if (CDisplayObject* const made = m_composition.get()) delete_widget(*made);
}

// FIX (A), here and in on_left: without the script's widget the original reads through null.
void CLowerScreenMenu::on_entered(const WidgetEvent& event) {
    CDisplayObjectContainer::on_entered(event);
    CDisplayObject* const made = m_composition.get();
    if (event.m_phase == EventPhase::kAtWidget && made) made->set_enabled(true);
}

void CLowerScreenMenu::on_left(const WidgetEvent& event) {
    CDisplayObjectContainer::on_left(event);
    CDisplayObject* const made = m_composition.get();
    if (event.m_phase == EventPhase::kAtWidget && made) made->set_enabled(false);
}

void take_away_main_menu(ObjectRef& menu) {
    auto* const there = static_cast<CDisplayObject*>(menu.get());
    if (!there) return;
    delete_widget(*there);
    menu.clear();
    for (const char* const script : {"mainmenu_root", "msemenu_mainmenu", "msemenu"}) script::g_script_host->unload(script);
}

void make_main_menu(ObjectRef& menu, const String& previous) {
    take_away_main_menu(menu);
    auto* const made = new CLowerScreenMenu;
    NamedValues values;
    values.set(StringId("X"), 0.0f);
    values.set(StringId("Y"), 0.0f);
    values.set(StringId("Enabled"), false);
    values.set(StringId("Focusable"), false);
    values.set(StringId("FocusIdx"), -1);
    start_widget(*made, StringId("MainMenuRoot"), &values);
    menu = ObjectRef(made);
    made->m_came_from = *previous.c_str() ? CLowerScreenMenu::kFromAMode : CLowerScreenMenu::kFromNone;
    begin_main_menu(*made);
    made->set_stage(1);
    made->set_enabled(true);
    g_menus->m_root->add_first(*made);
    g_menus->set_focus(made->m_composition.get(), false);
}

}  // namespace msr::game
