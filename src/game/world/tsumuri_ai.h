// The AI of a tsumuri, a snail that goes along walls and ceilings in its shell. docs/ai.md, "The tsumuri".
#pragma once
#include <cstdint>

#include "game/world/ai_component.h"
#include "game/world/moheek_ai.h"
#include "game/world/trail_attack.h"
#include "game/world/tsumuri_trail.h"

namespace msr::game {

// It goes back a little once it has hurt someone. Never called; preserved: a tsumuri has two of them, but no AI has one among its attacks. vtable 0x006D0F84
class CTsumuriRamAttack : public CRamAttack {
 public:
    static constexpr uint32_t k3dsSize = 0x14;
    static CClass s_class;   // @ 0x0078B7A0
    static void declare(Declare<CTsumuriRamAttack>&) {}              // @ 0x00324970
    const CClass* get_class() const override { return &s_class; }
    void has_hurt(CEntity& own, CEntity& who, Hit& hit) override;    // @ 0x00324910
};

// vtable 0x006DD03C
class CCharClassTsumuriAIComponent : public CCharClassBehaviorTreeAIComponent {
 public:
    static constexpr uint32_t k3dsSize = 0x274;
    static CClass s_class;   // @ 0x0078B8AC
    static void declare(Declare<CCharClassTsumuriAIComponent>& d);   // @ 0x004139D0
    const CClass* get_class() const override { return &s_class; }
    CCharClassTsumuriAIComponent() { m_follows = Follows::kWalls; }  // @ 0x00413960
    void set_defaults() override;                                    // @ 0x004138A4
    void add_presets() override { ++m_presets; }                     // as CCharClassHornoadAIComponent's. @ 0x004138BC
    void add_attacks() override;                                     // @ 0x00413C20, 0x00413D20
    Struck struck(const CEntity& own) const override;                // @ 0x005C545C
    ElectrifiedReaction reaction_to_armor(const Hit& hit) const override;   // not of its electricity. @ 0x005C547C

    float m_trail_length = 5000.0f;                  // +0x124
    float m_trail_between = 50.0f;                   // +0x128, its effects; nothing found reads it
    float m_trail_lasts = 3.0f;                      // +0x12C, seconds until it begins to go
    float m_trail_goes_at = 100.0f;                  // +0x130
    float m_sight_x = 0;                             // +0x134, where the line to its target ends for its attacks, beside the target's place; 0 in the game's files
    float m_sight_y = 0;                             // +0x138
    CCharClassTsumuriAcidDroolAttack m_drool;        // +0x13C
    CCharClassTsumuriAcidDroolAttack m_scared;       // +0x1D8, once its target has been within reach for a time, when it looks away from it
};

// Left out: that a part "DROOL" falls asleep with it, which its file doesn't have
// (in 0x00371684). vtable 0x006D45B8
class CTsumuriAIComponent : public CBehaviorTreeAIComponent {
 public:
    static constexpr uint32_t k3dsSize = 0x9E4;
    static CClass s_class;   // @ 0x0078BA58
    static void declare(Declare<CTsumuriAIComponent>&) {}            // @ 0x00371668
    const CClass* get_class() const override { return &s_class; }
    void take_settings(CCharClassComponent* settings, bool its_own) override;   // @ 0x00371968
    void renew() override;                                           // @ 0x00371638
    void put_away() override;                                        // @ 0x00371650
    void step(float delta) override;                                 // @ 0x00371684
    void pushed(CEntity& by) override;                               // @ 0x00371620
    void armor_pushes(CEntity& by, float seconds, float damage, const Touch& touch) override;   // @ 0x0037166C
    HitResult met_hit(Hit& hit) override;                            // its shell keeps off what isn't strong. @ 0x003717A8
    // The way to the nearer of two places of its target: where it stands and its top; or, when it touches nothing, its place and its middle. @ 0x005B7170
    float path_distance(bool only_ahead, bool unreached_too) const override { return path_distance_to_feet_or_top(only_ahead, unreached_too); }   // @ 0x005B7170

    bool m_has_trail = false;                        // +0x8E8, or is about to
    bool m_sees = false;                             // +0x8E9, its target, from its front and back
    float m_sees_for = 0;                            // +0x8EC, seconds
    // +0x8F0 not kept, 4 bytes: its settings once more
    CTsumuriRamAttack m_rams[2];                     // +0x8F4
    CTsumuriAcidDroolAttack m_drool;                 // +0x91C, when it is hit
    CTsumuriAcidDroolAttack m_scared;                // +0x980, by itself
};

}  // namespace msr::game
