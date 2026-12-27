// Shapes against polygons, such as a level's walls. docs/collision.md, "Two shapes".
#pragma once
#include "game/collision/contact.h"
#include "game/collision/shape.h"

namespace msr::game {

// For test_shapes, whose arguments these are: the answer is the listener's.
uint32_t polygons_meet_segment(const PolygonsShape& polygons, const Matrix& place, const Shape& segment, const Matrix& its_place, ShapeListener* listener, uint32_t flags);   // @ 0x001FDD74
uint32_t polygons_meet_circle(const PolygonsShape& polygons, const Matrix& place, const Shape& circle, const Matrix& its_place, ShapeListener* listener, uint32_t flags);     // @ 0x001FDAA8
uint32_t polygons_meet_box(const PolygonsShape& polygons, const Matrix& place, const Shape& box, const Matrix& its_place, ShapeListener* listener, uint32_t flags);           // @ 0x001FD908
uint32_t polygons_meet_capsule(const PolygonsShape& polygons, const Matrix& place, const Shape& capsule, const Matrix& its_place, ShapeListener* listener, uint32_t flags);   // @ 0x001FDC08
uint32_t polygons_meet_polygons(const PolygonsShape& a, const Matrix& a_place, const Shape& b, const Matrix& b_place, ShapeListener* listener, uint32_t flags);                // @ 0x001FDF10

// Whether two lines cross. Where they do, and the left of each, go into the contact. Two in the same direction never do.
bool segments_cross(const Vector2& a, const Vector2& a_to, const Vector2& b, const Vector2& b_to, Contact& contact);   // @ 0x00211164, whose first argument is always 0 here

// Whether a point is inside one of the closed polygons, or on a corner. In the polygons' own place.
bool polygons_hold(const PolygonsShape& polygons, const Vector2& point);   // @ 0x00213240

// The same for each of them alone: whether any holds it. With one polygon both say the same.
bool one_polygon_holds(const PolygonsShape& polygons, const Vector2& point);   // @ 0x001700FC

// Whether one alone holds it, by how many of its edges are to the point's right. Inline at 0x0025B0FC, 0x001FDF10
bool polygon_holds(const Polygon& polygon, const Vector2& point);

}  // namespace msr::game
