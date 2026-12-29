// The AI of a stronger hornoad: a hornoad that also spits at Samus. docs/attacks.md, "The stronger hornoad's spit".
#pragma once
#include <cstdint>

#include "game/world/hornoad_ai.h"

namespace msr::game {

// vtable 0x006DC32C
class CCharClassHornoadSpitAttack : public CCharClassAttack {
 public:
    static constexpr uint32_t k3dsSize = 0xB8;
    static CClass s_class;   // @ 0x00786C94
    static void declare(Declare<CCharClassHornoadSpitAttack>&) {}    // @ 0x003FEC58
    const CClass* get_class() const override { return &s_class; }

    // +0x84 not kept, 8 bytes: 9 and 0, which nothing found reads
    StringId m_actor{"hornoadspit"};                 // +0x8C, what it spits
    StringId m_up{""};                               // +0x90, its action when it aims higher than m_up_from
    StringId m_front_up{""};                         // +0x94, higher than m_front_up_from
    StringId m_front{""};                            // +0x98, and else
    float m_highest = 60.0f;                         // +0x9C, all four in degrees above where it looks
    float m_up_from = 0;                             // +0xA0
    float m_front_up_from = 0;                       // +0xA4
    float m_lowest = -60.0f;                         // +0xA8
    Vector3 m_offset{0, 0, 0};                       // +0xAC, from the joint in its mouth to where the spit begins
};

// vtable 0x006D1EC8
class CHornoadSpitAttack : public CAttack {
 public:
    static constexpr uint32_t k3dsSize = 0x1C;
    static CClass s_class;   // @ 0x00786DAC
    static void declare(Declare<CHornoadSpitAttack>&) {}             // @ 0x00334404
    const CClass* get_class() const override { return &s_class; }

    void take_settings(const CCharClassAttack* its) override;        // @ 0x003348A0
    // Only if it can turn its mouth that high or low; and the target's distance is counted once more, by left and right alone. @ 0x005B1060
    bool may_be_chosen(const AttackAsked& asked, int32_t preset) const override;
    StringId action(CEntity& own) const override;                    // one of three, by how high it aims. @ 0x005B138C
    void event_148() override;                                       // it spits. @ 0x00334408

    const CCharClassHornoadSpitAttack* m_its_spit = nullptr;   // +0x10, its settings, if they are such
    mutable StringId m_action{""};                   // +0x14, the one that it took; +0x18 is where that is

 private:
    Vector3 mouth(const CEntity& own) const;         // where the joint is, or its own place without one
    // How high it must aim from there for a spit of 700 a second, that falls by 1100 a second in each, to hit Samus; and which way that is. `low`, `high`: nearest_turn() goes by them, and `keeps` keeps
    // it between the two. FIX (A): 0 without Samus, where the original reads through null. @ 0x005B150C
    float aim(float low, float high, const Vector3& from, bool keeps, Vector3* way) const;
};

// vtable 0x006DFF40
class CCharClassHornoadStrongerAIComponent : public CCharClassHornoadAIComponent {
 public:
    static constexpr uint32_t k3dsSize = 0x274;
    static CClass s_class;   // @ 0x00786EC4
    static void declare(Declare<CCharClassHornoadStrongerAIComponent>&) {}     // @ 0x004468B4
    const CClass* get_class() const override { return &s_class; }
    void add_attacks() override;                                     // @ 0x004464EC

    CCharClassHornoadSpitAttack m_spit;              // +0x1BC
};

// vtable 0x006DC5F4
class CHornoadStrongerAIComponent : public CHornoadAIComponent {
 public:
    static constexpr uint32_t k3dsSize = 0x914;
    static CClass s_class;   // @ 0x00786FDC
    static void declare(Declare<CHornoadStrongerAIComponent>&) {}    // @ 0x00402710
    const CClass* get_class() const override { return &s_class; }
    void take_settings(CCharClassComponent* settings, bool its_own) override;  // @ 0x00402714

    // +0x8F4 not kept, 4 bytes: its settings once more
    CHornoadSpitAttack m_spit;                       // +0x8F8
};

}  // namespace msr::game
