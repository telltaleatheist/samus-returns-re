#include "game/graphics/material.h"

#include <algorithm>
#include <cmath>
#include <cstring>

#include "crt/arm_float.h"
#include "game/graphics/draw_state.h"
#include "game/graphics/shader_list.h"
#include "game/graphics/texture_units.h"
#include "game/math/interpolate.h"
#include "game/resource/model.h"

namespace msr::game {

using crt::canonical;

namespace {

uint32_t g_next_material = 1;   // at 0x0070B15C

template <size_t N> void to_bytes(const float* color, uint8_t (&bytes)[N]) {
    for (size_t i = 0; i < N; ++i) bytes[i] = uint8_t(crt::to_u32(canonical(color[i] * 255.0f)));
}

template <uint32_t N> std::unique_ptr<MovingNumbers<N>> moving(const resource::ModelCurve* curves, const float* now) {
    auto out = std::make_unique<MovingNumbers<N>>();
    for (uint32_t i = 0; i < N; ++i) {
        const resource::ModelCurve& from = curves[i];
        if (from.there)
            out->m_numbers[i] = {from.count, from.m08, from.m0C, from.value, from.keys};
        else
            out->m_numbers[i].m_value = now[i];
    }
    return out;
}

// What a material has that is of no file. The original's is at 0x00777A28.
const resource::ModelMaterial kNoFile = [] {
    resource::ModelMaterial from{};
    from.name = from.shader = from.lookup = "";
    for (resource::ModelTexture& texture : from.textures) texture.name = "";
    from.colors.cull = 2;
    from.state.alpha_compare = from.state.depth_compare = 1;
    from.state.stencil_compare[2] = 0xFF;
    return from;
}();
constexpr const Texture* kNoPictures[3] = {};

}  // namespace

Material::Material() : Material(kNoFile, kNoPictures) {}

Material::Material(const resource::Model& model, const resource::ModelMaterial& from)
    : Material(from, model.textures()[size_t(&from - model.file().materials().data())].data()) {}

Material::Material(const resource::ModelMaterial& from, const Texture* const* pictures)
    : m_from(&from), m_shader(g_shader_list ? g_shader_list->find(StringId(from.shader)) : nullptr), m08(from.colors.m08), m_cull(from.colors.cull),
      m_light10(from.colors.light10), m_light1C(from.colors.light1C), m_light28(from.colors.light28), m_state(from.state), mA0(from.m104), m_number(g_next_material++) {
    to_bytes(m_light10, m_light10_bytes);
    to_bytes(m_light1C, m_light1C_bytes);
    to_bytes(m_light28, m_light28_bytes);
    take_file_colors();
    for (uint32_t i = 0; i < 3; ++i) {
        m_textures[i] = from.textures[i].there ? &from.textures[i].settings : nullptr;
        m_pictures[i] = pictures[i];
    }
    const float strength = -std::fabs(from.state.light_strength);
    m_state.light_strength = strength <= -10.0f ? -10.0f : strength;   // it goes on to hold it to 10
    take_texture_places();
}

// FIX (A): the original leaves the last material's settings in use when it frees them. And as the last ones told: new ones that come to lie where
// they were would count as told already.
Material::~Material() { forget_kept(); }

void Material::forget_kept() {
    if (m_kept_textures) {
        if (g_texture_changes.m_kept == m_kept_textures.get()) drop_kept_textures();
        if (g_texture_changes.m_kept_told == m_kept_textures.get()) g_texture_changes.m_kept_told = nullptr;
        m_kept_textures.reset();
    }
    if (m_kept_state) {
        if (g_draw_request.m_kept == m_kept_state.get()) drop_kept_state();
        if (g_draw_request.m_kept_told == m_kept_state.get()) g_draw_request.m_kept_told = nullptr;
        m_kept_state.reset();
    }
}
Material::Material(Material&&) = default;

void Material::take_light_color(uint32_t which) { to_bytes(m_light38[which], m_light38_bytes[which]); }

void Material::take_mix_color(uint32_t which) { to_bytes(m_mix[which], m_mix_bytes[which]); }

void Material::take_file_colors() {
    for (uint32_t i = 0; i < 2; ++i) m_light38[i] = m_from->colors.light38[i], take_light_color(i);
    for (uint32_t i = 0; i < 3; ++i) m_mix[i] = m_from->colors.mix[i], take_mix_color(i);
}

void Material::take_texture_places() {
    for (uint32_t i = 0; i < 3; ++i) m_texture_places[i] = m_textures[i] ? float(std::clamp(m_textures[i]->place, 0, 2)) : 0.0f;
}

float MovingNumber::at(float frame) const {
    if (m_count == 0 || !m_keys) return m_value;
    const auto key = [this](uint32_t i) {
        Key k;
        std::memcpy(&k, m_keys + size_t{i} * sizeof k, sizeof k);
        return k;
    };
    uint32_t first = 0, last = m_count - 1;
    Key before = key(first), after = key(last);
    if (before.frame >= frame) return before.value;
    if (after.frame <= frame) return after.value;
    while (first != last) {
        const uint32_t middle = (first + last) / 2;
        const Key k = key(middle);
        if (k.frame > frame) {
            after = k;
            last = middle;
        } else {
            before = k;
            first = middle + 1;
        }
    }
    return curved(frame - before.frame, after.frame - before.frame, before.value, before.out, after.in, after.value);
}

MaterialAnimation::MaterialAnimation(const resource::ModelMaterialAnimation& from) : m_loops(from.loops), m_length(from.length), m_name(from.m04) {}

// FIX (A): going round never ends in the original when the length isn't above 0, or is too short to change the time. Ours stops.
void MaterialAnimation::step_time(float seconds) {
    if (!m_runs) {
        if (m_held_at >= 0.0f) m_time = m_held_at;
        return;
    }
    m_time = canonical(m_time + seconds * 30.0f);
    if (!(m_time > m_length)) return;
    if (m_loops == 0) m_time = m_length;
    if ((m_loops != 1 && m_loops != 2) || !(m_length > 0.0f)) return;
    const float round = m_loops == 1 ? m_length : m_length * 2.0f;
    while (m_time > round && m_time - round != m_time) m_time -= round;
}

// FIX (A): a list for the angle with nothing in it leaves it still, where the original reads through null.
TextureAnimation::TextureAnimation(const resource::ModelMaterialAnimation& from, const resource::TextureSettings& settings) : MaterialAnimation(from), m_settings(settings) {
    if (from.lists[0]) m_offset = moving<2>(&from.curves[0], m_settings.offset);
    if (from.lists[1]) m_angle = moving<1>(&from.curves[2], &m_settings.angle);
    if (from.lists[2]) m_scale = moving<2>(&from.curves[3], m_settings.scale);
}

void TextureAnimation::step(float seconds) {
    step_time(seconds);
    if (m_offset) {
        m_offset->go_to(m_time);
        std::copy_n(m_offset->m_now, 2, m_settings.offset);
    }
    if (m_angle) {
        m_angle->go_to(m_time);
        m_settings.angle = m_angle->m_now[0];
    }
    if (m_scale) {
        m_scale->go_to(m_time);
        std::copy_n(m_scale->m_now, 2, m_settings.scale);
    }
}

ColorAnimation::ColorAnimation(const resource::ModelMaterialAnimation& from, const float* color) : MaterialAnimation(from) {
    std::copy(color, color + 4, m_color);
    if (from.lists[0]) m_numbers = moving<4>(&from.curves[0], m_color);
}

// While it doesn't run its color stays as it was, or is all 0 when it isn't held at any time.
void ColorAnimation::step(float seconds) {
    step_time(seconds);
    if (!m_numbers) return;
    if (m_runs) {
        m_numbers->go_to(m_time);
        std::copy_n(m_numbers->m_now, 4, m_color);
    } else if (m_held_at == -1.0f) {
        std::fill_n(m_color, 4, 0.0f);
    }
}

std::unique_ptr<MaterialAnimation> start_animation(const resource::ModelMaterialAnimation& from, Material& material) {
    const int32_t which = from.m14;
    if (from.kind == 0 && which >= 0 && which < 3 && material.m_textures[which]) {
        auto made = std::make_unique<TextureAnimation>(from, *material.m_textures[which]);
        material.m_textures[which] = &made->m_settings;
        return made;
    }
    if (from.kind != 1 || which < -2 || which > 2) return nullptr;
    const float*& color = which < 0 ? material.m_light38[-1 - which] : material.m_mix[which];
    auto made = std::make_unique<ColorAnimation>(from, color);
    color = made->m_color;
    which < 0 ? material.take_light_color(uint32_t(-1 - which)) : material.take_mix_color(uint32_t(which));
    return made;
}

}  // namespace msr::game
