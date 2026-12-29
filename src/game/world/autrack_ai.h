// The autracks, machines that open when they see Samus, aim at her with a thin line, charge and fire. docs/attacks.md, "The autrack's shot".
#pragma once
#include <cstdint>

#include "game/base/string.h"
#include "game/combat/hit.h"
#include "game/sound/sound_id.h"
#include "game/world/attack.h"
#include "game/world/attack_settings.h"
#include "game/world/robot_ai.h"

namespace msr::game {

struct HeldEffect;

// vtable 0x006DF588
class CCharClassAutrackEnergyShotAttack : public CCharClassAttack {
 public:
    static constexpr uint32_t k3dsSize = 0x144;
    static CClass s_class;   // @ 0x00782D1C
    static void declare(Declare<CCharClassAutrackEnergyShotAttack>&) {}   // @ 0x0043838C
    const CClass* get_class() const override { return &s_class; }
    CCharClassAutrackEnergyShotAttack() { m_hit.m_damage = 100.0f, m_hit.m_whatever = true, m_hit.m_kinds = kLaser; }   // @ 0x00438390

    float m_closed = 0.33f;                          // +0x84, where in the action of aiming it begins, and ends before it closes
    float m_turns = 1.3f;                            // +0x88, seconds of that action in a second
    float m_turns_slowed = 0.5f;                     // +0x8C, the same while Phase Drift slows it
    float m_charges_for = 3.0f;                      // +0x90, seconds
    float m_waits_unseen = 2.0f;                     // +0x94, seconds without a line to her until it closes
    float m_waits_off_screen = 10.0f;                // +0x98, and off the screen
    float m_until_charging = 0.4f;                   // +0x9C, seconds after a shot
    float m_shot_shows = 0.18f;                      // +0xA0, seconds after a shot until it aims on
    String m_damage;                                 // +0xA4, a tunable number's name
    // +0xB8 not kept, 16 bytes: a name, "autrackenergyshot", and a place, which nothing found reads
    Hit m_hit;                                       // +0xC8
};

// It follows her with its head and a thin line while it charges, and once charged fires as soon as it looks at her. What it hits is always her. vtable 0x006D912C
class CAutrackEnergyShotAttack : public CAttack {
 public:
    static constexpr uint32_t k3dsSize = 0x60;
    static CClass s_class;   // @ 0x00782C90
    static void declare(Declare<CAutrackEnergyShotAttack>& d);       // @ 0x003C470C
    const CClass* get_class() const override { return &s_class; }

    void take_settings(const CCharClassAttack* its) override;        // @ 0x003C5184
    void begins() override;                                          // @ 0x003C5050
    void step(float delta) override;                                 // @ 0x003C4868
    void ends() override;                                            // @ 0x003C4818
    bool may_be_chosen(const AttackAsked& asked, int32_t preset) const override;   // @ 0x005BEF80

    const CCharClassAutrackEnergyShotAttack* m_its_own = nullptr;    // +0x10
    float m_charged = 0;                             // +0x14, seconds
    float m_without = 0;                             // +0x18, seconds that it hasn't seen her or is off the screen; both at once count twice
    float m_since_shot = 0;                          // +0x1C
    float m_shows_shot = 0;                          // +0x20, the same, up to the settings'
    Vector2 m_target{0, 0};                          // +0x24, where it saw her last
    Vector3 m_angles{0, 0, 0};                       // +0x2C, its own as it began
    float m_looks = 0;                               // +0x38, how far into the action of aiming, which goes once round: where its head looks
    StringId m_laser_effect{"lasertarget"};          // +0x3C
    HeldEffect* m_laser = nullptr;                   // +0x40, the thin line
    StringId m_charge_effect{"charge"};              // +0x44
    StringId m_charged_effect{"maxcharge"};          // +0x48
    StringId m_shot_effect{"laser"};                 // +0x4C
    sound::SoundId m_hums = 0;                       // +0x50, while it charges
    sound::SoundId m_moves = 0;                      // +0x58, while its head goes back; heard on if something else ends the attack then

 private:
    void light_laser(bool on);
    void show_laser();                               // and tells the creature's script. @ 0x003C41A8
    void charge();                                   // is seen and heard to. @ 0x003C42CC
    void stop_charging();                            // @ 0x003C4234
    void aim_laser(const Vector2& from, const Vector3& way);         // as far as a wall. @ 0x003C43F8
    void fire();                                     // what is seen and heard of it. @ 0x003C3DA0
    void hit(CEntity& her);                          // @ 0x003C45D0
};

// vtable 0x006DCC54
class CCharClassAutrackAIComponent : public CCharClassRobotAIComponent {
 public:
    static constexpr uint32_t k3dsSize = 0x2A0;
    static CClass s_class;   // @ 0x00782E34
    static void declare(Declare<CCharClassAutrackAIComponent>& d);   // @ 0x0040FCC4
    const CClass* get_class() const override { return &s_class; }
    CCharClassAutrackAIComponent() { m_follows = Follows::kGround, m_struck_only_ahead_hanging = true; }   // @ 0x0040FFE4
    void set_defaults() override;                                    // @ 0x0040F8CC
    void add_presets() override { ++m_presets; }                     // @ 0x0040FB78
    void add_attacks() override;                                     // @ 0x0040F8F0
    Struck struck_for(const CEntity& own, const Hit& hit) const override;   // its shot can't be struck back. @ 0x005C4C70
    ElectrifiedReaction reaction_to_armor(const Hit& hit) const override;   // @ 0x005C4C9C, 0x005C95DC

    CCharClassAutrackEnergyShotAttack m_shot;        // +0x128
    float m_turns = 1.3f;                            // +0x26C, and the next ones go to those of the shot
    float m_turns_slowed = 0.5f;                     // +0x270
    float m_charges_for = 3.0f;                      // +0x274
    float m_waits_unseen = 2.0f;                     // +0x278
    float m_waits_off_screen = 10.0f;                // +0x27C
    float m_until_charging = 0.4f;                   // +0x280
    float m_shot_shows = 0.18f;                      // +0x284
    float m_shot_damage = 100.0f;                    // +0x288, which the number of that name goes over
    String m_damage;                                 // +0x28C
};

// vtable 0x006D2F80
class CAutrackAIComponent : public CRobotAIComponent {
 public:
    static constexpr uint32_t k3dsSize = 0x940;
    static CClass s_class;   // @ 0x00782DA8
    static void declare(Declare<CAutrackAIComponent>&) {}            // @ 0x00355F4C
    const CClass* get_class() const override { return &s_class; }

    void take_settings(CCharClassComponent* settings, bool its_own) override;   // @ 0x00355F54
    bool goes_by_motion_speed() const override;                      // none has a movement. @ 0x005B4320

    // +0x8DC not kept, 4 bytes: its settings once more
    CAutrackEnergyShotAttack m_shot;                 // +0x8E0
};

// The black ones of later areas, which have a shield in place of the armor. vtable 0x006DF528
class CCharClassAutrackBlackAIComponent : public CCharClassAutrackAIComponent {
 public:
    static constexpr uint32_t k3dsSize = 0x2A0;
    static CClass s_class;   // @ 0x00782C04
    static void declare(Declare<CCharClassAutrackBlackAIComponent>&) {}   // @ 0x00438294
    const CClass* get_class() const override { return &s_class; }
};

// vtable 0x006D8FB4
class CAutrackBlackAIComponent : public CAutrackAIComponent {
 public:
    static constexpr uint32_t k3dsSize = 0x944;
    static CClass s_class;   // @ 0x00782B78
    static void declare(Declare<CAutrackBlackAIComponent>&) {}       // @ 0x003C3D78
    const CClass* get_class() const override { return &s_class; }
    HitResult met_hit(Hit& hit) override;                            // it only wakes. @ 0x003C3D7C
};

}  // namespace msr::game
