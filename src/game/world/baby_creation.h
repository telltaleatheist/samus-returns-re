// The part of Samus that has the Baby Metroid: it is made with her, and is there while she has it. docs/baby.md.
#pragma once
#include "game/world/component.h"
#include "game/world/entity.h"

namespace msr::game {

// Left out: that the picture shown while a level loads has the Baby too (*0x0076F2A0, +0x1D9), as ours has no such picture. vtable 0x006DE8B0
class CBabyHatchlingCreationComponent : public CComponent {
 public:
    static constexpr uint32_t k3dsSize = 0x34;
    static CClass s_class;   // @ 0x00782F4C
    static void declare(Declare<CBabyHatchlingCreationComponent>& d);   // @ 0x0042F454
    const CClass* get_class() const override { return &s_class; }

    CBabyHatchlingCreationComponent() = default;                     // @ 0x0042F108
    ~CBabyHatchlingCreationComponent() override;                     // @ 0x0042F06C
    void pre_begin_play() override;                                  // @ 0x0042F154
    void entered(ScenarioEntities&) override { show_if_hers(); }     // @ 0x0042F2B4
    void left(ScenarioEntities& scenario) override;                  // the Baby with her. @ 0x0042F4F8
    void player_is_reset(Blackboard&) override { show_if_hers(); }   // @ 0x0042F4F4

    bool spawn();                                    // "SpawnBaby": it is hers from now on. @ 0x0042F524
    bool show_if_hers();                             // whether it is there. @ 0x0042F2B8

    EntityHandle m_baby;                             // +0x30
};

}  // namespace msr::game
