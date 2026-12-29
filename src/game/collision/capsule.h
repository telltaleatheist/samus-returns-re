// A circle, a turned box, and a capsule with the shapes that it is tested as. docs/collision.md.
#pragma once
#include "crt/float_math.h"
#include "game/collision/boxes.h"
#include "game/collision/contact.h"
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
inline TurnedBox turned_box(const Vector2& middle, float angle, const Vector2& size) {
    const float cosine = crt::f32_cos(angle), sine = crt::f32_sin(angle);
    return {middle, {cosine, sine}, {-sine, cosine}, size};
}
// Its own axes about its middle, where it is upright.
class BoxAxes {
 public:
    BoxAxes(const TurnedBox& box, float angle) : m_box(box), m_cosine(crt::f32_cos(-plane::canonical(angle))), m_sine(crt::f32_sin(-plane::canonical(angle))) {}
    Bounds2 upright() const {
        const Vector2 half = plane::times(m_box.size, 0.5f);
        return {{-half.x, -half.y}, half};
    }
    Vector2 put_in(const Vector2& v) const { return {plane::canonical(plane::dot(v, m_box.across)), plane::canonical(plane::dot(v, m_box.up))}; }   // @ 0x00217CC0
    void put_out(Contact& contact) const {           // @ 0x0021EBA0
        contact.m_at = plane::flat(plane::plus(put_out(contact.m_at), m_box.middle));
        contact.m_toward = plane::flat(put_out(contact.m_toward));
        contact.m_normal = plane::flat(put_out(contact.m_normal));
    }

 private:
    Vector2 put_out(const Vector3& v) const { return {plane::canonical(v.x * m_cosine + v.y * m_sine), plane::canonical(v.x * -m_sine + v.y * m_cosine)}; }
    TurnedBox m_box;
    float m_cosine, m_sine;                          // of the turn back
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
