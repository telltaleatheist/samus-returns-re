// Where a thing of a pass stands: one matrix, worked out from the place, the angles and the scale.
#pragma once
#include <cstdint>

#include "game/math/matrix.h"

namespace msr::game {

struct ObjectPlace {
    static constexpr uint32_t k3dsSize = 0x5C;

    // Each leaves it alone, and says false, when nothing is off by more than 0.001. A NaN isn't off.
    bool move_to(const Vector3& place);    // inline at 0x0057F458, 0x0057EDD4
    bool turn_to(const Vector3& angles);   // inline at 0x0057F2F4, in radians
    bool scale_to(const Vector3& scale);   // inline at 0x0057E4C4
    void take_scale(const Vector3& scale) { m_scale = scale, m_known = (m_known & ~kMatrix) | kScale; }
    bool is_like(const ObjectPlace& other) const;   // by the angles and the scale if both know them, else by the matrix. Inline at 0x001B7138
    void put_at(const Vector3& place);     // inline at 0x001D7434
    void take_angles(const Vector3& angles);   // inline at 0x001D7208
    Vector3 place() const { return {m_matrix.rows[0][3], m_matrix.rows[1][3], m_matrix.rows[2][3]}; }   // 0x001D9E7C
    const Matrix& matrix();                // @ 0x001D91D4
    // The matrix as it is; the angles are found in it when they are next asked for.
    void take_matrix(const Matrix& whole) { m_matrix = whole, m_known = (m_known | kMatrix) & ~(kAngles | kScale); }   // inline at 0x0032A964
    const Vector3& angles() {              // inline at 0x001EBFF8
        if (!(m_known & kAngles)) m_angles = angles_of(m_matrix, m_angles.z), m_known |= kAngles;
        return m_angles;
    }

    const Vector3& scale() {               // @ 0x001D9198
        if (!(m_known & kScale)) m_scale = scale_of(m_matrix), m_known |= kScale;
        return m_scale;
    }

    Matrix m_matrix = scale_matrix(1, 1, 1);   // +0x00, the place in it always counts, the rest once kMatrix is set
    Vector3 m_angles{0, 0, 0};                 // +0x40
    Vector3 m_scale{1, 1, 1};                  // +0x4C
    enum Known : uint32_t { kAngles = 1, kScale = 2, kMatrix = 4 };
    uint32_t m_known = kAngles | kScale | kMatrix;   // +0x58
};

}  // namespace msr::game
