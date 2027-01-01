// The part of a creature that hurts who touches it: how much, by its settings and by the action it plays, and what it plays once it has. docs/attacks.md.
#pragma once
#include <cstdint>

#include "game/base/string.h"
#include "game/base/string_id.h"
#include "game/collision/contact.h"
#include "game/combat/damage_source.h"
#include "game/combat/hit.h"
#include "game/world/actor_class.h"
#include "game/world/component.h"

namespace msr::game {

struct Grab;
// vtable 0x006DA070
class CCharClassAttackComponent : public CCharClassComponent {
 public:
    static constexpr uint32_t k3dsSize = 0xB8;
    static CClass s_class;   // @ 0x0078E48C
    static void declare(Declare<CCharClassAttackComponent>& d);      // @ 0x003CEFC0
    const CClass* get_class() const override { return &s_class; }

    const char* source() const { return m_source.names.c_str(); }    // @ 0x005E6E80
    void set_source(const char* names) { m_source.add(names); }      // @ 0x003CF364

    String m_damage;                                 // +0x30, a tunable number's name
    DamageSources m_source{};                        // +0x44, there its names first and its kinds at +0x58
    bool m_without_turn = false;                     // +0x5C, Samus doesn't turn to it
    bool m_turns_to_collider = false;                // +0x5D
    HitEffect m_effect = HitEffect::kUnknown;        // +0x60
    bool m_without_reaction = false;                 // +0x64
    bool m_always_reacts = false;                    // +0x65
    String m_down;                                   // +0x68, the action after it has hurt someone below, as the next
    String m_up;                                     // +0x7C
    String m_front;                                  // +0x90
    String m_back;                                   // +0xA4
};

// Told by someone's attack part of each hit that took life.
struct HearsLifeTaken {
    virtual void hears_life_taken(float much, CEntity& of) = 0;

 protected:
    ~HearsLifeTaken() = default;
};

// vtable 0x006CEF98
class CAttackComponent : public CComponent {
 public:
    static constexpr uint32_t k3dsSize = 0xA0;
    static CClass s_class;   // @ 0x0079A9BC
    static void declare(Declare<CAttackComponent>& d);               // @ 0x002E52E0
    const CClass* get_class() const override { return &s_class; }

    CAttackComponent() = default;                                    // @ 0x002E6900
    void take_settings(CCharClassComponent* settings, bool its_own) override;   // @ 0x002E6808
    void renew() override;                                           // @ 0x002E4D50
    int32_t call(FunctionCall& given) override;                      // @ 0x002E6898

    // Plays that action, and is at an attack from then on. False when it may not. keeps: no attack ends of what stops for it.
    // vtable +0x80. @ 0x002E674C
    virtual bool start_attack(float seconds, const StringId& action, uint32_t flags, bool keeps, int32_t frame);
    virtual bool may_start(const StringId& action, uint32_t flags) const;   // vtable +0x84. @ 0x002E45CC
    virtual void end_attack();                                       // vtable +0x88. @ 0x002E6820
    // It hurts someone, whose collider that is; or their life says why it doesn't. vtable +0x94. @ 0x002E58C4
    virtual HitResult hurt(CEntity& who, Hit& hit, Collider* theirs);
    StringId damage_name() const;                    // of its action or its settings, whatever it is that touches. In 0x00372264
    // Someone is touched: a hit is made of its settings and its action. whatever: also while nothing can hurt them. vtable +0x98. @ 0x002E63F8
    virtual HitResult touched(CEntity& who, const Touch& touch, Collider* theirs, bool whatever);
    // It has hurt someone: the action after that, by where its target is, and it may turn to them. Whether it plays one. vtable +0x9C. @ 0x002E46A0
    virtual bool has_hurt();
    virtual void countered(CEntity& /*by*/, const Grab* /*kind*/) {}   // by a blow of the player's. vtable +0x90. @ 0x002E4D48
    virtual void begins() {}                                         // vtable +0xA0. @ 0x002E4D4C
    virtual void ends() { m_attacks = m_has_hurt = false; }          // vtable +0xA4. @ 0x002E4D38

    bool m_attacks = false;                          // +0x2D
    bool m_has_hurt = false;                         // +0x2E, someone in this attack; nothing ported sets it
    bool m_keeps = false;                            // +0x2F, no attack ends
    float m_ended_at = 0;                            // +0x30, the game's time
    bool m_turns = false;                            // +0x34, toward who it hurt
    float m_most_x = 0;                              // +0x38, of the angle about x then
    float m_least_x = 0;                             // +0x3C
    // +0x40 not kept, 8 bytes: a pointer and a table, not known
    // +0x48 not kept, 76 bytes: who hears that it hurt someone, and who joins and leaves meanwhile (0x002E53B4, 0x002E55BC)
    HearsLifeTaken* m_hears_life = nullptr;          // +0x94, 8 bytes: who is told how much life that took, besides its AI
    const CCharClassAttackComponent* m_its = nullptr;   // +0x9C, its settings

 protected:
    virtual void took_life(float much, CEntity& of, const Hit& hit);   // its AI's hears of it. Part of 0x002E58C4
    // What its action says of the damage: which of its colliders do it, how much, and how hard it hits.
    struct Said {
        StringId damage;                             // +0x00, a tunable number's name
        int32_t strength = 4;                        // +0x04, Hit::m_strength, 4 for none
        float points = -1.0f;                        // +0x08
    };
    // False when it says nothing, or not of that collider. `touch` null: of any. @ 0x002E4D80
    bool action_says(const Touch* touch, Said* said) const;

 private:
    String action_after() const;                     // in 0x002E46A0
    bool target_is_in_front(const CEntity& target, float* look) const;   // on the side that it looks to; in the same
};

// The tunable number of that name, 0 for none. @ 0x003D2264
float attack_damage(const char* name);

}  // namespace msr::game
