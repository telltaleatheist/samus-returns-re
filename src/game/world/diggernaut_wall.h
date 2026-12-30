// The wall behind the Diggernaut, whose wreck hangs in it until a Power Bomb goes off. docs/diggernaut.md, "Its end"
#pragma once
#include <cstdint>

#include "game/world/component.h"
#include "game/world/entity.h"

namespace msr::game {

// vtable 0x006E04D4
class CCharClassManicMinerWallControllerComponent : public CCharClassComponent {
 public:
    static constexpr uint32_t k3dsSize = 0x30;
    static CClass s_class;   // @ 0x0078D724
    static void declare(Declare<CCharClassManicMinerWallControllerComponent>&) {}
    const CClass* get_class() const override { return &s_class; }
};

// vtable 0x006DFCDC
class CManicMinerWallControllerComponent : public CComponent {
 public:
    static constexpr uint32_t k3dsSize = 0x34;
    static CClass s_class;   // @ 0x0078D7A4
    static void declare(Declare<CManicMinerWallControllerComponent>&) {}   // @ 0x004438EC
    const CClass* get_class() const override { return &s_class; }

    void entered(ScenarioEntities&) override;        // with the wreck in it, or open, as it was left. @ 0x004438F0

    EntityHandle m_machine;                          // +0x30, given as its last scene ends; nothing found asks for it
};

}  // namespace msr::game
