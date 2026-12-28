// An attack whose action depends on how much room there is: one that is too near to its target jumps back first, as far as the walls let it. docs/attacks.md.
#pragma once
#include <vector>

#include "game/base/string_id.h"
#include "game/math/vector3.h"
#include "game/world/attack.h"
#include "game/world/attack_settings.h"

namespace msr::game {

// vtable 0x006DCF18
class CCharClassInitSelectorAttack : public CCharClassAttack {
 public:
    static constexpr uint32_t k3dsSize = 0xAC;
    static CClass s_class;   // @ 0x0077BD84
    static void declare(Declare<CCharClassInitSelectorAttack>&) {}   // @ 0x00412D88
    const CClass* get_class() const override { return &s_class; }

    CCharClassInitSelectorAttack() = default;                        // @ 0x00412D8C

    // One of the actions, with what it needs.
    struct Choice {
        static constexpr uint32_t k3dsSize = 0x14;
        StringId m_action{""};                       // +0x00
        float m_ahead = -1.0f;                       // +0x04, room
        float m_behind = -1.0f;                      // +0x08
        float m_target_spins = -1.0f;                // +0x0C, seconds that Samus must be in a spin jump; 0 or less: whatever she does
        // +0x10 not kept, 4 bytes: the next
    };
    void add_choice(const StringId& action, float ahead, float behind, float target_spins);   // @ 0x00412BBC

    // The first that there is room for; its usual one when the target is as far off as it should be, or none fits. @ 0x005C4F0C
    StringId action(const CEntity& own) const override;
    const Choice* choose(const CEntity& own, const CEntity* target) const;   // null for none. In 0x005C4F0C and 0x005B6B88
    bool is_far_enough(const CEntity& own, const CEntity& target) const;     // or too far. The same
    void look_for_room(const CEntity& own, float* ahead, float* behind) const;   // up to a wall or the end of its path. @ 0x005C50D4

    float m_least = -1.0f;                           // +0x84, how far off the target is when no choice is needed; below 0: any
    float m_most = -1.0f;                            // +0x88, farther than this none is needed either
    std::vector<Choice> m_choices;                   // +0x8C, there a list
    float m_looks_for = -1.0f;                       // +0xA4, how far it looks: the most that a choice needs behind
    // +0xA8 not kept, 4 bytes: the most that one needs ahead, which nothing found reads
};

// vtable 0x006D3DE0
class CInitSelectorAttack : public CAttack {
 public:
    static constexpr uint32_t k3dsSize = 0x20;
    static CClass s_class;   // @ 0x0077C270
    static void declare(Declare<CInitSelectorAttack>&) {}            // @ 0x00368AB8
    const CClass* get_class() const override { return &s_class; }

    CInitSelectorAttack() = default;                                 // @ 0x00368B1C
    void take_settings(const CCharClassAttack* its) override;        // @ 0x00368AE4
    bool may_be_chosen(const AttackAsked& asked, int32_t preset) const override;   // only when one of its actions fits. @ 0x005B6B88

    // +0x10 not kept, 12 bytes: where it stood as it began (0x00368ABC), which nothing found reads
    const CCharClassInitSelectorAttack* m_its_choices = nullptr;     // +0x1C
};

}  // namespace msr::game
