#include "../tests/graphics/mesh_given.h"
#include "game/graphics/material.h"

using namespace msr;

const game::Material* msr::material_that_moves(const MaterialGiven* given) {
    if (!given) return nullptr;
    alignas(game::Material) static unsigned char room[sizeof(game::Material)];
    static resource::TextureSettings settings[3];
    auto& made = *reinterpret_cast<game::Material*>(room);
    for (int i = 0; i < 3; ++i) made.m_texture_places[i] = given->m_texture_places[i];
    for (int i = 0; i < 2; ++i) {
        const TextureGiven* const from = given->m_textures[i];
        made.m_textures[i] = from ? &settings[i] : nullptr;
        if (!from) continue;
        for (int k = 0; k < 2; ++k) settings[i].scale[k] = from->m_scale[k], settings[i].offset[k] = from->m_offset[k];
        settings[i].angle = from->m_angle;
    }
    return &made;
}
