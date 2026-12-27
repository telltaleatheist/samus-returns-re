// Samus's melee: what strikes when its button is pressed. The original has her Aeion abilities in the same part; none of them is ported. docs/melee.md.
#pragma once
#include <cstdint>
#include <vector>

#include "game/base/string_id.h"
#include "game/world/ai_component.h"
#include "game/world/component.h"
#include "game/world/input_component.h"

namespace msr::game {

struct Hit;
enum class HitResult : int32_t;

class EightTouches;

// What the actor file says of it. vtable 0x006DB0DC
class CCharClassAbilityComponent : public CCharClassComponent {
 public:
    static constexpr uint32_t k3dsSize = 0x3C;
    static CClass s_class;   // @ 0x0077B2C4
    static void declare(Declare<CCharClassAbilityComponent>& d);     // @ 0x003E550C
    const CClass* get_class() const override { return &s_class; }

    bool m_locks_on = false;                         // +0x30, she aims at what a blow threw back
    StringId m_kill_effect{""};                      // +0x34
    StringId m_kill_sound{""};                       // +0x38
};

// vtable 0x006CFF78. Left out: all that is about the abilities; docs/melee.md has them by address.
class CAbilityComponent : public CComponent {
 public:
    static constexpr uint32_t k3dsSize = 0xD4;
    static CClass s_class;   // @ 0x0077A658
    static void declare(Declare<CAbilityComponent>& d);              // @ 0x003055A0
    const CClass* get_class() const override { return &s_class; }

    CAbilityComponent() { m_hears.m_most = 20; }                     // @ 0x00309C48
    ~CAbilityComponent() override;                                   // @ 0x00309D9C

    void prepare() override;                                         // hears her input part. @ 0x00302A44
    void stops_playing(CEntity* next) override;                      // hears the next one's. @ 0x00305BBC
    void step(float delta) override;                                 // @ 0x00309840
    int32_t call(FunctionCall& given) override;                      // "AddAbility", which does nothing. @ 0x00309B9C

    // By name, for scripts. Without abilities none is active, and none can be chosen.
    void unlock_ability(const char*, bool) {}                    // @ 0x00305D48
    bool is_ability_active(const char*) { return false; }        // @ 0x00302968
    bool has_any_ability() { return false; }                         // @ 0x00306860
    bool choose_ability(const char*, bool, bool) { return false; }   // @ 0x0030761C

    // What the blow does to those that its collider touches, each once; and to one of them. @ 0x00304934, 0x00302DFC
    void strike_all(Collider& hers, const EightTouches& touches);
    Struck strike_one(CEntity& who, Collider* hers, const Touch& touch);

    // A hit of hers comes while she strikes: whether the blow counters it (kCountered) or keeps it off her (kBlocked), else kNothing. After the second it strikes who hits. @ 0x003099DC, 0x00308D14
    HitResult keeps_off(const Hit& hit) const;
    void answer(const Hit& hit);
    // A blow in time against an attack that says "Attack Fail Action": whether this one is, and what comes of it. @ 0x005ACD34; 0x00307B88, for a hit by way of 0x00307B78
    bool counters(CEntity& who, const Collider* its) const;
    void counter(CEntity& who);

    PlayerActionListener m_hears;                    // +0x54, "ABILITY_INPUT"
    // +0x7C not kept, 9 bytes: the abilities' button, how long it is held, and the one that fires
    bool m_is_allowed = true;                        // +0x85, as the game's +0x13CC is
    // +0x86 not kept, 1 byte: not known; on from the start
    bool m_begun = false;                            // +0x87, a blow whose action goes on
    float m_seconds = 0x1.fffffep127f;               // +0x88, since it began
    uint32_t m_blow = 0;                             // +0x8C: 1 a blow, 2 an electric one, which is an ability's; 0 none
    float m_struck_at = -1;                          // +0x90, the game's time. kAgainAtOnce: the next one waits for nothing
    float m_struck_angle = 0;                        // +0x94, hers about y as it began
    bool m_waits = false;                            // +0x98, the button was pressed when she couldn't: she does as soon as she can
    // +0x99 not kept, 1 byte: the abilities'
    bool m_accurate_aiming = false;                  // +0x9A
    bool m_electric_costs = true;                    // +0x9B, an electric blow Aeion
    // +0x9C not kept, 8 bytes: how long a tutorial waits, her part "SPECIALENERGY"
    float m_shown_at = 0;                            // +0xA4, the effect of a counter, the game's time
    StringId m_block_effect{""};                     // +0xA8
    std::vector<const CEntity*> m_struck;            // +0xAC, whom this blow has struck: only to compare, they may be gone
    // +0xD0 not kept, 4 bytes: its settings once more

    static constexpr float kAgainAtOnce = -0x1.fffffep127f;

 private:
    void hear_input();                                               // @ 0x00301174
    bool may_strike();                                               // or it waits. @ 0x003017F0
    void strike();                                                   // the ball becomes Samus first. @ 0x003009F0
    bool start_action_of_blow();                                     // @ 0x00305A7C
    void mark(bool begun);                                           // @ 0x003060D0
    void step_blow(float delta);                                     // @ 0x00300E40
    void strike_touched();                                           // the first part of 0x00304934
    bool reaches(const CEntity& who, const Vector3& at) const;       // @ 0x005AD6BC, with 0x00309498
    void throw_back(CEntity& who);                                   // a blow in time does. @ 0x00301E04
    void keep_away(CEntity& who, bool in_time);                      // as far as her collider reaches, with the blow's effect. In 0x00302DFC
    void hit_thing(CEntity& who, Collider* hers, const Touch& touch);   // @ 0x003041C8
    bool blocks(const Hit& hit) const;                               // @ 0x005AD58C
    void aim_at(CEntity& who);                                       // from now on, with a full charge for her gun at once
    void follow_up(CEntity& who);                                    // her own action after a blow in time. In 0x00302DFC
};

}  // namespace msr::game
