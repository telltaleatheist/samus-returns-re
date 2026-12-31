// Two shapes against each other. docs/collision.md, "Two shapes".
#pragma once
#include <array>

#include "game/collision/capsule.h"
#include "game/collision/contact.h"
#include "game/collision/shape.h"

namespace msr::game {

// How two shapes are tested: bits.
constexpr uint32_t kOutlinesOnly = 1;                // one that is inside the other without meeting its outline isn't told
constexpr uint32_t kOtherSide = 2;                   // a contact's two directions change places: the asker's shape comes second

// Each shape at a place, of which only where it is counts, but for a turned box. Without a listener the first contact is enough.
// Null shapes, and pairs that the original has no sums for, never touch.
uint32_t test_shapes(const Shape* a, const Matrix& a_place, const Shape* b, const Matrix& b_place, ShapeListener* listener, uint32_t flags);   // @ 0x001FBB34

// What the sums find, in the original's order. There a list with room for as many as the pair can have, eight at most.
struct Contacts {
    void add(const Vector2& at, const Vector2& toward, const Vector2& normal);   // @ 0x0020FCF4
    void add_inside(const Vector2& at);              // with neither direction

    uint32_t m_count = 0;
    std::array<Contact, 8> m_all;
};

// The sums, for shapes in the same place. Each is given no contacts yet; `inside`: whether one inside the other counts.
void segment_meets_circle(const Vector2& from, const Vector2& to, const Vector2& middle, float radius, bool inside, Contacts& contacts);   // @ 0x00210D48
void box_meets_segment(const Bounds2& box, const Vector2& from, const Vector2& to, bool inside, Contacts& contacts);                      // @ 0x0020FE68
void circle_meets_circle(const Vector2& a, float a_radius, const Vector2& b, float b_radius, bool inside, Contacts& contacts);            // @ 0x00208544
void box_meets_circle(const Bounds2& box, const Vector2& middle, float radius, bool inside, Contacts& contacts);                          // @ 0x002066D8
void box_meets_box(const Bounds2& a, const Bounds2& b, bool inside, Contacts& contacts);                                                  // @ 0x0020524C
// A capsule's, which has no more than four contacts, and with a line two: none as high as an earlier one.
void segment_meets_capsule(const Vector2& from, const Vector2& to, const Capsule& capsule, bool inside, Contacts& contacts);              // @ 0x0021070C
void circle_meets_capsule(const Circle& circle, const Capsule& capsule, bool inside, Contacts& contacts);                                 // @ 0x00208908
void box_meets_capsule(const Bounds2& box, const Capsule& capsule, bool inside, Contacts& contacts);                                      // @ 0x0020771C
// A turned box's: with another box the two directions change places.
void turned_box_meets_segment(const TurnedBox& box, const Vector2& from, const Vector2& to, bool inside, Contacts& contacts);             // @ 0x0021022C
void turned_box_meets_circle(const TurnedBox& box, const Circle& circle, bool inside, Contacts& contacts);                                // @ 0x00206F1C
void turned_box_meets_box(const TurnedBox& box, const Bounds2& upright, bool inside, Contacts& contacts);                                 // @ 0x002057C4
void turned_box_meets_capsule(const TurnedBox& box, const Capsule& capsule, bool inside, Contacts& contacts);                             // @ 0x00207D44
void turned_box_meets_turned_box(const TurnedBox& a, const TurnedBox& b, bool inside, Contacts& contacts);                                // @ 0x00205EC4

}  // namespace msr::game
