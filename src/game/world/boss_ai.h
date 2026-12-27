// The AI that the creatures share whom Samus fights in a place of their own: the Metroids and the others with a fight's camera and doors. docs/alpha.md.
#pragma once
#include <cstdint>

#include "game/base/string.h"
#include "game/base/string_id.h"
#include "game/world/ai_component.h"
#include "game/world/enemy_life.h"

namespace msr::game {

// vtable 0x006DA094
class CCharClassBossAIComponent : public CCharClassBehaviorTreeAIComponent {
 public:
    static constexpr uint32_t k3dsSize = 0x194;
    static CClass s_class;   // @ 0x007836C4
    static void declare(Declare<CCharClassBossAIComponent>& d);      // @ 0x003D23FC
    const CClass* get_class() const override { return &s_class; }

    void set_defaults() override;                                    // in the constructor. @ 0x003D2B60
    void after_reading() override;                                   // Left out: the cameras of its death, by its vtable +0x5C. @ 0x003D23D4
    bool asks_about(const CEntity&, const Hit&) const override { return true; }   // @ 0x005C00F4

    // +0x124 not kept, 48 bytes: the cameras of its death, one after the other
    bool m_camera_in_view = true;                    // +0x154, the fight's camera only begins with it in view
    float m_missiles = 0;                            // +0x158, what it gives when it dies: so many
    float m_super_missiles = 0;                      // +0x15C
    float m_power_bombs = 0;                         // +0x160
    float m_special_energy = 0;                      // +0x164
    float m_energy = 0;                              // +0x168
    int32_t m_camera_from = 0;                       // +0x16C, the frame that its death's camera begins at
    float m_camera_comes_for = 0;                    // +0x170, seconds
    float m_camera_goes_for = 0;                     // +0x174
    bool m_gets_angry = false;                       // +0x178
    bool m_leaves_turns_itself = false;              // +0x179
    bool m_shows_life = false;                       // +0x17A, by the colors of its model
    float m_recovers = -1.0f;                        // +0x17C, of its life in a second, while Samus is away; below 0: nothing
    bool m_death_stops_input = true;                 // +0x180
    bool m_death_guards_player = true;               // +0x181, nothing hurts her then
    float m_missile_sound_chance = 0.6f;             // +0x184
    float m_missile_sound_pause = 1.0f;              // +0x188, seconds
    StringId m_missile_sound_1{""};                  // +0x18C
    StringId m_missile_sound_2{""};                  // +0x190
};

// A script makes a fight of it: until it says that the creature is no placeholder, that does nothing and nothing touches it. Left out, each named in the log when a script asks for it: the fight's
// camera and doors (0x002E7E78, 0x002E6C5C, 0x002E7070, 0x002E8D20, 0x002E8E60). Without that camera no fight begins, and until one does no hit takes any of its life. Left out with the fight: when
// Samus comes into its place and when she leaves (0x002E9034), that it recovers, that it gets angry (0x002E6A78), its colors by its life (0x002E86D4), its cries at missiles, where its arena ends
// (0x005A0384), and what its death does besides (0x002E9274). vtable 0x006CF048
class CBossAIComponent : public CBehaviorTreeAIComponent {
 public:
    static constexpr uint32_t k3dsSize = 0xA84;
    static CClass s_class;   // @ 0x0078101C
    static void declare(Declare<CBossAIComponent>& d);               // @ 0x002E82D4
    const CClass* get_class() const override { return &s_class; }

    void renew() override;                                           // @ 0x002E7284
    void step(float delta) override;                                 // @ 0x002E941C
    HitResult met_hit(Hit& hit) override;                            // @ 0x002E98E0
    void attack_ended() override;                                    // @ 0x002E6DD0
    bool can_be_blocked() const override { return false; }           // @ 0x005ABC24
    bool shown_placeholder() const override { return m_placeholder; }

    void add_camera(const char* name);                               // @ 0x002E7070
    void set_camera(MemoryStream& given);                            // whether at once. @ 0x002E71E4
    void add_floor(const char* landmark);                            // @ 0x002E8D20
    void add_ceiling(const char* landmark);                          // @ 0x002E8E60
    void add_door(const char* name);                                 // @ 0x002E6D8C
    void add_door_until_death(const char* name);                     // @ 0x002E8D6C

    // +0x8D8 not kept, 36 bytes: the doors that its fight shuts
    String m_left_landmark;                          // +0x8FC, where its arena ends
    String m_right_landmark;                         // +0x910
    float m_arena_margin = 0;                        // +0x924
    // +0x928 not kept, 64 bytes: those two places, for how long it is near one, the fight's camera, and its floor and ceiling
    bool m_is_inside = false;                        // +0x968, the shape of its spawn point
    float m_inside_for = 0;                          // +0x96C, seconds
    float m_outside_for = 0;                         // +0x970
    // +0x974 not kept, 228 bytes: the same for Samus, whether it gets angry, the fight's name on the blackboard, and what shows its life
    float m_since_attack = 0;                        // +0xA58, seconds since its last one ended
    bool m_fights = false;                           // +0xA5C
    float m_fights_for = 0;                          // +0xA60, seconds
    // +0xA64 not kept, 32 bytes: whether the fight waits for a door, two more names on the blackboard, its cries and its flashes, and its settings once more
};

// vtable 0x006D1514
class CBossLifeComponent : public CEnemyLifeComponent {
 public:
    static constexpr uint32_t k3dsSize = 0xF4;
    static CClass s_class;   // @ 0x0079091C
    static void declare(Declare<CBossLifeComponent>&) {}             // @ 0x00329DAC
    const CClass* get_class() const override { return &s_class; }
    CBossLifeComponent() = default;                                  // in 0x00329D64
    Passes lets_through(uint32_t, const Collider*) const override { return Passes::kNo; }   // @ 0x00329DA4
};

}  // namespace msr::game
