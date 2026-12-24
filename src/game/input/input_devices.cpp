#include "game/input/input_devices.h"

#include "game/input/input_queue.h"

namespace msr::game {

InputDevices* g_input_devices = nullptr;

void InputDevices::start() {
    m_pad.start();
}

// Left out: a call to the pad when they are turned off, which is empty in this one (0x0052339C).
void InputDevices::set_enabled(bool enabled) {
    m_enabled = enabled;
}

void connect_input_queue() {
    g_input_devices->m_record = [] { g_input_queue->record(g_input_devices->m_pad); };   // 0x0012209C
    g_input_devices->m_hand_out = [] { g_input_queue->hand_out(); };                     // 0x00121FD8
}

// The devices are given the step's length too, and neither looks at it.
void step_input(float) {
    InputDevices& devices = *g_input_devices;
    if (!devices.m_enabled)
        return;
    devices.m_pad.step();
    devices.m_touch.step();
    if (devices.m_record)
        devices.m_record();
    if (devices.m_hand_out)
        devices.m_hand_out();
}

}  // namespace msr::game
