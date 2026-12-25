// The part of the menus' manager that says which widget has the focus. docs/menus.md, "The focus".
#include "game/menus/display_container.h"
#include "game/menus/menu_calls.h"
#include "game/menus/menu_manager.h"
#include "game/menus/widget_requests.h"

namespace msr::game {

namespace {

CDisplayObject* widget_of(const ObjectRef& ref) { return static_cast<CDisplayObject*>(ref.get()); }

ObjectRef to(CDisplayObject* widget) { return widget ? ObjectRef(widget) : ObjectRef(); }

}  // namespace

FocusNode* FocusList::find(const CDisplayObject* widget) const {
    FocusNode* node = m_first;
    while (node && node->m_widget != widget) node = node->m_next;
    return node;
}

void FocusList::add(CDisplayObject& widget) {
    if (find(&widget)) return;
    FocusNode* after = nullptr;
    if (widget.m_focus_number >= 0) {
        after = m_first;
        while (after && after->m_widget->m_focus_number >= 0 && widget.m_focus_number >= after->m_widget->m_focus_number) after = after->m_next;
    }
    FocusNode* const before = after ? after->m_before : m_last;
    FocusNode* const node = new FocusNode{&widget, after, before};
    (before ? before->m_next : m_first) = node;
    (after ? after->m_before : m_last) = node;
    ++m_count;
}

void FocusList::remove(const CDisplayObject& widget) {
    FocusNode* const node = find(&widget);
    if (!node) return;
    (node->m_before ? node->m_before->m_next : m_first) = node->m_next;
    (node->m_next ? node->m_next->m_before : m_last) = node->m_before;
    --m_count;
    delete node;
}

void add_to_focus_list(CDisplayObject& widget) { g_menus->m_focus_list.add(widget); }

void take_from_focus_list(CDisplayObject& widget) {
    MenuManager& menus = *g_menus;
    if (menus.m_focus.get() == &widget) {
        widget.on_unselected({ObjectRef(&widget), EventKind::kUnselected, false, EventPhase::kAtWidget});
        menus.m_focus = ObjectRef();
    }
    if (menus.m_focus_root.get() == &widget) menus.m_focus_root = ObjectRef();
    menus.m_focus_list.remove(widget);
}

void focus_number_changed(CDisplayObject& widget) {
    const Placement& now = widget.on_stage();
    if (!now.m_in_tree || !now.m_enabled || !widget.m_focusable) return;
    take_from_focus_list(widget);
    add_to_focus_list(widget);
}

bool MenuManager::can_have_focus(CDisplayObject* widget) const {
    if (!widget || !widget->on_stage().m_in_tree || !widget->m_focusable) return false;
    const CDisplayObject* const root = widget_of(m_focus_root);
    if (!root || root == widget) return true;
    return is_a(*root, &CDisplayObjectContainer::s_class) && widget->is_inside(static_cast<const CDisplayObjectContainer*>(root));
}

void MenuManager::set_focus(CDisplayObject* widget, bool backwards) {
    if (widget_of(m_focus) == widget) return;
    if (CDisplayObject* const old = widget_of(m_focus)) send_event(*old, EventKind::kUnselected);
    m_focus = to(can_have_focus(widget) ? widget : nullptr);
    if (CDisplayObject* const focused = widget_of(m_focus)) send_focused(*focused, backwards);
}

void MenuManager::focus_next() {
    if (m_focus_list.m_count == 0) return;
    const CDisplayObject* const focused = widget_of(m_focus);
    // FIX (A): one with the focus that isn't on the list counts as none; the original reads through null.
    const FocusNode* const from = focused ? m_focus_list.find(focused) : nullptr;
    const FocusNode* node = from && from->m_next ? from->m_next : m_focus_list.m_first;
    do {
        if (can_have_focus(node->m_widget) && node->m_widget->m_focus_number >= 0) return set_focus(node->m_widget, false);
        node = node->m_next;
        if (!node && from) node = m_focus_list.m_first;
    } while (node != from);
}

void MenuManager::set_focus_root(CDisplayObject* root) {
    if (widget_of(m_focus_root) == root) return;
    m_focus_root = to(root);
    if (!m_focus_root.get()) return focus_next();
    // It is the widget with the focus that is asked about here too, not the one under the touch.
    if (m_touched.get() && !can_have_focus(widget_of(m_focus))) {
        set_touched(nullptr, true);
        m29C = false;
    }
    if (m_focus.get() && !can_have_focus(widget_of(m_focus))) {
        set_focus(nullptr, false);
        focus_next();
    }
}

void MenuManager::set_touched(CDisplayObject* widget, bool tell) {
    if (widget_of(m_touched) == widget) return;
    if (CDisplayObject* const old = widget_of(m_touched); old && tell) send_event(*old, EventKind::kTouchUnpressed);
    m_touched = to(widget);
    if (CDisplayObject* const touched = widget_of(m_touched); touched && tell && !m_is_touching) send_event(*touched, EventKind::kTouchPressed);
}

}  // namespace msr::game
