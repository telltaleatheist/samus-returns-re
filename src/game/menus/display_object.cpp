#include "game/menus/display_object.h"

#include <cmath>
#include <utility>

#include "crt/arm_float.h"
#include "game/menus/display_container.h"
#include "game/menus/menu_calls.h"
#include "game/menus/widget_requests.h"
#include "game/reflection/declare.h"

namespace msr::game {

using crt::canonical;

constinit CClass CDisplayObject::s_class = a_class<CDisplayObject, CTypedObject>("CDisplayObject");

void CDisplayObject::declare(Declare<CDisplayObject>&) {}

// Its effects are deleted by take_apart(); one that wasn't taken apart leaves them.
CDisplayObject::~CDisplayObject() = default;

void CDisplayObject::start() {
    m_own.m_enabled = true;
    m_own.m_scale = {1, 1};
    m_own.m_angle = 0;
    m_own.m_color = {};
    m_focusable = false;
    m_focus_number = 0;
    m_autosize = false;
    m_order_is_new = true;
    m_order_in_tree = 0;
    m_order = INT32_MAX;
    m_changes = kAllChanged;
}

void CDisplayObject::v18() {}             // @ 0x004A6D5C
void CDisplayObject::on_take_apart() {}   // @ 0x004A630C
void CDisplayObject::v20() {}             // @ 0x004A6064
void CDisplayObject::v24() {}             // @ 0x004A8020
void CDisplayObject::v3C(const void*) {}     // @ 0x004A8230
void CDisplayObject::fit_size() {}             // @ 0x004A6378

void CDisplayObject::step(float seconds) {
    if (on_stage().m_enabled)
        for (uint32_t i = 0; i < m_effect_count; ++i) effect_at(i)->step(seconds);
    if (m_needs_redraw) redraw();
    if (m_order_is_new) order_is_known();
}

void CDisplayObject::redraw() {
    on_stage();
    m_needs_redraw = false;
}

void CDisplayObject::order_is_known() { m_order_is_new = false; }

void CDisplayObject::set_order(int32_t order, bool) {
    m_order = order;
    m_order_is_new = true;
    sort_widgets();
}

// The stage it is worked out to be on stays the old one until something else puts it out of date.
void CDisplayObject::stage_changed() {
    m_changes = kAllChanged;
    needs_redraw();
}

void CDisplayObject::redrawn() {
    m_needs_redraw = false;
    m_changes = 0;
}

void CDisplayObject::take_place_in_order(int32_t& next) {
    m_order_in_tree = next--;
    m_order_is_new = true;
}

void CDisplayObject::dispatch(WidgetEvent& event) {
    if (!event.m_stopped) {
        switch (event.m_kind) {
            case EventKind::kEntered: on_entered(event); break;
            case EventKind::kLeft: on_left(event); break;
            case EventKind::kSelected: on_selected(event); break;
            case EventKind::kUnselected: on_unselected(event); break;
            case EventKind::kGoLeft: on_go_left(event); break;
            case EventKind::kGoRight: on_go_right(event); break;
            case EventKind::kGoUp: on_go_up(event); break;
            case EventKind::kGoDown: on_go_down(event); break;
            case EventKind::kLeftStickLeft: on_left_stick_left(event); break;
            case EventKind::kLeftStickRight: on_left_stick_right(event); break;
            case EventKind::kLeftStickUp: on_left_stick_up(event); break;
            case EventKind::kLeftStickDown: on_left_stick_down(event); break;
            case EventKind::kActivated: on_activated(event); break;
            case EventKind::kCancel: on_cancel(event); break;
            case EventKind::kRButton: on_r_button(event); break;
            case EventKind::kLButton: on_l_button(event); break;
            case EventKind::kRTrigger: on_r_trigger(event); break;
            case EventKind::kLTrigger: on_l_trigger(event); break;
            case EventKind::kX: on_x(event); break;
            case EventKind::kY: on_y(event); break;
            case EventKind::kTouchPressed: on_touch_pressed(event); break;
            case EventKind::kTouchUnpressed: on_touch_unpressed(event); break;
            case EventKind::kTouchClick: on_touch_click(event); break;
            case EventKind::kStartDragged: on_start_dragged(event); break;
            case EventKind::kEndDragged: on_end_dragged(event); break;
            case EventKind::kUpdateDragged: on_update_dragged(event); break;
            case EventKind::kStartButton: on_start_button(event); break;
            case EventKind::kActivateReleased: on_activate_released(event); break;
            default: break;   // these go to the handlers alone
        }
    }
    m_handlers.run(event);
}

void CDisplayObject::add_handler(EventKind kind, std::unique_ptr<EventHandler> handler, std::unique_ptr<EventCondition> condition,
                                 uint32_t phases) {
    m_handlers.add(kind, std::move(handler), std::move(condition), phases);
}

void CDisplayObject::on_selected(const WidgetEvent& event) {
    if (event.m_phase == EventPhase::kAtWidget) set_state(String("Selected"), false, false);
}

void CDisplayObject::on_unselected(const WidgetEvent& event) {
    if (event.m_phase == EventPhase::kAtWidget) set_state(String("Unselected"), false, false);
}

void CDisplayObject::set_state(const String&, bool, bool) {}

void CDisplayObject::on_entered(const WidgetEvent& event) {
    if (event.m_phase != EventPhase::kAtWidget) return;
    changed(kEnabledChanged);
    if (m_focusable) add_to_focus_list(*this);
}

void CDisplayObject::on_left(const WidgetEvent& event) {
    if (event.m_phase != EventPhase::kAtWidget) return;
    changed(kEnabledChanged);
    if (m_focusable) take_from_focus_list(*this);
}

// Two quirks: a parent's scale moves the box but doesn't make it larger, and the box doesn't turn with the widget (the
// original turns the point back by the widget's angle, 0x004A6414, and then compares the one it had before).
bool CDisplayObject::set_touch_shape(uint32_t name) {
    m_touch_shape = touch_shape(name);
    return m_touch_shape != nullptr;
}

bool CDisplayObject::holds(const Vector2& point) {
    const Vector2 origin = on_stage().origin_in({1, 1});
    const Vector2 at{canonical(point.x - origin.x), canonical(point.y - origin.y)};
    if (m_touch_shape) return holds_point(*m_touch_shape, at);
    return at.x >= 0.0f && at.x <= m_own.m_size.x * m_own.m_scale.x && at.y >= 0.0f && at.y <= m_own.m_size.y * m_own.m_scale.y;
}

CDisplayObject* CDisplayObject::widget_at(int32_t stage, const Vector2& point, bool any, bool, uint32_t) {
    if (!m_own.m_enabled || on_stage().m_stage != stage || !holds(point)) return nullptr;
    return any || m_can_be_dragged || m_focusable ? this : nullptr;
}

bool CDisplayObject::is_on_and_in_tree() { return on_stage().m_enabled && m_worked_out.m_in_tree; }

void CDisplayObject::set_enabled(bool enabled) {
    if (m_own.m_enabled == enabled) return;
    const bool before = is_on_and_in_tree();
    m_own.m_enabled = enabled;
    changed(kEnabledChanged);
    const bool after = is_on_and_in_tree();
    if (after != before) send_event(*this, after ? EventKind::kEntered : EventKind::kLeft);
}

void CDisplayObject::set_visible(bool visible) {
    if (m_own.m_visible == visible) return;
    m_own.m_visible = visible;
    changed(kVisibleChanged);
}

void CDisplayObject::set_autosize(bool autosize) {
    if (m_autosize == autosize) return;
    m_autosize = autosize;
    changed(kSizeChanged);
}

void CDisplayObject::set_position(const Vector2& position, Edge across, Edge down) {
    Placement& own = m_own;
    if (own.m_across == across && own.m_down == down && position.x - own.m_position.x == 0.0f && position.y - own.m_position.y == 0.0f)
        return;
    own.m_position = position;
    own.m_across = across;
    own.m_down = down;
    changed(kPlaceChanged);
}

void CDisplayObject::set_size(const Vector2& size) {
    if (size.x - m_own.m_size.x == 0.0f && size.y - m_own.m_size.y == 0.0f) return;
    m_own.m_size = size;
    changed(kSizeChanged);
}

void CDisplayObject::set_scale(const Vector2& scale) {
    if (scale.x - m_own.m_scale.x == 0.0f && scale.y - m_own.m_scale.y == 0.0f) return;
    m_own.m_scale = scale;
    changed(kScaleChanged);
}

void CDisplayObject::set_color(const Color& color) {
    const auto close = [](float a, float b) { return std::fabs(a - b) < 0.001f; };
    const Color& own = m_own.m_color;
    if (close(own.r, color.r) && close(own.g, color.g) && close(own.b, color.b) && close(own.a, color.a)) return;
    m_own.m_color = color;
    changed(kColorChanged);
}

void CDisplayObject::set_stage(int32_t stage) {
    if (m_own.m_stage == stage) return;
    m_own.m_stage = stage;
    stage_changed();
}

void CDisplayObject::set_focusable(bool focusable) {
    if (m_focusable == focusable) return;
    const bool there = is_on_and_in_tree();
    m_focusable = focusable;
    if (!there) return;
    if (focusable)
        add_to_focus_list(*this);
    else
        take_from_focus_list(*this);
}

void CDisplayObject::set_focus_number(int32_t number) {
    if (m_focus_number == number) return;
    m_focus_number = number;
    focus_number_changed(*this);
}

const Placement& CDisplayObject::on_stage() {
    if (m_out_of_date) bring_up_to_date();
    return m_worked_out;
}

Vector2 CDisplayObject::inside(const Vector2& point) {
    const Placement& now = on_stage();
    return {canonical(canonical(point.x - now.m_position.x) / now.m_scale.x),
            canonical(canonical(point.y - now.m_position.y) / now.m_scale.y)};
}

Vector2 CDisplayObject::size_inside(const Vector2& size) {
    const Vector2& scale = on_stage().m_scale;
    return {canonical(size.x / scale.x), canonical(size.y / scale.y)};
}

Vector2 CDisplayObject::size_inside_parent(const Vector2& size) { return m_parent ? m_parent->size_inside(size) : size; }

void CDisplayObject::set_parent(CDisplayObjectContainer* parent) {
    if (m_parent == parent) return;
    if (m_parent) {
        if (on_stage().m_enabled) send_event(*this, EventKind::kLeft);
        m_parent->remove(*this);
    }
    m_parent = parent;
    changed(kAllChanged);
    bring_up_to_date();
    if (is_on_and_in_tree()) send_event(*this, EventKind::kEntered);
    v24();
}

bool CDisplayObject::has_effect_going() {
    for (uint32_t i = 0; i < m_effect_count; ++i)
        if (!effect_at(i)->is_over()) return true;
    return false;
}

bool CDisplayObject::is_inside(const CDisplayObjectContainer* container) const {
    const CDisplayObjectContainer* above = m_parent;
    while (above && above != container) above = above->m_parent;
    return above != nullptr;
}

void CDisplayObject::take_apart() {
    on_take_apart();
    if (m_focusable) take_from_focus_list(*this);
    for (uint32_t i = 0; i < m_effect_count; ++i) delete effect_at(i);
    m_effect_count = 0;
    m_is_set_up = false;
    v20();
}

void CDisplayObject::needs_redraw() {
    if (m_needs_redraw) return;
    m_needs_redraw = true;
    if (!m_is_on_redraw_list) redraw_later(*this);
}

void CDisplayObject::changed(uint32_t changes) {
    needs_redraw();
    m_out_of_date = true;
    m_changes |= changes;
}

// A parent's changes are the widget's too, all but a change of its size. Its place is worked out anew when the parent was
// turned or scaled, or when the widget itself was and it doesn't count from its origin.
void CDisplayObject::bring_up_to_date() {
    if (!m_parent) {
        m_worked_out = m_own;
    } else {
        const uint32_t parent_changes = m_parent->m_changes;
        uint32_t changes = parent_changes & ~uint32_t{kSizeChanged};
        if (parent_changes & (kAngleChanged | kScaleChanged) ||
            (m_changes & (kAngleChanged | kSizeChanged | kScaleChanged) && (m_own.m_across != Edge::kOrigin || m_own.m_down != Edge::kOrigin)))
            changes |= kPlaceChanged;
        m_changes |= changes;
        combine(m_parent->on_stage(), m_worked_out, m_own, parent_changes, m_changes);
    }
    m_out_of_date = false;
}

}  // namespace msr::game
