// A material of a model at play, and what makes its colors and textures move. docs/models.md, "Materials and nodes at play".
#pragma once
#include <cstdint>
#include <memory>

#include "game/base/string_id.h"
#include "game/resource/model_file.h"

namespace msr::resource {
class Model;
}

namespace msr::game {

struct DrawState;
struct Shader;
struct Texture;
struct TextureStates;

struct Material {
    static constexpr uint32_t k3dsSize = 0xC0;

    Material();                                   // @ 0x001E7E50, of no file: what makes it sets the rest
    Material(const resource::Model& model, const resource::ModelMaterial& from);   // @ 0x0057A890, 0x001E7A68
    Material(const resource::ModelMaterial& from, const Texture* const* pictures);  // the same one, with the three pictures of its textures
    ~Material();                                  // nothing draws with its settings any more
    void forget_kept();                           // as if it hadn't been drawn
    Material(Material&&);

    // After its color is another: the bytes that are drawn with.
    void take_light_color(uint32_t which);        // @ 0x005DFEBC
    void take_mix_color(uint32_t which);          // @ 0x001BE018
    void take_file_colors();                      // all that something may have moved. @ 0x001F78C8, 0x001F7830
    void take_texture_places();                   // @ 0x0057A83C

    const resource::ModelMaterial* m_from;        // +0x00
    Shader* m_shader;                             // +0x04, null: none of that name
    uint32_t m08;                                 // +0x08
    uint32_t m_cull;                              // +0x0C
    // The colors are the file's until something moves them.
    const float* m_light10;                       // +0x10
    const float* m_light1C;                       // +0x14
    const float* m_light28;                       // +0x18
    const float* m_light38[2];                    // +0x1C
    const float* m_mix[3];                        // +0x24
    uint8_t m_light10_bytes[3];                   // +0x30
    uint8_t m_light1C_bytes[3];                   // +0x33
    uint8_t m_light28_bytes[3];                   // +0x36
    uint8_t m_light38_bytes[2][3];                // +0x39: the original has both reds, then both greens, then both blues
    uint8_t m_mix_bytes[3][4];                    // +0x3F, by reds, greens, blues, alphas
    const resource::TextureSettings* m_textures[3];   // +0x4C, the file's too; null: none
    const Texture* m_pictures[3];                 // the first word of each of those in the original
    float m_texture_places[3];                    // +0x58, 0 to 2
    // The original has a copy of each of the file's numbers from here on, +0x64 to +0xA0 and +0xB8 to +0xBC.
    resource::MaterialState m_state;              // the strength of light, at +0x70, made -10 to 0
    uint32_t mA0;                                 // +0xA0
    uint32_t m_number;                            // +0xA4, counted over all that are made
    // Made at its first draw. The original has finished commands for the graphics chip, 8 bytes for each of these.
    std::unique_ptr<DrawState> m_kept_state;      // +0xA8, without depth
    std::unique_ptr<TextureStates> m_kept_textures;   // +0xB0
    // +0xBD not kept, 1 byte: whether the fog falls on it. It does on all that are ported (draw_billboards)
    bool m_corner_lights = true;                  // +0xBE, not in the file: the points that light corners fall on it
};

// One number that keys lead through, or one that stays.
struct MovingNumber {                             // 0x14 bytes
    struct Key {
        float frame, in, out, value;              // the slopes before and after it
    };
    float at(float frame) const;                  // @ 0x001DCD5C

    uint32_t m_count = 0;                         // +0x00, keys
    uint32_t m04 = 4;                             // +0x04
    uint32_t m08 = 0;                             // +0x08
    float m_value = 0;                            // +0x0C, without keys
    const uint8_t* m_keys = nullptr;              // +0x10, the file's
};

template <uint32_t N> struct MovingNumbers {
    void go_to(float frame) {
        for (uint32_t i = 0; i < N; ++i) m_now[i] = m_numbers[i].at(frame);
    }

    float m_now[N]{};
    MovingNumber m_numbers[N];
};

// Vtable 0x6E7814.
struct MaterialAnimation {
    explicit MaterialAnimation(const resource::ModelMaterialAnimation& from);   // inline in 0x00552534 and 0x005521F4
    virtual ~MaterialAnimation() = default;       // @ 0x005520D8
    virtual void step(float seconds) = 0;         // +0x08
    void step_time(float seconds);                // @ 0x0055201C

    uint32_t m_loops;                             // +0x04: 0 stops at the end, 1 starts again, 2 waits there as long as it lasted, then starts again
    float m_length;                               // +0x08, in frames, 30 a second
    float m_time = 0;                             // +0x0C
    StringId m_name;                              // +0x10
    float m_held_at = -1;                         // +0x14, where it is while it doesn't run; below 0: where it was
    bool m_runs = true;                           // +0x18
};

// Vtable 0x6E7854, 0x64 bytes. It has its own copy of the texture's settings, and the material uses that.
struct TextureAnimation : MaterialAnimation {
    TextureAnimation(const resource::ModelMaterialAnimation& from, const resource::TextureSettings& settings);   // @ 0x00552534
    void step(float seconds) override;            // @ 0x00552468

    resource::TextureSettings m_settings;         // +0x1C
    std::unique_ptr<MovingNumbers<2>> m_offset;   // +0x58
    std::unique_ptr<MovingNumbers<1>> m_angle;    // +0x5C
    std::unique_ptr<MovingNumbers<2>> m_scale;    // +0x60
};

// Vtable 0x6E7840, 0x30 bytes. The same for a color.
struct ColorAnimation : MaterialAnimation {
    ColorAnimation(const resource::ModelMaterialAnimation& from, const float* color);   // @ 0x005521F4, four numbers
    void step(float seconds) override;            // @ 0x00552128

    float m_color[4];                             // +0x1C
    std::unique_ptr<MovingNumbers<4>> m_numbers;  // +0x2C
};

// Makes a material move, by one of its own colors or textures. Null for one that has nothing to move. Inline in 0x00553400.
std::unique_ptr<MaterialAnimation> start_animation(const resource::ModelMaterialAnimation& from, Material& material);

}  // namespace msr::game
