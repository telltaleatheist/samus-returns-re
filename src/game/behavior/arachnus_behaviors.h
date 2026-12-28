// The nodes of Arachnus's trees for how he goes after Samus. docs/area2.md, "Arachnus".
#pragma once
#include <cstdint>

#include "game/base/string_id.h"
#include "game/behavior/gamma_behaviors.h"

namespace msr::game {

// On his feet. He would jump at her from no farther than the jump goes, if his settings let him come so near: they have him keep a distance, and then he never does. vtable 0x006E3078
class CArachnusChaseTargetAction : public CChaseTargetAction {
 public:
    static constexpr uint32_t k3dsSize = 0x6C;
    static CClass s_class;   // @ 0x00782664
    static void declare(Declare<CArachnusChaseTargetAction>& d);     // @ 0x002944B8
    const CClass* get_class() const override { return &s_class; }
    void begin() override;                                           // @ 0x00294504
    BehaviorStatus run(float delta) override;                        // @ 0x00294250

    StringId m_jump{""};                             // +0x5C
    Vector3 m_way{0, 0, 0};                          // +0x60, how far it takes him
};

// Knows how far each of his jumps on the way would take him, which nothing found reads. vtable 0x006E36A4
class CArachnusBallChaseTargetAction : public CChaseTargetAction {
 public:
    static constexpr uint32_t k3dsSize = 0x8C;
    static CClass s_class;   // @ 0x007820EC
    static void declare(Declare<CArachnusBallChaseTargetAction>& d);   // @ 0x00299030
    const CClass* get_class() const override { return &s_class; }
    void begin() override;                                           // @ 0x002990E4

    StringId m_jump_long{""};                        // +0x5C
    StringId m_jump{""};                             // +0x60
    StringId m_jump_short{""};                       // +0x64
    Vector3 m_way_long{0, 0, 0};                     // +0x68
    Vector3 m_way{0, 0, 0};                          // +0x74
    Vector3 m_way_short{0, 0, 0};                    // +0x80
};

}  // namespace msr::game
