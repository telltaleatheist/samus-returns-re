// Our corners of effects' particles, for tests/graphics/particle_corners.py. Of each picture: where the camera looks, how many effects, and each effect's sets as the script
// packs them. It answers with what each set's mesh is to draw and with the corners.
#include <cstdio>
#include <vector>

#include "crt/arm_float.h"
#include "game/graphics/particle_corners.h"
#include "game/graphics/particle_system.h"
#include "game/graphics/quad_buffers.h"

using namespace msr;
using namespace msr::game;

namespace {

template <class T> bool take(T& value) { return std::fread(&value, sizeof value, 1, stdin) == 1; }

template <class T> T taken() {
    T value{};
    if (!take(value)) std::exit(1);
    return value;
}

template <class T> void take(ParticleNumbers<T>& numbers, uint32_t most) {
    numbers.m_all = taken<T>();
    numbers.keep_each(taken<uint32_t>() ? most : 0);
    for (T& one : numbers.m_each) one = taken<T>();
}

void take_set(ParticleSystem& effect) {
    static const resource::ParticleSet kNone{};
    ParticleSet& set = effect.m_sets.emplace_back(kNone, effect.m_place);
    set.m_most = taken<uint32_t>(), set.m_alive = taken<uint32_t>(), set.m_last_frame = taken<uint32_t>();
    set.m_stepped = taken<uint32_t>(), set.m_in_world = taken<uint32_t>(), set.m_has_kind = taken<uint32_t>(), set.m_is_kind_2 = taken<uint32_t>();
    set.m_second_sizes = uint8_t(taken<uint32_t>());
    set.m270 = taken<Vector3>();
    for (float& corner : set.m_corners) corner = taken<float>();
    set.m_back = taken<Matrix>();
    set.m_order.resize(set.m_most);
    for (uint32_t& one : set.m_order) one = taken<uint32_t>();
    const uint32_t most = set.m_most;
    take(set.m_places, most), take(set.m_axis, most), take(set.m_size, most), take(set.m_second_size, most), take(set.m_color, most), take(set.m_alpha, most);
    take(set.m_shift, most), take(set.m_turn, most), take(set.m_scale, most);
}

void say(const ParticleSet& set) {
    const VertexFormat* const vertices = set.m_mesh.m_vertices;
    const IndexBuffer* const indices = set.m_mesh.m_parts[0].m_indices;
    const uint32_t frame = set.m_last_frame;
    if (!vertices || !indices) {
        std::printf("none %d %d %u\n", vertices != nullptr, indices != nullptr, frame);
        return;
    }
    const auto* const first = static_cast<const uint16_t*>(indices->m_indices);
    std::printf("set %u %u %td %u %u", frame, vertices->m_uses, vertices->m_data - g_quads.m_all_corners[g_quads.m_in_use], indices->m_count, set.m_mesh.m_first_use);
    for (const VertexUse use : {kPlace, kTexture0, kColor}) std::printf(" %td", vertices->m_attributes[use]->m_data - vertices->m_data);
    for (uint32_t i = 0; i < indices->m_count; ++i) std::printf(" %u", first[i]);
    std::puts("");
    for (uint32_t i = 0; i < set.m_alive * 4; ++i) {
        const auto* const numbers = reinterpret_cast<const float*>(vertices->m_data) + (first[0] + i) * 9;
        for (int n = 0; n < 9; ++n) std::printf("%.9g ", double(numbers[n]));
        std::puts("");
    }
}

}  // namespace

int main() {
    crt::set_game_float_mode();
    g_quads.start();
    Vector3 ahead;
    while (take(ahead)) {
        g_quads.next_frame();
        std::vector<ParticleSystem> effects(taken<uint32_t>());
        for (ParticleSystem& effect : effects) {
            effect.m_alive = taken<uint32_t>(), effect.m_seen = taken<uint32_t>();
            const uint32_t sets = taken<uint32_t>();
            effect.m_sets.reserve(sets);
            for (uint32_t i = 0; i < sets; ++i) take_set(effect);
            fill_corners(effect, ahead);
            fill_corners(effect, ahead);   // the second time in one picture: nothing more
            for (const ParticleSet& set : effect.m_sets) say(set);
        }
        std::printf("buffers %u %u %u %u\n", g_quads.m_first, g_quads.m_used, g_quads.m_frame, g_quads.m_in_use);
    }
    g_quads.end();
    return 0;
}
