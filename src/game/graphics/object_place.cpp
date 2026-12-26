#include "game/graphics/object_place.h"

#include <cstring>

#include "crt/arm_float.h"

namespace msr::game {

using crt::canonical;

namespace {

constexpr float kOff = 0.001f;   // at 0x006C85A0

bool is_off(float kept, float given) { return canonical(kept - kOff) > given || canonical(kept + kOff) < given; }

bool is_off(const Vector3& kept, const Vector3& given) {
    return is_off(kept.x, given.x) || is_off(kept.y, given.y) || is_off(kept.z, given.z);
}

}  // namespace

bool ObjectPlace::move_to(const Vector3& place) {
    if (!is_off(this->place(), place)) return false;
    put_at(place);
    return true;
}

bool ObjectPlace::is_like(const ObjectPlace& other) const {
    if (is_off(place(), other.place())) return false;
    constexpr uint32_t kBoth = kAngles | kScale;
    if ((m_known & other.m_known & kBoth) == kBoth && !is_off(m_angles, other.m_angles) && !is_off(m_scale, other.m_scale)) return true;
    return (m_known & kMatrix) == (other.m_known & kMatrix) && std::memcmp(&m_matrix, &other.m_matrix, sizeof(Matrix)) == 0;
}

void ObjectPlace::put_at(const Vector3& place) {
    float(&rows)[4][4] = m_matrix.rows;
    rows[0][3] = place.x;
    rows[1][3] = place.y;
    rows[2][3] = place.z;
}

bool ObjectPlace::turn_to(const Vector3& angles) {
    if (!is_off(this->angles(), angles)) return false;
    take_angles(angles);
    return true;
}

void ObjectPlace::take_angles(const Vector3& angles) {
    if (!(m_known & kScale) && m_known & kMatrix) {      // or the scale would be lost with the matrix
        m_scale = scale_of(m_matrix);
        m_known |= kScale;
    }
    m_angles = angles;
    m_known = (m_known & ~kMatrix) | kAngles;
}

void ObjectPlace::take_scale(const Vector3& scale) {
    if (m_known & kMatrix) angles();                     // or they would be lost with the matrix
    m_scale = scale;
    m_known = (m_known & ~kMatrix) | kScale;
}

bool ObjectPlace::scale_to(const Vector3& scale) {
    if (!is_off(this->scale(), scale)) return false;
    take_scale(scale);
    return true;
}

const Matrix& ObjectPlace::matrix() {
    if (!(m_known & kMatrix)) {
        const float(&rows)[4][4] = m_matrix.rows;
        m_matrix = place_turn_and_scale({rows[0][3], rows[1][3], rows[2][3]}, m_angles, m_scale);
        m_known |= kMatrix;
    }
    return m_matrix;
}

}  // namespace msr::game
