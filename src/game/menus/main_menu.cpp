#include "game/menus/main_menu.h"

#include "game/menus/menu_manager.h"
#include "game/menus/menu_parts.h"
#include "game/menus/widget_requests.h"
#include "game/reflection/declare.h"
#include "game/script/script_host.h"

namespace msr::game {

constinit CClass CLowerScreenMenu::s_class = a_class<CLowerScreenMenu, CDisplayObjectContainer>("CLowerScreenMenu");
void CLowerScreenMenu::declare(Declare<CLowerScreenMenu>&) {}

CLowerScreenMenu::~CLowerScreenMenu() {
    if (auto* const made = static_cast<CDisplayObject*>(m_composition.get())) delete_widget(*made);
}

// FIX (A), here and in on_left: without the script's widget the original reads through null.
void CLowerScreenMenu::on_entered(const WidgetEvent& event) {
    CDisplayObjectContainer::on_entered(event);
    auto* const made = static_cast<CDisplayObject*>(m_composition.get());
    if (event.m_phase == EventPhase::kAtWidget && made) made->set_enabled(true);
}

void CLowerScreenMenu::on_left(const WidgetEvent& event) {
    CDisplayObjectContainer::on_left(event);
    auto* const made = static_cast<CDisplayObject*>(m_composition.get());
    if (event.m_phase == EventPhase::kAtWidget && made) made->set_enabled(false);
}

void take_away_main_menu(ObjectRef& menu) {
    auto* const there = static_cast<CDisplayObject*>(menu.get());
    if (!there) return;
    delete_widget(*there);
    menu.clear();
    for (const char* const script : {"mainmenu_root", "msemenu_mainmenu", "msemenu"}) script::g_script_host->unload(script);
}

void make_main_menu(ObjectRef& menu, const String& previous, const StringId& name, NamedValues& values) {
    take_away_main_menu(menu);
    auto* const made = new CLowerScreenMenu;
    start_widget(*made, name, &values);
    menu = ObjectRef(made);
    made->m_came_from = *previous.c_str() ? CLowerScreenMenu::kFromAMode : CLowerScreenMenu::kFromNone;
    begin_main_menu(*made);
    made->set_stage(1);
    made->set_enabled(true);
    g_menus->m_root->add_first(*made);
    g_menus->set_focus(static_cast<CDisplayObject*>(made->m_composition.get()), false);
}

}  // namespace msr::game
