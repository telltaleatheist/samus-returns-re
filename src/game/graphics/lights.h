// The lights that fall on what is drawn: which ones, how strong, and what a program and a material make of them.
// docs/graphics.md, "The lights".
#pragma once
#include <cstdint>

#include "game/base/list.h"
#include "game/math/vector3.h"
#include "platform/gfx/draw_settings.h"

namespace msr::game {

struct Drawer;
struct DrawnLight;

enum LightKind : int32_t { kNoLight = 0, kDirectionLight = 1, kSpotLight = 2, kPointLight = 3, kLightOnEverything = 4 };

struct SceneLight;

// What a file moves of a light. light_file.h
struct LightMotion {
    virtual ~LightMotion() = default;
    virtual void go_to(SceneLight& light, float step) const = 0;
};

// A light of the scene, as the drawer looks into it. @ 0x00194A08, whose values these are.
struct SceneLight {
    static constexpr uint32_t k3dsSize = 0xCC;

    SceneLight() = default;
    ~SceneLight() { delete m_motion; }    // @ 0x005572F8
    SceneLight(const SceneLight&) = delete;
    SceneLight& operator=(const SceneLight&) = delete;

    uint8_t m_kind = kNoLight;            // +0x14, a LightKind
    Vector3 m_place{0, 0, 0};             // +0x18
    Vector3 m_direction{0, 0, 0};         // +0x24
    float m_diffuse_color[4] = {};        // +0x30, what m_diffuse was made from
    float m_ambient_color[4] = {};        // +0x40
    float m_highlight_colors[2][4] = {};  // +0x50
    uint8_t m_diffuse[3] = {};            // +0x70
    uint8_t m_ambient[3] = {};            // +0x73, for everything alike, which 0x0058AE38 passes over
    uint8_t m_highlights[2][3] = {};      // +0x76
    float m_nearest = 0.0f;               // +0x7C, it falls off from here to m_farthest
    float m_farthest = 0.0f;              // +0x80
    float m_angles[2] = {};               // +0x84, a spot's, in degrees
    float m_strength = 1.0f;              // +0x8C
    uint32_t m_past_end = 0;              // +0x90, 0: it stays at the end, 1: it goes round
    float m_length = 0.0f;                // +0x94
    LightMotion* m_motion = nullptr;      // +0x98, the first of eight parts in the original
    // +0x9C not kept, 28 bytes: the other parts
    float m_time = 0.0f;                  // +0xB8, in steps, whatever a step takes
    float m_corner_strength = 4.0f;       // +0xBC, of light at the corners
    float m_pixel_strength = 1.0f;        // +0xC0, only DrawnLight::step uses it
    float m_strength_too = 1.0f;          // +0xC4, times m_strength
    uint8_t m_at_corners = 0;             // +0xC8, not 0: it falls on corners, in the vertex program, and not on pixels
    // +0xC9 not kept, 1 byte: 0 from the start

    void set_diffuse(const float (&color)[4]) { set(color, m_diffuse_color, m_diffuse); }              // @ 0x001540D8
    void set_ambient(const float (&color)[4]) { set(color, m_ambient_color, m_ambient); }              // @ 0x00154090
    void set_highlight(int which, const float (&color)[4]) { set(color, m_highlight_colors[which], m_highlights[which]); }   // @ 0x00154120, 0x00154168

    void go_to(float step);               // @ 0x001E73C8, moves it to there

 private:
    static void set(const float (&color)[4], float (&kept)[4], uint8_t (&bytes)[3]);
};

// How a program looks something up in a table (gfx::LightTable).
struct LightTableUse {
    static constexpr uint32_t k3dsSize = 4;

    uint8_t m_looked_up_by;               // +0x00
    uint8_t m_from_zero;                  // +0x01, 0: from -1
    uint8_t m_scale;                      // +0x02
};

// One light with the material's colors in it, as it was told last.
struct ToldLight {
    static constexpr uint32_t k3dsSize = 0x2C;

    uint8_t m_number;                     // +0x00
    // +0x01 not kept, 1 byte: whether it lights both sides, which nothing sets
    uint8_t m_weakens[2];                 // +0x02, a highlight each
    uint8_t m_diffuse[3];                 // +0x04
    uint8_t m_ambient[3];                 // +0x07, always black: 0x0058AE38 gives every light a black one
    uint8_t m_highlights[2][3];           // +0x0A
    // +0x10 not kept, 28 bytes: where it is and how it falls off, in the 3DS's formats; ours goes to the renderer at once
};

// One light as the scene has it.
struct GivenLight {
    static constexpr uint32_t k3dsSize = 0x38;

    int32_t m_kind;                       // +0x00
    uint8_t m_ambient[3];                 // +0x04
    uint8_t m_diffuse[3];                 // +0x08
    uint8_t m_highlights[2][4];           // +0x0C, the fourth isn't used
    float m_nearest;                      // +0x14
    float m_farthest;                     // +0x18
    Vector3 m_place;                      // +0x1C
    Vector3 m_direction;                  // +0x28
    bool m_on;                            // +0x34
    bool m_changed;                       // +0x35
};

constexpr int kLightCount = 8;

struct Lights {
    static constexpr uint32_t k3dsSize = 0xB94;

    uint8_t m_told_overall[3];            // +0x000
    ToldLight m_told[kLightCount];        // +0x004
    uint8_t m_counts[kLightCount];        // +0x164, the first always does, if only in black
    uint8_t m_is_spot[kLightCount];       // +0x16C
    uint8_t m_falls_off[kLightCount];     // +0x174
    // +0x17C not kept, 8 bytes: which cast a shadow; nothing sets it
    uint8_t m_setup;                      // +0x184, which tables the 3DS's chip has at hand; another isn't looked into, even when it is on
    uint8_t m_fresnel_alphas;             // +0x185, 1: the first color's, 2: the second's
    // +0x186 not kept, 9 bytes: shadows and bumps, which nothing sets
    uint8_t m_first_on;                   // +0x18F
    uint8_t m_second_on;                  // +0x190
    // +0x191 not kept, 1 byte: the tables for reflections, which nothing sets
    LightTableUse m_uses[7];              // +0x194: the first highlight's, the second's, a spot's, Fresnel's, three for reflections
    uint8_t m_on_everything[3];           // +0x1B0, what falls on everything alike
    // +0x1B4 not kept, 1033 bytes: the falloff's table as commands; ours is in g_light_steps
    bool m_falloff_changed;               // +0x5BD
    // +0x5C0 not kept, 1033 bytes: a spot's, the same
    bool m_spot_changed;                  // +0x9C9
    uint8_t m_fresnel_for_first;          // +0x9CC
    uint8_t m_fresnel_for_second;         // +0x9CD
    GivenLight m_given[kLightCount];      // +0x9D0
    // +0xB90 not kept, 1 byte: that something here changed, which nothing seen reads
};
extern Lights g_lights;                   // @ 0x0079EED4

// A table of the program's, for a highlight or Fresnel.
struct MaterialTable {
    static constexpr uint32_t k3dsSize = 0x40C;

    // +0x00 not kept, 1032 bytes: it as commands; ours is in g_light_steps
    uint8_t m_on;                         // +0x408
    bool m_changed;                       // +0x409
};

// What the material and its program give.
struct MaterialLight {
    static constexpr uint32_t k3dsSize = 0xC3C;

    uint8_t m_colors[5][4];               // +0x00, by MaterialLightColor; the fourth of each isn't used
    MaterialTable m_tables[3];            // +0x14, by LightTableName
    bool m_colors_changed;                // +0xC38
};
extern MaterialLight g_material_light;    // @ 0x0079FB7C

enum MaterialLightColor { kOverallColor, kDiffuseColor, kFirstHighlightColor, kSecondHighlightColor, kOwnColor };
enum LightTableName { kFirstHighlight, kSecondHighlight, kFresnel, kFalloff, kSpot, kLightTableCount };

extern gfx::LightStep g_light_steps[kLightTableCount][256];

// What the tables of the falloff and of a spot were last made from.
extern float g_falloff_values[2][256];    // @ 0x0079DED4

void start_lights();                      // @ 0x00171CF0, the falloff's table and the uses at the start
void restart_lights();                    // 0x0054CC20

// @ 0x001AD478. `last_step`: from the last value on.
void make_light_table(float last_step, const float (&values)[256], gfx::LightStep (&steps)[256]);

// --- what a program sets ---
void set_light_setup(uint8_t setup);                            // @ 0x001E5810
void set_light_table_on(LightTableName table, uint8_t on);      // @ 0x001D2FE0, 0x001D3030, 0x001D3080
void set_light_table_use(LightTableName table, const LightTableUse& use);   // 0x001E5CA4, 0x001E5CCC, 0x001E5CF8 and six like them
void set_light_table(LightTableName table, const float (&values)[256]);     // @ 0x001E59F8, 0x001E5A28, 0x001E5C18
void set_weakened_highlight(int highlight, int light, uint8_t on);          // @ 0x001D2F80, 0x001D2FB0
void set_fresnel_for_first(uint8_t on);                         // @ 0x001E5E18
void set_fresnel_for_second(uint8_t on);                        // @ 0x001E5E74

// --- what a material sets ---
void set_material_light(MaterialLightColor which, const uint8_t (&color)[3]);   // @ 0x0054C130, 0x0054C178, 0x0054C208, 0x0054C250, 0x0054C1C0

// --- what the scene sets ---
// @ 0x0054BEC4, for a spotlight its table: from 0 to 1 between pi - to / 2 and pi - from / 4, of pi. Nothing for less than 0.001 of change.
void set_spot(float from, float to, int i);
// @ 0x0058D354. The first lights of those given that have any strength: 7 for pixels, 6 for corners. Those for pixels are set and told.
void choose_lights(Drawer& drawer, const List<DrawnLight*>& from, gfx::DrawSettings& told);
void set_light(const Drawer& drawer, int i, const SceneLight& light, gfx::DrawSettings& told);   // @ 0x0058AE38

// --- what the renderer is told ---
void tell_light_places(const Drawer& drawer, gfx::DrawSettings& told);   // 0x0054C2F0, 0x0054CBD8
void tell_falloff(gfx::DrawSettings& told);                              // 0x0054CAE4
void tell_light_uses(gfx::DrawSettings& told);                           // @ 0x00193ADC, 0x001BD064: how many, and what is on
void tell_light_tables(gfx::DrawSettings& told);                         // in 0x0054CCF0: those that changed
void tell_light_colors(gfx::DrawSettings& told);                         // @ 0x0054CF6C: those that changed, with the material's in them

}  // namespace msr::game
