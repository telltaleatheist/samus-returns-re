// Fog: a color that far pixels fade to.
#pragma once
#include <cstdint>

#include "platform/gfx/draw_settings.h"

namespace msr::game {

struct FogSettings {
    bool m_on;              // +0x00
    bool m_flipped;         // +0x01, the table runs from far to near
    uint8_t m_color[3];     // +0x02
    // +0x08 not kept, 528 bytes: the table as commands; ours is g_fog_table
    bool m_changed;         // +0x218
    bool m_table_changed;   // +0x219
};

extern FogSettings g_fog;             // @ 0x007A07B8
extern gfx::FogStep g_fog_table[128];

void restart_fog();                    // 0x0054CC20
void set_fog(bool on);                 // @ 0x00193AB8
void set_fog_flipped(bool flipped);    // @ 0x00193A94
void set_fog_table(const float (&values)[128]);   // @ 0x00193B04
void set_fog_color(uint8_t r, uint8_t g, uint8_t b);   // @ 0x001538BC

struct FogRange {
    float m_start = 0.0f;              // +0x00
    float m_end = 1.0f;                // +0x04
};
extern FogRange g_fog_range;           // @ 0x00764698
extern float g_fog_values[128];        // @ 0x007ACDB8, the table's values as last made

// @ 0x001535D4. A table that is no fog up to start / end and thickens evenly from there. Nothing for less than 0.001 of change.
void set_fog_range(float start, float end);

// @ 0x001AD820. `last_step`: from the last value on.
void make_fog_table(float last_step, const float (&values)[128], gfx::FogStep (&table)[128]);

void tell_fog(gfx::DrawSettings& told);   // @ 0x0054CECC

}  // namespace msr::game
