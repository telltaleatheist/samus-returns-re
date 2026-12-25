// A line against each kind of shape. docs/collision.md, "A line".
#pragma once
#include "game/collision/contact.h"
#include "game/collision/shape.h"

namespace msr::game {

// Against the shape put there. Without a listener the first contact is enough, but for polygons (0x0021C31C is always given one).
uint32_t test_line(const Line& line, const Shape& shape, const Matrix& place, ShapeListener* listener);   // @ 0x002182F0

// The sums. True if the line goes into it, and then the contact is filled in; else the contact is left as it was.
bool line_meets_segment(const Line& line, const Vector2& a, const Vector2& b, Contact& contact);          // @ 0x0021E644, from one side only
bool line_meets_circle(const Line& line, const Vector2& middle, float radius, Contact& contact);          // @ 0x0021B6F4
bool line_meets_box(const Line& line, const Bounds2& box, Contact& contact);                              // @ 0x0021E2C0
bool line_meets_capsule(const Line& line, const Vector2& low, const Vector2& high, float radius, Contact& contact);   // @ 0x0021B9C4

// Whether what meets an edge right at its end goes in there, and doesn't only brush the corner.
bool goes_in(const Polygon& polygon, uint32_t corner, const Contact& contact);                            // @ 0x0021F31C

}  // namespace msr::game
