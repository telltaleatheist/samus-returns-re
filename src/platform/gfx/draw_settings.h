// What the game tells our renderer: how the next draw looks, as plain values. docs/graphics.md, "What the renderer is told".
// The numbers are the 3DS graphics chip's own, as libctru's gpu/enums.h (zlib) names them.
#pragma once
#include <cstdint>

namespace msr::gfx {

// Settings hold until they are told again. These name the parts told since the last draw.
enum Changed : uint32_t {
    kViewport = 1 << 0,
    kBlend = 1 << 1,
    kBlendColor = 1 << 2,
    kAlphaTest = 1 << 3,
    kStencil = 1 << 4,
    kDepth = 1 << 5,
    kDepthRange = 1 << 6,
    kCull = 1 << 7,
    kTargetWrites = 1 << 8,
    kTexture0 = 1 << 9,        // the units after it follow
    kStage0 = 1 << 12,         // the stages after it follow
    kStageColors = 1 << 18,
    kStageBuffer = 1 << 19,
    kFog = 1 << 20,
    kFogTable = 1 << 21,
    kProgramSwitches = 1 << 22,
    kProgram = 1 << 23,
    kVertices = 1 << 24,
    kLights = 1 << 25,         // anything of Lighting
};

struct Viewport {
    uint32_t x, y, width, height;
};

// Off is add, one, zero.
struct Blend {
    uint8_t color_equation, alpha_equation;   // 0 add, 1 subtract, 2 reverse subtract, 3 the smaller, 4 the larger
    uint8_t color_source, alpha_source, color_target, alpha_target;   // the factors
    uint8_t color[4];
};

// Compares: 0 never, 1 always, 2 equal, 3 not equal, 4 less, 5 less or equal, 6 greater, 7 greater or equal.
struct AlphaTest {
    bool on;
    uint8_t reference, compare;
};

struct Stencil {
    bool on;
    uint8_t compare, write_mask, reference, mask;
    uint8_t fail, depth_fail, pass;   // 0 keep, 1 zero, 2 replace, 3 and 4 one more or less, 5 invert, 6 and 7 the same, wrapping
};

struct Depth {
    bool test, write;
    uint8_t compare;
    uint8_t color_mask;   // bits 0 to 3: red, green, blue, alpha
};

// Whether the target takes color, depth and stencil at all. Both this and Depth must allow a write.
struct TargetWrites {
    bool color, depth, stencil;
};

// depth = z * scale + offset, z from -1 to 0; by_w: times w as well, so that it counts evenly with the distance.
struct DepthRange {
    bool by_w;
    float scale, offset;
};

struct TextureUnit {
    uint8_t kind;             // 0 flat, 1 cube, 2 shadow, 3 projected, 4 shadow cube, 5 none (units 1 and 2: 0 none, else flat)
    const void* texels;       // as the game's file has them
    uint16_t width, height;
    uint8_t format;           // 0 to 13: RGBA8, RGB8, RGBA5551, RGB565, RGBA4, LA8, HILO8, L8, A8, LA4, L4, A4, ETC1, ETC1A4
    uint8_t wrap_s, wrap_t;   // 0 edge, 1 border, 2 repeat, 3 mirror
    bool magnify_linear;
    uint8_t minify;           // 0 nearest, 3 linear, no smaller sizes; 1, 2 nearest and 4, 5 linear, in the nearest size or between two
    float size_bias;          // sizes 0 when `minify` uses no smaller ones, as are the next two
    uint8_t first_size, last_size;
    uint8_t border[4];
};

// One of the six steps that mix a pixel's color.
struct Stage {
    uint8_t combine[2], scale[2];             // color, alpha
    uint8_t color_sources[3], color_operands[3];
    uint8_t alpha_sources[3], alpha_operands[3];
    uint8_t color[4];                         // the constant
};

struct StageBuffer {
    bool keeps_color[4], keeps_alpha[4];      // stages 1 to 4: whether each one's result goes on into the buffer
    uint8_t start[4];
};

struct FogStep {
    uint16_t value;   // 1/2048
    int16_t step;     // to the next value, 1/2048
};

struct Fog {
    bool on, flipped;
    uint8_t color[3];
    FogStep table[128];
};

struct LightStep {
    uint16_t value;   // 1/4096
    int16_t step;     // to the next value, 1/2048
};

// 256 steps from 0 to 1.
struct LightTable {
    bool on;
    bool from_minus_one;      // it runs from -1 to 1 instead
    uint8_t looked_up_by;     // the cosine between: 0 the normal and halfway from light to eye, 2 the normal and the eye, 3 the light and the normal
    uint8_t scale;            // of what it gives: 0 to 3 once, 2, 4, 8 times; 6 a quarter, 7 a half
    LightStep steps[256];
};

// Colors have the material's own in them already. Places are as the eye sees them: the eye at 0, looking along -z.
struct Light {
    bool is_point;            // else from one direction, the same everywhere
    float place[3];           // or the direction towards it
    uint8_t diffuse[3];
    uint8_t highlights[2][3];
    bool falls_off;           // Lighting::falloff looked up by distance * falloff_scale + falloff_offset
    float falloff_scale, falloff_offset;
    bool is_spot, casts_shadow, weakens_highlights[2];   // the last: by its "geometry factor"
    float spot_direction[3];  // from where it points to the light; Lighting::spot looked up by the cosine between it and the way to the light
};

// What a pixel gets from the lights: a first color, of what lies on everything and the diffuse light, and a second, of the highlights.
struct Lighting {
    uint8_t overall[3];
    LightTable highlights[2];
    LightTable fresnel;       // gives alphas
    bool fresnel_alpha[2];    // of the first color, of the second
    bool bumps;               // normals from a texture
    LightStep falloff[256];   // one for all lights, as the game has it
    LightStep spot[256];      // the same
    uint8_t count;            // more than there is room for: counted, not drawn
    uint8_t order[8] = {0, 1, 2, 3, 4, 5, 6, 7};   // which of `lights` those are
    Light lights[8];
};

// The numbers a vertex program reads, by their place in it.
struct ProgramNumbers {
    float rows[96][4];
    uint8_t loops[4][3];
    uint16_t switches;
    uint32_t rows_changed[3];   // a bit for each row told since the last draw
    uint8_t loops_changed;
};

// One of the values a vertex program takes for each corner.
struct VertexInput {
    uint8_t count;       // numbers for each corner, 1 to 4: the program gets 0, 0, 0, 1 for those left out, by position
    uint8_t type;        // 0 int8, 1 uint8, 2 int16, 3 float; whole numbers reach the program unscaled
    const void* data;    // the first corner's; null: every corner has `constant`
    uint32_t stride;     // bytes from one corner to the next
    uint32_t bytes;      // that `data` has. FIX (A): a draw whose indices lead past them is refused
    float constant[4];
};

struct DrawSettings {
    bool touch_screen;          // where it draws, else the top one; holds from draw to draw, with no bit in changed
    Viewport viewport;
    Blend blend;
    AlphaTest alpha_test;
    Stencil stencil;
    Depth depth;
    DepthRange depth_range;
    uint8_t cull;               // 0 nothing, 1 and 2 the faces that turn one way or the other
    TargetWrites target_writes;
    TextureUnit textures[3];
    Stage stages[6];
    StageBuffer stage_buffer;
    Fog fog;
    Lighting lighting;
    ProgramNumbers numbers;
    uint32_t changed;           // of Changed
    const char* program;        // its file's name, without folder and ending; null: none. It lasts as long as the game's list
    VertexInput inputs[12];     // by the program's own numbers; count 0: not given
};

struct Draw {
    const void* indices;
    uint32_t count;
    bool wide;                  // 16-bit indices, else 8-bit
};

// One whole screen filled.
struct ScreenClear {
    bool touch_screen, color, depth;
    float rgba[4];
    float to_depth;
};

// A copy of what is drawn, for the draws that read it: the top screen's picture as it is by now, or an earlier copy made smaller.
struct PictureCopy {
    const void* from;            // an earlier copy's `to`; null: the top screen, which then lies in the texture's first corner
    const void* to;              // what the draws give as the texture's bytes. None are read there
    uint16_t width, height;      // of the copy. Made of an earlier one, all of that is stretched to it
};

class Renderer {
public:
    virtual ~Renderer() = default;
    virtual void draw(const DrawSettings& settings, const Draw& draw) = 0;   // done with every byte it was told of when it returns
    virtual void clear(const ScreenClear& /*what*/) {}
    virtual bool copy_picture(const PictureCopy& /*what*/) { return false; }  // false: it makes none
    virtual void texture_changed(const void* /*texels*/) {}                  // these texels changed, or are about to go
};

}  // namespace msr::gfx
