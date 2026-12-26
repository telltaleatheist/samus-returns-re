// The sphere around a thing, by which the camera sees it.
#pragma once
#include <cstdint>

#include "game/math/vector3.h"

namespace msr::game {

// The whole numbers are what the world's pass asks with, ten thousand times and ten times as large.
struct Bounds {                       // @ 0x001D6310
    static constexpr uint32_t k3dsSize = 0x38;

    void set_center(const Vector3& center);   // @ 0x001D623C
    void set_radius(float radius);            // @ 0x001D62AC, a negative one changes nothing
    void grow(const Vector3& center, float radius);   // @ 0x00591870, by how much farther than its own radius the other reaches
    void scale(float by);                     // @ 0x00209D38, of the size it was made with

    // +0x00 not kept, 4 bytes: its class (0x006E8CD8)
    float m_radius = 0.0f;            // +0x04
    Vector3 m_center{0, 0, 0};        // +0x08
    float m14[4] = {};                // +0x14, from where to where it goes: scaled, and as it was made. The second and the fourth are the radius too
    int32_t m_whole_radius = 0;       // +0x24
    int32_t m_whole_center[3] = {};   // +0x28
    bool m_has_none = true;           // +0x34, what has no size is always seen
    int8_t m_hid_by = 0;              // +0x35, the side of what the camera sees that hid it last
};

// From where to where some points go. A number that isn't one is passed over, unless it is the first.
struct Span {
    static constexpr uint32_t k3dsSize = 0x08;

    void take(float x);
    float size() const { return most - least; }

    float least = 1.0f;               // +0x00, so while there is none
    float most = -1.0f;               // +0x04
};
struct PointBox {                     // @ 0x001D642C
    static constexpr uint32_t k3dsSize = 0x1C;

    void take(const Vector3& point);  // @ 0x001D6368
    Vector3 middle() const;           // @ 0x001D9CC0; 0x001D9C98 is its size

    // +0x00 not kept, 4 bytes: its class
    Span x;                           // +0x04
    Span y;                           // +0x0C
    Span z;                           // +0x14
};

struct CameraView;
// For what has a size. It begins with the side that hid it last. `touching`: also what only touches a side from without. 0x005827F4 with it, 0x001D9B1C without
bool is_seen(Bounds& bounds, const CameraView& view, bool touching);
bool sphere_is_seen(const Vector3& center, float radius, const CameraView* view);   // @ 0x0019E6F0, what is smaller than 0.0001 always is

}  // namespace msr::game
