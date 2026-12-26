// Samus's life: what suits and modes make of harm, the time after it in which nothing hurts her, and her energy tanks. docs/life.md, "Samus".
#pragma once
#include <cstdint>

#include "game/base/string_id.h"
#include "game/world/life_component.h"

namespace msr::game {

// vtable 0x006D4F98. It goes along from Samus to the ball and back.
class CPlayerLifeComponent : public CCharacterLifeComponent {
 public:
    static constexpr uint32_t k3dsSize = 0xF8;
    static CClass s_class;   // @ 0x0079B154
    static void declare(Declare<CPlayerLifeComponent>& d);
    const CClass* get_class() const override { return &s_class; }

    CPlayerLifeComponent() = default;                                // @ 0x00382AFC
    void begins_to_play(CEntity* before) override;                   // @ 0x003831C4
    void input_ends() { m_not_hurt_for = 0; }                        // vtable +0x60. @ 0x003832F8
    void player_is_reset(Blackboard& kept) override;                 // @ 0x00383424
    void level_changed() override;                                   // @ 0x00383624
    void step(float delta) override;                                 // @ 0x0038402C
    int32_t call(FunctionCall& given) override;                      // @ 0x00385D90

    void set_life(float life, bool tells) override;                  // her inventory has it too. @ 0x003840C4
    void set_most(float most) override;                              // @ 0x00382A84
    void die(bool with_action, bool by_player) override;             // @ 0x00385CE0
    // The way in for all that hurts her. @ 0x00384C94
    HitResult hit(Hit& hit) override;
    Passes lets_through(uint32_t kinds) const override;              // all, while nothing can hurt her. @ 0x003832E4
    void died(State before, const Hit* hit) override;                // not ported: she stays as she is. @ 0x00383D14
    virtual void react(Hit& /*hit*/) {}                              // vtable +0x98. @ 0x0038493C, not ported
    virtual void turn_to(Hit& /*hit*/, bool /*always*/) {}           // vtable +0xB0. @ 0x003B68D8, not ported

    int32_t tanks() const { return m_tanks; }                        // full ones

    float m_safe_for = 1;                            // +0xC0, seconds after harm in which nothing hurts her
    StringId m_hard_action{""};                      // +0xC4, that she plays when she is hit hard
    // +0xC8 not kept, 4 bytes: 0.3, the seconds she is red
    float m_tank = 100;                              // +0xCC, the energy in one
    int32_t m_most_tanks = 0;                        // +0xD0
    int32_t m_tanks = 0;                             // +0xD4
    float m_reset_left = 0;                          // +0xD8, seconds until she can be hurt again after a reset
    StringId m_hard_effect{"system/fx/hits/hardimpact.bcptl"};   // +0xDC
    // +0xE0 not kept, 4 bytes: a handle to her part "ABILITY" (0x00382FB0), for what her abilities do to a hit
    // +0xE4 not kept, 1 byte: the ball shoots off by its Spider Boost, and hurts what it hits; nothing ported sets it
    // +0xE8 not kept, 16 bytes: how she flashes

 private:
    float factor(uint32_t kinds, bool* never) const;                 // of her suits and the game's mode; `never`: they keep all of it off
};

}  // namespace msr::game
