// An event on its way: down to its widget through the parents, to the widget, and up again. docs/menus.md, "Sending an event".
#include <vector>

#include "game/menus/display_container.h"
#include "game/menus/menu_calls.h"
#include "game/menus/menu_manager.h"

namespace msr::game {

namespace {

void hand_to(const ObjectRef& widget, WidgetEvent& event, EventPhase phase) {
    event.m_phase = phase;
    if (auto* const there = static_cast<CDisplayObject*>(widget.get())) there->dispatch(event);
}

}  // namespace

// The parents are the manager's, one list for all events. So when a widget answers an event by sending another, the first one
// goes up again through the parents of the second. FIX (A): an event on its way down or up goes on over the list it was
// using, and passes over a parent that is gone; the original reads what was freed, so what it finds depends on its heap.
bool send_event(CDisplayObject& widget, EventKind kind, NamedValues* values) {
    WidgetEvent event{ObjectRef(&widget), kind, values};
    std::vector<ObjectRef>& parents = g_menus->m_event_parents;
    parents.clear();
    for (CDisplayObject* parent = widget.m_parent; parent; parent = parent->m_parent) parents.emplace_back(parent);

    const std::vector<ObjectRef> down = parents;
    for (size_t i = down.size(); i-- > 0 && !event.is_over();) hand_to(down[i], event, EventPhase::kGoingDown);
    if (!event.is_over()) hand_to(event.m_widget, event, EventPhase::kAtWidget);
    const std::vector<ObjectRef> up = parents;
    for (size_t i = 0; i < up.size() && !event.is_over(); ++i) hand_to(up[i], event, EventPhase::kGoingUp);
    return event.m_stopped;
}

void send_focused(CDisplayObject& widget, bool backwards) {
    NamedValues values;
    values.set(StringId("SelectedBackwards"), backwards);
    send_event(widget, EventKind::kSelected, &values);
}

}  // namespace msr::game
