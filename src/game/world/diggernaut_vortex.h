// The Diggernaut's vortex: from its mouth it draws in Samus, her bombs and her missiles. docs/diggernaut.md, "Its vortex".
#pragma once
#include <cstdint>
#include <vector>

#include "game/base/string_id.h"
#include "game/math/vector3.h"
#include "game/world/attack_settings.h"
#include "game/world/entity.h"
#include "game/world/omega_attacks.h"

namespace msr::game {

class Collider;

// vtable 0x006E05B0
class CCharClassManicMinerBotAbsorptionVortexAttack : public CCharClassAttack {
 public:
    static constexpr uint32_t k3dsSize = 0xA4;
    static CClass s_class;   // @ 0x007871E4
    static void declare(Declare<CCharClassManicMinerBotAbsorptionVortexAttack>&) {}   // @ 0x0051A52C
    const CClass* get_class() const override { return &s_class; }

    CCharClassManicMinerBotAbsorptionVortexAttack() = default;       // @ 0x0051A474
    StringId action(const CEntity& own) const override;              // on her side. @ 0x005CBFAC

    StringId m_from_left{"attackabsorptionl2rinit"};                 // +0x84
    StringId m_to_right{"attackabsorptionl2r"};                      // +0x88
    StringId m_ends_left{"attackabsorptionl2rend"};                  // +0x8C
    StringId m_from_right{"attackabsorptionr2linit"};                // +0x90
    StringId m_to_left{"attackabsorptionr2l"};                       // +0x94
    StringId m_ends_right{"attackabsorptionr2lend"};                 // +0x98
    int32_t m_times = 3;                                             // +0x9C, how often it goes across, each time the other way
    float m_speed = 800.0f;                                          // +0xA0, with which it draws in what she shot, in a second
};

// vtable 0x006DFFC4
class CManicMinerBotAbsorptionVortexAttack : public COmegaStrikes {
 public:
    static constexpr uint32_t k3dsSize = 0xA8;
    static CClass s_class;   // @ 0x00787644
    static void declare(Declare<CManicMinerBotAbsorptionVortexAttack>&) {}   // @ 0x004469D0
    const CClass* get_class() const override { return &s_class; }

    CManicMinerBotAbsorptionVortexAttack() = default;                // @ 0x004479B8
    void take_settings(const CCharClassAttack* its) override;        // @ 0x00447980
    void begins() override;                                          // @ 0x00447788
    void ends() override;                                            // bombs that didn't come as far go off where they are, and missiles are gone. @ 0x00447120
    void step(float delta) override;                                 // @ 0x00447270
    bool action_ended(const Action& ended) override;                 // @ 0x004469D4

    const CCharClassManicMinerBotAbsorptionVortexAttack* m_its_own = nullptr;   // +0x10
    int32_t m_done = 0;                              // +0x14, how often it went across
    std::vector<EntityHandle> m_bombs;               // +0x18, that it draws in, a chain there
    std::vector<EntityHandle> m_missiles;            // +0x58

 private:
    void draw_in(float delta);                                       // @ 0x00446AC4
    void take_her(Collider& reach, const Vector3& middle) const;                            // in 0x00447270
};

}  // namespace msr::game
