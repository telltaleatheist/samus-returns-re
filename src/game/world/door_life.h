// The life part of a door: which shots open it from which side, and when it closes again. docs/doors.md.
#pragma once
#include <cstdint>

#include "game/base/string_id.h"
#include "game/math/vector2.h"
#include "game/math/vector3.h"
#include "game/world/entity.h"
#include "game/world/item_life.h"

namespace msr::game {

struct DrawnModel;

// vtable 0x006D1700
class CDoorLifeComponent : public CItemLifeComponent {
 public:
    static constexpr uint32_t k3dsSize = 0x244;
    static CClass s_class;   // @ 0x00790B34
    static void declare(Declare<CDoorLifeComponent>& d);
    const CClass* get_class() const override { return &s_class; }

    enum class State : int32_t { kOpen = 1, kClosed = 2, kLocked = 3, kNone = 4 };

    CDoorLifeComponent();                                            // @ 0x0032FA54

    void set_scenario_params(MemoryStream& given) override;          // what its level says. @ 0x0032D684
    void pre_begin_play() override;                                  // it is closed. @ 0x0032C454
    void begin_play() override;                                      // @ 0x0032F900
    void renew() override;                                           // @ 0x0032D390
    void entered(ScenarioEntities&) override;                        // one that was closing is closed. @ 0x0032DDA8
    void left(ScenarioEntities&) override;                           // an open one that she is far from closes. @ 0x0032EC6C
    void player_is_reset(Blackboard& kept) override;                 // whether it was opened before. @ 0x0032DE38
    void step(float delta) override;                                 // @ 0x0032F204
    HitResult hit(Hit& hit) override;                                // @ 0x0032F580
    Passes lets_through(uint32_t, const Collider*) const override { return Passes::kNo; }   // @ 0x0032D3FC
    bool is_open_to(const Hit& hit) const override;                  // by the side that is hit. @ 0x005AFE54
    bool breaks(Hit& hit) override;                                  // it opens. @ 0x0032CF04

    // It shuts, and no shot opens it. An open one waits until she is out of it, but at_once. False for one that is locked already, which stays so. @ 0x0032F480
    bool lock(bool at_once);
    bool unlock();                                                   // a locked one is closed after a while. @ 0x0032C0A4

    State state() const { return m_state; }

    // The three colors of the material that glows.
    struct Colors {
        float of[3][4];
    };

    float m_least_open = 5.0f;                       // +0xC8, seconds
    float m_closes_beyond = 2000.0f;                 // +0xCC, how far she is then
    bool m_overcharged = false;                      // +0xD0, once open it stays open
    EntityHandle m_shield;                           // +0xD4, while that is there no shot opens it
    // +0xD8 not kept, 52 bytes: the machine of its states (0x006A6DBC)
    State m_wanted = State::kNone;                   // +0x10C, of that
    bool m_steps_state = false;                      // +0x110, a change waits for the state's step to be done
    // +0x111 not kept, 111 bytes: a switch that nothing sets, and the states
    float m_open_for = 0;                            // +0x180, seconds
    float m_unlocks_in = -1.0f;                      // +0x184, seconds, for one that is locked; 0 or less: it stays locked
    bool m_pales = false;                            // +0x188, unlocked, it is on its way back to its usual colors
    bool m_was_seen_open = false;                    // +0x189, an overcharged one: its light goes 0.3 seconds later
    float m_light_speed = 0.65f;                     // +0x18C
    float m_light_waits = 0;                         // +0x190, above 0: the light is on its way, and is looked at in each step
    float m_light = 0;                               // +0x194, what it was told last: 0 none, 0.5 as it rests, 1 as it opens
    uint32_t m_opens_from_left = 0;                  // +0x198, a DamageSource for each
    uint32_t m_opens_from_right = 0;                 // +0x19C
    uint32_t m_later_from_left = 0;                  // +0x1A0, once a charged shot has opened it
    uint32_t m_later_from_right = 0;                 // +0x1A4
    int32_t m_left_glow = 0;                         // +0x1A8, not 0: a hot haze comes from its left side; 1: a fire is heard too
    int32_t m_right_glow = 0;                        // +0x1AC
    StringId m_was_opened;                           // +0x1B0, the name of that on the blackboard
    StringId m_was_broken;                           // +0x1B4, the same for the map: that a charged shot opened it
    Vector3 m_middle{0, 0, 0};                       // +0x1B8
    Vector2 m_size{0, 0};                            // +0x1C4
    bool m_locks_after_her = false;                  // +0x1CC, once she is out of it
    bool m_is_red = false;                           // +0x1CD, locked, it has the colors for that
    float m_flash_left = 0;                          // +0x1D0, seconds, of a locked one that was hit
    Colors m_flash;                                  // +0x1D4, what it flashes with now
    Colors m_colors;                                 // +0x204, at full light
    State m_state = State::kNone;                    // ours alone: in the original the machine's

 private:
    void set_interaction_params(MemoryStream& given);                // vtable +0xB8. @ 0x0032DFF0
    bool close();                                                    // @ 0x0032FA10
    bool lock_at_once();                                             // @ 0x0032F3C4
    bool can_be_closed_safely();                                     // @ 0x0032D3DC, with 0x005B01F8

    void want(State state);                                          // inline, many times
    void change();                                                   // @ 0x006A6DBC
    bool has_fire() const { return m_left_glow == 1 || m_right_glow == 1; }
    void burns_shut() const;                                         // it is heard, as long as it is shut. @ 0x0032EDA0
    void open_starts();                                              // @ 0x0032C998
    void open_step(float delta);                                     // @ 0x0032D110
    void closed_starts();                                            // @ 0x0032C73C
    void locked_starts();                                            // @ 0x0032C7E0
    void locked_step(float delta);                                   // @ 0x0032CF70
    DrawnModel* model() const;
    void show_colors(const Colors& colors) const;                    // at once
    void change_colors(const Colors& colors, float seconds) const;
    bool wants_charge() const;                                       // from either side
    float resting_light() const { return wants_charge() ? 0.0f : 0.5f; }
    void light_up(float light, float speed);                         // the lower the speed the sooner; 0: at once. @ 0x0032DB00
    void step_light(float delta);                                    // @ 0x0032E0B0
    void step_flash(float delta);                                    // in 0x0032F204
    void forget_charge();                                            // inline at 0x0032DE38 and 0x0032C998
    // How far the player is from it, and how far she may be to be in it. False without her. Inline at 0x0032D110 and 0x005B01F8
    bool measure(Vector2& apart, Vector2& within) const;
};

}  // namespace msr::game
