// Samus's melee: what strikes when its button is pressed; docs/melee.md. And her Aeion abilities, which are in the same part: docs/abilities.md.
#pragma once
#include <cstdint>
#include <memory>
#include <vector>

#include "game/base/string_id.h"
#include "game/world/ability.h"
#include "game/world/ai_component.h"
#include "game/world/component.h"
#include "game/world/input_component.h"
#include "game/world/script_component.h"

namespace msr::game {

struct Hit;
enum class HitResult : int32_t;

class CAbilityEnergyShield;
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

// vtable 0x006CFF78. docs/abilities.md has what is left out of the abilities, by address.
class CAbilityComponent : public CComponent {
 public:
    static constexpr uint32_t k3dsSize = 0xD4;
    static CClass s_class;   // @ 0x0077A658
    static void declare(Declare<CAbilityComponent>& d);              // @ 0x003055A0
    const CClass* get_class() const override { return &s_class; }

    CAbilityComponent() { m_hears.m_most = 20; }                     // @ 0x00309C48
    ~CAbilityComponent() override;                                   // @ 0x00309D9C

    void prepare() override;                                         // hears her input part. @ 0x00302A44
    void begin_play() override;                                      // @ 0x00309B60
    void begins_to_play(CEntity* before) override;                   // @ 0x00304884
    void stops_playing(CEntity* next) override;                      // hears the next one's. @ 0x00305BBC
    void left(ScenarioEntities& from) override;                      // @ 0x00308418
    void player_is_reset(Blackboard& kept) override;                 // @ 0x0030771C
    void level_changed() override;                                   // @ 0x00306978
    void turned_off() override;                                      // @ 0x003009BC
    void show_weakness(bool weak, bool ends);                        // on her and her ball; as it `ends` there is a burst. @ 0x00306BC0, 0x00307788
    void step(float delta) override;                                 // @ 0x00309840
    void happened(int16_t kind, NamedValues& with);                  // in an action: 28, the trail of the blow. vtable +0x74. @ 0x003061EC
    int32_t call(FunctionCall& given) override;                      // "AddAbility". @ 0x00309B9C

    // By name, for scripts.
    void unlock_ability(const char* name, bool unlocked);            // @ 0x00305D48
    bool is_ability_active(const char* name);                        // @ 0x00302968
    bool has_any_ability();                                          // @ 0x00306860
    bool choose_ability(const char* name, bool sounds, bool tells);  // whether she has it. `sounds`: another one than before is heard. @ 0x0030761C, 0x00307364

    CAbility* ability(const StringId& name) const;                   // null: she can't have it. @ 0x001C84BC
    void choose(CAbility* next, bool tells);                         // null: none. @ 0x00305E14
    void forget_ability_before();
    void choose_if_there(const StringId& name);                      // @ 0x00306054
    void let_use(const StringId& name, bool may);                    // that one, and that it is chosen. 0x003084C0 and 0x00308480
    void go_back_to(StringId& before);                               // that one is chosen again, if any, and forgotten. Without Aeion all are off. In 0x002C02BC and as the Queen lets her out
    void choose_any();                                               // the first that she has, when there is none. @ 0x00308ED4
    void turn_all_off(bool in_any_case);                             // or those that can be. @ 0x003080C0
    void cutscene_begins();                                          // @ 0x003054FC
    void cutscene_is_over() { see_whether_allowed(0); }              // @ 0x00305BB0
    void disable_for(float seconds);                                 // she can use none, and those that are on go off. @ 0x00305940
    void use_aeion(float amount);                                    // or what she has. @ 0x00306760
    HeldEffect* show_effect(const Color& color);                     // her effect "specialab", from now on; null: she has none. @ 0x00309588
    void hide_effect(HeldEffect& effect);                            // if one of her effects parts still has it

    // What the blow does to those that its collider touches, each once; and to one of them. @ 0x00304934, 0x00302DFC
    void strike_all(Collider& hers, const EightTouches& touches);
    Struck strike_one(CEntity& who, Collider* hers, const Touch& touch, const Hit* answered = nullptr);   // `answered`: the hit of its that she strikes back at

    // A hit of hers comes while she strikes: whether the blow counters it (kCountered) or keeps it off her (kBlocked), else what her lightning armor makes of it. After the second it strikes who hits. @ 0x003099DC, 0x00308D14
    HitResult keeps_off(Hit& hit);
    void answer(const Hit& hit);
    bool strikes_who_touches(const Hit& hit);                        // whoever that is of, with the blow under way, if that one touches its collider. @ 0x003090D8
    // A blow in time against an attack that says "Attack Fail Action": whether this one is, and what comes of it. @ 0x005ACD34; 0x00307B88, for a hit by way of 0x00307B78
    bool counters(CEntity& who, const Collider* its) const;
    void counter(CEntity& who, const Hit* hit = nullptr);            // `hit`: of theirs, if one came

    std::vector<std::unique_ptr<CAbility>> m_abilities;   // +0x30
    CAbility* m_chosen = nullptr;                    // +0x48
    bool m_was_refused = false;                      // +0x4C, a number there: the button does nothing for a moment
    float m_refused_for = 0;                         // +0x50, seconds since
    PlayerActionListener m_hears;                    // +0x54, "ABILITY_INPUT"
    bool m_button_is_down = false;                   // +0x7C, the abilities'
    float m_button_seconds = 0;                      // +0x80
    bool m_aims = false;                             // +0x84, she holds a button to aim or for the missiles
    bool m_is_allowed = true;                        // +0x85, as the game's +0x13CC is
    bool m_can_be_used = true;                       // +0x86, the abilities now
    bool m_begun = false;                            // +0x87, a blow whose action goes on
    float m_seconds = 0x1.fffffep127f;               // +0x88, since it began
    enum : uint32_t { kNoBlow, kPlainBlow, kElectricBlow };
    uint32_t m_blow = kNoBlow;                       // +0x8C, the one under way, electric with the Lightning Armor on
    float m_struck_at = -1;                          // +0x90, the game's time. kAgainAtOnce: the next one waits for nothing
    float m_struck_angle = 0;                        // +0x94, hers about y as it began
    bool m_waits = false;                            // +0x98, the button was pressed when she couldn't: she does as soon as she can
    bool m_began_to_aim = false;                     // +0x99
    bool m_accurate_aiming = false;                  // +0x9A
    bool m_electric_costs = true;                    // +0x9B, an electric blow Aeion
    float m_disabled_for = -1.0f;                    // +0x9C, seconds left
    // +0xA0 not kept, 4 bytes: her part "SPECIALENERGY"
    float m_shown_at = 0;                            // +0xA4, the effect of a counter, the game's time
    StringId m_block_effect{""};                     // +0xA8
    std::vector<const CEntity*> m_struck;            // +0xAC, whom this blow has struck: only to compare, they may be gone
    // +0xD0 not kept, 4 bytes: its settings once more

    static constexpr float kAgainAtOnce = -0x1.fffffep127f;

    void allow(bool allowed, bool turns_off = false);                // @ 0x00306410
    CAbilityEnergyShield* armor() const;                             // null: she can't have it

 private:
    void hear_of(CEntity* next);                                     // her input part from now on
    void hear_abilities();                                           // the rest of 0x00301174
    void release_button();                                           // the chosen one goes on or off. @ 0x003092A0
    void step_button(float delta);                                   // @ 0x00307A68
    void refuse();
    void show_refusal(bool too_little, bool cannot_stop) const;      // of the chosen one, by the HUD. @ 0x00309044
    void see_whether_allowed(float delta);                           // @ 0x00308514
    void hear_input();                                               // @ 0x00301174
    bool may_strike();                                               // or it waits. @ 0x003017F0
    void strike();                                                   // the ball becomes Samus first. @ 0x003009F0
    bool start_action_of_blow();                                     // @ 0x00305A7C
    void mark(bool begun);                                           // @ 0x003060D0
    void step_blow(float delta);                                     // @ 0x00300E40
    void strike_touched();                                           // the first part of 0x00304934
    bool reaches(const CEntity& who, const Vector3& at) const;       // @ 0x005AD6BC
    void throw_back(CEntity& who);                                   // a blow in time does. @ 0x00301E04
    void keep_away(CEntity& who, bool in_time);                      // as far as her collider reaches, with the blow's effect. In 0x00302DFC
    void hit_thing(CEntity& who, Collider* hers, const Touch& touch);   // @ 0x003041C8
    // Who touches the collider of such a blow while she strikes: that collider, or null. @ 0x003096A0
    Collider* touches_with(CEntity& who, uint32_t blow, Touch* touch = nullptr) const;
    uint32_t kinds_of_blow() const;                                  // a DamageSource for each
    void call_script(const char* function, CScriptComponent::Values values = {}) const;   // of hers, which sounds
    void show_trail(bool on, bool end) const;                        // of the blow, and what comes at its end
    void show_where_it_reaches(const CEntity& who) const;            // @ 0x003044EC
    void show_block(const Touch& touch) const;                       // @ 0x0030504C
    bool blocks(const Hit& hit) const;                               // @ 0x005AD58C
    void aim_at(CEntity& who);                                       // from now on, with a full charge for her gun at once
    void follow_up(CEntity& who);                                    // her own action after a blow in time. In 0x00302DFC
};

CAbilityComponent* abilities_of(const CEntity& player);              // null: she has no such part

CAbilityComponent* abilities_of_who_plays();                         // of who plays now. @ 0x00270C60
// Whether the player has one of the abilities that use Aeion. @ 0x005AD404
bool can_use_aeion();

// Whether what is there is before one who strikes from a place, turned so. @ 0x00309498
bool blow_reaches(const Vector3& from, const Vector3& angles, const Vector3& at, bool only_ahead);

}  // namespace msr::game
