#include "game/menus/display_container.h"

#include <cstring>
#include <string_view>

#include "game/menus/menu_calls.h"
#include "game/menus/widget_requests.h"
#include "game/reflection/declare.h"

namespace msr::game {

constinit CClass CDisplayObjectContainer::s_class = a_class<CDisplayObjectContainer, CDisplayObject>("CDisplayObjectContainer");

void CDisplayObjectContainer::declare(Declare<CDisplayObjectContainer>&) {}

WidgetList::~WidgetList() {
    while (WidgetNode* const node = m_first) {
        m_first = node->m_next;
        delete node;
    }
}

void WidgetList::add_last(CDisplayObject& widget) {
    WidgetNode* const node = new WidgetNode{&widget, nullptr};
    (m_count ? m_last->m_next : m_first) = node;
    m_last = node;
    ++m_count;
}

void WidgetList::add_first(CDisplayObject& widget) {
    WidgetNode* const node = new WidgetNode{&widget, m_first};
    m_first = node;
    if (!m_count) m_last = node;
    ++m_count;
}

void WidgetList::add_after(WidgetNode& before, CDisplayObject& widget) {
    before.m_next = new WidgetNode{&widget, before.m_next};
    if (m_last == &before) m_last = before.m_next;
    ++m_count;
}

WidgetNode* WidgetList::remove(const WidgetNode* wanted) {
    WidgetNode* before = nullptr;
    WidgetNode* node = m_first;
    for (; node && node != wanted; node = node->m_next) before = node;
    if (!node) return nullptr;
    WidgetNode* const next = node->m_next;
    (before ? before->m_next : m_first) = next;
    if (m_last == node) m_last = before;
    --m_count;
    delete node;
    return next;
}

CDisplayObjectContainer::~CDisplayObjectContainer() = default;

void CDisplayObjectContainer::start() {
    CDisplayObject::start();
    on_start();
    m_takes_touches_outside = false;
}

void CDisplayObjectContainer::v18() { v108(); }
void CDisplayObjectContainer::on_take_apart() { delete_children(); }
void CDisplayObjectContainer::on_start() { delete_children(); }
void CDisplayObjectContainer::v108() {}   // @ 0x004F029C
void CDisplayObjectContainer::v114() {}   // @ 0x004F0D28

void CDisplayObjectContainer::redraw() {
    CDisplayObject::redraw();
    v114();
    for (const WidgetNode* node = m_children.m_first; node; node = node->m_next) {
        node->m_widget->bring_up_to_date();
        node->m_widget->redraw();
    }
    redrawn();
}

void CDisplayObjectContainer::order_is_known() {
    CDisplayObject::order_is_known();
    for (const WidgetNode* node = m_children.m_first; node; node = node->m_next) node->m_widget->order_is_known();
}

void CDisplayObjectContainer::set_order(int32_t order, bool children_too) {
    CDisplayObject::set_order(order, children_too);
    if (!children_too) return;
    for (const WidgetNode* node = m_children.m_first; node; node = node->m_next) node->m_widget->set_order(--order, true);
}

void CDisplayObjectContainer::v3C(const void* what) {
    for (const WidgetNode* node = m_children.m_first; node; node = node->m_next) node->m_widget->v3C(what);
}

void CDisplayObjectContainer::buttons_changed() {
    for (const WidgetNode* node = m_children.m_first; node; node = node->m_next) node->m_widget->buttons_changed();
}

void CDisplayObjectContainer::stage_changed() {
    CDisplayObject::stage_changed();
    for (const WidgetNode* node = m_children.m_first; node; node = node->m_next) node->m_widget->stage_changed();
}

void CDisplayObjectContainer::take_place_in_order(int32_t& next) {
    CDisplayObject::take_place_in_order(next);
    for (const WidgetNode* node = m_children.m_first; node; node = node->m_next) node->m_widget->take_place_in_order(next);
}

void CDisplayObjectContainer::on_entered(const WidgetEvent& event) {
    CDisplayObject::on_entered(event);
    if (event.m_phase != EventPhase::kAtWidget) return;
    for (const WidgetNode* node = m_children.m_first; node; node = node->m_next)
        if (node->m_widget->m_own.m_enabled) node->m_widget->on_entered(event);
}

void CDisplayObjectContainer::on_left(const WidgetEvent& event) {
    if (event.m_phase == EventPhase::kAtWidget)
        for (const WidgetNode* node = m_children.m_first; node; node = node->m_next)
            if (node->m_widget->m_own.m_enabled) node->m_widget->on_left(event);
    CDisplayObject::on_left(event);
}

void CDisplayObjectContainer::set_state(const String& name, bool children_too, bool anew) {
    CDisplayObject::set_state(name, children_too, anew);
    if (!children_too) return;
    for (const WidgetNode* node = m_children.m_first; node; node = node->m_next) node->m_widget->set_state(name, true, anew);
}

CDisplayObject* CDisplayObjectContainer::widget_at(int32_t stage, const Vector2& point, bool any, bool last, uint32_t passed_on) {
    if (!m_own.m_enabled || !(m_takes_touches_outside || holds(point))) return nullptr;
    CDisplayObject* found = nullptr;
    for (const WidgetNode* node = m_children.m_first; node && (last || !found); node = node->m_next)
        if (CDisplayObject* const widget = node->m_widget->widget_at(stage, point, any, last, passed_on)) found = widget;
    return found ? found : CDisplayObject::widget_at(stage, point, any, last, passed_on);
}

void CDisplayObjectContainer::delete_children() {
    while (m_children.m_count) delete_widget(*m_children.m_first->m_widget);
}

// Deleting one at once takes it out of the list too, and then this ends: only the first of them goes. Those whose deletion
// the manager puts off are taken out here, one after another.
void CDisplayObjectContainer::delete_children_but(const String& beginning) {
    const WidgetNode* node = m_children.m_first;
    while (node) {
        if (std::strncmp(node->m_widget->m_name.c_str(), beginning.c_str(), size_t(beginning.length())) == 0) {
            node = node->m_next;
            continue;
        }
        delete_widget(*node->m_widget);
        node = m_children.remove(node);
    }
}

bool CDisplayObjectContainer::add(CDisplayObject& widget) {
    if (child(widget.m_name)) return false;
    widget.set_parent(this);
    m_children.add_last(widget);
    needs_redraw();
    sort_widgets();
    return true;
}

bool CDisplayObjectContainer::add_first(CDisplayObject& widget) {
    if (child(widget.m_name)) return false;
    widget.set_parent(this);
    m_children.add_first(widget);
    needs_redraw();
    sort_widgets();
    return true;
}

// With a place that isn't in the list, the widget gets its parent and the list doesn't get the widget.
bool CDisplayObjectContainer::add_before(CDisplayObject& widget, const WidgetNode* before) {
    if (child(widget.m_name)) return false;
    widget.set_parent(this);
    WidgetNode* previous = nullptr;
    WidgetNode* node = m_children.m_first;
    for (; node && node != before; node = node->m_next) previous = node;
    if (node && previous) m_children.add_after(*previous, widget);
    if (node && !previous) m_children.add_first(widget);
    needs_redraw();
    sort_widgets();
    return true;
}

void CDisplayObjectContainer::remove(CDisplayObject& widget) {
    const WidgetNode* node = m_children.m_first;
    while (node && node->m_widget != &widget) node = node->m_next;
    m_children.remove(node);
}

CDisplayObject* CDisplayObjectContainer::child(const StringId& name) const {
    for (const WidgetNode* node = m_children.m_first; node; node = node->m_next)
        if (node->m_widget->m_name == name) return node->m_widget;
    return nullptr;
}

CDisplayObject* CDisplayObjectContainer::child(uint32_t name_hash) const {
    for (const WidgetNode* node = m_children.m_first; node; node = node->m_next)
        if (node->m_widget->m_name.hash() == name_hash) return node->m_widget;
    return nullptr;
}

CDisplayObject* CDisplayObjectContainer::find(const String& path) {
    CDisplayObject* at = this;
    std::string_view rest = path.c_str();   // FIX (A): a string without text is an empty path
    while (at && !rest.empty()) {
        if (!is_a(*at, &s_class)) return nullptr;
        const std::string_view name = rest.substr(0, rest.find('.'));
        at = static_cast<CDisplayObjectContainer*>(at)->child(StringId(name, name_hash(name)));
        rest.remove_prefix(name.size() < rest.size() ? name.size() + 1 : name.size());
    }
    return at;
}

}  // namespace msr::game
