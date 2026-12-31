// What a place does to the picture: fog, light and tints, and how they pass over from one place to the next.
// docs/graphics.md, "The surroundings".
#pragma once
#include <cstdint>

#include "game/base/list.h"
#include "game/base/string_id.h"
#include "game/math/vector3.h"

namespace msr::game {

struct PlayerLight;

// One of a level's looks, by name. Speeds are parts of the way in a second; one below a thousandth: at once.
// @ 0x001A78A4, copied @ 0x001C71D4
struct SurroundingsPreset {
    static constexpr uint32_t k3dsSize = 0x17C;

    // Other speeds for whoever comes from the preset of that name. No file of the game's has any.
    struct From {
        static constexpr uint32_t k3dsSize = 0x08;
        StringId m_name;                     // +0x00
        float m_speed = 0.0f;                // +0x04
    };
    struct FromBoth {
        static constexpr uint32_t k3dsSize = 0x0C;
        StringId m_name;                     // +0x00
        float m_speed = 0.0f;                // +0x04
        float m_second_speed = 0.0f;         // +0x08
    };

    float m_fog_speed = 0.0f;                // +0x00
    float m_fog_color[4] = {};               // +0x04
    float m_fog_reach_speed = 0.0f;          // +0x14
    float m_fog_reach = 0.0f;                // +0x18
    List<FromBoth> m_fog_from;               // +0x1C
    float m_overall_speed = 0.0f;            // +0x34
    float m_overall_light[4] = {};           // +0x38
    List<From> m_overall_from;               // +0x48
    float m_depth_speed = 0.0f;              // +0x60
    float m_depth_color[3] = {};             // +0x64
    float m_depth = 0.0f;                    // +0x70
    List<From> m_depth_from;                 // +0x74
    float m_picture_speed = 0.0f;            // +0x8C
    float m_picture_color[4] = {};           // +0x90
    float m_picture_strength_speed = 0.0f;   // +0xA0
    float m_picture_strength = 0.0f;         // +0xA4
    List<FromBoth> m_picture_from;           // +0xA8
    float m_player_speed = 0.0f;             // +0xC0
    float m_player_colors[3][4] = {};        // +0xC4
    float m_player_range_speed = 0.0f;       // +0xF4
    float m_player_range[2] = {};            // +0xF8
    List<FromBoth> m_player_from;            // +0x100
    float m_sky_speed = 0.0f;                // +0x118
    Vector3 m_sky{0, 0, 0};                  // +0x11C
    float m_ground_speed = 0.0f;             // +0x128
    Vector3 m_ground{0, 0, 0};               // +0x12C
    List<FromBoth> m_corner_from;            // +0x138
    float m_bloom_speed = 0.0f;              // +0x150
    Vector3 m_bloom{0, 0, 0};                // +0x154
    List<From> m_bloom_from;                 // +0x160
    StringId m_name;                         // +0x178
};

enum SurroundingNumber : uint32_t {
    kFogColor, kFogReach, kOverallLight, kDepthColor, kPictureColor, kPictureStrength, kPlayerColors, kPlayerRange, kSky, kGround, kBloom, kSurroundingCount
};

// Eleven things on their way from what they were to what the preset has. @ 0x001358AC
struct SurroundingValues {
    static constexpr uint32_t k3dsSize = 0x1CC;

    void step(float delta);                                     // @ 0x00120C4C

    // Each sets off from what the picture has now. A speed near 0: it is there at once.
    void go_to_fog_color(const float (&to)[4], float speed);        // @ 0x001A9A38
    void go_to_fog_reach(float to, float speed);                    // @ 0x00186F14
    void go_to_overall_light(const float (&to)[4], float speed);    // @ 0x001A9B30
    void go_to_depth_color(const float (&to)[3], float depth, float speed);   // @ 0x001A9AC0
    void go_to_picture_color(const float (&to)[4], float speed);    // @ 0x001A9D9C
    void go_to_picture_strength(float to, float speed);             // @ 0x001A9D30
    void go_to_player_colors(const float (&to)[3][4], float speed);   // @ 0x001A9B68
    void go_to_player_range(const float (&to)[2], float speed);     // @ 0x001A9E1C
    void go_to_sky(const Vector3& to, float speed);                 // @ 0x001A9EBC
    void go_to_ground(const Vector3& to, float speed);              // @ 0x001A9F18
    void go_to_bloom(const Vector3& to, float speed);               // @ 0x001A9F74

    float m_fog_set_off[4] = {1, 1, 1, 1};       // +0x00, as the next, and nothing reads it
    float m_fog_from[4] = {1, 1, 1, 1};          // +0x10
    float m_fog_to[4] = {1, 1, 1, 1};            // +0x20
    float m_reach_set_off = 1.0f;                // +0x30, nor this
    float m_reach_from = 1.0f;                   // +0x34
    float m_reach_to = 1.0f;                     // +0x38
    float m_overall_from[4] = {1, 1, 1, 1};      // +0x3C
    float m_overall_to[4] = {1, 1, 1, 1};        // +0x4C
    Vector3 m_depth_color_from{0, 0, 0};         // +0x5C
    Vector3 m_depth_color_to{0, 0, 0};           // +0x68
    float m_depth_from = 0.0f;                   // +0x74, nothing reads it: the depth jumps
    float m_depth_to = 0.0f;                     // +0x78
    float m_picture_from[4] = {1, 1, 1, 1};      // +0x7C
    float m_picture_to[4] = {1, 1, 1, 1};        // +0x8C
    float m_strength_from = 0.0f;                // +0x9C
    float m_strength_to = 0.0f;                  // +0xA0
    struct Colors {
        static constexpr uint32_t k3dsSize = 0x20;
        float from[4] = {1, 1, 1, 1};            // +0x00
        float to[4] = {1, 1, 1, 1};              // +0x10
    } m_player_colors[3];                        // +0xA4
    float m_player_range_from[2] = {};           // +0x104
    float m_player_range_to[2] = {};             // +0x10C
    Vector3 m_sky_from{0, 0, 0};                 // +0x114
    Vector3 m_sky_to{0, 0, 0};                   // +0x120
    Vector3 m_ground_from{0, 0, 0};              // +0x12C
    Vector3 m_ground_to{0, 0, 0};                // +0x138
    Vector3 m_bloom_from{0, 0, 0};               // +0x144
    Vector3 m_bloom_to{0, 0, 0};                 // +0x150
    Vector3 m_bloom{0, 0, 0};                    // +0x15C, told to the world's drawer
    // By SurroundingNumber. FIX (A): the original leaves these as the memory was; ours begin at 0.
    float m_at[kSurroundingCount] = {};          // +0x168, 0 to 1
    float m_speed[kSurroundingCount] = {};       // +0x194
    bool m_done[kSurroundingCount] = {};         // +0x1C0

 private:
    void set_off(SurroundingNumber which, float speed);         // @ 0x001C8900
    void move_on(SurroundingNumber which, float delta);         // @ 0x0014B698
};

// @ 0x00186DB0
struct Surroundings {
    static constexpr uint32_t k3dsSize = 0x1F8;

    void start();                                               // 0x0011066C, less its flags for sounds and scripts
    void begin_level(bool has_looks);                           // in 0x001644F4, once its file was read
    void step(float delta, const Vector3* her, float now);      // @ 0x00110718, with the player's place, null without one, and the seconds since the start
    void apply(const SurroundingsPreset* preset, bool at_once);   // @ 0x001D092C

    // +0x00 not kept, 4 bytes: the level's presets, sounds and music
    StringId m_name;                             // +0x04, the preset's
    SurroundingValues m_values;                  // +0x08
    // +0x1D4 not kept, 8 bytes: the sounds
    PlayerLight* m_light = nullptr;              // +0x1DC, player_light.h
    bool m_has_light = false;                    // +0x1E0, on from the first level on
    // +0x1E1 not kept, 23 bytes: whether there is fog, and what scripts lock
};
extern Surroundings* g_surroundings;             // @ 0x0076F28C

// What the picture has now, and setting it: the renderer's.
void mix(const float (&from)[4], const float (&to)[4], float at, float (&out)[4]);   // of two colors, each number from 0 to 1. @ 0x001D503C
void set_world_fog_color(const float (&color)[4]);      // @ 0x0013FDD4 with 0, the world's pass
void world_fog_color(float (&color)[4]);                // @ 0x001D9BAC
void set_world_fog_reach(float reach);                  // @ 0x00155454
float world_fog_reach();                                // @ 0x001D993C
void turn_world_fog(bool on);                           // @ 0x001B73A8 with 0, 0x0058FD88
void set_world_fog_range(float start, float end);       // @ 0x0012BB44
void turn_own_light_off();                              // 0x001B7478 with 0, the one the world begins with

}  // namespace msr::game
