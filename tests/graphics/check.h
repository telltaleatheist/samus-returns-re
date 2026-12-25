// What the renderer's test programs share: counting what is wrong, and made-up settings and textures.
#pragma once
#include <SDL3/SDL.h>

#include <array>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <vector>

#include "platform/gfx/draw_settings.h"
#include "platform/gfx/shader_draw.h"

inline int failures = 0;

#define CHECK(what)                                                   \
    do {                                                              \
        if (!(what)) {                                                \
            std::printf("%s:%d: %s\n", __FILE__, __LINE__, #what);    \
            ++failures;                                               \
        }                                                             \
    } while (0)

inline void same(const char* what, long long got, long long wanted) {
    if (got != wanted) {
        std::printf("%s: %lld, not %lld\n", what, got, wanted);
        ++failures;
    }
}

inline int finish(const char* what) {
    std::printf(failures ? "%s: %d wrong\n" : "%s: all as worked out\n", what, failures);
    return failures ? 1 : 0;
}

// The bytes SDL's structs keep between and after their fields, which nothing promises.
inline void fill_padding(msr::gfx::PixelRules& r, int with) {
    constexpr size_t blend = offsetof(SDL_GPUColorTargetBlendState, padding1), depth = offsetof(SDL_GPUDepthStencilState, padding1);
    std::memset(reinterpret_cast<char*>(&r.blend) + blend, with, sizeof r.blend - blend);
    std::memset(reinterpret_cast<char*>(&r.depth_stencil) + depth, with, sizeof r.depth_stencil - depth);
}

using Color = std::array<uint8_t, 4>;

// Every stage hands on what it was given; nothing blended, tested or cut away.
inline msr::gfx::DrawSettings plain_settings(uint32_t width, uint32_t height) {
    msr::gfx::DrawSettings s = {};
    s.viewport = {0, 0, width, height};
    s.blend.color_source = s.blend.alpha_source = 1;
    s.alpha_test.compare = 1;
    s.depth = {false, false, 1, 15};
    s.target_writes = {true, true, true};
    s.textures[0].kind = 5;
    for (msr::gfx::Stage& stage : s.stages)
        stage.color_sources[0] = stage.alpha_sources[0] = 15;
    // x to the right and y up over the whole picture, both from 0 to 1, as the flat program turns them.
    s.numbers.rows[25][1] = -2, s.numbers.rows[25][3] = 1;
    s.numbers.rows[26][0] = 2, s.numbers.rows[26][3] = -1;
    return s;
}

struct Corner {
    float place[2];
    float color[4];
    float uv[2];
};

// Two triangles from (left, low) to (right, high), counterclockwise as they are seen, uv 0, 0 at the top left.
struct Quad {
    std::array<Corner, 4> corners;
    std::array<uint8_t, 6> indices = {0, 1, 2, 2, 1, 3};

    explicit Quad(std::array<float, 4> color, float left = 0, float low = 0, float right = 1, float high = 1) {
        for (int i = 0; i < 4; ++i) {
            const bool r = i & 1, h = i & 2;
            corners[size_t(i)] = {{r ? right : left, h ? high : low}, {color[0], color[1], color[2], color[3]}, {r ? 1.0f : 0.0f, h ? 0.0f : 1.0f}};
        }
    }

    // Told in the settings, with the vertex program.
    msr::gfx::Draw draw(msr::gfx::DrawSettings& s, const char* program = "shader_hud_ctr") const {
        const uint32_t stride = sizeof(Corner), whole = sizeof corners;
        s.program = program;
        s.inputs[0] = {2, 3, corners[0].place, stride, whole, {}};
        s.inputs[1] = {4, 3, corners[0].color, stride, whole - uint32_t(offsetof(Corner, color)), {}};
        s.inputs[2] = {2, 3, corners[0].uv, stride, whole - uint32_t(offsetof(Corner, uv)), {}};
        s.changed |= msr::gfx::kProgram | msr::gfx::kVertices;
        return {indices.data(), uint32_t(indices.size()), false};
    }
};

// SDL for a program that asks the graphics card. The tests' harness names SDL's dummy screen, which has none; no window is made, and
// the program stays in the background.
inline bool start_unseen() {
    SDL_ResetHint(SDL_HINT_VIDEO_DRIVER);
#if defined(__APPLE__)
    SDL_SetHintWithPriority(SDL_HINT_VIDEO_DRIVER, "cocoa", SDL_HINT_OVERRIDE);
#elif defined(_WIN32)
    SDL_SetHintWithPriority(SDL_HINT_VIDEO_DRIVER, "windows", SDL_HINT_OVERRIDE);
#else
    SDL_SetHintWithPriority(SDL_HINT_VIDEO_DRIVER, "offscreen", SDL_HINT_OVERRIDE);
#endif
    SDL_SetHint(SDL_HINT_MAC_BACKGROUND_APP, "1");
    if (!SDL_Init(SDL_INIT_VIDEO)) {
        std::printf("SDL: %s\n", SDL_GetError());
        return false;
    }
    return true;
}
