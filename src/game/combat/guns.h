// The guns that Samus's gun part holds, and how they fire. The five beams', the missiles', the ball's two and the Grapple Beam's are ported. docs/shots.md, "Her guns".
#pragma once
#include <cstdint>
#include <initializer_list>
#include <string>

#include "game/base/string_id.h"
#include "game/combat/shots.h"
#include "game/reflection/class.h"
#include "game/script/arguments.h"
#include "game/world/entity.h"

namespace msr::game {

struct Color;
class CGrappleBeamComponent;
class CProjectileMovement;
class CGunComponent;
struct HeldEffect;

// The arm cannon of a model of Samus's. In 0x0051B248, 0x00404EB4
void color_cannon(CComponent* model, const float (&color)[4]);

// vtable 0x006E0600
class CGun : public CTypedObject {
 public:
    static CClass s_class;   // @ 0x0078FAA4
    static void declare(Declare<CGun>&) {}                           // @ 0x0051B294
    const CClass* get_class() const override { return &s_class; }

    bool is_owned() const;                           // she has the item it needs, or it needs none. @ 0x005CC004
    // It is chosen, though it may be a gun of the other kind that fires now. vtable +0x58, less its sound. @ 0x0051B778
    void taken(const CGunComponent& by) { m_in_use = true, show_taken(by); }
    // Her model shows whether it is the one that fires; one of the primary guns gives her cannon its color. vtable +0x70. @ 0x0051B248
    virtual void show_taken(const CGunComponent& by);
    virtual void step_in_use() {}                    // vtable +0x50, in each step while it is the one that fires; of the beams nothing
    virtual void put_away() { m_in_use = false; }    // vtable +0x5C. @ 0x0051AE08
    virtual bool may_change() const;                 // vtable +0x68, one that comes by itself may take its place: a while after a shot. @ 0x005CC14C

    // What the fire button does to it. The gun part fires it when the answer is 1.
    virtual int pressed() { return 1; }              // vtable +0x24, as the power beam's. @ 0x0051B1E0
    virtual int let_go() { return 0; }               // vtable +0x28, the same. @ 0x0051B010
    // Only the Grapple Beam's does something in these, of whose beam they say when it lets go.
    virtual void jump_pressed() {}                   // vtable +0x2C. @ 0x0051B1F0
    virtual void landed() {}                         // vtable +0x30, of the primary gun in use. @ 0x0051B770
    virtual void turns() {}                          // vtable +0x34, the same, as she begins to turn. @ 0x0051B68C
    virtual bool holds_laser() const { return false; }   // vtable +0x20, the line of her aim doesn't come back. @ 0x005CC458
    virtual void pre_begin_play() {}                 // vtable +0x6C, as her own parts. @ 0x0051AF34
    bool can_charge(int32_t kind) const;             // vtable +0x38, kind: FireKind's. @ 0x005CC460
    virtual bool can_fire() const;                   // vtable +0x14, as the beams'. @ 0x005CC408
    virtual bool fire(const FireKind& how) = 0;      // vtable +0x18. Whether a shot left it, also one that ended at once
    // What it does to someone, whether by a shot or as she spins into them with a full charge.
    virtual float damage() const = 0;                // vtable +0x84
    virtual float charged_factor() const { return 1; }   // vtable +0x88, as of all but the beams. @ 0x005CC1A4
    virtual uint32_t kinds() const = 0;              // vtable +0x90, a DamageSource for each
    virtual void fired(const FireKind& how);         // vtable +0x1C. @ 0x0051B698

    // At the muzzle, by effects that Samus's own part keeps. `kind`: FireKind's. gun_effects.cpp
    void take_burst(const std::string& name);        // that and a 0 or a 1, one shot after the other. @ 0x0051A7C0
    void charge_shows(int32_t kind) const;           // vtable +0x40, a charge can be fired. @ 0x0051AF3C
    void charge_is_full(int32_t kind) const;         // vtable +0x44. @ 0x0051B018
    void charge_ends(int32_t kind) const;            // vtable +0x48. @ 0x0051AEBC
    void end_bursts() const;                         // @ 0x0051B298
    virtual Color charge_color() const;              // vtable +0x3C. @ 0x0051B19C

    virtual Color burst_color() const;   // vtable +0x4C, of its fire in the Beam Burst. @ 0x0051B340
    // The Aeion that a shot costs in the Beam Burst, another number while the Phase Drift slows time. vtable +0x8C, but for three beams. @ 0x005CC3F8. The power beam's (0x005A8748) reads two numbers that nothing registers, and it never fires so
    virtual float burst_cost() const { return 0; }

    // What a shot of it sounds like where it ends, by its kinds (a DamageSource for each). gun_sounds.cpp
    virtual void sound_of_wall(uint32_t /*kinds*/, const Vector3& /*at*/) {}   // vtable +0x74. @ 0x0051B244
    // It hurts someone. Whoever is missed in the next while is heard less. vtable +0x78. @ 0x0051B180
    virtual void sound_of_hurt(uint32_t /*kinds*/, const Vector3& /*at*/, const CEntity* /*whom*/) { note_hurt(); }
    virtual void sound_of_no_harm(uint32_t /*kinds*/, const Vector3& /*at*/, const CEntity* /*whom*/) {}   // vtable +0x7C, it is kept off. @ 0x0051B1E8
    virtual void sound_of_nothing(uint32_t /*kinds*/, const Vector3& /*at*/, const CEntity* /*whom*/) {}   // vtable +0x80, it can't be hurt. @ 0x0051B1EC

    StringId m_actor;                                // +0x08, the class of the actor that it fires; of the beams nothing reads it
    CEntity* m_entity = nullptr;                     // +0x0C
    StringId m_name;                                 // +0x10
    StringId m_item;                                 // +0x14
    float m_between = 0;                             // +0x18, the seconds from one shot to the next
    int32_t m_burst_rate = -1;                       // +0x1C, a float there: steps without a shot between two of the Beam Burst; below 0 the tunable number
    float m_fired_at = 0;                            // +0x20, the game's time
    float m_hurt_at = 0;                             // +0x24, the same, when a shot last hurt someone
    bool m_second_burst = false;                     // +0x28, of the next shot
    StringId m_bursts_of[2];                         // +0x2C, as it fires
    StringId m_charged_burst;                        // +0x34, with a full charge
    StringId m_boosted_burst;                        // +0x38, in the Beam Burst
    StringId m_tells;                                // +0x3C, the function of her script that hears of a shot, which makes its sound
    bool m_charges = false;                          // +0x40
    StringId m_charge_effect;                        // +0x44, a charge that isn't full yet
    StringId m_full_effect;                          // +0x48
    StringId m_boost_end_effect;                     // +0x4C, as the Beam Burst's fire ends; of no gun
    StringId m_boost_effect;                         // +0x50, while it lasts
    // +0x54 not kept, 5428 bytes: the strips behind its shots, and whom it tells of a shot
    bool m_bursts = false;                           // +0x1588, the Beam Burst works with it
    bool m_colors_cannon = false;                    // +0x1589, a primary one
    float m_color[4] = {1, 1, 1, 1};                 // +0x158C, that her cannon has, and her spin while such a charge is full
    StringId m_charge_sound;                         // +0x159C
    StringId m_burst_sound;                          // +0x15A0, while it fires in the Beam Burst
    StringId m_burst_end_sound;                      // +0x15A4, and after that
    bool m_in_use = false;                           // +0x15A9

 protected:
    CGun() = default;                                // @ 0x0051B804
    void note_hurt();
    // Of someone whom a beam does no harm: by the creature's settings, or a door's. @ 0x005CC1C0
    void sound_of_shield(uint32_t kinds, const Vector3& at, const CEntity* whom) const;

    // From where a shot leaves, and where to: the joint "DC_Shot" of her model, or her place without one, and where her upper half aims.
    struct Aimed {
        Vector3 muzzle, direction{1, 0, 0};
        uint8_t aims = 0;                            // an Aim
    };
    Aimed aimed() const;                             // inline at 0x002B07D0, 0x002DC420
    void tell(std::initializer_list<script::ScriptValue> values = {}) const;   // her script, of a shot. 0x0020F0F0
    void show_fired(const FireKind& how);            // in 0x0051B698

 private:
    HeldEffect* begin_effect(const StringId& name, bool restarts) const;   // null: she has none of that name. @ 0x0051AE18
    void end_effect(const StringId& name, bool after_last) const;          // @ 0x0051A8AC
};

// vtable 0x006CBEC4. A group is what one choice of beam stands for; of a group's guns the one with the greatest rank that she has counts.
class CPrimaryGun : public CGun {
 public:
    static CClass s_class;   // @ 0x00790214
    static void declare(Declare<CPrimaryGun>&) {}                    // @ 0x0025435C
    const CClass* get_class() const override { return &s_class; }

    int32_t m_group = 0;                             // +0x15AC
    int32_t m_rank = 0;                              // +0x15B0

 protected:
    CPrimaryGun() = default;                         // @ 0x00254728
};

// What a beam's shot is told as it leaves, each a call of its gun's in the original.
struct BeamNumbers {
    uint32_t kinds;                                  // vtable +0x90, a DamageSource for each
    float damage;                                    // vtable +0x84
    float charged_factor;                            // vtable +0x88
    float metroid_factor;                            // vtable +0x94
    float heat;                                      // vtable +0x98, for the hit's +0x6C
    float heat_of_shot;                              // vtable +0x9C, for the hit's +0x70
};

// Where the shots of the Beam Burst leave from: one of a row of places across the way she aims, some of them a drawn way ahead. The patterns, which follow each
// other round and round, say which one. docs/shots.md, "The Beam Burst"
struct BurstPlaces {
    static constexpr uint32_t k3dsSize = 0x3C;
    static constexpr uint32_t kPlaces = 3, kMostPatterns = 8;
    using Table = uint8_t[kPlaces][kMostPatterns];
    // Of the first two beams @ 0x006C56E0, 0x006C570A, of the others @ 0x006C56C8, 0x006C56F2
    static constexpr Table kInSix = {{0, 1, 0, 0, 0, 1}, {1, 0, 0, 1, 0, 0}, {0, 0, 1, 0, 1, 0}};
    static constexpr Table kInEight = {{0, 1, 0, 0, 0, 1, 0, 0}, {1, 0, 0, 1, 0, 0, 1, 0}, {0, 0, 1, 0, 1, 0, 0, 1}};

    float m_ahead;                                   // +0x00, of which a share is drawn
    float m_least_ahead;                             // +0x04, the least share; from 1 on none is drawn
    float m_from;                                    // +0x08, to her side: the first place
    float m_to;                                      // +0x0C, and the last
    bool m_draws_again = false;                      // of +0x10 to +0x18: an angle, which nothing uses; but another number is drawn for it
    // +0x1C not kept, 4 bytes: 0 or 6, which nothing uses either
    // +0x20 not kept, 4 bytes: how many places, always kPlaces
    uint32_t m_patterns;                             // +0x24
    const Table* m_shoots;                           // +0x28, of each place, in which patterns it does
    // +0x2C not kept, 4 bytes: the pattern that it begins with
    uint32_t m_passes_over = 0;                      // +0x30, how often it doesn't shoot after a pattern
    uint32_t m_left = 0;                             // +0x34, of those
    uint32_t m_pattern = 0;                          // +0x38

    bool place(uint32_t number, const Vector3& ahead, const Vector3& side, Vector3* out) const;   // from the muzzle. False: it doesn't shoot. @ 0x0041BDC0
    bool any_place(const Vector3& ahead, const Vector3& side, Vector3* out) const;                // the first that does. @ 0x0041BF90
    void next();                                     // inline at 0x002B07D0, 0x002788CC, 0x002C3E14, 0x002CEEA0
};

// vtable 0x006E0860
class CBeamGun : public CPrimaryGun {
 public:
    static CClass s_class;   // @ 0x0078F79C
    static void declare(Declare<CBeamGun>&) {}                       // @ 0x00594C68
    const CClass* get_class() const override { return &s_class; }

 protected:
    CBeamGun() = default;                            // @ 0x00594F10

    bool fire_one(Beam beam, const FireKind& how, const BeamNumbers& numbers, const Aimed& its) const;   // @ 0x002B0A94, 0x00278BB0, and in 0x0024EBB0
    // One to each side of her aim and one between them, which each have places of their own in the Beam Burst, in that order. True even when no place for a shot was left. @ 0x002CEB10 with 0x002CEEA0, 0x002C3A80 with 0x002C3E14
    bool fire_three(Beam beam, const FireKind& how, const BeamNumbers& numbers, float to_the_side, BurstPlaces (&burst)[3], const StringId& shakes) const;
    // One, or in the Beam Burst those of the places' pattern. False: there was no room for the last. The rest of 0x002B07D0, 0x002788CC
    bool fire_or_burst(Beam beam, const FireKind& how, const BeamNumbers& numbers, BurstPlaces& burst, const StringId& shakes) const;
};

// vtable 0x006CCD80. The one that she begins with.
class CPowerBeamGun : public CBeamGun {
 public:
    static constexpr uint32_t k3dsSize = 0x15F0;
    static CClass s_class;   // @ 0x0078FFFC
    static void declare(Declare<CPowerBeamGun>&) {}                  // @ 0x002B07CC
    const CClass* get_class() const override { return &s_class; }
    Color charge_color() const override;             // @ 0x002AF8E8
    void sound_of_wall(uint32_t kinds, const Vector3& at) override;                          // @ 0x002AFA18
    void sound_of_hurt(uint32_t kinds, const Vector3& at, const CEntity* whom) override;      // @ 0x002AF82C
    void sound_of_no_harm(uint32_t kinds, const Vector3& at, const CEntity* whom) override;   // @ 0x002AF938
    void sound_of_nothing(uint32_t kinds, const Vector3& at, const CEntity* whom) override;   // @ 0x002AF948

    bool fire(const FireKind& how) override;         // @ 0x002B07D0, with 0x005A86DC to 0x005A8728
    float damage() const override;                   // @ 0x005A86EC
    float charged_factor() const override;           // @ 0x005A8718
    uint32_t kinds() const override;                 // @ 0x005A86FC

    BurstPlaces m_burst{60, 1, -15, 15, false, 6, &BurstPlaces::kInSix};       // +0x15B4, in 0x002AF698
};

// vtable 0x006CBCD0
class CIceBeamGun : public CBeamGun {
 public:
    static constexpr uint32_t k3dsSize = 0x15B4;
    static CClass s_class;   // @ 0x0078FC2C
    static void declare(Declare<CIceBeamGun>&) {}                    // @ 0x0024EBAC
    const CClass* get_class() const override { return &s_class; }
    Color charge_color() const override;             // @ 0x0024DCF4
    void sound_of_wall(uint32_t kinds, const Vector3& at) override;                          // @ 0x0024EA68
    void sound_of_hurt(uint32_t kinds, const Vector3& at, const CEntity* whom) override;      // @ 0x0024DBA0
    void sound_of_no_harm(uint32_t kinds, const Vector3& at, const CEntity* whom) override;   // @ 0x0024E830
    void sound_of_nothing(uint32_t kinds, const Vector3& at, const CEntity* whom) override;   // @ 0x0024E94C

    bool fire(const FireKind& how) override;         // @ 0x0024EBB0, with 0x0059FE70 to 0x0059FEBC
    float damage() const override;                   // @ 0x0059FE8C
    float charged_factor() const override;           // @ 0x0059FEAC
    uint32_t kinds() const override;                 // @ 0x0059FE9C
};

// vtable 0x006CC7C4. Its shot, as those of the next two, flies through walls.
class CWaveBeamGun : public CBeamGun {
 public:
    static constexpr uint32_t k3dsSize = 0x15F0;
    static CClass s_class;   // @ 0x0079064C
    static void declare(Declare<CWaveBeamGun>&) {}                   // @ 0x00278878
    const CClass* get_class() const override { return &s_class; }
    Color charge_color() const override;             // @ 0x0027762C
    void sound_of_wall(uint32_t kinds, const Vector3& at) override;                          // @ 0x002785B8
    void sound_of_hurt(uint32_t kinds, const Vector3& at, const CEntity* whom) override;      // @ 0x0027737C
    void sound_of_no_harm(uint32_t kinds, const Vector3& at, const CEntity* whom) override;   // @ 0x005CC1B0
    void sound_of_nothing(uint32_t kinds, const Vector3& at, const CEntity* whom) override;   // @ 0x00277678

    bool fire(const FireKind& how) override;         // @ 0x002788CC, with 0x005A4E64 to 0x005A4EEC
    float damage() const override;                   // @ 0x005A4E90
    float charged_factor() const override;           // @ 0x005A4EBC
    uint32_t kinds() const override;                 // @ 0x005A4EA0
    Color burst_color() const override;              // @ 0x0027887C
    float burst_cost() const override;               // @ 0x005A4F18

    BurstPlaces m_burst{0, 1, -20, 20, false, 6, &BurstPlaces::kInSix};        // +0x15B4, in 0x002771FC
};

// vtable 0x006CDBBC
class CPlasmaBeamGun : public CBeamGun {
 public:
    static constexpr uint32_t k3dsSize = 0x1668;
    static CClass s_class;   // @ 0x0078FEC8
    static void declare(Declare<CPlasmaBeamGun>&) {}                 // @ 0x002C2B38
    const CClass* get_class() const override { return &s_class; }
    Color charge_color() const override;             // @ 0x002C2744
    void sound_of_wall(uint32_t kinds, const Vector3& at) override;                          // @ 0x002C2878
    void sound_of_hurt(uint32_t kinds, const Vector3& at, const CEntity* whom) override;      // @ 0x002C2688
    void sound_of_no_harm(uint32_t kinds, const Vector3& at, const CEntity* whom) override;   // @ 0x002C278C
    void sound_of_nothing(uint32_t kinds, const Vector3& at, const CEntity* whom) override;   // @ 0x002C279C

    bool fire(const FireKind& how) override;         // @ 0x002C3A80, with 0x005A99EC to 0x005A9A74
    float damage() const override;                   // @ 0x005A9A18
    float charged_factor() const override;           // @ 0x005A9A44
    uint32_t kinds() const override;                 // @ 0x005A9A28
    Color burst_color() const override;              // @ 0x002C3A34
    float burst_cost() const override;               // @ 0x005A9AA0

    // One side, the middle, the other side. In 0x002C40C4
    BurstPlaces m_burst[3] = {{50, 0.5f, 0, 20, true, 8, &BurstPlaces::kInEight, 1},                 // +0x15B4
                              {0, 1, -10, 10, false, 8, &BurstPlaces::kInEight, 1, 1, 1},
                              {50, 0.5f, -20, 0, true, 8, &BurstPlaces::kInEight, 1, 2, 2}};
};

// vtable 0x006CDDE4
class CSpazerBeamGun : public CBeamGun {
 public:
    static constexpr uint32_t k3dsSize = 0x1668;
    static CClass s_class;   // @ 0x00790418
    static void declare(Declare<CSpazerBeamGun>&) {}                 // @ 0x002CDC00
    const CClass* get_class() const override { return &s_class; }
    Color charge_color() const override;             // @ 0x002CD7FC
    void sound_of_wall(uint32_t kinds, const Vector3& at) override;                          // @ 0x002CD940
    void sound_of_hurt(uint32_t kinds, const Vector3& at, const CEntity* whom) override;      // @ 0x002CD740
    void sound_of_no_harm(uint32_t kinds, const Vector3& at, const CEntity* whom) override;   // @ 0x002CD848
    void sound_of_nothing(uint32_t kinds, const Vector3& at, const CEntity* whom) override;   // @ 0x002CD864

    bool fire(const FireKind& how) override;         // @ 0x002CEB10, with 0x005AA504 to 0x005AA58C
    float damage() const override;                   // @ 0x005AA530
    float charged_factor() const override;           // @ 0x005AA55C
    uint32_t kinds() const override;                 // @ 0x005AA540
    Color burst_color() const override;              // @ 0x002CEAC0
    float burst_cost() const override;               // @ 0x005AA5B8

    // One side, the middle, the other side. In 0x002CF158
    BurstPlaces m_burst[3] = {{50, 0.5f, 0, 20, true, 8, &BurstPlaces::kInEight, 1},                 // +0x15B4
                              {0, 1, -10, 10, false, 8, &BurstPlaces::kInEight, 1, 1, 1},
                              {50, 0.5f, -20, 0, true, 8, &BurstPlaces::kInEight, 1, 2, 2}};
};

// vtable 0x006CE498. It comes into her hand by itself while she aims at what it can take hold of. docs/grapple-beam.md
// Its beam is an actor of its own, made with her. Without one the gun is as while its beam rests.
class CGrappleBeamGun : public CPrimaryGun {
 public:
    static constexpr uint32_t k3dsSize = 0x15C0;
    static CClass s_class;   // @ 0x0078F9B8
    static void declare(Declare<CGrappleBeamGun>&) {}                // @ 0x002D6760
    const CClass* get_class() const override { return &s_class; }
    Color charge_color() const override;             // @ 0x002D5EBC
    void sound_of_hurt(uint32_t, const Vector3&, const CEntity*) override {}   // @ 0x002D5EB8

    CGrappleBeamGun() = default;                     // @ 0x002D6A98
    ~CGrappleBeamGun() override;                     // the beam goes with it. @ 0x002D6A14

    void pre_begin_play() override;                  // makes the beam anew. @ 0x002D5F84, with 0x002D62F4
    void step_in_use() override;                     // the gun before it comes back once nothing keeps this one. @ 0x002D68B4
    void put_away() override;                        // @ 0x002D5DDC
    int pressed() override;                          // @ 0x002D5F04
    int let_go() override;                           // @ 0x002D5E80
    void jump_pressed() override;                    // a spin ends the beam, and she lets go of what she hangs from. @ 0x002D5F28, 0x00399214
    void landed() override;                          // @ 0x002D6974
    void turns() override;                           // the beam goes, unless it holds something. @ 0x002D6870
    bool holds_laser() const override;               // @ 0x005AA798
    bool may_change() const override;                // @ 0x005AA6F0
    bool can_fire() const override;                  // @ 0x005AA764
    bool fire(const FireKind& how) override;         // @ 0x002D6764
    float damage() const override;                   // @ 0x005AA748
    uint32_t kinds() const override { return 0; }    // @ 0x005CC19C

    CGrappleBeamComponent* beam() const;             // null without one
    void beam_rests();                               // it is off, and out of the scenario. @ 0x002D63F4
    void beam_holds();                               // @ 0x002D6388
    using CGun::aimed;

    EntityHandle m_beam;                             // +0x15B4
    // +0x15B8 not kept, 4 bytes: the beam's own part
    bool m_is_kept = false;                          // +0x15BC, she swings by it: it stays in her hand

 private:
    void go_back(CGunComponent& guns, bool unless_fires) const;      // if neither the aim nor its beam keeps it. Inline in 0x002D68B4, 0x002D6974
};

// vtable 0x006E0918. The Morph Ball's, which lays bombs where the ball is.
class CBombGun : public CPrimaryGun {
 public:
    static constexpr uint32_t k3dsSize = 0x15B4;
    static CClass s_class;   // @ 0x0078F828
    static void declare(Declare<CBombGun>&) {}                       // @ 0x005959C0
    const CClass* get_class() const override { return &s_class; }

    bool can_fire() const override;                  // the player has the item, and not all of the store's lie there. @ 0x005E3468
    bool fire(const FireKind& how) override;         // @ 0x005959C4, with 0x005E3438, 0x005E3448, 0x005E3458
    float damage() const override;                   // @ 0x005E3448
    uint32_t kinds() const override;                 // @ 0x005E3458
};

// vtable 0x006CCF88. The guns that she readies, whose shots are counted.
class CSecondaryGun : public CGun {
 public:
    static CClass s_class;   // @ 0x0079038C
    static void declare(Declare<CSecondaryGun>&) {}                  // @ 0x002B2370
    const CClass* get_class() const override { return &s_class; }

    virtual float left() const = 0;                  // vtable +0xA4, how many she has
    virtual float most() const = 0;                  // vtable +0xA0, how many she can have

    StringId m_left_item;                            // +0x15AC, whose amount says how many there are; that of m_item how many there can be

 protected:
    CSecondaryGun() = default;                       // @ 0x002B2374
};

// vtable 0x006CCE38. The Morph Ball's, which lays one at a time.
class CPowerBombGun : public CSecondaryGun {
 public:
    static constexpr uint32_t k3dsSize = 0x15B0;
    static CClass s_class;   // @ 0x00790110
    static void declare(Declare<CPowerBombGun>&) {}                  // @ 0x002B17E4
    const CClass* get_class() const override { return &s_class; }

    // One is left, and the store's is at rest: so the one before is gone. The seconds between two aren't asked. @ 0x005A87B8
    bool can_fire() const override;
    bool fire(const FireKind& how) override;         // @ 0x002B17E8, with 0x005A877C, 0x005A878C, 0x005A879C
    float damage() const override;                   // @ 0x005A878C
    uint32_t kinds() const override;                 // @ 0x005A879C
    float left() const override;                     // of who plays. @ 0x002B0D7C
    float most() const override;                     // the original's table has none, as nothing asks it
};

// vtable 0x006CE930
class CMissileBaseGun : public CSecondaryGun {
 public:
    static CClass s_class;   // @ 0x0078FD38
    static void declare(Declare<CMissileBaseGun>&) {}                // @ 0x002DC0A4
    const CClass* get_class() const override { return &s_class; }
    void sound_of_wall(uint32_t kinds, const Vector3& at) override;                          // @ 0x002DBE58
    void sound_of_hurt(uint32_t kinds, const Vector3& at, const CEntity* whom) override;      // @ 0x002DB8D0
    void sound_of_no_harm(uint32_t kinds, const Vector3& at, const CEntity* whom) override;   // @ 0x002DBB20
    void sound_of_nothing(uint32_t kinds, const Vector3& at, const CEntity* whom) override;   // @ 0x002DBCBC

    bool can_fire() const override;                  // one is left, the last one is long enough ago, and not all of the store's fly. @ 0x005AA9A8
    float left() const override;                     // of who plays. @ 0x002DB8A8
    float most() const override;                     // @ 0x002DB884
    // Left out: the Grapple Beam as in added_speed().
    bool fire(const FireKind& how) override;         // @ 0x002DC420

    virtual void count_one() = 0;                    // vtable +0xA8, she has one less
    virtual float heat() const = 0;                  // vtable +0x98, for the hit's +0x6C

 protected:
    CMissileBaseGun() = default;                     // @ 0x002DC88C
    float with_tank(float left, float in_tank, bool super_missiles) const;   // in count_one() of both

 public:
    // It leaves the gun: not from inside or behind a wall that she stands at. True when it ends there at once. @ 0x002DC0A8
    bool ends_in_gun(const CEntity& shot, CProjectileMovement& flies, const Vector3& muzzle, const Vector3& direction) const;
};

// vtable 0x006CBDF4
class CMissileGun : public CMissileBaseGun {
 public:
    static constexpr uint32_t k3dsSize = 0x15B0;
    static CClass s_class;   // @ 0x0078FDC4
    static void declare(Declare<CMissileGun>&) {}                    // @ 0x00252DAC
    const CClass* get_class() const override { return &s_class; }

    void put_away() override;                        // her cannon shuts. @ 0x00252064
    void show_taken(const CGunComponent& by) override;   // it opens. @ 0x00252CBC
    void step_in_use() override;                     // the missile in it is seen while it can be fired. @ 0x00252DB0
    void count_one() override;                       // @ 0x00252170
    float damage() const override;                   // @ 0x0059FF14
    uint32_t kinds() const override;                 // @ 0x0059FF24
    float heat() const override;                     // @ 0x0059FEF8
};

// The missile's in all but its numbers, its part of her cannon, and what comes after the last one. vtable 0x006CFAFC
class CSuperMissileGun : public CMissileBaseGun {
 public:
    static constexpr uint32_t k3dsSize = 0x15B0;
    static CClass s_class;   // @ 0x00790548
    static void declare(Declare<CSuperMissileGun>&) {}               // @ 0x002F84EC
    const CClass* get_class() const override { return &s_class; }

    void put_away() override;                        // @ 0x002F81A0
    void show_taken(const CGunComponent& by) override;   // @ 0x002F83EC
    void step_in_use() override;                     // @ 0x002F8F30
    void count_one() override;                       // after the last one the missiles are the ones readied. @ 0x002F82B8
    float damage() const override;                   // @ 0x005AC558
    uint32_t kinds() const override;                 // @ 0x005AC568
    float heat() const override;                     // @ 0x005AC548
};

}  // namespace msr::game
