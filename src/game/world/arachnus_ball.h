// Arachnus while he is rolled up. He is two creatures that take turns: this ball, which rolls and rams, and the one on his feet, which the ball makes and keeps out of sight.
// docs/area2.md, "Arachnus".
#pragma once
#include <cstdint>

#include "game/base/string_id.h"
#include "game/math/matrix.h"
#include "game/world/attack.h"
#include "game/world/attack_settings.h"
#include "game/world/boss_ai.h"
#include "game/world/enemy_movement.h"

namespace msr::game {

// vtable 0x006DE95C
class CCharClassArachnusBallRamAttack : public CCharClassAttack {
 public:
    static constexpr uint32_t k3dsSize = 0x94;
    static CClass s_class;   // @ 0x00781FD4
    static void declare(Declare<CCharClassArachnusBallRamAttack>&) {}   // @ 0x0042F8F8
    const CClass* get_class() const override { return &s_class; }

    CCharClassArachnusBallRamAttack() = default;     // @ 0x0042F8C0

    StringId m_wall{"attackramwall"};                // +0x84, the action when a wall in front stops him
    StringId m_wall_back{"attackramwallback"};       // +0x88, the same when he rolls backward from it
    float m_far = 10000.0f;                          // +0x8C, how far off the place is that he goes to
    int32_t m_most_rams = 3;                         // +0x90, one after the other
};

// He warns, rolls at Samus until something stops him, and does it again while she is in the arena; then he gets on his feet. vtable 0x006D6C58
class CArachnusBallRamAttack : public CAttack {
 public:
    static constexpr uint32_t k3dsSize = 0x24;
    static CClass s_class;   // @ 0x00781E30
    static void declare(Declare<CArachnusBallRamAttack>&) {}         // @ 0x003A275C
    const CClass* get_class() const override { return &s_class; }

    void take_settings(const CCharClassAttack* its) override;        // @ 0x003A3498
    void begins() override;                                          // @ 0x003A33A8
    void ends() override;                                            // after a number of rams that was asked for he jumps. @ 0x003A2C84
    void event_148() override;                                       // a ram is over. @ 0x003A2A94
    void met(CEntity& own, const Touch& touch) override;             // @ 0x003A2760

    void ram(CEntity& own);                          // toward Samus, to a place far behind her. @ 0x003A2630

    const CCharClassArachnusBallRamAttack* m_its_own = nullptr;      // +0x10
    int32_t m_rams = 0;                              // +0x14, so far
    Vector3 m_bounce{0, 0, 0};                       // +0x18, how far he goes in the action at a wall
};

// Left out: his jump (+0x228) and his stomp (+0x2B8), which nobody asks for while he can't get on his feet. vtable 0x006DF494
class CCharClassArachnusBallAIComponent : public CCharClassBossAIComponent {
 public:
    static constexpr uint32_t k3dsSize = 0x354;
    static CClass s_class;   // @ 0x00782290
    static void declare(Declare<CCharClassArachnusBallAIComponent>& d);   // @ 0x00437D70
    const CClass* get_class() const override { return &s_class; }

    void set_defaults() override;                                    // in the constructor. @ 0x00437CA8
    void add_presets() override { ++m_presets; }                     // as CCharClassHornoadAIComponent's. @ 0x00437C04
    void add_attacks() override;                                     // @ 0x00437AA8, with 0x00437F40
    // But for what wakes him, and for her spin, nothing but a bomb does anything to him. @ 0x005C9400
    bool ignores(const CEntity& own, const Hit& hit) const override;
    Bounds3 fight_box(const CEntity& own) const override;            // @ 0x005C946C

    CCharClassArachnusBallRamAttack m_ram;           // +0x194
    StringId m_other{""};                            // +0x33C, the actor that he is on his feet
    float m_brakes_from = 500.0f;                    // +0x340, @ 0x005E8240, 0x005E8248; nothing found reads it
    StringId m_to_feet{"mb2relax"};                  // +0x344, how he gets on them: with Samus in front
    StringId m_to_feet_turned{"mb2turn"};            // +0x348, behind him
    StringId m_to_feet_hit{"mb2stunned"};            // +0x34C, by a bomb in front
    StringId m_to_feet_hit_back{"mb2stunnedback"};   // +0x350, and behind him
};

// Left out: that the other fights when he does (0x003C2E78). vtable 0x006D8DA8
class CArachnusBallAIComponent : public CBossAIComponent {
 public:
    static constexpr uint32_t k3dsSize = 0xAEC;
    static CClass s_class;   // @ 0x00782178
    static void declare(Declare<CArachnusBallAIComponent>&) {}       // @ 0x003C3344
    const CClass* get_class() const override { return &s_class; }

    CArachnusBallAIComponent() = default;                            // @ 0x003C2B24
    void take_settings(CCharClassComponent* settings, bool its_own) override;   // @ 0x003C38BC
    void start() override;                                           // @ 0x003C2B08
    void renew() override;                                           // @ 0x003C2BB0
    void begin_play() override;                                      // the other has the same camera. @ 0x003C3868
    void put_away() override;                                        // @ 0x003C2EE4
    void entered(ScenarioEntities& to) override;                     // @ 0x003C338C
    void left(ScenarioEntities& from) override;                      // the original puts the other in here too. @ 0x003C33D8
    void turned_on() override;                                       // @ 0x003C3988
    void step(float delta) override;                                 // @ 0x003C3518
    void came_from_point() override;                                 // @ 0x003C3ABC
    HitResult met_hit(Hit& hit) override;                            // @ 0x003C36B8
    void happened(int16_t kind, NamedValues* arguments) override;    // of an action: 92, he gets on his feet; 193, he hits a wall. @ 0x003C3348
    void order_attacks(AttackAsked& asked, int32_t preset, bool) const override { order_varied(asked, preset); }   // @ 0x003C33C0
    bool may_be_held(const Grab&, const CEntity&) const override { return true; }   // @ 0x005BEED8, 0x005BEEE0

    bool goes_by_motion_speed() const override { return true; }      // @ 0x005BEED0

    // The other takes his place, turned as he is and not too near the ends of the arena. `action`: what it begins with; empty: as Samus is in front or behind. @ 0x003C2F44
    void get_on_feet(const StringId& action);
    void hits_wall();                                                // it shakes all, and the statue behind him. @ 0x003C3410
    CEntity* other() const { return m_other.get(); }

    // He stays asleep in the statue's arms, whatever comes near, while what he is on his feet isn't there: he couldn't be beaten.
    static inline bool s_stays_asleep = true;                        // ours alone: it goes with the rest of him

    CArachnusBallRamAttack m_ram;                    // +0xA88
    // +0xAAC not kept, 56 bytes: his jump and his stomp
    EntityHandle m_other;                            // +0xAE4, what he is on his feet
    bool m_is_awake = false;                         // +0xAE8, his intro has begun

 private:
    const CCharClassArachnusBallAIComponent& settings() const { return *static_cast<const CCharClassArachnusBallAIComponent*>(own()); }
    void make_other();                                               // @ 0x003C2BD0
    void wake_up();                                                  // in 0x003C3518 and 0x003C36B8
    float within_arena(float x) const;                               // in 0x003C2F44
};

// His ball turns as it rolls. vtable 0x006D587C
class CArachnusBallMovement : public CEnemyMovement {
 public:
    static constexpr uint32_t k3dsSize = 0x3F4;
    static CClass s_class;   // @ 0x00782204
    static void declare(Declare<CArachnusBallMovement>&) {}          // @ 0x00390058
    const CClass* get_class() const override { return &s_class; }

    CArachnusBallMovement() = default;                               // @ 0x0038FD44
    void begin_play() override;                                      // @ 0x0039005C
    void take_step(float delta) override;                            // @ 0x0038FDA4
    void roll();                                                     // in it, by how far he came

    Vector3 m_rolled{0, 0, 0};                       // +0x3E4, how the ball is turned
    float m_looked = 0;                              // +0x3F0, the side that he looked to at the last step
};

}  // namespace msr::game
