// The three textures a draw may read, and how each is read. docs/graphics.md, "The settings".
#pragma once
#include <cstdint>
#include <memory>

#include "platform/gfx/draw_settings.h"

namespace msr::game {

// A texture the game has loaded: a record of TexturePool.
struct Texture {
    int32_t m_format;          // +0x0C, 0 to 13; 0x10 and 0x20 also mean 0
    uint16_t m_width;          // +0x10
    uint16_t m_height;         // +0x12
    uint8_t m_sizes;           // +0x14, how many sizes it holds
    const uint8_t* m_texels;   // +0x20
    int32_t m_place;           // +0x24, in the pool's order
};

// What the game's code asked for, in its own numbers. What each member is at the start: 0x005FA448.
struct TextureRequest {
    static constexpr uint32_t k3dsSize = 0x1C;

    int32_t m_wrap_t = -1;      // +0x00
    int32_t m_wrap_s = -1;      // +0x04
    int32_t m_minify = -1;      // +0x08
    int32_t m_magnify = -1;     // +0x0C
    int32_t m_border = 0;       // +0x10, red in the lowest byte
    uint8_t m_kind = 1;         // +0x18, when it is on; the first unit's is 0
    bool m_restarted = true;    // +0x19
    bool m_on = false;          // +0x1A
};

// What the chip is to do. At the start: 0x004254C4.
struct TextureState {
    const uint8_t* m_texels = nullptr;   // +0x00
    uint16_t m_width = 0;       // +0x04
    uint16_t m_height = 0;      // +0x06
    uint8_t m_format = 12;      // +0x08
    uint8_t m_wrap_t = 2;       // +0x09
    uint8_t m_wrap_s = 2;       // +0x0A
    uint8_t m_magnify = 0;      // +0x0B
    uint8_t m_minify = 0;       // +0x0C
    float m_size_bias = 0.0f;   // +0x10
    uint8_t m_first_size = 0;   // +0x14
    uint8_t m_last_size = 0;    // +0x15
    uint8_t m_border[4] = {};   // +0x16
    uint8_t m_kind = 0;         // +0x1C; the first unit's is 5
};

// The first unit's has room for a cube's six faces, which nothing sets.
struct TextureStates {
    TextureState m_first;      // +0x00
    // +0x38 not kept, 4 bytes: the address of this
    TextureState m_second;     // +0x3C
    // +0x5C not kept, 4 bytes: the address of this
    TextureState m_third;      // +0x60
    // +0x80 not kept, 4 bytes: the address of this
    // +0x84 not kept, 36 bytes: a fourth unit's, which no address in the code names
};

struct TextureChanges {
    bool m_unit[3] = {true, true, true};  // +0x00
    bool m_any = true;                    // +0x03
    float m_size_bias = -0.8f;            // +0x04, of every texture: a larger size than the nearest, so sharper. Nothing changes it
    const TextureStates* m_kept_told = nullptr;   // +0x0C, the last of these told
    const TextureStates* m_kept = nullptr;        // +0x10, a material's own, made once; null: g_textures holds all
    // +0x14 not kept, 8 bytes: the size of the material's commands
};

extern TextureStates g_textures;              // @ 0x007ADCE0
extern TextureRequest g_texture_requests[3];  // @ 0x007ADC8C
extern const Texture* g_current_textures[3];  // @ 0x007AD480
extern TextureChanges g_texture_changes;      // @ 0x007646E0

// 0x0054A51C, 0x0054A5DC, 0x0054A69C. Null turns the unit off, but the texture stays the current one: setting it again
// doesn't turn the unit on.
void set_texture(int unit, const Texture* texture);
void set_texture_on(int unit, bool on);        // 0x00171370, 0x001713A4, 0x001713D8
void set_texture_wrap_t(int unit, int wrap);   // 0x0017140C, 0x0054A874, 0x0054A944
void set_texture_wrap_s(int unit, int wrap);   // 0x00171474, 0x0054A8DC, 0x0054A9AC
void set_texture_magnify(int unit, int filter);   // 0x001714DC, 0x0054AA14, 0x0054AAC0: 0 and 1 nearest, 2 and 3 linear
void set_texture_minify(int unit, int filter);    // 0x00171534, 0x0054AA6C, 0x0054AB18: 0 and 1 nearest, 2 linear
void set_texture_border(int unit, int color);  // 0x0054A75C, 0x0054A7B8, 0x0054A814
std::unique_ptr<TextureStates> keep_textures();   // @ 0x0054BACC, for a material: all three as they are set now
void use_kept_textures(const TextureStates& kept);   // @ 0x0054BB48
void drop_kept_textures();                     // @ 0x001934F8, no material's own from here on
void restart_textures();                       // @ 0x0054AB6C, at the start of a frame

// The texture with these texels is gone: no unit reads them any more. The next one set is set, even if
// it has the same record.
void forget_texels(const uint8_t* texels);

uint8_t chip_texture_format(int format);       // @ 0x0054ADD0

void tell_textures(gfx::DrawSettings& told);       // @ 0x0054ABDC
void tell_first_texture(gfx::DrawSettings& told);  // @ 0x0054AE98, for sprites

}  // namespace msr::game
