// One of the attacks that a creature with an AI chooses among. The base does nothing: each creature's own say what happens. docs/attacks.md.
#pragma once
#include <cstdint>

#include "game/base/string_id.h"
#include "game/reflection/class.h"

namespace msr::game {

class CEntity;
struct Hit;
struct Touch;

// Left out: whose it is (+0x08) and its settings (+0x0C), with which it says whether it may be chosen (vtable +0x24, 0x005E19D4). vtable 0x006E0704
class CAttack : public CTypedObject {
 public:
    static constexpr uint32_t k3dsSize = 0x10;
    static CClass s_class;   // @ 0x0077B898
    static void declare(Declare<CAttack>&) {}                        // @ 0x00592638
    const CClass* get_class() const override { return &s_class; }

    virtual void begins() {}                                         // vtable +0x18
    virtual void step(float /*delta*/) {}                            // vtable +0x1C
    virtual void ends() {}                                           // vtable +0x20
    virtual void event_148() {}                                      // vtable +0x28, its action set that off
    virtual void event_142() {}                                      // vtable +0x2C
    virtual void has_hurt(CEntity& /*own*/, CEntity& /*who*/, Hit&) {}   // vtable +0x30
    virtual void met(CEntity& /*own*/, const Touch&) {}              // vtable +0x34, its movement was stopped
    // The seconds until the next, after one with that preset. Left out: what the preset says. vtable +0x38. @ 0x005E28E8
    virtual float pause_after(CEntity& /*own*/, int32_t /*preset*/) const { return 0; }
    // The action that it plays. Left out: its settings' (their vtable +0x14). vtable +0x3C. @ 0x005E26D4
    virtual StringId action(CEntity& /*own*/) const { return StringId(""); }
};

}  // namespace msr::game
