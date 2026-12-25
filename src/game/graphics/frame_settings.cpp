#include "game/graphics/frame_settings.h"

#include <algorithm>

#include "crt/arm_float.h"
#include "game/graphics/draw.h"
#include "game/graphics/draw_state.h"
#include "game/graphics/fog.h"
#include "game/graphics/lights.h"
#include "game/graphics/scene_steps.h"

namespace msr::game {

float g_76488C;

namespace {

uint8_t to_byte(float x) { return static_cast<uint8_t>(crt::to_u32(x)); }

// A NaN stays.
float held(float x) { return x <= 0.0f ? 0.0f : x >= 1.0f ? 1.0f : x; }

Rgba weighed(const float (&color)[5]) {
    const auto part = [&](int i) { return to_byte(color[i] * color[0] * 255.0f); };
    return {part(1), part(2), part(3), part(4)};
}

// From 0x0013F0A0: the top screen's picture for each eye, of which ours has one. The color (+0x8F00) stays 0
// unless the byte at 0x0070B0A1 is set (0x001536FC). docs/graphics.md.
void clear_top_picture() {
    settle_target();
    if (g_renderer)
        g_renderer->clear({false, true, true, {0.0f, 0.0f, 0.0f, 0.0f}, 1.0f});
}

}  // namespace

void Drawer::tell_frame() const {
    clear_top_picture();
    if (g_draw_defaults.m_clears_pictures) {
        clear_pictures();
        g_draw_defaults.m_clears_pictures = false;
    }
    set_mix_color(3, m_third_color.r, m_third_color.g, m_third_color.b, m_third_color.a);
    set_mix_color(4, m_fourth_color.r, m_fourth_color.g, m_fourth_color.b, m_fourth_color.a);
    set_mix_color(5, m_fifth_color.r, m_fifth_color.g, m_fifth_color.b, m_fifth_color.a);
    for (int i = 0; i < 3; ++i)
        g_lights.m_on_everything[i] = to_byte(m_light[i] * g_draw_defaults.m_brightness * 255.0f);
    set_fog_color(to_byte(m_fog_color[0] * 255.0f), to_byte(m_fog_color[1] * 255.0f), to_byte(m_fog_color[2] * 255.0f));
    set_fog_range(m_fog_start, m_fog_end);
    g_76488C = m_picture_colors[0][4];
}

void Drawer::reset_picture_colors() {
    for (auto& color : m_picture_colors) {
        color[0] = color[4] = 1.0f;
        color[1] = color[2] = color[3] = 0.0f;
    }
    m_fourth_color = m_fifth_color = {0, 0, 0, 255};
}

bool Drawer::set_picture_color(uint32_t which, const float (&color)[4]) {
    if (which >= 2) return false;
    for (int i = 0; i < 4; ++i) m_picture_colors[which][1 + i] = held(color[i]);
    (which == 0 ? m_fourth_color : m_fifth_color) = weighed(m_picture_colors[which]);
    return true;
}

bool Drawer::set_picture_strength(uint32_t which, float strength) {
    if (which >= 2) return false;
    m_picture_colors[which][0] = held(strength);
    (which == 0 ? m_fourth_color : m_fifth_color) = weighed(m_picture_colors[which]);
    return true;
}

void Drawer::set_overall_light(const float (&color)[4]) { std::copy_n(color, 4, m_light); }

void Drawer::set_depth_color(const float (&color)[4]) {
    std::copy_n(color, 4, m_depth_color);
    const auto byte = [&](int i) { return to_byte(color[i] * 255.0f); };
    m_third_color = {byte(0), byte(1), byte(2), byte(3)};
}

}  // namespace msr::game
