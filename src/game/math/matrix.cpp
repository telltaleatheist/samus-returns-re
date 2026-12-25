#include "game/math/matrix.h"

#include "crt/arm_float.h"

namespace msr {

using crt::canonical;

Matrix product(const Matrix& a, const Matrix& b) {
    Matrix out;
    for (int row = 0; row < 4; ++row)
        for (int column = 0; column < 4; ++column) {
            float sum = a.rows[row][0] * b.rows[0][column];
            for (int i = 1; i < 4; ++i)
                sum += a.rows[row][i] * b.rows[i][column];
            out.rows[row][column] = canonical(sum);
        }
    return out;
}

Matrix scale_matrix(float x, float y, float z) { return {{{x, 0, 0, 0}, {0, y, 0, 0}, {0, 0, z, 0}, {0, 0, 0, 1}}}; }

Matrix place_and_scale(const Vector3& place, const Vector3& scale) {
    Matrix out = {{{1, 0, 0, 0}, {0, 1, 0, 0}, {-0.0f, 0, 1, 0}, {0, 0, 0, 1}}};   // what 0x001C9614 gives for no turn
    const float moved[3] = {place.x, place.y, place.z};
    for (int row = 0; row < 3; ++row) {
        out.rows[row][0] = canonical(out.rows[row][0] * scale.x);   // @ 0x001C3394
        out.rows[row][1] = canonical(out.rows[row][1] * scale.y);
        out.rows[row][2] = canonical(out.rows[row][2] * scale.z);
        out.rows[row][3] = canonical(out.rows[row][3] + moved[row]);   // @ 0x001C33C8
    }
    return out;
}

}  // namespace msr
