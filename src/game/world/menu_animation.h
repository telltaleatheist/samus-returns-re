// The hatchling in Samus's ship behind the menu: each time it is done with one action it chooses the next itself. docs/menus.md, "The scene behind the menu".
#pragma once
#include "game/world/animation_component.h"
#include "game/world/component.h"

namespace msr::game {

// vtable 0x006DDF64. @ 0x00420D94
class CMenuAnimationChangeComponent : public CComponent,             // +0x00
                                      public ActionEndListener {     // +0x30, four words there: itself, its function and whom it asked
 public:
    static constexpr uint32_t k3dsSize = 0x40;
    static CClass s_class;   // @ 0x00791234
    static void declare(Declare<CMenuAnimationChangeComponent>&) {}  // @ 0x00420F54
    const CClass* get_class() const override { return &s_class; }

    void begin_play() override;                                      // it hears of its actions' ends. @ 0x00420F78
    void step(float) override {}                                     // @ 0x00420F74
    bool action_ended(const Action& ended) override;                 // @ 0x00420DF8, by 0x00420F58
};

}  // namespace msr::game
