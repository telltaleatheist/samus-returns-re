// Boxes around things, and a list of them in an order that lets what is near be found without looking at all. docs/collision.md.
#pragma once
#include <cstdint>

#include "game/base/list.h"
#include "game/math/vector2.h"
#include "game/math/vector3.h"

namespace msr::game {

// The less, or the greater; the second when one of them is a NaN.
inline float lesser(float a, float b) { return a < b ? a : b; }
inline float greater(float a, float b) { return a > b ? a : b; }

// A new one is around nothing.
struct Bounds2 {
    static constexpr uint32_t k3dsSize = 0x10;
    Vector2 least{0x1.fffffep127f, 0x1.fffffep127f};     // +0x00
    Vector2 most{-0x1.fffffep127f, -0x1.fffffep127f};    // +0x08
};
// Around both, or around the point too.
Bounds2 around(const Bounds2& a, const Bounds2& b);
Bounds2 around(const Bounds2& a, const Vector2& point);

struct Bounds3 {
    static constexpr uint32_t k3dsSize = 0x18;
    Vector3 least{0, 0, 0};                              // +0x00
    Vector3 most{0, 0, 0};                               // +0x0C
};

// One of a tree's boxes. Each is followed by all those that are within it: the first half, then the second.
struct BoxNode {
    static constexpr uint32_t k3dsSize = 0x14;           // @ 0x001E4D5C, 0x001B3308
    static constexpr uint32_t kThing = 0x80000000;
    Bounds2 m_bounds;                                    // +0x00
    // For one thing's box, kThing and the thing's number (27 bits are looked at); else where the boxes go on after those within it.
    uint32_t m_next = 0;                                 // +0x10
};

inline bool overlap(const Bounds2& a, const Bounds2& b) {   // not if any is a NaN
    return a.most.x >= b.least.x && a.least.x <= b.most.x && a.most.y >= b.least.y && a.least.y <= b.most.y;
}

// Each thing in a tree whose box that one overlaps, in the tree's order, until `see(its number)` is false.
template <class See> void visit(const List<BoxNode>& tree, const Bounds2& box, See&& see) {
    for (uint32_t i = 0; i < tree.size();) {
        const BoxNode& node = tree.begin()[i];
        const bool thing = node.m_next & BoxNode::kThing, meets = overlap(box, node.m_bounds);
        if (meets && thing && !see(node.m_next & 0x07FFFFFF)) return;
        if (!meets && !thing && node.m_next <= i) return;                  // FIX (A): the original goes round and round
        i = meets || thing ? i + 1 : node.m_next;
    }
}

// The tree of these boxes, a thing each. Among those in the same place the order is the original's.
void build_tree(const List<const Bounds2*>& boxes, List<BoxNode>& tree);   // @ 0x001D1760

}  // namespace msr::game
