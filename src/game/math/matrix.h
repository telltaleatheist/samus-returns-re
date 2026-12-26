// Four rows of four floats. A place is in the last column, as the vertex programs take it.
#pragma once
#include <cstdint>

#include "game/math/vector3.h"

namespace msr {

struct Matrix {
    float rows[4][4];   // +0x00
};

Matrix product(const Matrix& a, const Matrix& b);              // @ 0x001DD414
Matrix inverse(const Matrix& of);                               // @ 0x00204F44, and inline in 0x001E601C; the same again when there is none
Vector3 placed(const Matrix& by, const Vector3& point);        // @ 0x001ECA64, divided by the fourth number
Vector3 turned(const Matrix& by, const Vector3& direction);    // @ 0x001EC99C, not moved
// @ 0x0016DA54
constexpr Matrix scale_matrix(float x, float y, float z) { return {{{x, 0, 0, 0}, {0, y, 0, 0}, {0, 0, z, 0}, {0, 0, 0, 1}}}; }
Matrix turn_matrix(const Vector3& turns);                      // @ 0x001C9614, about x, then y, then z; 256 is once round
Matrix look_at(const Vector3& eye, const Vector3& target, const Vector3& up);   // @ 0x00190C90, what a camera there sees by
// Which of a matrix's columns points somewhere, from it or away. Any other number is none.
enum Axis : uint16_t { kAxisX = 1, kAxisY, kAxisZ, kAxisNegX, kAxisNegY, kAxisNegZ };
// The turn after which the axis `look` points from the eye to the target, and `up` up as far as it can. Not every pair keeps what
// the axes' names say, and without a `look` it is all 0; where the two places are one, nothing is turned. @ 0x00521EC0
Matrix look_matrix(const Vector3& eye, const Vector3& target, uint32_t look, uint32_t up);
Matrix place_and_scale(const Vector3& place, const Vector3& scale);   // 0x001E49E4 without a turn
Matrix turn_about_z(float angle);         // @ 0x001F6A90, in radians
Matrix turn_by(const Vector3& angles);   // @ 0x0020FB4C, 0x001F6944, in radians
Matrix place_turn_and_scale(const Vector3& place, const Vector3& angles, const Vector3& scale);   // @ 0x001E49E4, in radians
Vector3 scale_of(const Matrix& m);   // the length of each column
void make_rows_one_long(Matrix& m);  // the first three, less the place. @ 0x00190E48
// The turns about x, y and z, in radians, that `turn_by` would make it from. Any scale is taken out first. @ 0x0020A5B4
Vector3 angles_of(const Matrix& m);
// The same when it is known what the turn about z was: a matrix has two such sets of turns, and this is the one that keeps it. From -pi to pi.
// @ 0x001D9014, 0x001D8E40
Vector3 angles_of(const Matrix& m, float z_before);
// Place and scale in a straight line, the turn by the shorter way round. Share 0: `a`, 1: `b`. The scale isn't taken out before
// the turn is found, so what is stretched turns a little otherwise, at both ends too. @ 0x00521CB0
Matrix between(const Matrix& a, const Matrix& b, float share);

}  // namespace msr
