// What is shown on the lower screen in play: the widget that the pause menu's script has everything in. Its own work, the energy, the
// missiles and the rest that it keeps up to date, isn't ported (0x004FB1E8, 0x004FC7AC, 0x004F6EE4): scripts can call its functions, and
// nothing comes of them.
#pragma once
#include "game/menus/display_container.h"

namespace msr::game {

// vtable 0x006E5A5C
class CHUD : public CDisplayObjectContainer {
 public:
    static constexpr uint32_t k3dsSize = 0x398;
    static CClass s_class;   // @ 0x0079C574
    static void declare(Declare<CHUD>&) {}
    const CClass* get_class() const override { return &s_class; }
    CallAnswer call(uint32_t name, const CallArguments* arguments) override;   // @ 0x004F6EE4
};

}  // namespace msr::game
