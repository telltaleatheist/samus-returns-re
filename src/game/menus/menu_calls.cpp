#include "game/menus/menu_calls.h"

#include "game/menus/display_container.h"

namespace msr::game {

void redraw_later(CDisplayObject&) {}
void sort_widgets() {}
void add_to_focus_list(CDisplayObject&) {}
void take_from_focus_list(CDisplayObject&) {}
void focus_number_changed(CDisplayObject&) {}
void send_event(CDisplayObject&, EventKind) {}
Vector2 lower_screen() { return {320, 240}; }
bool holds_point(const TouchShape&, const Vector2&) { return false; }

void delete_widget(CDisplayObject& widget) {
    if (widget.m_parent) widget.m_parent->remove(widget);
    widget.take_apart();
    delete &widget;
}

}  // namespace msr::game
