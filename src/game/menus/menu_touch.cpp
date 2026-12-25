// The touch screen's part of a step of the menus: a touch as events for the widget under it, and dragging. docs/menus.md, "Touch".
#include "crt/arm_float.h"
#include "game/input/input_devices.h"
#include "game/menus/display_container.h"
#include "game/menus/menu_calls.h"
#include "game/menus/menu_manager.h"

namespace msr::game {

using crt::canonical;

namespace {

constexpr float kJump = 0.25f;   // a square, in parts of the stage

CDisplayObject* widget_of(const ObjectRef& ref) { return static_cast<CDisplayObject*>(ref.get()); }

// Where a widget with its middle at that point of the stage has its corner, as one of its parent's own points. @ 0x0017A758
Vector2 corner_in_parent(CDisplayObject& widget, const Vector2& point) {
    const Vector2& size = widget.on_stage().m_scale;   // the scale, whatever the size is
    const Vector2 corner{canonical(point.x - size.x * 0.5f), canonical(point.y - size.y * 0.5f)};
    return widget.m_parent ? widget.m_parent->inside(corner) : corner;
}

}  // namespace

void MenuManager::end_drag() {
    if (CDisplayObject* const dragged = widget_of(m_touched)) {
        send_event(*dragged, EventKind::kEndDragged);
        set_touched(nullptr, false);
    }
    m_is_dragging = false;
}

void MenuManager::start_drag(const Vector2& point, CDisplayObject& widget) {
    if (m_is_dragging) end_drag();
    m_touched = ObjectRef(&widget);
    send_event(widget, EventKind::kStartDragged);
    CDisplayObject* const dragged = widget_of(m_touched);
    m_is_dragging = dragged != nullptr;
    // FIX (A): an answer can delete the widget; the original then reads through null.
    if (!dragged) return;
    const Vector2 from = dragged->m_own.place_of_edge(Edge::kOrigin, Edge::kOrigin);
    const Vector2 to = corner_in_parent(*dragged, point);
    m_drag_offset = {canonical(from.x - to.x), canonical(from.y - to.y)};
}

void MenuManager::drag_to(const Vector2& point) {
    CDisplayObject* const dragged = widget_of(m_touched);
    if (!dragged || !dragged->m_can_be_dragged) {
        if (m_is_dragging) end_drag();
        return;
    }
    Vector2 place{0, 0};
    if (dragged->m_parent) {
        const Vector2 corner = corner_in_parent(*dragged, point);
        place = {canonical(corner.x + m_drag_offset.x), canonical(corner.y + m_drag_offset.y)};
        dragged->drag_to(place);
    }
    NamedValues values;
    values.set(StringId("v2ParentCenteredPositionX"), place.x);
    values.set(StringId("v2ParentCenteredPositionY"), place.y);
    // FIX (A): asked for again, as moving it could delete it; the original then makes an event for null.
    if (CDisplayObject* const moved = widget_of(m_touched)) send_event(*moved, EventKind::kUpdateDragged, &values);
}

void MenuManager::touch_at(const Vector2& point, float seconds) {
    CDisplayObject* const widget = m_root->widget_at(kStageDown, point, false, true, 0);
    if (!widget || !can_have_focus(widget)) {
        set_touched(nullptr, true);
        m_lets_go_as_click = false;
        return;
    }
    m_lets_go_as_click = true;
    if (widget_of(m_touched) == widget) {
        if (widget->m_can_be_dragged) {
            m_drag_wait -= seconds;
            if (!(m_drag_wait > 0)) start_drag(point, *widget);
        }
    } else if (m_is_touching && widget_of(m_touch_began_on) != widget) {
        set_touched(nullptr, true);
        m_lets_go_as_click = false;
    } else {
        set_touched(widget, true);
        const CDisplayObject* const touched = widget_of(m_touched);
        if (touched && touched->m_can_be_dragged) m_drag_wait = 0;
    }
    if (CDisplayObject* const touched = widget_of(m_touched)) send_event(*touched, EventKind::kTouchOver);
}

bool MenuManager::let_go() {
    bool clicked = false;
    if (CDisplayObject* const touched = widget_of(m_touched)) send_event(*touched, EventKind::kTouchUnpressed);
    if (m_is_dragging) {
        end_drag();
    } else if (CDisplayObject* const touched = widget_of(m_touched); touched && m_lets_go_as_click) {
        clicked = true;
        send_event(*touched, EventKind::kTouchClick);
        set_touched(nullptr, false);
        m_lets_go_as_click = false;
    }
    m_touch_began_on = ObjectRef();
    return clicked;
}

bool MenuManager::take_touch(float seconds) {
    const TouchDevice& touch = g_input_devices->m_touch;
    Vector2 pixels{0, 0};
    touch.position(&pixels.x, &pixels.y);
    const Vector2 point = from_pixels(kStageDown, pixels);
    bool clicked = false;
    if (!touch.is_touched()) {
        if (m_is_touching) clicked = let_go();
    } else {
        const Vector2 moved{m_touched_at.x - point.x, m_touched_at.y - point.y};
        // One that moves half the stage or more in a step is left out, and so is each after it that is as far from the last one taken.
        if (m_is_touching && moved.x * moved.x + moved.y * moved.y > kJump) return false;
        m_touched_at = point;
        if (m_touched.get() && m_is_dragging)
            drag_to(point);
        else
            touch_at(point, seconds);
        if (!m_is_touching) m_touch_began_on = m_touched;
    }
    m_is_touching = touch.is_touched();
    return clicked;
}

}  // namespace msr::game
