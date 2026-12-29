// The AI of a gawron, and its one attack: it bursts out of the rock, looks to Samus while it charges, and flies at her until it meets something and explodes. docs/attacks.md, "The gawron's ram".
#pragma once
#include <cstdint>

#include "game/combat/hit.h"
#include "game/math/vector3.h"
#include "game/world/ai_component.h"
#include "game/world/attack.h"
#include "game/world/trail_attack.h"

namespace msr::game {

// It has a trail's settings, and nothing reads those: it leaves none. vtable 0x006DFF18. @ 0x004462DC, 0x004463D4
class CCharClassGawronKamikazeFlightAttack : public CCharClassTrailAttack {
 public:
    static constexpr uint32_t k3dsSize = 0x13C;
    static CClass s_class;   // @ 0x007859EC
    static void declare(Declare<CCharClassGawronKamikazeFlightAttack>&) {}     // @ 0x004463D0
    const CClass* get_class() const override { return &s_class; }
    CCharClassGawronKamikazeFlightAttack();

    // +0x9C not kept, 4 bytes: 0.33, and nothing found reads it
    float m_charges_for = 3.0f;                      // +0xA0, seconds until it flies
    // +0xA4 not kept, 4 bytes: m_fTimeToStartCharge, and nothing found reads it
    float m_flies_for = 0.18f;                       // +0xA8, seconds until it explodes by itself
    // +0xAC not kept, 4 bytes: the damage once more
    float m_radius = 200.0f;                         // +0xB0, of the explosion
    // +0xB4 not kept, 12 bytes: a vector, 0, and nothing found reads it
    Hit m_hit;                                       // +0xC0
};

// vtable 0x006DC5A4
class CGawronKamikazeFlightAttack : public CAttack {
 public:
    static constexpr uint32_t k3dsSize = 0x2C;
    static CClass s_class;   // @ 0x00785A78
    static void declare(Declare<CGawronKamikazeFlightAttack>&) {}              // @ 0x00402064
    const CClass* get_class() const override { return &s_class; }

    void take_settings(const CCharClassAttack* its) override;                  // @ 0x00402554
    void begins() override;                                                    // @ 0x00402524
    void step(float delta) override;                                           // @ 0x00402344
    void ends() override { m_flown = -1.0f; }                                  // @ 0x00402328
    void event_148() override;                                                 // it has made up its mind where to. @ 0x00402264
    // It dies of it itself, and so may eight others near it. vtable +0x44. @ 0x00402068
    virtual void explode();

    const CCharClassGawronKamikazeFlightAttack* m_its_ram = nullptr;           // +0x10
    float m_charged = 0;                             // +0x14, seconds
    float m_flown = 0;                               // +0x18, seconds; -1: it doesn't fly
    bool m_follows = true;                           // +0x1C, it still looks to where she is
    Vector3 m_way{0, 0, 0};                          // +0x20, that it will fly

 private:
    HitResult strike(CEntity& whom);                 // @ 0x00401F30
};

// vtable 0x006DC16C
class CCharClassGawronAIComponent : public CCharClassBehaviorTreeAIComponent {
 public:
    static constexpr uint32_t k3dsSize = 0x284;
    static CClass s_class;   // @ 0x00785B04
    static void declare(Declare<CCharClassGawronAIComponent>& d);              // @ 0x003FD804
    const CClass* get_class() const override { return &s_class; }
    CCharClassGawronAIComponent() { m_follows = Follows::kGround; }            // though it flies. @ 0x003FD774
    void set_defaults() override;                                              // @ 0x003FD428
    void add_presets() override { ++m_presets; }                               // as CCharClassHornoadAIComponent's. @ 0x003FD6D0
    void add_attacks() override;                                               // @ 0x003FD448
    // Nothing that it does can be countered, and a blow has it die otherwise. @ 0x005C3990
    Struck struck(const CEntity& own) const override;

    // +0x5C not kept, 1 byte: set, and nothing found reads it
    CCharClassGawronKamikazeFlightAttack m_ram;      // +0x124
    float m_charging = 1.1f;                         // +0x260, seconds
    float m_until_charge = 0.1f;                     // +0x264, does nothing
    float m_until_end = 2.0f;                        // +0x268, seconds
    float m_damage = 100.0f;                         // +0x26C
    float m_radius = 170.0f;                         // +0x270
    float m_trail_length = 5000.0f;                  // +0x274, this and the next three do nothing: it leaves no trail
    float m_trail_apart = 50.0f;                     // +0x278
    float m_trail_lasts = 0.5f;                      // +0x27C
    float m_trail_goes_at = 2000.0f;                 // +0x280
};

// vtable 0x006D1938
class CGawronAIComponent : public CBehaviorTreeAIComponent {
 public:
    static constexpr uint32_t k3dsSize = 0x908;
    static CClass s_class;   // @ 0x00785B90
    static void declare(Declare<CGawronAIComponent>&) {}                       // @ 0x0033018C
    const CClass* get_class() const override { return &s_class; }
    void take_settings(CCharClassComponent* settings, bool its_own) override;  // @ 0x0033024C
    void begin_play() override;                                                // without what the others do then. @ 0x0033020C
    void happened(int16_t kind, NamedValues* arguments) override;              // @ 0x00330190
    void met(const Touch& touch) const override;                               // @ 0x003301C4
    void has_hurt(CEntity& who, const Hit& hit) override;                      // @ 0x003302B0
    bool goes_by_motion_speed() const override;                                // while it flies. @ 0x005B0358

    // +0x8D8 not kept, 4 bytes: its settings once more
    CGawronKamikazeFlightAttack m_ram;               // +0x8DC

 private:
    void bursts() const;                             // it stays here and dies of its ram. @ 0x003302C8
};

}  // namespace msr::game
