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

void Bounds::scale(float by) {
    m14[1] = m14[3];
    const float middle = (m14[0] + m14[3]) * 0.5f;
    if (m14[0] <= m14[3]) {
        m14[1] = middle + (m14[3] - middle) * by;
        m14[0] = middle + (m14[0] - middle) * by;
    }
    m_radius = m14[1];
    m_whole_radius = crt::to_s32(std::ceil(m_radius * 10000.0f));
    m_has_none = m_whole_radius == 0;
}

void Span::take(float x) {
    if (!(least <= most)) least = most = x;
    else if (least > x) least = x;
    else if (most < x) most = x;
}

void PointBox::take(const Vector3& point) {
    x.take(point.x);
    y.take(point.y);
    z.take(point.z);
}

Vector3 PointBox::middle() const {
    const auto of = [](const Span& span) { return crt::canonical((span.least + span.most) * 0.5f); };
    return {of(x), of(y), of(z)};
}

}  // namespace msr::game
