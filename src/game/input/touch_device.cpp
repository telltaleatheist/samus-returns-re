#include "game/input/touch_device.h"

#include "game/input/input_source.h"

namespace msr::game {

void TouchDevice::step() {
    m_last_x = m_x;
    m_last_y = m_y;
    m_last_down = m_down;
    TouchSample sample;
    if (g_input_source->newest_touch(&sample)) {
        m_x = sample.x;
        m_y = sample.y;
        m_down = sample.down;
    }
    if (g_input_source->is_withheld()) {   // 0x00426CBC
        m_x = m_y = 0;
        m_down = 0;
    }
    if (m_last_down) {
        constexpr float kNew = 0x1.999998p-3f, kOld = 0x1.99999ap-1f;   // 0.2 and 0.8, at 0x005232A0
        const auto from = [](float edge, uint16_t at) { return edge - static_cast<float>(at); };
        m_drag_x = (from(240.0f, m_x) - from(240.0f, m_last_x)) * kNew + m_drag_x * kOld;
        m_drag_y = (from(320.0f, m_y) - from(320.0f, m_last_y)) * kNew + m_drag_y * kOld;
    } else {
        m_drag_x = m_drag_y = 0.0f;
    }
}

void TouchDevice::position(float* x, float* y) const {
    if (!is_touched())
        return;
    *x = m_x;
    *y = m_y;
}

}  // namespace msr::game
