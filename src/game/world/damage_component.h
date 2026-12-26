// The part of one who can be hurt by a touch: at each step it finds who touches her, and has their attack part hurt her. docs/attacks.md.
#pragma once
#include <cstdint>

#include "game/base/string_id.h"
#include "game/collision/collider.h"
#include "game/world/component.h"

namespace msr::game {

// vtable 0x006CF2BC
class CDamageComponent : public CComponent {
 public:
    static constexpr uint32_t k3dsSize = 0x50;
    static CClass s_class;   // @ 0x0078EA70
    static void declare(Declare<CDamageComponent>& d);               // @ 0x002EDF28
    const CClass* get_class() const override { return &s_class; }

    CDamageComponent() = default;                                    // inline at 0x002EDDB8
    void renew() override {}                                         // it keeps its order and interval. @ 0x002EDF20
    void step(float delta) override;                                 // @ 0x002EDFC8

    // "DamageValues": the layers of its own, those of who may hurt it, and a name, though it is declared with four numbers there. What is empty stays. @ 0x002EDE54
    void set_layers(MemoryStream& given);

    StringId m_name{"Body"};                         // +0x30, nothing found reads it
    uint16_t m_own_layers = kHittablePlayer;         // +0x34, its entity's colliders on these feel a touch
    uint16_t m_their_layers = kDamage;               // +0x36, of those on these
    // +0x38 not kept, 24 bytes: its colliders of the last step
};

}  // namespace msr::game
