// Where things touch, and who is told. docs/collision.md.
#pragma once
#include <cstdint>

#include "game/base/handle.h"
#include "game/collision/boxes.h"
#include "game/math/vector2.h"
#include "game/math/vector3.h"

namespace msr::game {

class Collider;

// A line from one place to another, with a direction: it is touched only by what it goes into.
struct Line {
    static constexpr uint32_t k3dsSize = 0x18;
    Vector2 from{0, 0};                              // +0x00
    Vector2 to{0, 0};                                // +0x08
    Vector2 along{0, 0};                             // +0x10, from one to the other
};

Bounds2 around(const Line& line);

struct Contact {                                     // @ 0x002174F0
    static constexpr uint32_t k3dsSize = 0x2C;
    // What it says; and what is touched: an edge of polygons, or a collider.
    enum : uint32_t { kEdge = 0x01, kAt = 0x08, kNormal = 0x10, kToward = 0x20, kColliders = 0x40, kShare = 0x200 };
    Vector3 m_at{0, 0, 0};                           // +0x00
    Vector3 m_toward{0, 0, 0};                       // +0x0C, for a line its direction, or toward a circle's middle; for two shapes one's, docs/collision.md
    Vector3 m_normal{0, 0, 0};                       // +0x18, away from what is touched
    float m_share = 0;                               // +0x24, of the line's length up to there
    uint32_t m_says = 0;                             // +0x28
};

// What a listener answers, and what a search gives back: bits.
constexpr uint32_t kTouched = 1, kEnough = 2;        // kEnough: look no further

// Told of each contact with one shape.
class ShapeListener {
 public:
    static constexpr uint32_t kNoEdge = 0xFFFFFFFF;
    virtual ~ShapeListener() = default;
    // The edge: its polygon's number times 0x10000, and that of the corner it begins at.
    virtual uint32_t touched(uint32_t edge, const Contact& contact) = 0;   // table +0x00
};

// A contact with something in a space.
struct Touch {                                       // @ 0x001E527C
    static constexpr uint32_t k3dsSize = 0x38;
    Handle<Collider> m_collider;                     // +0x00, null once it is gone. @ 0x00213F08, 0x006B7B08
    uint32_t m_edge = ShapeListener::kNoEdge;        // +0x04
    Contact m_contact;                               // +0x08
    uint8_t m_surface = 1;                           // +0x34, what the edge is made of: Polygon::Corner::m_surface
};

class TouchListener {
 public:
    virtual ~TouchListener() = default;
    virtual uint32_t touched(const Touch& touch) = 0;   // table +0x00
};

}  // namespace msr::game
