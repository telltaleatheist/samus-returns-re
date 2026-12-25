// What a shader file says of pixels: the six mixing stages, and the lights' tables. docs/graphics.md, "The shader files".
#pragma once
#include <cstddef>
#include <cstdint>

#include "game/graphics/color_mixing.h"

namespace msr::game {

struct Drawer;
struct Material;

struct PixelStage {
    static constexpr uint32_t k3dsSize = 0x4C;

    uint32_t m_color_combine;       // +0x00
    uint32_t m_color_sources[3];    // +0x04
    uint32_t m_color_operands[3];   // +0x10
    uint32_t m_color_kept;          // +0x1C
    uint32_t m_color_scale;         // +0x20
    uint32_t m_alpha_combine;       // +0x24
    uint32_t m_alpha_sources[3];    // +0x28
    uint32_t m_alpha_operands[3];   // +0x34
    uint32_t m_alpha_kept;          // +0x40
    uint32_t m_alpha_scale;         // +0x44
    uint32_t m_color;               // +0x48, which of the constant colors
};

struct PixelSettings {
    static constexpr uint32_t k3dsSize = 0xE1C;

    uint32_t m_light_setup;         // +0x00
    // Three tables for the lights. What sets them apart belongs to the lights, which aren't ported.
    bool m_first_on;                // +0x04
    bool m_first_flag;              // +0x05
    uint32_t m_first_input;         // +0x08
    uint32_t m_first_scale;         // +0x0C
    uint32_t m_first_table[256];    // +0x10
    bool m_first_for_lights;        // +0x410
    bool m_second_on;               // +0x411
    bool m_second_flag;             // +0x412
    uint32_t m_second_input;        // +0x414
    uint32_t m_second_scale;        // +0x418
    uint32_t m_second_table[256];   // +0x41C
    bool m_second_for_lights;       // +0x81C
    bool m_third_on;                // +0x81D
    bool m_third_flag;              // +0x81E
    uint32_t m_third_input;         // +0x820
    uint32_t m_third_scale;         // +0x824
    uint32_t m_third_table[256];    // +0x828
    bool m_third_colors;            // +0xC28
    bool m_third_alphas;            // +0xC29
    uint32_t m_unread[5];           // +0xC2C, nothing here reads them
    PixelStage m_stages[6];         // +0xC40
    uint32_t m_stage_count;         // +0xE08
    bool m_lit;                     // +0xE10, a stage takes one of the light's two colors
    bool m_takes_color;             // +0xE11, a stage takes its constant color
    MixStages* m_kept;              // +0xE14, all the stages as this left them; made when first chosen
    // +0xE18 not kept, 4 bytes: how long the commands are that the original keeps there
};

// The lights, which aren't ported. Null: nothing happens.
struct LightHooks {
    void (*settle)(const PixelSettings& pixels, bool first) = nullptr;   // 0x001E5810 to 0x001E5E74, as called by 0x0019391C
    void (*tell_vertex_lights)(Drawer& drawer) = nullptr;                // 0x0019A2A4
    void (*tell_lights)() = nullptr;                                     // 0x00193ADC
    void (*take_colors)(const Material& material) = nullptr;             // 0x0054C130, 0x0054C1C0, 0x0054C178, 0x0054C208, 0x0054C250
};
extern LightHooks g_light_hooks;

// Reads the settings from a shader file. False when the data ends too early.
bool read_pixel_settings(const uint8_t* data, size_t size, PixelSettings* out);   // @ 0x0054B494

// Makes them the ones in use.
void settle_pixels(PixelSettings& pixels);        // the second half of 0x0019391C

}  // namespace msr::game
