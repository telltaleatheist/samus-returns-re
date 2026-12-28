// How a swarm hurts who touches it: a group hurts as much as it has creatures left. docs/swarms.md.
#pragma once
#include <cstdint>

#include "game/world/attack_component.h"

namespace msr::game {

class CSwarmControllerComponent;

// vtable 0x006DE45C
class CCharClassSwarmAttackComponent : public CCharClassAttackComponent {
 public:
    static constexpr uint32_t k3dsSize = 0xBC;
    static CClass s_class;   // @ 0x0078DE28
    static void declare(Declare<CCharClassSwarmAttackComponent>& d);   // @ 0x0042CEBC
    const CClass* get_class() const override { return &s_class; }

    float m_most_damage = 0;                         // +0xB8, of one touch
};

// vtable 0x006D6844
class CSwarmAttackComponent : public CAttackComponent {
 public:
    static constexpr uint32_t k3dsSize = 0xA8;
    static CClass s_class;   // @ 0x0078E0B8
    static void declare(Declare<CSwarmAttackComponent>&) {}          // @ 0x003A0BC0
    const CClass* get_class() const override { return &s_class; }

    void take_settings(CCharClassComponent* settings, bool its_own) override;   // @ 0x003A0C5C
    void prepare() override;                                         // @ 0x003A0A5C
    // The damage counts once for each creature that lives in the group that touches. @ 0x003A0BC4
    HitResult hurt(CEntity& who, Hit& hit, Collider* theirs) override;

    const CCharClassSwarmAttackComponent* m_own = nullptr;   // +0xA0, its settings
    CSwarmControllerComponent* m_controller = nullptr;       // +0xA4, a handle there
};

}  // namespace msr::game
