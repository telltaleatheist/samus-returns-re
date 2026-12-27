// A rock icicle: it hangs from the ceiling, falls once Samus is in the shape of its spawn point, and breaks on the ground. docs/ai.md, "The rock icicle".
#pragma once
#include <cstdint>

#include "game/world/ai_component.h"
#include "game/world/enemy_movement.h"

namespace msr::game {

// Left out: +0x5C, which is set too and which nothing ported asks. vtable 0x006DEB1C
class CCharClassRockIcicleAIComponent : public CCharClassBehaviorTreeAIComponent {
 public:
    static constexpr uint32_t k3dsSize = 0x128;
    static CClass s_class;   // @ 0x0078B458
    static void declare(Declare<CCharClassRockIcicleAIComponent>&) {}   // @ 0x004302E0
    const CClass* get_class() const override { return &s_class; }
    void set_defaults() override;                                    // @ 0x004301CC
    void add_presets() override { ++m_presets; }                     // as CCharClassHornoadAIComponent's. @ 0x004301F0
    Struck struck(const CEntity& own) const override;                // @ 0x005C86F8

    // +0x124 not kept, 4 bytes: nothing of its class reads or writes them
};

// Left out: the one of two sounds that it lands with (0x00592A38, in its step). vtable 0x006D77CC
class CRockIcicleAIComponent : public CBehaviorTreeAIComponent {
 public:
    static constexpr uint32_t k3dsSize = 0x8F0;
    static CClass s_class;   // @ 0x0078B4E4
    static void declare(Declare<CRockIcicleAIComponent>&) {}         // @ 0x003AF724
    const CClass* get_class() const override { return &s_class; }
    void entered(ScenarioEntities& of) override;                     // finds the ground below it. @ 0x003AF798
    void step(float delta) override;                                 // @ 0x003AF96C
    void met(const Touch& touch) const override;                     // @ 0x003AF730
    bool goes_by_motion_speed() const override;                      // while it falls. @ 0x005BCC84

    // +0x8D5 not kept, 1 byte: whether it found ground, which nothing found reads
    Vector3 m_ground{0, 0, 0};                       // +0x8D8
    float m_half_height = 0;                         // +0x8E4, of its collider
    // +0x8E8 not kept, 4 bytes: its settings once more
    bool m_landed = false;                           // +0x8EC, it is about to
};

// It doesn't fall past the ground that its AI found. vtable 0x006D41FC
class CRockIcicleMovement : public CEnemyMovement {
 public:
    static constexpr uint32_t k3dsSize = 0x3E4;
    static CClass s_class;   // @ 0x0078B5FC
    static void declare(Declare<CRockIcicleMovement>&) {}            // @ 0x0036E018
    const CClass* get_class() const override { return &s_class; }
    bool may_go(const Vector3& from, const Vector3& to, Vector3* out) const override;   // @ 0x0036E01C
};

}  // namespace msr::game
