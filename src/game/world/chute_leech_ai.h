// The AI of a chute leech: it waits until Samus is near, jumps up and floats back down. All of that is in its tree. docs/ai.md, "The chute leech".
#pragma once
#include <cstdint>

#include "game/world/ai_component.h"

namespace msr::game {

// vtable 0x006DE9AC
class CCharClassChuteLeechAIComponent : public CCharClassBehaviorTreeAIComponent {
 public:
    static constexpr uint32_t k3dsSize = 0x124;
    static CClass s_class;   // @ 0x00783850
    static void declare(Declare<CCharClassChuteLeechAIComponent>&) {}   // @ 0x0042FB98
    const CClass* get_class() const override { return &s_class; }
    void add_presets() override { ++m_presets; }                     // as CCharClassHornoadAIComponent's. @ 0x0042FAB4
    Struck struck(const CEntity& own) const override;                // @ 0x005C8664
};

// vtable 0x006D6EF0
class CChuteLeechAIComponent : public CBehaviorTreeAIComponent {
 public:
    static constexpr uint32_t k3dsSize = 0x8D8;
    static CClass s_class;   // @ 0x007838DC
    static void declare(Declare<CChuteLeechAIComponent>&) {}         // @ 0x003A4ABC
    const CClass* get_class() const override { return &s_class; }
};

}  // namespace msr::game
