#include "game/graphics/fog.h"

#include <algorithm>
#include <cmath>

#include "crt/arm_float.h"

namespace msr::game {

FogSettings g_fog;
gfx::FogStep g_fog_table[128];
FogRange g_fog_range;
float g_fog_values[128];

void restart_fog() { g_fog.m_changed = g_fog.m_table_changed = true; }

void set_fog(bool on) {
    if (g_fog.m_on == on)
        return;
    g_fog.m_on = on;
    g_fog.m_changed = true;
}

void set_fog_flipped(bool flipped) {
    if (g_fog.m_flipped == flipped)
        return;
    g_fog.m_flipped = flipped;
    g_fog.m_changed = true;
}

void set_fog_table(const float (&values)[128]) {
    make_fog_table(0.0f, values, g_fog_table);
    g_fog.m_table_changed = true;
}

void set_fog_color(uint8_t r, uint8_t g, uint8_t b) {
    uint8_t (&color)[3] = g_fog.m_color;
    if (color[0] == r && color[1] == g && color[2] == b)
        return;
    color[0] = r, color[1] = g, color[2] = b;
    g_fog.m_changed = true;
}

void set_fog_range(float start, float end) {
    const auto close = [](float was, float now) { return was - 0.001f <= now && was + 0.001f >= now; };
    if (close(g_fog_range.m_start, start) && close(g_fog_range.m_end, end))
        return;
    g_fog_range = {start, end};
    const float first = crt::canonical(start / end);
    for (int i = 0; i < 128; ++i) {
        const float x = crt::canonical(static_cast<float>(i) * 0.0078125f - first);
        g_fog_values[i] = crt::canonical(1.0f - (x <= 0.0f ? 0.0f : x >= 1.0f ? 1.0f : x));   // a NaN stays one
    }
    set_fog_table(g_fog_values);
}

void make_fog_table(float last_step, const float (&values)[128], gfx::FogStep (&table)[128]) {
    for (int i = 0; i < 128; ++i) {
        const float value = values[i], step = i < 127 ? values[i + 1] - value : last_step;
        uint32_t whole = 0, bits = 0;   // 1/2048; the step is a signed number of 13 bits
        if (value > 0.0f && std::isfinite(value))
            whole = value * 2048.0f < 2048.0f ? crt::to_u32(value * 2048.0f) : 2047;
        if (step != 0.0f && std::isfinite(step)) {
            const float moved = std::clamp((step + 2.0f) * 2048.0f, 0.0f, 8191.0f);
            bits = crt::to_u32(moved < 4096.0f ? moved + 4096.0f : moved - 4096.0f);
        }
        // A step a hair below 0 rounds up to a 14th bit, which the original leaves in the value's lowest.
        whole |= bits >> 13;
        bits &= 0x1FFF;
        table[i] = {static_cast<uint16_t>(whole), static_cast<int16_t>(bits < 0x1000 ? static_cast<int>(bits) : static_cast<int>(bits) - 0x2000)};
    }
}

void tell_fog(gfx::DrawSettings& told) {
    if (g_fog.m_changed) {
        told.fog.on = g_fog.m_on;
        told.fog.flipped = g_fog.m_flipped;
        std::copy_n(g_fog.m_color, 3, told.fog.color);
        told.changed |= gfx::kFog;
        g_fog.m_changed = false;
    }
    if (g_fog.m_table_changed) {
        std::copy_n(g_fog_table, 128, told.fog.table);
        told.changed |= gfx::kFogTable;
        g_fog.m_table_changed = false;
    }
}

}  // namespace msr::game
