// The input of a step of the menus: the touch screen's (menu_touch.cpp), then the pad's messages and sticks as events for the
// widget with the focus. docs/menus.md, "Input".
#include "game/engine/game_clock.h"
#include "game/input/input_devices.h"
#include "game/menus/display_container.h"
#include "game/menus/menu_calls.h"
#include "game/menus/menu_manager.h"

namespace msr::game {

namespace {

// Stick squares: how far one is pushed, how far it was the step before when a new push counts at once.
constexpr float kPushed = 0.09f, kWasAtRest = 0.0225f, kSecondWasAtRest = 0.045f;
constexpr float kRepeatSeconds = 0.2f;
constexpr float kNearRest = 0.5625f;   // L3 counts as held only with the stick nearer than this
constexpr float kL3Seconds = 0.4f;

float square(const Vector2& v) { return v.x * v.x + v.y * v.y; }

// What a step's events go to, and which buttons and directions were answered in it.
struct PadStep {
    // Gives back whether someone stopped the event.
    bool send(EventKind kind, NamedValues* values = nullptr) {
        auto* const widget = static_cast<CDisplayObject*>(m_target.get());
        return widget && send_event(*widget, kind, values);
    }
    // With the number of the pad, when the menus listen to any.
    void send_with_pad(EventKind kind, uint32_t pad) {
        const uint32_t listens_to = g_input_devices->m_pad.m_pad;
        if (listens_to != 0xFF && listens_to != kAnyPad) {
            send(kind);
            return;
        }
        NamedValues values;
        values.set(StringId("uUserIndex"), static_cast<int32_t>(pad));
        send(kind, &values);
    }
    bool is_done() const { return m_accept_is_done || m_back_is_done; }

    void press(const InputMessage& message);
    void release(const InputMessage& message);
    void send_stick();
    void send_second_stick();

    ObjectRef m_target;
    bool m_accept_is_done = false;
    bool m_back_is_done = false;
    bool m_across_is_answered = false;
    bool m_down_is_answered = false;
    Vector2 m_direction{0, 0};   // the last one asked for, down being above 0
};

void PadStep::press(const InputMessage& message) {
    const uint64_t input = message.m_input;
    if (input == g_menus->m_accept) {
        if (m_accept_is_done) return;
        send_with_pad(EventKind::kActivated, message.m_pad);
        m_accept_is_done = m_back_is_done = true;
        return;
    }
    if (input == g_menus->m_back) {
        if (m_back_is_done) return;
        send(EventKind::kCancel);
        m_accept_is_done = m_back_is_done = true;
        return;
    }
    switch (input) {
        case kInputStart:
            if (is_done()) return;
            m_accept_is_done = true;
            send_with_pad(EventKind::kStartButton, message.m_pad);
            return;
        case kInputRight:
            if (m_across_is_answered) return;
            m_across_is_answered = send(EventKind::kGoRight);
            m_direction.x = 1;
            return;
        case kInputLeft:
            if (m_across_is_answered) return;
            m_across_is_answered = send(EventKind::kGoLeft);
            m_direction.x = -1;
            return;
        case kInputUp:
            if (m_down_is_answered) return;
            m_down_is_answered = send(EventKind::kGoUp);
            m_direction.y = -1;
            return;
        case kInputDown:
            if (m_down_is_answered) return;
            m_down_is_answered = send(EventKind::kGoDown);
            m_direction.y = 1;
            return;
        case kInputR: send(EventKind::kRButton); return;
        case kInputL: send(EventKind::kLButton); return;
        case kInputZR: send(EventKind::kRTrigger); return;
        case kInputZL: send(EventKind::kLTrigger); return;
    }
    if (is_done()) return;
    switch (input) {
        case kInputX: send(EventKind::kX); return;
        case kInputY: send(EventKind::kY); return;
        case kInputR3: send(EventKind::kR3); return;
        case kInputL3: send(EventKind::kL3); return;
        case kInputZoomIn: send(EventKind::kZoomIn); return;
        case kInputZoomOut: send(EventKind::kZoomOut); return;
        case kInputSetDefault: send(EventKind::kSetDefault); return;
    }
}

void PadStep::release(const InputMessage& message) {
    if (message.m_input != g_menus->m_accept || m_accept_is_done) return;
    send(EventKind::kActivateReleased);
    m_accept_is_done = m_back_is_done = true;
}

// Whether a stick asks for a direction now: when it is pushed from rest, and from then on every 0.2 seconds.
bool asks(const Vector2& stick, const Vector2& before, float was_at_rest, float& sent_at) {
    const float now = g_clock->m_total;
    if (!(now - sent_at > kRepeatSeconds) && square(before) > was_at_rest) return false;
    if (!(square(stick) > kPushed)) return false;
    sent_at = now;
    return true;
}

// Each direction is sent as the D-pad's and then as the stick's. Only an answer to the first counts.
void PadStep::send_stick() {
    const Vector2& stick = g_menus->m_stick;
    if (!asks(stick, g_menus->m_stick_before, kWasAtRest, g_menus->m_stick_sent_at)) return;
    m_direction = {stick.x, -stick.y};
    const auto send_both = [&](EventKind as_button, EventKind as_stick) {
        const bool answered = send(as_button);
        send(as_stick);
        return answered;
    };
    if (stick.y > 0)
        m_down_is_answered = send_both(EventKind::kGoUp, EventKind::kLeftStickUp);
    else if (stick.y < 0)
        m_down_is_answered = send_both(EventKind::kGoDown, EventKind::kLeftStickDown);
    else if (stick.x > 0)
        m_across_is_answered = send_both(EventKind::kGoRight, EventKind::kLeftStickRight);
    else if (stick.x < 0)
        m_across_is_answered = send_both(EventKind::kGoLeft, EventKind::kLeftStickLeft);
}

void PadStep::send_second_stick() {
    const Vector2& stick = g_menus->m_second_stick;
    if (!asks(stick, g_menus->m_second_stick_before, kSecondWasAtRest, g_menus->m_second_stick_sent_at)) return;
    if (stick.y > 0)
        send(EventKind::kRightStickUp);
    else if (stick.y < 0)
        send(EventKind::kRightStickDown);
    else if (stick.x > 0)
        send(EventKind::kRightStickRight);
    else if (stick.x < 0)
        send(EventKind::kRightStickLeft);
}

}  // namespace

void take_menu_input(float seconds) {
    MenuManager& menus = *g_menus;
    const bool clicked = menus.take_touch(seconds);
    if (auto* const focused = static_cast<CDisplayObject*>(menus.m_focus.get())) focused->on_input(menus.m_input);

    PadStep step;
    step.m_accept_is_done = clicked;
    step.m_target = menus.m_focus.get() ? menus.m_focus : ObjectRef(menus.m_root);
    bool l3_is_held = false;
    const uint32_t count = menus.m_input.m_count;
    for (uint32_t i = 0; i < count && step.m_target.get(); ++i) {
        const InputMessage& message = menus.m_input.m_messages[i];
        if (message.m_input == kInputStickX) menus.m_stick.x = message.m_value;
        if (message.m_input == kInputStickY) menus.m_stick.y = message.m_value;
        if (message.m_input == kInputSecondX) menus.m_second_stick.x = message.m_value;
        if (message.m_input == kInputSecondY) menus.m_second_stick.y = message.m_value;
        if (message.m_event == InputEvent::kPressed) step.press(message);
        if (message.m_event == InputEvent::kHeld && message.m_input == kInputL3) l3_is_held = true;
        if (message.m_event == InputEvent::kReleased) step.release(message);
    }

    // The original waits only a moment when the input device is called "Keyboard". This console's has an empty name.
    if (!l3_is_held || square(menus.m_stick) >= kNearRest) {
        menus.m_l3_seconds = 0;
    } else if (menus.m_l3_seconds < kL3Seconds) {
        menus.m_l3_seconds += seconds;
        if (menus.m_l3_seconds >= kL3Seconds) step.send(EventKind::kL3Hold);
    }

    if (!step.m_across_is_answered && !step.m_down_is_answered) step.send_stick();
    step.send_second_stick();

    if (step.m_across_is_answered || step.m_down_is_answered || !(square(step.m_direction) > 0)) return;
    if (menus.m_directional_focus)
        menus.focus_towards(step.m_direction);
    else if (step.m_direction.y > 0)
        menus.focus_next();
    else if (step.m_direction.y < 0)
        menus.focus_previous();
}

}  // namespace msr::game
