// A shape that is moved along a straight way, against one that stands still. docs/collision.md, "A shape moved along a way".
#pragma once
#include "game/collision/contact.h"
#include "game/collision/shape.h"

namespace msr::game {

// What `a` meets of `b` on its way. Each contact's share is how much of the way is gone by then, its normal points away from what stands still, and
// m_toward into it; for a line against a box the two change places. If `a` is polygons, the box goes the way instead. Without a listener the first
// contact is enough. Pairs that the original has no sums for never touch.
uint32_t test_way(const Shape& a, const Matrix& a_place, const Shape& b, const Matrix& b_place, const Vector2& way, ShapeListener* listener);   // @ 0x005DCFEC

// The sums, for shapes in the same place. True if the box meets it, and then the contact is filled in.
bool box_meets_box_on_way(const Bounds2& box, const Vector2& way, const Bounds2& still, Contact& contact);                              // @ 0x00538FD8
bool box_meets_segment_on_way(const Bounds2& box, const Vector2& way, const Vector2& from, const Vector2& to, Contact& contact);        // @ 0x0053A254
// The same with the box standing still.
bool segment_meets_box_on_way(const Vector2& from, const Vector2& to, const Vector2& way, const Bounds2& still, Contact& contact);      // @ 0x0053A8BC

}  // namespace msr::game
