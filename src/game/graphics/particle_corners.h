// The corners of a set's particles: four each, turned to the camera. docs/effects.md, "Corners".
#pragma once
#include "game/math/vector3.h"

namespace msr::game {

struct ParticleSet;
struct ParticleSystem;

struct ParticleCorner {
    static constexpr uint32_t k3dsSize = 0x24;

    Vector3 m_at;             // +0x00
    float m_on_texture[2];    // +0x0C
    float m_color[4];         // +0x14
};

// Of all that are alive, four from `out` on for each. `ahead`: where the camera looks. The original has 96 functions, one for each choice of numbers that every
// particle has for itself; 0x005579C4 picks one.
void make_corners(const ParticleSet& set, const Vector3& ahead, ParticleCorner* out);

// Into the frame's buffers, once in each picture. A set with none that lives, or that has made no step in view, has no vertices.
void fill_corners(ParticleSet& set, const Vector3& ahead);   // @ 0x005574B4
void fill_corners(ParticleSystem& system, const Vector3& ahead);   // @ 0x00576BA8, 0x0055747C

}  // namespace msr::game
