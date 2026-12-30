// The autoads, machines that walk along the ground until they see Samus, run after her and strike the ground, which sends a wave out all around. docs/attacks.md, "The autoad's shock wave".
#pragma once
#include <cstdint>

#include "game/base/string.h"
#include "game/world/attack.h"
#include "game/world/attack_settings.h"
#include "game/world/robot_ai.h"
#include "game/world/shock_wave.h"

namespace msr::game {

struct HeldEffect;

// vtable 0x006DE984
class CCharClassAutoadShockwaveAttack : public CCharClassAttack {
 public:
    static constexpr uint32_t k3dsSize = 0xD0;
    static CClass s_class;   // @ 0x007829C0
    static void declare(Declare<CCharClassAutoadShockwaveAttack>&) {}   // @ 0x0042FA14
    const CClass* get_class() const override { return &s_class; }

    float damage() const;                                            // @ 0x005C8630
    float aeion() const;                                             // @ 0x005C861C
    float disables_for() const;                                      // @ 0x005C8644

    float m_radius = 0;                              // +0x84, how far it runs; as the next ones, those of the AI's settings
    float m_reaction_radius = 0;                     // +0x88, which nothing found reads
    float m_expands_for = 0;                         // +0x8C, seconds until it is there
    float m_stays_for = 0;                           // +0x90, and then
    String m_damage;                                 // +0x94, the name of a number
    String m_aeion;                                  // +0xA8, the same, what she loses of it
    String m_disables;                               // +0xBC, the same, seconds in which she can use no ability
};

// vtable 0x006D6CA4
class CAutoadShockwaveAttack : public CAttack {
 public:
    static constexpr uint32_t k3dsSize = 0x1C;
    static CClass s_class;   // @ 0x00782920
    static void declare(Declare<CAutoadShockwaveAttack>&) {}         // @ 0x003A3564
    const CClass* get_class() const override { return &s_class; }

    void take_settings(const CCharClassAttack* its) override;        // @ 0x003A36B4
    bool may_be_chosen(const AttackAsked& asked, int32_t preset) const override;   // @ 0x005BBC48
    void event_148() override;                                       // it strikes the ground. @ 0x003A3568
    ShockWave wave() const;                                          // in 0x003A3568

    const CCharClassAutoadShockwaveAttack* m_its_own = nullptr;      // +0x10
    // +0x14 not kept, 8 bytes: its target as it begins, which nothing found reads
};

// vtable 0x006DC0AC
class CCharClassAutoadAIComponent : public CCharClassRobotAIComponent {
 public:
    static constexpr uint32_t k3dsSize = 0x248;
    static CClass s_class;   // @ 0x00782AEC
    static void declare(Declare<CCharClassAutoadAIComponent>& d);    // @ 0x003FCAA8
    const CClass* get_class() const override { return &s_class; }
    CCharClassAutoadAIComponent() { m_follows = Follows::kWalls; }   // @ 0x003FCFA4
    void set_defaults() override;                                    // @ 0x003FC940
    void add_presets() override { ++m_presets; }                     // @ 0x003FC960
    void add_attacks() override;                                     // @ 0x003FCD18

    float m_detection_radius = 300.0f;               // +0x128, how far from its path it still goes after her
    float m_damage_radius = 500.0f;                  // +0x12C, and the next ones go to those of the shock wave
    float m_expands_for = 1.0f;                      // +0x130
    float m_stays_for = 0.1f;                        // +0x134
    float m_reaction_radius = 200.0f;                // +0x138
    String m_damage;                                 // +0x13C
    String m_aeion;                                  // +0x150
    String m_disables;                               // +0x164
    CCharClassAutoadShockwaveAttack m_shockwave;     // +0x178
};

// vtable 0x006D127C
class CAutoadAIComponent : public CRobotAIComponent {
 public:
    static constexpr uint32_t k3dsSize = 0x914;
    static CClass s_class;   // @ 0x00782A4C
    static void declare(Declare<CAutoadAIComponent>&) {}             // @ 0x00328D38
    const CClass* get_class() const override { return &s_class; }

    void take_settings(CCharClassComponent* settings, bool its_own) override;   // @ 0x00329878
    void begin_play() override;                                      // without what the others do then, as the next. @ 0x003297E4
    void put_away() override;                                        // @ 0x00328CF0
    void step(float delta) override;                                 // @ 0x0032972C
    void on_ground_again() override;                                 // it stands, and keeps its path. @ 0x003297A8
    // Wherever she is within a distance of its path. Then it knows the place on it that is nearest to her. @ 0x00329164
    void look_for_target(bool* reached, bool* there, int32_t* on_side) override;
    // The ball at its place. Of Samus one of three places is enough: her middle, below the top of her and above her feet. @ 0x005AF4A4
    bool sees(Sight how, const SightLine& line = {}) const override;

    void set_detected(bool yes);                                     // not while it gets angry. @ 0x00328D3C

    // +0x8DC not kept, 4 bytes: its settings once more
    float m_unseen_for = 0;                          // +0x8E0, seconds since it had a free line to her
    // +0x8E4 not kept, 4 bytes: the settings' radius once more
    Vector3 m_last_reached{0, 0, 0};                 // +0x8E8
    bool m_detected = false;                         // +0x8F4
    CAutoadShockwaveAttack m_shockwave;              // +0x8F8

 private:
    void begin_anew();                                               // in 0x003297E4 and 0x00328CF0
    void keep_last_reached(const Vector3& place);                    // its tree knows it too. @ 0x003293A0
    void take_detected(bool yes);                                    // it runs from now on, or walks. @ 0x00328DA0
    HeldEffect* anger() const;                                       // the effect; null without particles
};

// The black ones of the last areas, which have a shield in place of the armor. vtable 0x006DEFEC
class CCharClassAutoadBlackAIComponent : public CCharClassAutoadAIComponent {
 public:
    static constexpr uint32_t k3dsSize = 0x248;
    static CClass s_class;   // @ 0x00782894
    static void declare(Declare<CCharClassAutoadBlackAIComponent>&) {}   // @ 0x004325F8
    const CClass* get_class() const override { return &s_class; }
};

// vtable 0x006D7BEC
class CAutoadBlackAIComponent : public CAutoadAIComponent {
 public:
    static constexpr uint32_t k3dsSize = 0x918;
    static CClass s_class;   // @ 0x00782808
    static void declare(Declare<CAutoadBlackAIComponent>&) {}        // @ 0x003B1994
    const CClass* get_class() const override { return &s_class; }
    HitResult met_hit(Hit& hit) override;                            // it only wakes. @ 0x003B1998
};

}  // namespace msr::game
