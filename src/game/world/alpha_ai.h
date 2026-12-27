// The AI of an Alpha Metroid, and of the newborn, the first that Samus meets. docs/alpha.md.
#pragma once
#include <cstdint>

#include "game/base/list.h"
#include "game/base/string.h"
#include "game/base/string_id.h"
#include "game/collision/contact.h"
#include "game/math/matrix.h"
#include "game/world/aerial_ramming.h"
#include "game/world/boss_ai.h"

namespace msr::game {

// What Alphas and Gammas share. vtable 0x006DE26C
class CCharClassBaseAlphaAIComponent : public CCharClassBossAIComponent {
 public:
    static constexpr uint32_t k3dsSize = 0x1C0;
    static CClass s_class;   // @ 0x00781D18
    static void declare(Declare<CCharClassBaseAlphaAIComponent>& d);   // @ 0x0042C19C
    const CClass* get_class() const override { return &s_class; }

    CCharClassBaseAlphaAIComponent() = default;                      // @ 0x0042C40C

    StringId m_mine{"alphaelectricmine"};            // +0x194, the actor of its electric mines
    Vector3 m_mine_offset{0, 0, 0};                  // +0x198
    float m_mines_most_pause = 1.0f;                 // +0x1A4, seconds from one mine to the next
    float m_mines_most_distance = 300.0f;            // +0x1A8
    float m_mines_least_distance = 150.0f;           // +0x1AC
    StringId m_mines_effect{""};                     // +0x1B0
    float m_mines_apart = 80.0f;                     // +0x1B4, of the same throw
    float m_ram_wall_distance = 300.0f;              // +0x1B8
    float m_ram_slope_distance = 150.0f;             // +0x1BC
};

// Left out: its attacks but the ram. vtable 0x006DB100
class CCharClassAlphaAIComponent : public CCharClassBaseAlphaAIComponent {
 public:
    static constexpr uint32_t k3dsSize = 0x5B8;
    static CClass s_class;   // @ 0x00781AEC
    static void declare(Declare<CCharClassAlphaAIComponent>& d);     // @ 0x003E56F4
    const CClass* get_class() const override { return &s_class; }

    void set_defaults() override;                                    // in the constructor. @ 0x003E7648
    void after_reading() override;                                   // @ 0x003E56DC
    void add_presets() override { m_presets += 3; }                  // @ 0x003E5654
    void add_attacks() override;                                     // @ 0x003E6AD0, with 0x003E5E04
    float preset_from(int32_t preset) const override { return preset == 1 ? 0.66f : preset == 2 ? 0.33f : 0.0f; }   // in 0x003E5654
    Bounds3 fight_box(const CEntity& own) const override;            // @ 0x005C1C54
    Struck struck(const CEntity& own) const override;                // @ 0x005C1C20

    enum class Type : int32_t { kUnknown = 0, kNewborn = 1, kNormal = 2, kEvolved = 3 };

    Type m_type = Type::kNormal;                     // +0x1C0
    float m_stagger = 500.0f;                        // +0x1C4, how fast a missile throws it back
    float m_death_impulse = 0;                       // +0x1C8
    float m_frozen_for = 10.0f;                      // +0x1CC, seconds
    float m_frozen_speed = 0.5f;                     // +0x1D0, a share of its own
    float m_frozen_charged_for = 10.0f;              // +0x1D4, the same after a charged shot
    float m_frozen_charged_speed = 0.5f;             // +0x1D8
    float m_frozen_charged_damage = 250.0f;          // +0x1DC, at most, until it is free
    Vector3 m_fight_box{0, 0, 0};                    // +0x1E0
    StringId m_death_camera{""};                     // +0x1EC
    StringId m_death_close_camera{""};               // +0x1F0
    float m_hit_speed_chance = 0;                    // +0x1F4, that a hit has it go faster for a time
    float m_hit_speed = 2.0f;                        // +0x1F8, so many times
    float m_hit_speed_for = 0.56f;                   // +0x1FC, seconds
    StringId m_hit_speed_curve{""};                  // +0x200
    StringId m_plasma_effect{""};                    // +0x204
    StringId m_missile_plasma_effect{""};            // +0x208
    float m_mines_after = 2.5f;                      // +0x20C, seconds since its last attack
    CCharClassAerialRammingAttack m_ram;             // +0x210
    // +0x2FC not kept, 700 bytes: its other attacks' settings
};

// Left out: its electric mines (0x003909E0, 0x0039158C), and what the water does. vtable 0x006D5A08
class CBaseAlphaAIComponent : public CBossAIComponent {
 public:
    static constexpr uint32_t k3dsSize = 0xCC4;
    static CClass s_class;   // @ 0x00781A60
    static void declare(Declare<CBaseAlphaAIComponent>& d);          // @ 0x0039092C
    const CClass* get_class() const override { return &s_class; }

    CBaseAlphaAIComponent() { m_tells_point = false; }               // @ 0x00391D58
    void renew() override;                                           // @ 0x00390808
    void step(float delta) override;                                 // @ 0x00391AC0

    void add_mine_path(float preset, const char* path);              // of the level, where it leaves mines. @ 0x0039144C
    CAerialRammingAttack::She where_she_is() const;                  // she hangs, or she stands on a slope or near to a wall. @ 0x003916E4

    // +0xA84 not kept, 60 bytes: the mines that it is about to leave
    List<List<String>> m_mine_paths;                 // +0xAC0, for each preset; the original has room for 3 presets with 8 names each
    // +0xCB0 not kept, 12 bytes: the water
    CAerialRammingAttack::She m_she = CAerialRammingAttack::She::kInTheOpen;   // +0xCBC, where Samus is, for its ram
    // +0xCC0 not kept, 4 bytes: its settings once more
};

// Left out: its attacks but the ram, arenas of several layers (SetMultiLayerArenaPoly and the three with it, which its script asks for in vain, named in the log), what ice and a hold of
// Samus's melee do to it (0x0030A1B4, 0x00309F34), that a hit has it go faster for a time (0x0030B9F4), and the edges
// of its spawn group, for one of its attacks (+0xD1C). vtable 0x006D0000
class CAlphaAIComponent : public CBaseAlphaAIComponent {
 public:
    static constexpr uint32_t k3dsSize = 0x14B4;
    static CClass s_class;   // @ 0x007819C4
    static void declare(Declare<CAlphaAIComponent>& d);              // @ 0x0030AF10
    const CClass* get_class() const override { return &s_class; }

    CAlphaAIComponent() = default;                                   // @ 0x0030D97C
    void renew() override;                                           // @ 0x0030A434
    void take_settings(CCharClassComponent* settings, bool its_own) override;   // @ 0x0030D780
    void step(float delta) override;                                 // the ground under it, and its path along that. @ 0x0030BF84
    bool goes_by_motion_speed() const override;                      // while it flies. @ 0x005AD820
    HitResult met_hit(Hit& hit) override;                            // Left out: what plasma keeps off. @ 0x0030CA44
    void died(const Hit& hit) override;                              // it is thrown away from her. A newborn's message goes. Left out: its ice (0x00309F34). @ 0x0030BE64
    void countered(CEntity& by) override;                            // the message of a newborn goes, and its ram counts as over. @ 0x0030A10C
    bool may_be_held(const Grab&, const CEntity&) const override { return true; }   // @ 0x005AD90C, 0x005AD920
    void hold_ends() override;                                       // it is turned around. @ 0x0030D8BC
    void fight_changed() override;                                   // a newborn's teaches the player to strike back, until that was done. @ 0x0030A5AC
    void was_hurt(const Hit& hit) override;                          // a missile throws it back, where its action lets it. @ 0x0030C4D0
    bool can_be_blocked() const override { return true; }            // @ 0x005AD79C
    const Touch* ground_touch() const override { return &m_ground; }   // @ 0x005AD914

    void set_layer_shape(float layer, const char* name);             // vtable +0x1BC. @ 0x0030B814
    void add_layer_path(float layer, const char* name);              // vtable +0x1C4. @ 0x0030BB3C
    void add_layer_mine_path(float layer, const char* name);         // @ 0x0030BD74
    void add_layer_idle_path(float layer, const char* name);         // @ 0x0030BC34

    // +0xCC4 not kept, 16 bytes: how frozen it is, and its settings once more
    Touch m_ground;                                  // +0xCD4, under it, however far down
    // +0xD0C not kept, 28 bytes: how fast a hit has it go, and its spawn group's edges
    bool m_uses_group_edges = true;                  // +0xD28
    // +0xD2C not kept, 1064 bytes: how long a Super Missile holds it, its colors, and the arenas of several layers
    bool m_mines_if_hanging = true;                  // +0x1154, it may leave some while Samus hangs where it can't get
    bool m_was_countered = false;                    // +0x1155
    CAlphaAerialRammingAttack m_ram;                 // +0x1158
    // +0x12D0 not kept, 484 bytes: its other attacks

 private:
    bool is_newborn() const;
    float factor(const Hit& hit, bool in_head) const;                // of the damage
};

}  // namespace msr::game
