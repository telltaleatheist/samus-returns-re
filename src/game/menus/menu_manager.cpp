#include "game/menus/menu_manager.h"

#include "crt/arm_float.h"
#include "game/input/input_devices.h"
#include "game/input/input_queue.h"
#include "game/menus/display_container.h"
#include "game/menus/menu_calls.h"
#include "game/script/script_host.h"

namespace msr::game {

using crt::canonical;

MenuManager* g_menus;

void begin_widget(CDisplayObject& widget, const StringId& name) {
    if (widget.mE8) widget.take_apart();
    widget.mE8 = true;
    widget.m_parent = nullptr;
    widget.m_name = name;
    widget.start();
    widget.v18();
}

MenuManager::MenuManager() {
    m_input.m_inputs = 0x3F73FFB;
    m_input.m_hears_when_paused = true;
    m_input.m_deaf_steps = 1;
}

void MenuManager::start() {
    m_root = new CDisplayObjectContainer;
    begin_widget(*m_root, StringId("Root"));
    redraw_later(*m_root);
    m_root->m_own.m_in_tree = true;
    add_stage(StringId("Up"), kStageUp).set_on(true);
    add_stage(StringId("Down"), kStageDown).set_on(true);
    add_stage(StringId("LoadingUp"), kStageLoadingUp).set_on(true);
    add_stage(StringId("LoadingDn"), kStageLoadingDown).set_on(true);
    add_stage(StringId("SystemErrorMessageScene"), kStageDown).set_on(true);
    m_back = g_input_devices->m_pad.m_back;
    m_accept = g_input_devices->m_pad.m_accept;
    g_input_queue->listen(&m_input);
    screen_changed();
    script::g_script_host->load("gui/scripts/guimanager.lua", "GUIManager", true);
}

MenuStage& MenuManager::add_stage(const StringId& name, int32_t number) {
    MenuStage& added = m_stages.append(name, MenuStage());
    added.set_up(name, number);
    return added;
}

MenuStage* MenuManager::stage(const StringId& name) {
    const uint32_t at = m_stages.find(name);
    return at < m_stages.size() ? &m_stages.value(at) : nullptr;
}

MenuStage* MenuManager::stage(int32_t number) {
    for (uint32_t i = 0; i < m_stages.size(); ++i)
        if (m_stages.value(i).m_number == number) return &m_stages.value(i);
    return nullptr;
}

void MenuManager::screen_changed() {
    const MenuStage& up = *stage(kStageUp);
    m_screen_scale = {canonical(up.m_width / 400.0f), canonical(up.m_height / 240.0f)};
    if (!m_root) return;
    m_root->stage_changed();
    m_root->step(0);
    m_root->redraw();
}

}  // namespace msr::game
