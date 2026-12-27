// The attack of a creature that leaves a trail behind it: its settings. docs/attacks.md, "The tsumuri's trail".
#pragma once
#include <cstdint>

#include "game/world/attack_settings.h"

namespace msr::game {

// vtable 0x006D5D00
class CCharClassTrailAttack : public CCharClassAttack {
 public:
    static constexpr uint32_t k3dsSize = 0x9C;
    static CClass s_class;   // @ 0x0077BF28
    static void declare(Declare<CCharClassTrailAttack>& d);          // @ 0x003958DC
    const CClass* get_class() const override { return &s_class; }

    StringId m_actor{""};                            // +0x84, the trail's class
    StringId m_effect{"acidtrail"};                  // +0x88
    float m_length = 2000.0f;                        // +0x8C, that it may get, as far as its creature goes
    float m_lasts = 3.0f;                            // +0x90, seconds until it begins to go
    float m_goes_at = 100.0f;                        // +0x94, so fast, from its beginning on
    float m_reached_for = -1.0f;                     // +0x98, seconds that the target must have been within reach; below 0 for any
};

// vtable 0x006DF1F8
class CCharClassTsumuriAcidDroolAttack : public CCharClassTrailAttack {
 public:
    static constexpr uint32_t k3dsSize = 0x9C;
    static CClass s_class;   // @ 0x0078B688
    static void declare(Declare<CCharClassTsumuriAcidDroolAttack>&) {}   // @ 0x004330F4
    const CClass* get_class() const override { return &s_class; }
    CCharClassTsumuriAcidDroolAttack() { m_actor = StringId("tsumuriaciddrool"); }   // @ 0x004330F8
};

}  // namespace msr::game
