// The AI of a drivel, and its one attack: it flies along a path under the ceiling and lets drops of acid fall on Samus. docs/attacks.md, "The drivel's acid".
#pragma once
#include <cstdint>

#include "game/world/ai_component.h"
#include "game/world/attack.h"
#include "game/world/attack_settings.h"

namespace msr::game {

// vtable 0x006DE2D4
class CCharClassDrivelAcidBombAttack : public CCharClassAttack {
 public:
    static constexpr uint32_t k3dsSize = 0x98;
    static CClass s_class;   // @ 0x00783B98
    static void declare(Declare<CCharClassDrivelAcidBombAttack>&) {}           // @ 0x0042C574
    const CClass* get_class() const override { return &s_class; }

    float m_within = 100.0f;                         // +0x84, by left and right
    StringId m_actor{"drivelacidbomb"};              // +0x88, the class of a drop
    Vector3 m_offset{0, 0, 0};                       // +0x8C, where it begins, from the joint
};

// vtable 0x006D5D28
class CDrivelAcidBombAttack : public CAttack {
 public:
    static constexpr uint32_t k3dsSize = 0x14;
    static CClass s_class;   // @ 0x00783C24
    static void declare(Declare<CDrivelAcidBombAttack>&) {}                    // @ 0x00395AC0
    const CClass* get_class() const override { return &s_class; }

    void take_settings(const CCharClassAttack* its) override;                  // @ 0x00395DC4
    bool may_be_chosen(const AttackAsked& asked, int32_t preset) const override;   // only while it is above Samus. @ 0x005BAC58
    // A drop falls, while the drivel is on the screen. One that would begin inside something is gone at once. @ 0x00395AC4
    void event_148() override;

    const CCharClassDrivelAcidBombAttack* m_its_bomb = nullptr;                // +0x10
};

// vtable 0x006DC10C
class CCharClassDrivelAIComponent : public CCharClassBehaviorTreeAIComponent {
 public:
    static constexpr uint32_t k3dsSize = 0x1BC;
    static CClass s_class;   // @ 0x00783CB0
    static void declare(Declare<CCharClassDrivelAIComponent>&) {}              // @ 0x003FD400
    const CClass* get_class() const override { return &s_class; }
    CCharClassDrivelAIComponent() { m_follows = Follows::kGround; }            // though it flies. @ 0x003FD3A0
    void set_defaults() override;                                              // @ 0x003FD08C
    void add_presets() override { ++m_presets; }                               // as CCharClassHornoadAIComponent's. @ 0x003FD2FC
    void add_attacks() override;                                               // @ 0x003FD0AC
    // Nothing that it does can be countered. @ 0x005C3960
    Struck struck(const CEntity& own) const override;

    // +0x5C not kept, 1 byte: set, and nothing found reads it
    CCharClassDrivelAcidBombAttack m_bomb;           // +0x124
};

// vtable 0x006D17C4
class CDrivelAIComponent : public CBehaviorTreeAIComponent {
 public:
    static constexpr uint32_t k3dsSize = 0x8F0;
    static CClass s_class;   // @ 0x00783D3C
    static void declare(Declare<CDrivelAIComponent>&) {}                       // @ 0x0032FF14
    const CClass* get_class() const override { return &s_class; }
    void take_settings(CCharClassComponent* settings, bool its_own) override;  // @ 0x0032FF18
    bool goes_by_motion_speed() const override;                                // while it flies. @ 0x005B0320

    // +0x8D8 not kept, 4 bytes: its settings once more
    CDrivelAcidBombAttack m_bomb;                    // +0x8DC
};

}  // namespace msr::game
