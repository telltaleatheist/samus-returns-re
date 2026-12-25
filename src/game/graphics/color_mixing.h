// How a pixel's color is mixed from the textures, the light and constant colors, in six stages.
#pragma once
#include <cstdint>

#include "platform/gfx/draw_settings.h"

namespace msr::game {

struct Rgba {
    static constexpr uint32_t k3dsSize = 4;

    uint8_t r;   // +0x00
    uint8_t g;   // +0x01
    uint8_t b;   // +0x02
    uint8_t a;   // +0x03
};

struct MixStage {
    static constexpr uint32_t k3dsSize = 0x18;

    uint8_t m_color_combine;       // +0x00
    uint8_t m_color_operands[3];   // +0x01
    uint8_t m_color_sources[3];    // +0x04
    uint8_t m_color_scale;         // +0x07
    uint8_t m_color_kept;          // +0x08, 1: the result goes on into the buffer
    uint8_t m_alpha_combine;       // +0x09
    uint8_t m_alpha_operands[3];   // +0x0A
    uint8_t m_alpha_sources[3];    // +0x0D
    uint8_t m_alpha_scale;         // +0x10
    uint8_t m_alpha_kept;          // +0x11
    Rgba m_color;                  // +0x12
    // +0x16 not kept, 2 bytes: which stage of the chip's this is
};

struct StageColorChoice {
    int32_t m_color;               // +0x00, which of the constant colors
    bool m_stage_changed;          // +0x04
};

struct ToldColor {
    Rgba m_color;                  // +0x00
    // +0x04 not kept, 4 bytes: which stage of the chip's it goes to
};

// The stages and the buffer.
struct MixStages {
    MixStage m_stages[6];          // +0x00
    Rgba m_buffer_start;           // +0x90
};

struct ColorMixing {
    MixStages m_all;               // +0x00
    Rgba m_colors[6];              // +0x94, the constant colors
    StageColorChoice m_choices[6];   // +0xAC
    // +0xDC not kept, 4 bytes: set to 6 by 0x0054CC20, and nothing that names this object reads it
    ToldColor m_told_colors[6];    // +0xE0
    bool m_colors_changed;         // +0x110
    bool m_stages_changed;         // +0x111
    bool m_buffer_changed;         // +0x112
};

struct KeptLightTable {
    static constexpr uint32_t k3dsSize = 0x408;

    uint8_t m_looked_up_by;        // +0x00, as in LightTableUse
    uint8_t m_from_zero;           // +0x01
    uint8_t m_scale;               // +0x02
    uint8_t m_on;                  // +0x03, off: the table stays as it was told before, which Fresnel's can still be looked up in
    uint16_t m_values[256];        // +0x04, as in gfx::LightStep
    int16_t m_steps[256];          // +0x204
};

// A program's own stages and light tables. In the original these are commands; the places here are only for the tests.
struct KeptPixels {
    MixStages m_stages;            // +0x00
    KeptLightTable m_tables[3];    // +0x94, the first highlight's, the second's, Fresnel's
};

// The chosen program's are told whole when they aren't the last ones told.
struct KeptMixing {
    float m_spot[2];               // +0x00, what a spotlight's table was made for (lights.h)
    const KeptPixels* m_told;      // +0x14
    const KeptPixels* m_current;   // +0x18
    // +0x1C not kept, 8 bytes: how long the commands are
    uint32_t m_light_count;        // +0x24, of the lights on pixels, as last chosen (lights.h)
    // +0x2C not kept, 8 bytes: how long the commands are that say where the lights are, for each eye
};

extern ColorMixing g_color_mixing;             // @ 0x0079FA68
extern KeptMixing g_kept_mixing;               // @ 0x00764564

// `slot` is one of a stage's three inputs.
void set_stage_color_combine(int stage, uint8_t how);     // @ 0x001E587C
void set_stage_alpha_combine(int stage, uint8_t how);     // @ 0x001E5A9C
void set_stage_color_scale(int stage, uint8_t scale);     // @ 0x001E58BC
void set_stage_alpha_scale(int stage, uint8_t scale);     // @ 0x001E5ADC
void set_stage_color_kept(int stage, uint8_t kept);       // @ 0x001E5838
void set_stage_alpha_kept(int stage, uint8_t kept);       // @ 0x001E5A58
void set_stage_color_input(int stage, int slot, uint8_t source, uint8_t operand);   // 0x001E58FC, 0x001E5950, 0x001E59A4
void set_stage_alpha_input(int stage, int slot, uint8_t source, uint8_t operand);   // 0x001E5B1C, 0x001E5B70, 0x001E5BC4
void choose_stage_color(int stage, int color, bool always);   // @ 0x001E5C48
bool set_mix_color(int color, uint8_t r, uint8_t g, uint8_t b, uint8_t a);   // @ 0x00171C8C, true when it changes

void restart_mixing();                            // @ 0x0054CC20, with restart_lights() and restart_fog()

void tell_mixing(gfx::DrawSettings& told);        // @ 0x0054CCF0, as a part of tell_pixels()
void tell_kept_mixing(const KeptPixels& kept, gfx::DrawSettings& told);   // @ 0x001E5EC8
void tell_stage_colors(gfx::DrawSettings& told);  // @ 0x0054D6B8

}  // namespace msr::game
