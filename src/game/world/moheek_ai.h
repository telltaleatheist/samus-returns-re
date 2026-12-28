// The AI of a moheek, and its attacks: the one that goes along walls rams Samus, the one on level ground electrifies it. docs/attacks.md, "The moheek's ram" and "The moheek's electricity".
#pragma once
#include <cstdint>

#include "game/world/ai_attack_component.h"
#include "game/world/ai_component.h"
#include "game/world/attack.h"
#include "game/world/attack_settings.h"

namespace msr::game {

// vtable 0x006D3338
class CCharClassRamAttack : public CCharClassAttack {
 public:
    static constexpr uint32_t k3dsSize = 0xAC;
    static CClass s_class;   // @ 0x0077BE10
    static void declare(Declare<CCharClassRamAttack>&) {}            // @ 0x0035E104
    const CClass* get_class() const override { return &s_class; }

    // +0x84 not kept, 20 bytes: an action's name, for the end, which nothing found reads
    bool m_only_as_far = true;                       // +0x98, not at a target that is farther off than its action carries it
    float m_least = -1.0f;                           // +0x9C, how far off the target may be along the path; 0 or below for any
    float m_most = -1.0f;                            // +0xA0
    bool m_only_ahead = false;                       // +0xA4, that way round
    bool m_not_at_corners = false;                   // +0xA5, not beside one that turns its path much
    float m_reached_for = -1.0f;                     // +0xA8, seconds that the target must have been within reach
};

// It goes on the way that it looks for as long as its action lasts. vtable 0x006CBBB0
class CRamAttack : public CAttack {
 public:
    static constexpr uint32_t k3dsSize = 0x14;
    static CClass s_class;   // @ 0x0077C2FC
    static void declare(Declare<CRamAttack>&) {}                     // @ 0x0024ACB8
    const CClass* get_class() const override { return &s_class; }

    void take_settings(const CCharClassAttack* its) override;        // @ 0x0024AE74
    void step(float delta) override;                                 // @ 0x0024ACBC
    // Only at a target that is ahead of it, when that counts, by the way along its path. @ 0x0059F5C0
    bool may_be_chosen(const AttackAsked& asked, int32_t preset) const override;
    virtual float carries() const;                                   // how far its action takes it; -1 without a model's part for actions. vtable +0x44. @ 0x0059FA60

    const CCharClassRamAttack* m_its_ram = nullptr;                  // +0x10

 private:
    bool is_at_corner(const GroundPath& path) const;                 // in 0x0059F5C0
};

// vtable 0x006DE2FC
class CCharClassElectrifyFloorAttack : public CCharClassAttack {
 public:
    static constexpr uint32_t k3dsSize = 0x94;
    static CClass s_class;   // @ 0x0077BBE0
    static void declare(Declare<CCharClassElectrifyFloorAttack>& d);   // @ 0x0042C688
    const CClass* get_class() const override { return &s_class; }

    float m_scale = 0.5f;                            // +0x84, of what is seen
    Vector3 m_color{0.4f, 0.7f, 1.0f};               // +0x88
};

// The ground along its path is electric from when its action says so until the attack is over. One creature at a time does it. vtable 0x006D5D74
class CElectrifyFloorAttack : public CAttack {
 public:
    static constexpr uint32_t k3dsSize = 0x14;
    static CClass s_class;   // @ 0x0077C0CC
    static void declare(Declare<CElectrifyFloorAttack>&) {}          // @ 0x00395E7C
    const CClass* get_class() const override { return &s_class; }

    void take_settings(const CCharClassAttack* its) override;        // @ 0x003960E8
    void begins() override;                                          // @ 0x003960A0
    void ends() override;                                            // @ 0x00395FF0, 0x0039AF84
    bool may_be_chosen(const AttackAsked& asked, int32_t preset) const override;   // @ 0x005BACF0
    void event_148() override;                                       // @ 0x00395E80

    const CCharClassElectrifyFloorAttack* m_its_electric = nullptr;  // +0x10
};

// vtable 0x006D611C
class CMoheekElectricAttack : public CElectrifyFloorAttack {
 public:
    static constexpr uint32_t k3dsSize = 0x14;
    static CClass s_class;   // @ 0x00788074
    static void declare(Declare<CMoheekElectricAttack>&) {}          // @ 0x0039AF80
    const CClass* get_class() const override { return &s_class; }
};

// vtable 0x006D739C
class CMoheekAttackComponent : public CAIAttackComponent {
 public:
    static constexpr uint32_t k3dsSize = 0x1EC;
    static CClass s_class;   // @ 0x00788100
    static void declare(Declare<CMoheekAttackComponent>&) {}         // @ 0x003ABED8
    const CClass* get_class() const override { return &s_class; }
    HitResult hurt(CEntity& who, Hit& hit, Collider* theirs) override;   // its electricity gets through the Screw Attack too. @ 0x003ABEDC
};

// Left out: what becomes of it when it touches the lightning armor (its vtable +0x40, 0x005C3C5C). vtable 0x006DC378
class CCharClassMoheekAIComponent : public CCharClassBehaviorTreeAIComponent {
 public:
    static constexpr uint32_t k3dsSize = 0x264;
    static CClass s_class;   // @ 0x00787F5C
    static void declare(Declare<CCharClassMoheekAIComponent>&) {}    // @ 0x003FF3D4
    const CClass* get_class() const override { return &s_class; }
    CCharClassMoheekAIComponent() { m_follows = Follows::kWalls; }   // @ 0x003FF364
    void add_presets() override { ++m_presets; }                     // as CCharClassHornoadAIComponent's. @ 0x003FF2C0
    void add_attacks() override;                                     // @ 0x003FF15C
    Struck struck(const CEntity& own) const override { return struck_by_action(own); }   // @ 0x005C3C0C
    ElectrifiedReaction reaction_to_armor(const Hit& hit) const override;   // not of its electricity. @ 0x005C3C5C

    CCharClassElectrifyFloorAttack m_electricity;    // +0x124
    CCharClassRamAttack m_ram;                       // +0x1B8
};

// vtable 0x006D2094
class CMoheekAIComponent : public CBehaviorTreeAIComponent {
 public:
    static constexpr uint32_t k3dsSize = 0x904;
    static CClass s_class;   // @ 0x00787FE8
    static void declare(Declare<CMoheekAIComponent>&) {}             // @ 0x003374D0
    const CClass* get_class() const override { return &s_class; }
    void take_settings(CCharClassComponent* settings, bool its_own) override;   // @ 0x00337620
    void pushed(CEntity& by) override;                               // @ 0x00257DC0
    void armor_pushes(CEntity& by, float seconds, float damage, const Touch& touch) override;   // @ 0x003374D4
    void thawed() override;                                          // it finds its place on its path again. @ 0x003374F0

    // +0x8D5 not kept, 1 byte: whether its tree says that it is on level ground, which nothing found reads. @ 0x0033752C
    // +0x8D8 not kept, 4 bytes: its settings once more
    CMoheekElectricAttack m_electricity;             // +0x8DC
    CRamAttack m_ram;                                // +0x8F0
};

void keep_side(CAIComponent& ai);                                    // in its tree's values, the one that it looks to now. @ 0x00257DD8

}  // namespace msr::game
