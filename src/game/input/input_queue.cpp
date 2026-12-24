#include "game/input/input_queue.h"

#include <algorithm>

#include "game/engine/frame_steps.h"
#include "game/engine/game_clock.h"
#include "game/engine/game_object.h"

namespace msr::game {

InputQueue* g_input_queue = nullptr;

namespace {

constexpr unsigned kRecordedInputs = 30;
constexpr float kPushed = 0x1.47ae14p-7f;   // 0.01, at 0x001362CC

bool anything_happened(const InputQueue::Record& r) {
    return r.m_held || r.m_released || r.m_pressed ||
           std::any_of(r.m_values, r.m_values + kRecordedInputs, [](float v) { return v > kPushed || v < -kPushed; });
}

}  // namespace

// While the free camera has the controls, a message takes the place of an older one about the same input.
void InputListener::take(const InputMessage& message) {
    if (m_count >= kMostMessages)
        return;
    if (free_camera_stops_time()) {
        for (uint32_t i = 0; i < m_count;) {
            const InputMessage& old = m_messages[i];
            const bool ends = old.m_event == InputEvent::kReleased, now_ends = message.m_event == InputEvent::kReleased;
            if (old.m_input == message.m_input && (old.m_event == message.m_event || ends != now_ends))
                m_messages[i] = m_messages[--m_count];
            else
                ++i;
        }
    }
    m_messages[m_count++] = message;
}

void InputQueue::listen(InputListener* listener) {
    if (!listener || std::find(m_listeners.begin(), m_listeners.end(), listener) != m_listeners.end())
        return;
    listener->m_deaf_steps = std::max(listener->m_deaf_steps, 1);   // a press that opened it isn't its own
    m_listeners.push_back(listener);
}

void InputQueue::stop_listening(InputListener* listener, bool forget) {
    if (!listener)
        return;
    std::erase(m_listeners, listener);
    if (forget)
        listener->m_count = 0;
}

void InputQueue::add_record(const PadDevice& pad, uint32_t which) {
    if (!pad.pad_is_connected(which))
        return;
    Record& r = m_records[m_count];
    r = {.m_pad = which};
    for (unsigned i = 0; i < kRecordedInputs; ++i) {
        const uint32_t input = 1u << i;
        r.m_held |= pad.is_held(input) ? input : 0;
        r.m_pressed |= pad.was_pressed(input) ? input : 0;
        r.m_released |= pad.was_released(input) ? input : 0;
        r.m_values[i] = pad.value(input);
    }
    ++m_count;
}

void InputQueue::record(const PadDevice& pad) {
    if (!m_enabled || m_count >= kMostRecords)
        return;
    if (pad.m_pad == kAnyPad || pad.m_pad == 0xFF) {
        for (uint32_t i = 0; i < pad.pad_count(); ++i)
            add_record(pad, i);
    } else if (pad.m_pad < pad.pad_count()) {
        add_record(pad, pad.m_pad);
    }
}

void InputQueue::hand_out() {
    if (!m_enabled)
        return;
    const bool paused = game_is_paused() && !free_camera_stops_time();
    const float now = g_clock->m_total;
    bool happened = false;
    for (uint32_t at = 0; at < m_count; ++at) {
        const Record& r = m_records[at];
        happened = happened || anything_happened(r);
        for (InputListener* listener : m_listeners) {
            if (!listener->m_hears_when_paused && paused) {
                if (!m_was_paused)
                    listener->take({kInputPaused, InputEvent::kPressed, now, 0.0f, r.m_pad});
                continue;
            }
            if (listener->m_deaf_steps > 0)
                continue;
            for (unsigned i = 0; i < kRecordedInputs; ++i) {
                const uint32_t input = 1u << i;
                if (!(listener->m_inputs & input))
                    continue;
                if (r.m_pressed & input)
                    listener->take({input, InputEvent::kPressed, now, r.m_values[i], r.m_pad});
                if (r.m_held & input)
                    listener->take({input, InputEvent::kHeld, now, r.m_values[i], r.m_pad});
                if (r.m_released & input)
                    listener->take({input, InputEvent::kReleased, now, r.m_values[i], r.m_pad});
            }
        }
    }
    m_was_paused = paused;
    for (InputListener* listener : m_listeners)
        listener->m_deaf_steps = std::max(listener->m_deaf_steps - 1, 0);
    m_count = 0;
    if (!happened)
        nothing_was_pressed();
}

}  // namespace msr::game
