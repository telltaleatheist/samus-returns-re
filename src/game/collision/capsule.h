// A circle, a turned box, and a capsule with the shapes that it is tested as. docs/collision.md.
#pragma once
#include "game/collision/boxes.h"
#include "game/collision/plane.h"

namespace msr::game {

struct Circle {
    Vector2 middle;
    float radius;
};
// Around its middle, with its own x and y.
struct TurnedBox {
    Vector2 middle, across, up, size;
};
// Upright: between two circles, a box as wide as they are.
struct Capsule {
    Vector2 middle;
    float half_length, radius;
};

inline Circle top_of(const Capsule& c) { return {{c.middle.x, plane::canonical(c.middle.y + c.half_length)}, c.radius}; }       // 0x00212E9C
inline Circle bottom_of(const Capsule& c) { return {{c.middle.x, plane::canonical(c.middle.y - c.half_length)}, c.radius}; }    // 0x00212ECC
inline Bounds2 middle_of(const Capsule& c) {                                                                             // 0x005CDBBC
    return {plane::minus(c.middle, {c.radius, c.half_length}), plane::plus(c.middle, {c.radius, c.half_length})};
}
inline Bounds2 box_around(const Circle& c) { return {plane::minus(c.middle, {c.radius, c.radius}), plane::plus(c.middle, {c.radius, c.radius})}; }
inline Bounds2 box_around(const Capsule& c) {
    const Vector2 half{c.radius, plane::canonical(c.half_length + c.radius)};
    return {plane::minus(c.middle, half), plane::plus(c.middle, half)};
}

}  // namespace msr::game
