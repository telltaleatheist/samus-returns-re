// An effect at play: its sets of particles and the emitters that give birth to them. docs/effects.md.
#pragma once
#include <array>
#include <cstdint>
#include <map>
#include <memory>
#include <vector>

#include "game/graphics/model_object.h"
#include "game/graphics/vertex_format.h"
#include "game/math/vector2.h"
#include "game/resource/particle_file.h"

namespace msr::game {

struct ParticleEmitter;
struct ParticleSystem;

// One of the numbers of a set's particles: one for all, or one for each. Vtables 0x6E7CD0 and on, but for the kinds of T.
template <class T> struct ParticleNumbers {
    void keep_each(uint32_t most) { m_each.resize(most); }
    const T& of(uint32_t particle) const { return m_each.empty() ? m_all : m_each[particle]; }
    void begin(uint32_t particle) { if (!m_each.empty()) m_each[particle] = m_all; }

    // +0x04 not kept, 4 bytes: the set
    T m_all{};                                                // +0x08
    std::vector<T> m_each;                                    // after that; empty: all have m_all
};

// What a set's mesh is given to draw.
struct FilledParticles {
    struct Free {
        void operator()(VertexFormat* it) const { free_vertices(it); }
        void operator()(IndexBuffer* it) const { free_indices(it); }
    };
    std::unique_ptr<VertexFormat, Free> m_vertices;
    std::unique_ptr<IndexBuffer, Free> m_indices;
};

// Vtable 0x6E7948.
struct ParticleSet {
    static constexpr uint32_t k3dsSize = 0x31C;

    ParticleSet(const resource::ParticleSet& from, const Matrix& system);   // @ 0x00576264

    // So many more, or as many as there is room for, which it answers. An emitter that isn't there: where the set is.
    uint32_t give_birth(uint32_t count, ParticleEmitter* emitter);   // @ 0x001E779C
    void step(float seconds);                                 // @ 0x001B54FC
    void step_unseen(float seconds);                          // @ 0x001B5458, they only grow old. Its mesh loses its vertices
    void restart();                                           // @ 0x005761CC
    void move(const Matrix& system);                          // @ 0x005761F4
    float past_life(uint32_t particle) const;                 // which part of its life is over. @ 0x00578AD8

    ParticleNumbers<ParticleEmitter*> m_emitter;              // +0x04
    ParticleNumbers<float> m_birth;                           // +0x14, when, by m_clock
    ParticleNumbers<float> m_life;                            // +0x24
    ParticleNumbers<Vector3> m_places;                        // +0x34
    ParticleNumbers<Vector3> m_axis;                          // +0x4C
    ParticleNumbers<Vector3> m_size;                          // +0x64
    ParticleNumbers<Vector3> m_second_size;                   // +0x7C
    ParticleNumbers<Vector3> m_speed;                         // +0x94
    ParticleNumbers<Vector3> m_color;                         // +0xAC
    ParticleNumbers<float> m_alpha;                           // +0xC4
    ParticleNumbers<Vector2> m_shift;                         // +0xD4
    ParticleNumbers<float> m_turn;                            // +0xE8
    ParticleNumbers<Vector2> m_scale;                         // +0xF8
    ParticleNumbers<Vector3> m_moved;                         // +0x10C, how far in the last step
    const std::vector<resource::ParticleRule>* m_birth_rules; // +0x124, the file's. The original makes an object of each
    const std::vector<resource::ParticleRule>* m_step_rules;  // +0x130
    ObjectMesh m_mesh;                                        // +0x13C, what is drawn
    FilledParticles m_filled[2];                              // +0x234, one can be filled while the other is drawn; first the two vertices, then the two indices
    uint8_t m_second_sizes = 1;                               // +0x244, 2: a rule adds to the second size
    float m_corners[8]{};                                     // +0x248, x and y of each, from the pivot
    uint32_t m_last_frame = 0;                                // +0x268, by QuadBuffers, when its corners were made
    float m_clock = 0;                                        // +0x26C
    Vector3 m270{1, 1, 1};                                    // +0x270
    uint32_t m_kind;                                          // +0x27C
    Vector2 m_pivot;                                          // +0x280
    uint32_t m_most;                                          // +0x288
    uint32_t m_alive = 0;                                     // +0x28C
    uint32_t m_stands_for;                                    // no field: where the set would lie in the original's memory, of which it makes noise
    std::vector<uint32_t> m_order;                            // +0x290, the first m_alive of them are alive
    Matrix m_place;                                           // +0x294, the system's, or none for one in the world
    const Matrix* m_system;                                   // no field: where the effect is. The rules that ask for it have the effect itself
    Matrix m_back = {{{1, 0, 0, 0}, {0, 1, 0, 0}, {0, 0, 1, 0}, {0, 0, 0, 1}}};   // +0x2D4, from there
    // +0x314 not kept, 4 bytes: what turns its corners, chosen by which numbers each has (0x005579C4)
    bool m_has_kind;                                          // +0x318
    bool m_is_kind_2;                                         // +0x319
    bool m_in_world;                                          // +0x31A
    bool m_stepped = false;                                   // +0x31B

 private:
    void grow_old(float seconds);
};

// Vtable 0x6E7980.
struct ParticleEmitter {
    static constexpr uint32_t k3dsSize = 0x90;

    ParticleEmitter(ParticleSet* set, const resource::ParticleEmitter& from);   // @ 0x00578678

    void step(float seconds, bool seen);                      // @ 0x001B56B4; not seen, 0x001B55D0: nothing is born, but it draws its random numbers
    void restart();                                           // @ 0x00578630
    Vector3 birth_place() const;                              // @ 0x001F74BC, four random numbers, but none for a point

    ParticleSet* m_set;                                       // +0x04
    float m_clock = 0;                                        // +0x08
    float m_next;                                             // +0x0C, when it begins, and then again
    float m_left_over = 0;                                    // +0x10
    Matrix m_place;                                           // +0x14
    // +0x54 not kept, 56 bytes: the file's place, size, life, start, rate, period, shape and the one after it
    const resource::ParticleEmitter* m_from;
    bool m_goes_on;                                           // +0x8C
};

// Vtable 0x6E7968.
struct ParticleSystem : LoadedObject {
    static constexpr uint32_t k3dsSize = 0xE8;

    ParticleSystem() = default;                               // @ 0x005781B0
    ~ParticleSystem() override = default;                     // @ 0x005783B8

    void step(float seconds);                                 // @ 0x00194B1C
    void restart();                                           // @ 0x00578134
    void set_emits(bool on);                                  // off: its emitters are as at the start. @ 0x00577320
    void move(const Matrix& to);                              // @ 0x00577380
    void set_mix_color(uint32_t material, uint32_t which, const float (&color)[4]);   // @ 0x001D4054
    const float* find_parameter(const StringId& name) const;  // two numbers; null: the file has none of that name. @ 0x00576C28

    // Each in the file's order.
    std::vector<ParticleSet> m_sets;                          // +0x14, +0x28
    std::vector<Material> m_materials;                        // +0x18, +0x2C
    std::vector<ObjectNode> m_nodes;                          // +0x1C, +0x30
    std::vector<ParticleEmitter> m_emitters;                  // +0x20, +0x24, +0x34
    float m_period = 1.0f / 30;                               // +0x38, of its own steps while it is seen
    float m_left_over = 0;                                    // +0x3C
    Matrix m_place{{{1, 0, 0, 0}, {0, 1, 0, 0}, {0, 0, 1, 0}, {0, 0, 0, 1}}};   // +0x40
    uint32_t m_flags = 0;                                     // +0x80, those of all its materials
    float m_mix[3][4]{};                                      // +0x84, the colors that set_mix_color() gave: all materials have the same
    std::map<uint32_t, std::array<float, 2>> m_parameters;     // +0xB4, 48 bytes: a table by the names' hashes
    bool m_emits = true;                                      // +0xE4
    bool m_alive = false;                                     // +0xE5
    bool m_seen = false;                                      // +0xE6
    bool m_whole_periods = true;                              // +0xE7, what is left of the time after those waits

 private:
    void step_emitters(float seconds, bool seen);
    void fill() override;                                     // @ 0x005773C4, 0x00576C90
};

}  // namespace msr::game
