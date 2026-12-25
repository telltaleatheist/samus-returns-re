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

    // +0x00 not kept, 4 bytes: its class (0x006E8CD8)
    float m_radius = 0.0f;            // +0x04
    Vector3 m_center{0, 0, 0};        // +0x08
    float m14[4] = {};                // +0x14, the second and the fourth are the radius too
    int32_t m_whole_radius = 0;       // +0x24
    int32_t m_whole_center[3] = {};   // +0x28
    bool m_has_none = true;           // +0x34, what has no size is always seen
    int8_t m_hid_by = 0;              // +0x35, the side of what the camera sees that hid it last
};

struct CameraView;
bool sphere_is_seen(const Vector3& center, float radius, const CameraView* view);   // @ 0x0019E6F0, what is smaller than 0.0001 always is

}  // namespace msr::game
