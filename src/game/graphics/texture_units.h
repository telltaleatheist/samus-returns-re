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

// What the game's code asked for, in its own numbers.
struct TextureRequest {
    static constexpr uint32_t k3dsSize = 0x1C;

    int32_t m_wrap_t;       // +0x00
    int32_t m_wrap_s;       // +0x04
    int32_t m_minify;       // +0x08
    int32_t m_magnify;      // +0x0C
    int32_t m_border;       // +0x10, red in the lowest byte
    uint8_t m_kind;         // +0x18, when it is on
    bool m_restarted;       // +0x19
    bool m_on;              // +0x1A
};

// What the chip is to do.
struct TextureState {
    const uint8_t* m_texels;   // +0x00
    uint16_t m_width;          // +0x04
    uint16_t m_height;         // +0x06
    uint8_t m_format;          // +0x08
    uint8_t m_wrap_t;          // +0x09
    uint8_t m_wrap_s;          // +0x0A
    uint8_t m_magnify;         // +0x0B
    uint8_t m_minify;          // +0x0C
    float m_size_bias;         // +0x10
    uint8_t m_first_size;      // +0x14
    uint8_t m_last_size;       // +0x15
    uint8_t m_border[4];       // +0x16
    uint8_t m_kind;            // +0x1C
};

// The first unit's has room for a cube's six faces, which nothing sets.
struct TextureStates {
    TextureState m_first;      // +0x00
    // +0x38 not kept, 4 bytes: the address of this
    TextureState m_second;     // +0x3C
    // +0x5C not kept, 4 bytes: the address of this
    TextureState m_third;      // +0x60
    // +0x80 not kept, 4 bytes: the address of this
};

struct TextureChanges {
    bool m_unit[3];                       // +0x00
    bool m_any;                           // +0x03
    float m_size_bias;                    // +0x04, for a texture set from now on
    const TextureStates* m_kept_told;     // +0x0C, the last of these told
    const TextureStates* m_kept;          // +0x10, a material's own, made once; null: g_textures holds all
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
