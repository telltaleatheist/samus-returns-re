#include "game/graphics/bounds.h"

#include <cmath>

#include "crt/arm_float.h"

namespace msr::game {

void Bounds::set_center(const Vector3& center) {
    m_center = center;
    m_whole_center[0] = crt::to_s32(center.x * 10.0f);
    m_whole_center[1] = crt::to_s32(center.y * 10.0f);
    m_whole_center[2] = crt::to_s32(center.z * 10.0f);
}

void Bounds::set_radius(float radius) {
    if (!(radius >= 0.0f)) return;
    m_radius = m14[1] = m14[3] = radius;
    m_whole_radius = crt::to_s32(std::ceil(radius * 10000.0f));   // 0x001ED6F4
    m_has_none = m_whole_radius == 0;
}

}  // namespace msr::game
