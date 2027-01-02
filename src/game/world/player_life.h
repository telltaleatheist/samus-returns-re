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
    void renew() override;                                           // @ 0x00383114
    void begins_to_play(CEntity* before) override;                   // @ 0x003831C4
    void input_ends() { m_not_hurt_for = 0, end_flash(); }           // a cutscene takes her input. vtable +0x60. @ 0x003832F8
    void player_is_reset(Blackboard& kept) override;                 // @ 0x00383424
    void level_changed() override;                                   // @ 0x00383624
    void step(float delta) override;                                 // @ 0x0038402C
    int32_t call(FunctionCall& given) override;                      // @ 0x00385D90

    void set_life(float life, bool tells) override;                  // her inventory has it too. @ 0x003840C4
    void set_most(float most) override;                              // @ 0x00382A84
    void die(bool with_action, bool by_player) override;             // @ 0x00385CE0
    // The way in for all that hurts her. @ 0x00384C94
    HitResult hit(Hit& hit) override;
    void lost_all(float before, const Hit& hit) override;            // her Reserve Tank fills her before she counts as dead. @ 0x00382A18
    Passes lets_through(uint32_t kinds, const Collider*) const override;   // all, while nothing can hurt her. @ 0x003832E4
    void died(State before, const Hit* hit) override;                // @ 0x00383D14
    void came_alive(State before) override;                          // @ 0x00384094
    void revived();                                                  // the player goes on. vtable +0xAC. @ 0x00383F88
    // vtable +0x98: she is thrown back and plays an action, the hit's own or that for being hurt. @ 0x0038493C
    virtual void react(Hit& hit);

    int32_t tanks() const { return m_tanks; }                        // full ones

    enum class Flash : int32_t { kNone, kHurt, kUnhurt };
    void flash(Flash how, float seconds = -1);                       // from now on, below 0: as long as nothing hurts her. @ 0x00382CBC, and in 0x00384C94
    void step_flash(float delta);                                    // @ 0x00382CF0
    void end_flash();                                                // @ 0x00382BBC

    float m_safe_for = 1;                            // +0xC0, seconds after harm in which nothing hurts her
    StringId m_hard_action{""};                      // +0xC4, that she plays when she is hit hard
    float m_red_for = 0.3f;                          // +0xC8, seconds that she is red
    float m_tank = 100;                              // +0xCC, the energy in one
    int32_t m_most_tanks = 0;                        // +0xD0
    int32_t m_tanks = 0;                             // +0xD4
    float m_reset_left = 0;                          // +0xD8, seconds until she can be hurt again after a reset
    StringId m_hard_effect{"system/fx/hits/hardimpact.bcptl"};   // +0xDC
    // +0xE0 not kept, 4 bytes: a handle to her part "ABILITY" (0x00382FB0), for what her abilities do to a hit
    bool m_hurts_in_flight = false;                  // +0xE4, the ball flies off by its Spider Boost: it hurts who hits it
    float m_flash_left = 0;                          // +0xE8, seconds
    float m_red_left = 0;                            // +0xEC
    float m_flash_since = 0;                         // +0xF0
    Flash m_flash = Flash::kHurt;                    // +0xF4: first red, or white from the start

 protected:
    // Ours alone, for the test.
    virtual void play(const StringId& action, float seconds, uint32_t flags);
    virtual void tell_scripts(const char* function);                 // with her name
    virtual bool begin_end();                                        // of the mode INGAME; false: it isn't there

 private:
    void throw_back(const Hit& hit);                                 // @ 0x00383648
    bool hits_back(Hit& hit);                                        // of the ball in its Spider Boost; false: nothing happens to her. In 0x00384C94
    void go_on_flashing();                                           // in 0x00383114 and 0x003831C4
    float factor(uint32_t kinds, bool* never) const;                 // of her suits and the game's mode; `never`: they keep all of it off
};

}  // namespace msr::game
