// The settings of a draw that aren't textures or colors: blending, tests, culling, the depth range and the viewport.
// Each setter keeps what it was given and leaves what it means to the graphics chip in g_draw_state; tell_changes (draw.h)
// passes that on. docs/graphics.md, "The settings".
#pragma once
#include <cstdint>
#include <memory>

#include "platform/gfx/draw_settings.h"

namespace msr::game {

// What the chip is to do. At 0x00425214 the original fills it with the values given here.
struct DrawState {
    static constexpr uint32_t k3dsSize = 0x80;

    bool m_blend = false;               // +0x00
    uint8_t m_color_equation = 0;       // +0x01
    uint8_t m_alpha_equation = 0;       // +0x02
    uint8_t m_color_source = 6;         // +0x03
    uint8_t m_alpha_source = 6;         // +0x04
    uint8_t m_color_target = 7;         // +0x05
    uint8_t m_alpha_target = 7;         // +0x06
    uint8_t m_blend_color[4] = {255, 255, 255, 255};   // +0x07
    // +0x0C not kept, 4 bytes: the address of this
    // +0x10 not kept, 8 bytes: logic operations, which nothing turns on
    // +0x18 not kept, 24 bytes: shadow maps, which nothing turns on
    bool m_alpha_test = false;          // +0x30
    uint8_t m_alpha_reference = 0;      // +0x31
    uint8_t m_alpha_compare = 0;        // +0x32
    // +0x34 not kept, 4 bytes: the address of this
    bool m_stencil = false;             // +0x38
    uint8_t m_stencil_write_mask = 255;   // +0x39
    uint8_t m_stencil_compare = 1;      // +0x3C
    uint32_t m_stencil_reference = 0;   // +0x40
    uint32_t m_stencil_mask = 255;      // +0x44
    uint8_t m_stencil_fail = 0;         // +0x48
    uint8_t m_stencil_depth_fail = 0;   // +0x49
    uint8_t m_stencil_pass = 0;         // +0x4A
    // +0x4C not kept, 4 bytes: the address of this
    uint8_t m_color_mask = 15;          // +0x50
    bool m_depth_test = true;           // +0x54
    bool m_depth_write = true;          // +0x55
    uint8_t m_depth_compare = 4;        // +0x56
    // +0x58 not kept, 4 bytes: the address of this
    bool m_cull = true;                 // +0x5C
    uint8_t m_cull_face = 1;            // +0x5D
    uint8_t m_front_face = 1;           // +0x5E
    // +0x60 not kept, 4 bytes: the address of this
    float m_depth_by_w = 0.0f;          // +0x64, not 0: depth is z / this, not z / w
    bool m_depth_offset_on = false;     // +0x68
    float m_depth_offset = 0.0f;        // +0x6C
    float m_depth_near = 0.0f;          // +0x70
    float m_depth_far = 1.0f;           // +0x74
    uint8_t m_depth_bits = 24;          // +0x78
    // +0x7C not kept, 4 bytes: the address of this
};

// A picture that is drawn in, lying on its side as the 3DS's screens do.
struct DrawTarget {
    static constexpr uint32_t k3dsSize = 0x48;

    uint32_t m_place;                   // +0x00, in the 3DS's video memory; ours leaves it 0
    float m_clear_color[4];             // +0x10
    float m_clear_depth;                // +0x34
    uint8_t m_clear_stencil;            // +0x38
    uint32_t m_height;                  // +0x40, of the upright picture
    uint32_t m_width;                   // +0x44
};
extern DrawTarget g_targets[2];         // @ 0x0077757C, the second for the right eye

// What the game's code asked for, in its own numbers, and what of it isn't told yet.
struct DrawRequest {
    bool m_color_writes = true;         // +0x00
    bool m_blend = false;               // +0x01
    bool m_alpha_test = false;          // +0x02
    bool m_depth_test = true;           // +0x03
    bool m_depth_write = true;          // +0x04
    bool m_stencil = false;             // +0x05
    uint8_t m_alpha_reference = 0;      // +0x06
    uint8_t m_screen = 0;               // +0x07, 2: the touch screen
    bool m_target_changed = true;       // +0x08
    bool m_viewport_changed = true;     // +0x09
    bool m_state_changed = true;        // +0x0A
    bool m_blend_changed = true;        // +0x0B
    int32_t m_stencil_fail = 0;         // +0x14
    int32_t m_stencil_depth_fail = 0;   // +0x18
    int32_t m_stencil_pass = 0;         // +0x1C
    int32_t m_stencil_compare = 0;      // +0x20
    int32_t m_stencil_reference = 0;    // +0x24
    int32_t m_stencil_mask = 0;         // +0x28
    int32_t m_cull = 2;                 // +0x2C
    int32_t m_blend_source = 1;         // +0x30
    int32_t m_blend_target = 0;         // +0x34
    int32_t m_blend_equation = 0;       // +0x38
    int32_t m_alpha_compare = 0;        // +0x3C
    int32_t m_depth_compare = 5;        // +0x40
    float m_depth_by_w = 1.0f;          // +0x44
    float m_depth_near = 0.0f;          // +0x48
    float m_depth_far = 1.0f;           // +0x4C
    uint32_t m_target = 0;              // +0x68, which of g_targets
    DrawTarget* m_target_now = nullptr;   // +0x6C
    int32_t m_viewport = 0;             // +0x70, from 1
    const DrawState* m_kept_told = nullptr;   // +0x74, the last of these told
    const DrawState* m_kept = nullptr;  // +0x78, a material's own state, made once; null: g_draw_state holds all
    // +0x7C not kept, 8 bytes: the size of the material's commands
};

struct ViewportRequest {
    static constexpr uint32_t k3dsSize = 0x10;

    int32_t m_y;        // +0x00, of the upright picture, as are the others: the 3DS's screens lie on their side
    int32_t m_x;        // +0x04
    int32_t m_height;   // +0x08
    int32_t m_width;    // +0x0C
};

extern DrawState g_draw_state;             // @ 0x00777628
extern DrawRequest g_draw_request;         // @ 0x0070B094
extern ViewportRequest g_viewports[50];    // @ 0x007776A8
extern uint8_t g_stencil_operations[8];    // @ 0x0070B120

// @ 0x00549DA8, with 0x00170D98. 0 the top screen, 2 the touch screen; both through the same target, one after the other. 1 the
// right eye's.
void choose_screen(uint32_t screen);
void settle_target();                             // @ 0x00170D98
// The part of the screen drawn in from here on, until it is taken away; the first two stay.
void add_viewport(const ViewportRequest& viewport);   // @ 0x00152B78
void take_viewport();                             // @ 0x00152B50
void restart_state();                             // the end of 0x0054A10C, without the pictures the game draws into (0x0054A078)

// The game's numbers for compares are the chip's with 0 and 1 the other way around: 0 always, 1 never.
void set_blend(bool on);                          // @ 0x00170884
void set_blend_equation(int equation);            // @ 0x001707C8, 0 add to 4 the larger
void set_blend_factors(int source, int target);   // @ 0x001709C0, 0 to 9
void set_color_writes(bool on);                   // @ 0x001708B4
void set_cull(int mode);                          // @ 0x001708F0, 2 and 3 the two ways of turning, 4 nothing
void set_alpha_test(bool on);                     // @ 0x00170960
void set_alpha_reference(float reference);        // @ 0x00549E0C, 0 to 1
void set_alpha_compare(int compare);              // @ 0x00549E6C
void set_depth_test(bool on);                     // @ 0x00170990
void set_depth_write(bool on);                    // @ 0x00170B1C
void set_depth_compare(int compare);              // @ 0x00170B90
void set_depth_range(float by_w, float near_depth, float far_depth);   // @ 0x001B4760
void set_stencil(bool on);                        // @ 0x00549B20
void set_stencil_compare(int compare, int reference, int mask);        // @ 0x00549B9C

// @ 0x00549A24. What becomes of the stencil; each operation is 0 to 7. The original looks the chip's numbers up in a table
// that holds only zeros (0x0070B120), so every operation is "keep".
void set_stencil_operations(int compared, int fail, int depth_fail, int pass);

std::unique_ptr<DrawState> keep_state();          // @ 0x0054BB9C, for a material: all as it is set now
void use_kept_state(const DrawState& kept);       // @ 0x0054BC18
void drop_kept_state();                           // @ 0x00192D74, no material's own state from here on

void tell_viewport(gfx::DrawSettings& told);                              // @ 0x005C79DC and its caller
void tell_state(const DrawState& state, gfx::DrawSettings& told);         // @ 0x005C6634
void tell_material_state(const DrawState& state, gfx::DrawSettings& told);   // @ 0x0054A220, without the depth settings
void tell_depth_range(const DrawState& state, gfx::DrawSettings& told);   // @ 0x005C6A80
void tell_depth(const DrawState& state, gfx::DrawSettings& told);         // @ 0x005C6EAC
void tell_blend_rule(const DrawState& state, gfx::DrawSettings& told);    // 0x00549998

}  // namespace msr::game
