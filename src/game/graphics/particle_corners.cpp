#include "game/graphics/particle_corners.h"

#include <algorithm>
#include <bit>

#include "crt/arm_float.h"
#include "game/graphics/particle_system.h"
#include "game/graphics/quad_buffers.h"
#include "game/math/directions.h"

namespace msr::game {

using crt::canonical;

static_assert(sizeof(ParticleCorner) == QuadBuffers::kCornerBytes);

namespace {

constexpr float kSteps = 40.743664f;   // of 256 to a turn, in a radian

struct Ways {
    Vector3 right, up;
};

Vector3 across(const Vector3& a, const Vector3& b) {
    return {canonical(a.y * b.z - a.z * b.y), canonical(a.z * b.x - a.x * b.z), canonical(a.x * b.y - a.y * b.x)};
}

// Turned about z, then x, then y. @ 0x002480CC, 0x00247318
Vector3 turned_by(const Vector3& angles, const Vector3& v) {
    float sx, cx, sy, cy, sz, cz;
    table_sin_cos(canonical(angles.x * kSteps), sx, cx);
    table_sin_cos(canonical(angles.y * kSteps), sy, cy);
    table_sin_cos(canonical(angles.z * kSteps), sz, cz);
    const float y = sz * v.x + cz * v.y, x = cz * v.x - sz * v.y, z = sx * y + cx * v.z;
    return {canonical(cy * x + sy * z), canonical(cx * y - sx * v.z), canonical(cy * z - sy * x)};
}

// What y becomes when all is turned about `axis`. Of 0x00521BA4
Vector3 y_turned_about(const Vector3& axis, float angle) {
    float sine, cosine;
    table_sin_cos(canonical(angle * kSteps), sine, cosine);
    const auto [x, y, z] = axis;
    const float part = y * (1.0f - cosine);
    return {canonical(x * part - z * sine), canonical(cosine + y * part), canonical(x * sine + z * part)};
}

// Kind 0 lies as its axis says; 1 has its up from the axis and turns about it toward the camera; 2 always faces the camera. @ 0x00557740
Ways ways_of(const ParticleSet& set, const Vector3& ahead, const Vector3& axis) {
    if (!set.m_is_kind_2) {
        const Vector3 up = turned_by(axis, {0, 1, 0});
        return {set.m_has_kind ? one_long(across(up, ahead)) : turned_by(axis, {1, 0, 0}), up};
    }
    // Looking against z, by more than 0.8, it is turned about z itself.
    const Vector3 up = std::bit_cast<uint32_t>(ahead.z) > 0xBF4CCCCDu ? y_turned_about({0, 0, 1}, -axis.z) : y_turned_about(ahead, axis.z);
    const Vector3 right = one_long(across(up, ahead));
    return {right, across(ahead, right)};
}

}  // namespace

void make_corners(const ParticleSet& set, const Vector3& camera_ahead, ParticleCorner* out) {
    const Vector3 ahead = set.m_in_world ? camera_ahead : one_long(turned(set.m_back, camera_ahead));
    const float adds = float(set.m_second_sizes & 2), multiplies = float(set.m_second_sizes & 1);
    for (uint32_t i = 0; i < set.m_alive; ++i) {
        const uint32_t particle = set.m_order[i];
        const Vector3 &place = set.m_places.of(particle), &size = set.m_size.of(particle), &second = set.m_second_size.of(particle), &color = set.m_color.of(particle);
        const auto length = [&](float a, float b, float times) { return canonical(adds * times * (a + b) + multiplies * times * (a * b)); };
        const Ways ways = ways_of(set, ahead, set.m_axis.of(particle));
        const Vector3 right = scaled(ways.right, length(size.x, second.x, set.m270.x)), up = scaled(ways.up, length(size.y, second.y, set.m270.y));
        const Vector2 &shift = set.m_shift.of(particle), &scale = set.m_scale.of(particle);
        float sine, cosine;
        table_sin_cos(canonical(-(kSteps * set.m_turn.of(particle))), sine, cosine);
        constexpr float kOnTexture[4][2] = {{0.5f, -0.5f}, {-0.5f, -0.5f}, {0.5f, 0.5f}, {-0.5f, 0.5f}};
        for (int corner = 0; corner < 4; ++corner) {
            const float x = set.m_corners[2 * corner], y = set.m_corners[2 * corner + 1];
            const auto [u, v] = kOnTexture[corner];
            *out++ = {{canonical(x * right.x + y * up.x + place.x), canonical(x * right.y + y * up.y + place.y), canonical(x * right.z + y * up.z + place.z)},
                      {canonical(0.5f + (u * cosine - v * sine - shift.x) * scale.x), canonical(0.5f + (u * sine + v * cosine - shift.y) * scale.y)},
                      {color.x, color.y, color.z, set.m_alpha.of(particle)}};
        }
    }
}

// FIX (A): the original writes on past the room of all effects of a picture, 1,024 particles; ours leaves out those that don't fit.
void fill_corners(ParticleSet& set, const Vector3& ahead) {
    if (set.m_alive != 0 && set.m_last_frame == g_quads.m_frame) return;
    set.m_mesh.m_vertices = nullptr;
    set.m_mesh.m_parts[0].m_indices = nullptr;
    if (set.m_alive == 0 || !set.m_stepped || set.m_alive > QuadBuffers::kQuads - g_quads.m_first) {
        set.m_last_frame = 0;
        return;
    }
    set.m_last_frame = g_quads.m_frame;
    make_corners(set, ahead, reinterpret_cast<ParticleCorner*>(g_quads.m_corners));
    g_quads.m_first += set.m_alive;
    g_quads.m_used = std::max(g_quads.m_used, g_quads.m_first);
    FilledParticles& filled = set.m_filled[g_quads.m_in_use];
    const bool is_new = !filled.m_vertices;
    if (is_new) filled.m_vertices.reset(make_vertices(QuadBuffers::kQuads * 4 * QuadBuffers::kCornerBytes, nullptr, kNotKept | kInterleaved));
    VertexFormat* const vertices = filled.m_vertices.get();
    // All sets' vertices begin where the buffer does; the indices go on from set to set.
    const auto set_floats = [&](VertexUse use, uint32_t offset, uint32_t numbers) {
        set_attribute(vertices, use, offset, numbers << 16 | 3, g_quads.m_all_corners[g_quads.m_in_use], set.m_alive * 4 * numbers * 4);
    };
    set_floats(kPlace, 0, 3), set_floats(kTexture0, 0xC, 2), set_floats(kColor, 0x14, 4);
    settle_vertices(vertices);
    if (!filled.m_indices) filled.m_indices.reset(make_indices(QuadBuffers::kQuads * 12, nullptr, kNotKept));
    set_indices(filled.m_indices.get(), set.m_alive * 6, 1 << 16 | 2, g_quads.m_indices);
    set.m_mesh.m_vertices = vertices;
    set.m_mesh.m_parts[0].m_indices = filled.m_indices.get();
    if (is_new) set.m_mesh.find_first_use();
    g_quads.m_corners += set.m_alive * 4 * QuadBuffers::kCornerBytes;
    g_quads.m_indices += set.m_alive * 6;
}

void fill_corners(ParticleSystem& system, const Vector3& ahead) {
    for (ParticleSet& set : system.m_sets) {
        if (system.m_alive && system.m_seen) {
            fill_corners(set, ahead);
        } else {
            set.m_mesh.m_vertices = nullptr;
            set.m_mesh.m_parts[0].m_indices = nullptr;
        }
    }
}

}  // namespace msr::game
