// The trail of acid that a tsumuri leaves: the attack that makes it, and the parts of the trail's own actor. docs/attacks.md, "The tsumuri's trail".
#pragma once
#include <cstdint>

#include "game/base/string.h"
#include "game/base/string_id.h"
#include "game/sound/sound_id.h"
#include "game/world/ai_attack_component.h"
#include "game/world/trail_attack.h"
#include "game/world/trail_collision.h"

namespace msr::game {

// vtable 0x006D8B78
class CTsumuriAcidDroolAttack : public CTrailAttack {
 public:
    static constexpr uint32_t k3dsSize = 0x64;
    static CClass s_class;   // @ 0x0078B714
    static void declare(Declare<CTsumuriAcidDroolAttack>&) {}        // @ 0x003BC63C
    const CClass* get_class() const override { return &s_class; }

    void take_settings(const CCharClassAttack* its) override;        // @ 0x003BCDCC
    void begins() override;                                          // @ 0x003BCD88
    void ends() override;                                            // @ 0x003BCD38
    bool may_be_chosen(const AttackAsked& asked, int32_t preset) const override;   // @ 0x005BD59C
    void event_148() override;                                       // first it turns if its target is ahead, so that the trail leads away from it. @ 0x003BC684
    void is_over() override;                                         // it walks on. @ 0x003BC46C
    void draw_wait();                                                // vtable +0x54. @ 0x003BC640

    bool has_trail() const;                                          // @ 0x005BD728
    bool turns() const;                                              // @ 0x005BD7CC
    bool has_room() const;                                           // its path goes on for as long as the trail gets, away from its target. @ 0x005BD758, with 0x005E27FC and 0x005E293C

    const CCharClassTsumuriAcidDroolAttack* m_its_drool = nullptr;   // +0x5C
    float m_waits = 0;                               // +0x60, seconds that it must have seen its target for
};

// vtable 0x006DBE64
class CTsumuriAcidDroolCollision : public CTrailCollision {
 public:
    static constexpr uint32_t k3dsSize = 0x114;
    static CClass s_class;   // @ 0x00794344
    static void declare(Declare<CTsumuriAcidDroolCollision>&) {}     // @ 0x003FBFD4
    const CClass* get_class() const override { return &s_class; }
    void put_away() override;                                        // the tsumuri may leave another. @ 0x003FBF7C
    // +0x110 not kept, 4 bytes: a handle to the tsumuri's AI, for which m_creature is enough
};

// vtable 0x006DF220
class CCharClassTsumuriAttackComponent : public CCharClassAttackComponent {
 public:
    static constexpr uint32_t k3dsSize = 0xC4;
    static CClass s_class;   // @ 0x0078B938
    static void declare(Declare<CCharClassTsumuriAttackComponent>& d);   // @ 0x004331BC
    const CClass* get_class() const override { return &s_class; }

    float m_damage_every = 1.0f;                     // +0xB8, seconds
    float m_dies_after = -1.0f;                      // +0xBC, seconds; below 0: it doesn't by this
    StringId m_cloud{"cloud"};                       // +0xC0, the effect that ends then
};

// Also the stronger drivel's cloud's. vtable 0x006D8BD8
class CTsumuriAttackComponent : public CAIAttackComponent {
 public:
    static constexpr uint32_t k3dsSize = 0x20C;
    static CClass s_class;   // @ 0x0078BAE4
    static void declare(Declare<CTsumuriAttackComponent>&) {}        // @ 0x003BCF54
    const CClass* get_class() const override { return &s_class; }

    void take_settings(CCharClassComponent* settings, bool its_own) override;   // @ 0x003BD5A4
    void renew() override;                                           // @ 0x003BCEAC
    void put_away() override;                                        // the drivel that dropped it counts one less. @ 0x003BCEE0
    void step(float delta) override;                                 // @ 0x003BD3FC
    HitResult hurt(CEntity& who, Hit& hit, Collider* theirs) override;   // @ 0x003BD50C

    bool m_touched_now = false;                      // +0x1EC, since the last step
    float m_not_for = 0;                             // +0x1F0, seconds until it hurts again; goes on only while it touches her
    float m_dies_in = 0;                             // +0x1F4
    float m_gone_in = -1.0f;                         // +0x1F8
    sound::SoundId m_alarm = 0;                      // +0x1FC, on her
    bool m_harms = false;                            // +0x204, and the scripts know that
    const CCharClassTsumuriAttackComponent* m_its_own = nullptr;   // +0x208
    EntityPointer m_dropped_by = nullptr;             // the stronger drivel. Its actor's +0xF0, where one of the level has the list it is of

 private:
    void tell_harm();                                // @ 0x003BD0D0
    void sound_alarm();                              // on her, until some time after the last hit
    void tell_harm_ended();                          // not while something else goes on harming her. @ 0x003BCF58
};

}  // namespace msr::game
