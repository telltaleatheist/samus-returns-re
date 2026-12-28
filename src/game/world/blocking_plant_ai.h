// The plant that fills a passage until it is dead, and then for good. docs/ai.md, "The blocking plant".
#pragma once
#include <cstdint>

#include "game/world/ai_component.h"

namespace msr::game {

// vtable 0x006DF960
class CCharClassBlockingPlantAIComponent : public CCharClassBehaviorTreeAIComponent {
 public:
    static constexpr uint32_t k3dsSize = 0x128;
    static CClass s_class;   // @ 0x007833F8
    static void declare(Declare<CCharClassBlockingPlantAIComponent>& d);   // @ 0x0043F630
    const CClass* get_class() const override { return &s_class; }
    CCharClassBlockingPlantAIComponent() { m_follows = Follows::kGround; }   // @ 0x0043F5E4

    void set_defaults() override;                                    // @ 0x0043F518
    void add_presets() override { ++m_presets; }                     // as CCharClassHornoadAIComponent's. @ 0x0043F540
    void add_states(AIStateMachine& to, CEntity& creature) const override;   // the one to begin with alone, which nothing begins. @ 0x005CA968

    const StringId& shield_sound(uint32_t kinds) const override;     // of three shots at once another. @ 0x005CA6F4; the hit's is as others have it, 0x005CA5CC

    float m_deactivated_for = 3.0f;                  // +0x124, seconds, which nothing found reads
};

// vtable 0x006D9EFC
class CBlockingPlantAIComponent : public CAIComponent {
 public:
    static constexpr uint32_t k3dsSize = 0x8E0;
    static CClass s_class;   // @ 0x00783340
    static void declare(Declare<CBlockingPlantAIComponent>&) {}      // @ 0x003CE89C
    const CClass* get_class() const override { return &s_class; }

    void renew() override {}                                         // @ 0x003CE898
    HitResult met_hit(Hit& hit) override;                            // the Beam Burst makes it twitch. @ 0x003CED70
    void was_hurt(const Hit& hit) override;                          // @ 0x003CED38
    void came_from_point() override;                                 // one that was killed is there as what is left of it. @ 0x003CEDB8

    // +0x8D8 not kept, 4 bytes: its settings once more
    // +0x8DC not kept, 1 byte: false once it is dead, and nothing found reads it

 private:
    StringId kept_as() const;
    void keep_dead() const;                                          // @ 0x003CE8A0
};

}  // namespace msr::game
