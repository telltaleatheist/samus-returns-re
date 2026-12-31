// Who wants to know what of all that is touched, and the questions that need no more than one answer. docs/collision.md, "Who is told".
#pragma once
#include <array>

#include "game/collision/contact.h"

namespace msr::game {

class Collider;
class Space;

// Keeps the last contact it is told of, and wants no more. vtable 0x006E759C
class FirstTouch : public TouchListener {
 public:
    static constexpr uint32_t k3dsSize = 0x3C;
    uint32_t touched(const Touch& touch) override;   // @ 0x006B91C0

    Touch m_touch;                                   // +0x04
};

// Keeps the contact that is nearest to a place; of two as near, the first. vtable 0x006E75C4
class NearestTouch : public FirstTouch {
 public:
    static constexpr uint32_t k3dsSize = 0x4C;
    explicit NearestTouch(const Vector3& from) : m_from(from) {}
    uint32_t touched(const Touch& touch) override;   // @ 0x006B93CC

    bool m_any = false;                              // +0x3C
    Vector3 m_from;                                  // +0x40
};

// The same with the one that is farthest from it. vtable 0x006E75D0
class FarthestTouch : public NearestTouch {
 public:
    using NearestTouch::NearestTouch;
    uint32_t touched(const Touch& touch) override;   // @ 0x006B955C
};

// Keeps the contact that comes first on the way: the one with the least share; of two with the same, the first. vtable 0x006E75DC
class SoonestTouch : public FirstTouch {
 public:
    static constexpr uint32_t k3dsSize = 0x40;
    uint32_t touched(const Touch& touch) override;   // @ 0x006B9678

    bool m_any = false;                              // +0x3C
    // +0x3D not kept, 1 byte: not known, 0
};

// Keeps up to 32, in the order they are told. vtable 0x006E7674
class TouchList : public TouchListener {
 public:
    static constexpr uint32_t k3dsSize = 0x708;
    uint32_t touched(const Touch& touch) override;   // @ 0x006B9DB4

    uint32_t m_count = 0;                            // +0x04
    std::array<Touch, 32> m_touches;                 // +0x08
};

// The same for 10. vtable 0x006E7638
class ShortTouchList : public TouchListener {
 public:
    static constexpr uint32_t k3dsSize = 0x238;
    uint32_t touched(const Touch& touch) override;   // @ 0x006B99CC

    uint32_t m_count = 0;                            // +0x04
    std::array<Touch, 10> m_touches;                 // +0x08
};

// The same, but of a collider that it has already only the contact that is nearer to a place. One that is as near is kept as well. vtable 0x006E76B0
class NearestOfEach : public ShortTouchList {
 public:
    static constexpr uint32_t k3dsSize = 0x244;
    explicit NearestOfEach(const Vector3& from) : m_from(from) {}
    uint32_t touched(const Touch& touch) override;   // @ 0x006BA084

    Vector3 m_from;                                  // +0x238
};

// The same two for 12. vtables 0x006E7644, 0x006E76BC
class TwelveTouches : public TouchListener {
 public:
    static constexpr uint32_t k3dsSize = 0x2A8;
    uint32_t touched(const Touch& touch) override;   // @ 0x006B9AB0

    uint32_t m_count = 0;                            // +0x04
    std::array<Touch, 12> m_touches;                 // +0x08
};
class NearestOfEachOfTwelve : public TwelveTouches {
 public:
    static constexpr uint32_t k3dsSize = 0x2B4;
    explicit NearestOfEachOfTwelve(const Vector3& from) : m_from(from) {}
    uint32_t touched(const Touch& touch) override;   // @ 0x006BA36C

    Vector3 m_from;                                  // +0x2A8
};

// The same for 8. vtable 0x006E7698
class EightTouches : public TouchListener {
 public:
    static constexpr uint32_t k3dsSize = 0x1C8;
    uint32_t touched(const Touch& touch) override;   // @ 0x006B9F48

    uint32_t m_count = 0;                            // +0x04
    std::array<Touch, 8> m_touches;                  // +0x08
};

// The same for 4. vtable 0x006E768C
class FourTouches : public TouchListener {
 public:
    static constexpr uint32_t k3dsSize = 0xE8;
    uint32_t touched(const Touch& touch) override;   // @ 0x006B9EF0

    uint32_t m_count = 0;                            // +0x04
    std::array<Touch, 4> m_touches;                  // +0x08
};

// The same for 3. vtable 0x006E7680
class ThreeTouches : public TouchListener {
 public:
    static constexpr uint32_t k3dsSize = 0xB0;
    uint32_t touched(const Touch& touch) override;   // @ 0x006B9E98

    uint32_t m_count = 0;                            // +0x04
    std::array<Touch, 3> m_touches;                  // +0x08
};

// The same for 2. vtable 0x006E7668
class TwoTouches : public TouchListener {
 public:
    static constexpr uint32_t k3dsSize = 0x78;
    uint32_t touched(const Touch& touch) override;   // @ 0x006B9D5C

    uint32_t m_count = 0;                            // +0x04
    std::array<Touch, 2> m_touches;                  // +0x08
};

// Keeps the 8 nearest to a place, the nearest first; of two as near, the one that came first. vtable 0x006E76D4
class NearestTouches : public TouchListener {
 public:
    static constexpr uint32_t k3dsSize = 0x1D4;
    explicit NearestTouches(const Vector3& from) : m_from(from) {}
    uint32_t touched(const Touch& touch) override;   // @ 0x006BA710

    uint32_t m_count = 0;                            // +0x04
    std::array<Touch, 8> m_touches;                  // +0x08
    Vector3 m_from;                                  // +0x1C8
};

// How the ground under a thing is looked for: a line goes from the middle of its box, or from less high, straight down. "Down" is any direction.
struct GroundSearch {
    Vector3 down{0, -1, 0};
    float below = 0;                                 // how far under the box's lower side the line goes
    float above = 0;                                 // how high over that side it starts at most
    float back = 0;                                  // it starts that much further along `down`, and still ends in the same place
    float flattest = 0;                              // the ground's direction times `down` is this at most: -1 for level ground, 0 for a wall
};
// The ground under a collider with its place there. The contact's two directions are against each other, and `stands_at` is where the thing's place would
// be for the box's lower side to be on it. Null for what isn't wanted; nothing is written if there is no ground.
bool find_ground(Space& space, uint32_t layers, const Collider& thing, const Vector3& place, const GroundSearch& how, Vector3* stands_at, Touch* touch);   // @ 0x001F2B28

// Whether two colliders touch where they are, in a space or not.
bool colliders_touch(Collider& a, Collider& b);      // @ 0x001F3480, less finding Samus's
bool shapes_touch(const Collider& a, const Collider& b, uint32_t flags);   // the same without a look at their boxes first

// Whether a line between two points touches the walls an odd number of times: so one of the points is in the rock, and the other isn't.
bool wall_between(Space& space, const Vector2& a, const Vector2& b);   // @ 0x00158E4C

// The last collider on those layers, but for that one, whose polygons hold the point; null when none do. As if each stood at 0, 0: the original
// doesn't ask where they are.
Collider* polygons_at(const Space& space, uint32_t layers, const Vector2& point, const Collider* but);   // @ 0x00159030

}  // namespace msr::game
