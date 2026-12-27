#include "game/menus/menu_manager.h"

#include "crt/arm_float.h"
#include "game/base/sort.h"
#include "game/engine/game_object.h"
#include "game/input/input_devices.h"
#include "game/input/input_queue.h"
#include "game/menus/display_container.h"
#include "game/menus/menu_calls.h"
#include "game/menus/menu_parts.h"
#include "game/menus/widget_requests.h"
#include "game/reflection/class_table.h"
#include "game/script/script_host.h"

namespace msr::game {

using crt::canonical;

MenuManager* g_menus;

void redraw_later(CDisplayObject& widget) {
    g_menus->m_to_redraw.append(&widget);
    widget.m_is_on_redraw_list = true;
}

void sort_widgets() { g_menus->m_order_is_old = true; }

std::optional<int32_t> stage_called(const StringId& name) {
    const MenuStage* const stage = g_menus->stage(name);
    return stage ? std::optional<int32_t>(stage->m_number) : std::nullopt;
}

const char* stage_name(int32_t number) {
    const MenuStage* const stage = g_menus->stage(number);
    return stage ? stage->m_name.c_str() : nullptr;
}

void picture_goes(const SpriteItem& item) {
    if (g_menus->m_root) g_menus->m_root->v3C(&item);   // none before start()
}

SpriteSheets& sprite_sheets() { return g_menus->m_sheets; }

void delete_widget(CDisplayObject& widget) {
    if (g_menus->m_is_redrawing && widget.m_is_on_redraw_list) {
        g_menus->m_to_delete.append(ObjectRef(&widget));
        return;
    }
    if (widget.m_parent) widget.m_parent->remove(widget);
    widget.take_apart();
    if (widget.m_is_on_redraw_list) g_menus->take_off_redraw_list(widget);
    delete &widget;
}

void start_widget(CDisplayObject& widget, const StringId& name, NamedValues* values) {
    widget.set_up(name, values);
    if (!widget.m_is_on_redraw_list &&
        (widget.mF0 || widget.m_needs_redraw || (widget.on_stage().m_enabled && widget.has_effect_going())))
        redraw_later(widget);
}

CDisplayObject* MenuManager::make_widget(const StringId& name, const String& class_name, NamedValues* properties) {
    const CClass* const type = class_table().find(class_name);
    CTypedObject* const made = type && type->code->create ? type->code->create() : nullptr;
    // FIX (A): when the class makes nothing, or something that is no widget, the original goes on with none and reads through null.
    if (!made) return nullptr;
    if (!is_a(*made, &CDisplayObject::s_class)) {
        delete made;
        return nullptr;
    }
    CDisplayObject& widget = *static_cast<CDisplayObject*>(made);
    start_widget(widget, name, properties);
    return &widget;
}

MenuManager::MenuManager(SymbolTables::ReadFile read) : m_symbols(std::move(read)) {
    m_input.m_inputs = 0x3F73FFB;
    m_input.m_hears_when_paused = true;
    m_input.m_deaf_steps = 1;
}

void MenuManager::start() {
    m_root = new CDisplayObjectContainer;
    m_root->set_up(StringId("Root"), nullptr);
    redraw_later(*m_root);
    m_root->m_own.m_in_tree = true;
    add_stage(StringId("Up"), kStageUp).set_on(true);
    add_stage(StringId("Down"), kStageDown).set_on(true);
    add_stage(StringId("LoadingUp"), kStageLoadingUp).set_on(true);
    add_stage(StringId("LoadingDn"), kStageLoadingDown).set_on(true);
    add_stage(StringId("SystemErrorMessageScene"), kStageDown).set_on(true);
    m_focus = ObjectRef();
    m_touched_at = {0, 0};
    m_is_touching = m_lets_go_as_click = false;
    m_back = g_input_devices->m_pad.m_back;
    m_accept = g_input_devices->m_pad.m_accept;
    g_input_queue->listen(&m_input);
    screen_changed();
    script::g_script_host->load("gui/scripts/guimanager.lua", "GUIManager", true);
}

// The original also tells the scripts when another kind of pad is used, which can't happen: this one has an empty name.
void MenuManager::step(float seconds) {
    if (g_game->m_speed > 0) seconds = canonical(seconds / g_game->m_speed);
    m_stick = m_second_stick = {0, 0};
    if (!m_drops_input &&
        (pauses_game() || (!m_hears_nothing && !save_is_going_on() && !*g_game->m_mode_asked_for.c_str())))
        take_menu_input(seconds);
    m_stick_before = m_stick;
    m_second_stick_before = m_second_stick;
    m_drops_input = false;
    m_input.m_count = 0;
    m_bindings.step(seconds);
    if (!m_focus.get()) focus_next();
    if (m_order_is_old) {
        int32_t next = 0;
        m_root->take_place_in_order(next);
        m_order_is_old = false;
    }
    redraw(seconds);
}

void MenuManager::redraw(float seconds) {
    const auto place = [](const CDisplayObject* w) { return w->m_order == INT32_MAX ? w->m_order_in_tree : w->m_order; };
    List<CDisplayObject*> done(0x400);   // docs/fixes.md
    m_is_redrawing = true;
    uint32_t next = 0;
    do {
        for (CDisplayObject* const widget : m_to_redraw) m_redrawing.append(widget);
        m_to_redraw.clear();
        sort(m_redrawing.begin() + next, m_redrawing.end(), [&](const CDisplayObject* a, const CDisplayObject* b) { return place(a) > place(b); });
        for (const uint32_t count = m_redrawing.size(); next < count; ++next) {
            CDisplayObject* const widget = m_redrawing[next];
            widget->step(seconds);
            if (widget->mF0 || widget->m_needs_redraw) continue;
            if (widget->on_stage().m_enabled && widget->has_effect_going()) continue;
            if (widget->m_is_on_redraw_list && m_to_redraw.find(widget) == m_to_redraw.end()) done.append(widget);
        }
        next = m_redrawing.size();
    } while (!m_to_redraw.empty());
    m_is_redrawing = false;
    for (CDisplayObject* const widget : done) take_off_redraw_list(*widget);
    for (uint32_t i = 0; i < m_to_delete.size(); ++i)
        if (CTypedObject* const widget = m_to_delete[i].get()) delete_widget(static_cast<CDisplayObject&>(*widget));
    m_to_delete.clear();
}

void MenuManager::take_off_redraw_list(CDisplayObject& widget) {
    List<CDisplayObject*>& list = m_to_redraw.find(&widget) == m_to_redraw.end() ? m_redrawing : m_to_redraw;
    list.remove(&widget);
    widget.m_is_on_redraw_list = false;
}

void MenuManager::drop_input() {
    m_input.m_count = 0;
    m_drops_input = true;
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
    bring_up_to_date(true);
}

void MenuManager::buttons_changed() {
    if (m_root) m_root->buttons_changed();
}

void MenuManager::bring_up_to_date(bool anew) {
    if (!m_root) return;
    if (anew) m_root->stage_changed();
    m_root->step(0);
    m_root->redraw();
}

}  // namespace msr::game
