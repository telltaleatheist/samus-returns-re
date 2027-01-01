// Settings of two kinds of part that no actor file on the cartridge has. docs/actor-files.md, "Parts whose component isn't ported".
#pragma once
#include <cstdint>

#include "game/world/ai_component.h"

namespace msr::game {

// vtable 0x006DB18C. Nothing of its own. Never used; preserved
class CCharClassDummyAIComponent : public CCharClassAIComponent {   // @ 0x003E7934
 public:
    static constexpr uint32_t k3dsSize = 0x11C;
    static CClass s_class;   // @ 0x00783750
    static void declare(Declare<CCharClassDummyAIComponent>&) {}    // @ 0x003E7974
    const CClass* get_class() const override { return &s_class; }
};

// vtable 0x006DB42C. Nothing of its own. Never used; preserved
class CCharClassSpittleComponent : public CCharClassComponent {     // @ 0x003F2BE8
 public:
    static constexpr uint32_t k3dsSize = 0x30;
    static CClass s_class;   // @ 0x00792234
    static void declare(Declare<CCharClassSpittleComponent>&) {}    // @ 0x003F2C28
    const CClass* get_class() const override { return &s_class; }
};

}  // namespace msr::game
