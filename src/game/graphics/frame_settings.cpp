#include "game/graphics/frame_settings.h"

#include "crt/arm_float.h"
#include "game/graphics/fog.h"
#include "game/graphics/scene_steps.h"

namespace msr::game {

FrameStart g_frame_start;
AllLight g_all_light;
float g_76488C;

namespace {

uint8_t to_byte(float x) { return static_cast<uint8_t>(crt::to_u32(x)); }

}  // namespace

void FrameSettings::tell() const {
    if (g_frame_start.m_clears_pictures) {
        clear_pictures();
        g_frame_start.m_clears_pictures = false;
    }
    set_mix_color(3, m_third_color.r, m_third_color.g, m_third_color.b, m_third_color.a);
    set_mix_color(4, m_fourth_color.r, m_fourth_color.g, m_fourth_color.b, m_fourth_color.a);
    set_mix_color(5, m_fifth_color.r, m_fifth_color.g, m_fifth_color.b, m_fifth_color.a);
    for (int i = 0; i < 3; ++i)
        g_all_light.m_color[i] = to_byte(m_light[i] * g_frame_start.m_brightness * 255.0f);
    set_fog_color(to_byte(m_fog_color[0] * 255.0f), to_byte(m_fog_color[1] * 255.0f), to_byte(m_fog_color[2] * 255.0f));
    set_fog_range(m_fog_start, m_fog_end);
    g_76488C = m8B70;
}

}  // namespace msr::game
