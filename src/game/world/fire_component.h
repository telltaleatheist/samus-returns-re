// The part that fires what Samus's gun part or the ball's bombs ask for, after her model has its pose. docs/shots.md, "From the button to the shot".
#pragma once
#include <cstdint>

#include "game/combat/shots.h"
#include "game/world/component.h"

namespace msr::game {

class CGun;

// vtable 0x006CD894
class CFireComponent : public CComponent {
 public:
    static constexpr uint32_t k3dsSize = 0x44;
    static CClass s_class;   // @ 0x0078F92C
    static void declare(Declare<CFireComponent>&) {}                 // @ 0x002BD178
    const CClass* get_class() const override { return &s_class; }

    CFireComponent() = default;                                      // @ 0x002BD0BC

    void step(float delta) override;                                 // @ 0x002BD17C

    bool waits() const { return m_gun != nullptr; }                  // @ 0x005A92A8
    // In its next step. Null: nothing after all. @ 0x002BD11C
    void ask(CGun* gun, bool second, const FireKind& how);

    CGun* m_gun = nullptr;                           // +0x30
    bool m_second = false;                           // +0x34, it is a secondary one
    FireKind m_how;                                  // +0x38
    // +0x40 not kept, 4 bytes: nothing ported reads it
};

}  // namespace msr::game
