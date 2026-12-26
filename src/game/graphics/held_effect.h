// An effect that something of the game has standing in a pass: made from its file's name, and held until it is taken out again. docs/effects.md, "In the scene".
#pragma once
#include "game/base/string_id.h"
#include "game/graphics/effect_in_pass.h"

namespace msr::game {

struct HeldEffect {                                    // @ 0x001D42E8
    static constexpr uint32_t k3dsSize = 0x1D8;

    HeldEffect() = default;
    ~HeldEffect();                                     // out of its pass
    HeldEffect(const HeldEffect&) = delete;
    HeldEffect& operator=(const HeldEffect&) = delete;

    // +0x00 not kept, 4 bytes: its class
    resource::Resource* m_file = nullptr;              // +0x04
    uint32_t m_marks = 0x0609F001;                     // +0x08
    // +0x0C not kept, 8 bytes: what kind it is once more, and itself
    EffectInPass m_object;                             // +0x14
    // +0x118 not kept, 192 bytes: who carries it, and how, which is no one here
};

// Null when there is no such effect. Its first step begins it. In 0x001C3164, which also keeps a table of all effects, for their numbers.
HeldEffect* hold_effect(const StringId& name, int32_t pass);

}  // namespace msr::game
