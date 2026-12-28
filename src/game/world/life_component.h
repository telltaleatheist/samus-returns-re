// The part of an entity that has its life: how much, what takes it, and what happens when none is left. docs/life.md.
#pragma once
#include <cstdint>

#include "game/base/string.h"
#include "game/base/string_id.h"
#include "game/combat/hit.h"
#include "game/math/vector3.h"
#include "game/world/component.h"

namespace msr { class NamedValues; }

namespace msr::game {

// vtable 0x006CDB08
class CLifeComponent : public CComponent {
 public:
    static constexpr uint32_t k3dsSize = 0xB4;
    static CClass s_class;   // @ 0x0079B0C8
    static void declare(Declare<CLifeComponent>& d);
    const CClass* get_class() const override { return &s_class; }

    enum class State : uint8_t { kNew = 0, kAlive = 1, kDead = 2 };

    CLifeComponent() = default;                                      // @ 0x002C2418

    void set_params(MemoryStream& given) override;                   // as much life as a file says. @ 0x002C2388
    void pre_begin_play() override { take_from_items(); }            // @ 0x002C1344
    void renew() override;                                           // @ 0x002C109C
    void level_changed() override;                                   // @ 0x002C1988
    void step(float delta) override;                                 // its times. @ 0x002C1D88
    int32_t call(FunctionCall& given) override;                      // @ 0x002C2114

    // vtable +0x74, kind 35 of an action: it dies. @ 0x002C17F8
    void happened(int16_t kind, NamedValues* arguments);
    // vtable +0x80, from none to all. The dead come alive when it is more than none. @ 0x002C1E80
    virtual void set_life(float life, bool tells);
    virtual void set_most(float most);                               // vtable +0x84. @ 0x002C0FBC
    // vtable +0x88, at once. by_player: who plays did it. @ 0x002C2084
    virtual void die(bool with_action, bool by_player);
    virtual HitResult hit(Hit& hit) = 0;                             // vtable +0x8C
    // vtable +0x90. `touched`: which of its colliders is met, or null. @ 0x002C12F4
    virtual Passes lets_through(uint32_t kinds, const Collider* touched) const;
    virtual HitResult lose_to(const Hit& hit);                       // vtable +0x94, the hit's damage. @ 0x002C1EE0
    virtual void lost_all(float /*before*/, const Hit&) {}           // vtable +0x9C, to a hit. @ 0x002C0F74
    virtual void died(State before, const Hit* hit);                 // vtable +0xA0. @ 0x002C1CA0
    virtual void came_alive(State before);                           // vtable +0xA4. @ 0x002C1E6C
    void set_state(State to, const Hit* hit);                        // vtable +0xA8. @ 0x002C0FE4
    void tell_hurt(const Hit& hit, bool to_script);                  // its script, and who listens: spikes are heard. @ 0x002C19B8

    // Each answers whether anything changed.
    bool gain_part(float part);                                      // of all it can have. @ 0x002C0EE4
    bool lose(float life);                                           // @ 0x002C0F78
    bool lose_part(float part);                                      // @ 0x002C1028
    void take_from_items();                                          // as much as its inventory has. @ 0x002C1348
    void tell_point();                               // where it was made, of its end. @ 0x002C1C7C, and inline at 0x002C1CD0
    bool cannot_be_hurt() const { return m_cannot_be_hurt || m_not_hurt_for > 0; }   // @ 0x005A9960, but for a switch of the game's (+0xC61 of *0x0076F320)
    bool is_dead() const { return m_state == State::kDead; }
    float most() const { return m_most; }                            // @ 0x005E5614
    float life() const { return m_life; }                            // @ 0x005E5628

    // +0x30 not kept, 4 bytes: where it was made, a handle (0x002C1148)
    float m_most = -1.0f;                            // +0x34
    float m_life = -1.0f;                            // +0x38
    float m3C = 0;                                   // +0x3C, seconds in which nothing takes life from it; nothing ported sets it
    bool m_keeps_last = false;                       // +0x40, it keeps 1 of its life
    float m44 = 0;                                   // +0x44, seconds; nothing ported asks
    bool m_cannot_be_hurt = false;                   // +0x48
    float m_not_hurt_for = 0;                        // +0x4C, seconds in which it can't be hurt
    bool m_only_reacts = false;                      // +0x50, it can't be hurt, but is hit
    State m_state = State::kNew;                     // +0x51
    float m_alive_for = 0;                           // +0x54, seconds
    float m_dead_for = 0;                            // +0x58, seconds
    String m_hit_joint{"DC_Root"};                   // +0x5C, of its model, where a hit is seen
    String m_when_hurt;                              // +0x70, a function of its script
    bool m_leaves_space = true;                      // +0x84, its colliders go when it dies
    bool m85 = true;                                 // +0x85, "Wants Camera FX Preset"
    Vector3 m_hit_shift{0, 0, 0};                    // +0x88, of what is seen of a hit
    float m_hurt_at = 0;                             // +0x94, the game's time when fire last hurt Samus and was told
    Vector3 m_hit_at{0, 0, 0};                       // +0x98, where the last hit of an enemy was
    Vector3 m_hit_toward{0, 0, 0};                   // +0xA4, and its direction
    bool mB0 = false;                                // +0xB0, where it was made was told of its end

 private:
    void set_on_damage_callback(const char* function) { m_when_hurt.set(function); }   // @ 0x002C194C
    void set_only_reacts(bool on) { m_only_reacts = on; }                              // @ 0x002C1C44
    void set_cannot_be_hurt(bool on) { m_cannot_be_hurt = on; }                        // @ 0x002C110C
    void set_not_hurt_for(float seconds) { m_not_hurt_for = seconds; }                 // @ 0x002C17BC
    void set_life_told(float life) { set_life(life, true); }                           // @ 0x005E5630
};

// Of a creature or a player. vtable 0x006D80C0
class CCharacterLifeComponent : public CLifeComponent {
 public:
    static constexpr uint32_t k3dsSize = 0xC0;
    static CClass s_class;   // @ 0x0079AF34
    static void declare(Declare<CCharacterLifeComponent>& d);
    const CClass* get_class() const override { return &s_class; }

    CCharacterLifeComponent() = default;                             // @ 0x003B6ABC
    void step(float delta) override;                                 // without life it dies. @ 0x003B6A58
    Passes lets_through(uint32_t kinds, const Collider*) const override;   // the Plasma Beam. @ 0x003B6848

    // It looks to the side of who hits it, and the hit knows. `always`: also while its action keeps its angles. vtable +0xB0. @ 0x003B68D8
    virtual void turn_to(Hit& hit, bool always);

    StringId m_hurt_action{""};                      // +0xB4
    StringId m_death_action{""};                     // +0xB8
    // +0xBC not kept, 4 bytes: a handle, not known

 protected:
    Vector3 away_angles(const Hit& hit) const;                       // it looks at who hits it, who is to that side. @ 0x003B6950
};

// The entity's life part, or null.
CLifeComponent* life_of(const CEntity& entity);

}  // namespace msr::game
