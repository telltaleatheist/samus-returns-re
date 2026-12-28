// The AI that the machines share: armor that only strong shots go through, and that throws back who runs into it. docs/ai.md, "The machines".
#pragma once
#include <cstdint>

#include "game/world/ai_component.h"

namespace msr::game {

// Left out: the sound of a hit that does nothing, one of three (vtable +0x48, 0x005C28D0), as nothing ported asks for it. vtable 0x006DB3CC
class CCharClassRobotAIComponent : public CCharClassBehaviorTreeAIComponent {
 public:
    static constexpr uint32_t k3dsSize = 0x128;
    static CClass s_class;   // @ 0x007837D0
    static void declare(Declare<CCharClassRobotAIComponent>& d);     // @ 0x003F2B24
    const CClass* get_class() const override { return &s_class; }
    CCharClassRobotAIComponent() { m_follows = Follows::kGround; }   // @ 0x003F2B74
    Struck struck(const CEntity&) const override { return Struck::kBlocked; }   // @ 0x005C2A78

    StringId m_bump_effect{""};                      // +0x124, where someone ran into it
};

// vtable 0x006D0BD0
class CRobotAIComponent : public CBehaviorTreeAIComponent {
 public:
    static constexpr uint32_t k3dsSize = 0x8DC;
    static CClass s_class;   // @ 0x0078B570
    static void declare(Declare<CRobotAIComponent>&) {}              // @ 0x003209AC
    const CClass* get_class() const override { return &s_class; }

    HitResult met_hit(Hit& hit) override;                            // @ 0x00320D34
    void has_hurt(CEntity& who, const Hit& hit) override;            // @ 0x0032096C
    void blocked(CEntity& by) override;                              // it counts as a hit when it moves toward her. @ 0x003209B0
    virtual void bumped(CEntity& who, const Hit& hit);               // vtable +0x16C. @ 0x00320AC0

    // +0x8D8 not kept, 4 bytes: its settings once more
};

}  // namespace msr::game
