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

// Not the sphere around both: the first is gone from the size, unless it is the larger one.
void Bounds::grow(const Vector3& center, float radius) {
    const float x = std::fabs(center.x - m_center.x) + radius, y = std::fabs(center.y - m_center.y) + radius, z = std::fabs(center.z - m_center.z) + radius;
    float by = crt::canonical(std::sqrt(x * x + y * y + z * z) - m_radius);
    if (by < 0.0f) by = 0.0f;
    for (int i = 0; i < 4; i += 2) {   // 0x005919DC
        float* const span = m14 + i;
        if (span[1] < span[0]) span[0] = span[1] = by;
        else if (by < span[0]) span[0] = by;
        else if (!(by <= span[1])) span[1] = by;
    }
    m_radius = m14[1];
    m_whole_radius = crt::to_s32(std::ceil(m_radius * 10000.0f));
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
