// What the Diggernaut attacks with its rocks: they fall from the ceiling in waves, and with them it may aim a laser at Samus. docs/diggernaut.md, "Its rocks".
#pragma once
#include <cstdint>

#include "game/base/string_id.h"
#include "game/math/vector3.h"
#include "game/sound/sound_id.h"
#include "game/world/attack_settings.h"
#include "game/world/omega_attacks.h"

namespace msr::game {

class CLookAtPosControl;

// vtable 0x006E036C
class CCharClassManicMinerBotRockThrowingAttack : public CCharClassAttack {
 public:
    static constexpr uint32_t k3dsSize = 0xD0;
    static CClass s_class;   // @ 0x00787414
    static void declare(Declare<CCharClassManicMinerBotRockThrowingAttack>&) {}   // @ 0x005172B8
    const CClass* get_class() const override { return &s_class; }

    CCharClassManicMinerBotRockThrowingAttack() = default;           // @ 0x005172BC
    StringId action(const CEntity& own) const override;              // by the arm it has left, or right out of another attack. @ 0x005CBC94

    StringId m_throws{"attackrockthrowing"};                         // +0x84
    StringId m_ends{"attackrockthrowingend"};                        // +0x88
    StringId m_begins_left{"attackrockthrowingleftinit"};            // +0x8C
    StringId m_throws_left{"attackrockthrowingleft"};                // +0x90
    StringId m_ends_left{"attackrockthrowingleftend"};               // +0x94
    StringId m_begins_right{"attackrockthrowingrightinit"};          // +0x98
    StringId m_throws_right{"attackrockthrowingright"};              // +0x9C
    StringId m_ends_right{"attackrockthrowingrightend"};             // +0xA0
    int32_t m_waves = 3;                                             // +0xA4
    float m_wave_every = 2.7f;                                       // +0xA8, seconds
    float m_apart = 125.0f;                                          // +0xAC, how much higher or lower than the others a rock may begin
    float m_speed = 500.0f;                                          // +0xB0, of the rocks, in a second
    bool m_has_laser = true;                                         // +0xB4
    float m_laser_speed = 550.0f;                                    // +0xB8, of the place it aims at, in a second
    float m_laser_prepares = 4.0f;                                   // +0xBC, seconds
    float m_laser_hurts = 1.0f;                                      // +0xC0, seconds
    StringId m_aims_sound{"actors/manicminer/mm_laser_searchloop.wav"};   // +0xC4
    StringId m_prepares_sound{"actors/manicminer/mm_shootinit_01.wav"};   // +0xC8
    StringId m_shoots_sound{"actors/manicminer/mm_shoot_01.wav"};         // +0xCC
};

// The laser goes after Samus until it has come up with her and she stands still; there it stays, and after a while it burns whoever is near. vtable 0x006DF374
class CManicMinerBotRockThrowingAttack : public COmegaStrikes {
 public:
    static constexpr uint32_t k3dsSize = 0x74;
    static CClass s_class;   // @ 0x007878F4
    static void declare(Declare<CManicMinerBotRockThrowingAttack>&) {}   // @ 0x004336F4
    const CClass* get_class() const override { return &s_class; }

    CManicMinerBotRockThrowingAttack() = default;                    // @ 0x004358B8
    void take_settings(const CCharClassAttack* its) override;        // @ 0x00435880
    void begins() override;                                          // @ 0x00435674
    void ends() override;                                            // @ 0x00434840
    void step(float delta) override;                                 // @ 0x0043498C
    void event_148() override;                                       // the first wave. @ 0x004343F4
    bool action_ended(const Action& ended) override;                 // @ 0x00433838

    const CCharClassManicMinerBotRockThrowingAttack* m_its_own = nullptr;   // +0x10
    float m_until_wave = -1.0f;                                      // +0x14, seconds; not above 0: none is to come
    int32_t m_waves = 0;                                             // +0x18, that fell
    bool m_from_left = false;                                        // +0x1C, the next one's first rock
    float m_laser_for = 0;                                           // +0x20, seconds since its action has the laser
    float m_shaken_for = 0;                                          // +0x24, seconds
    Vector3 m_aim{0, 0, 0};                                          // +0x28
    Vector3 m_aim_speed{0, 0, 0};                                    // +0x34, in a second
    float m_burns = 0;                                               // +0x40, seconds left
    float m_prepares = 0;                                            // +0x44, the same
    bool m_ends_after_laser = false;                                 // +0x48
    float m_fades_in = 0;                                            // +0x5C, seconds until it is seen less and less before it burns
    float m_blinks_for = 0;                                          // +0x60, seconds
    bool m_laser_is_over = false;                                    // +0x64
    sound::SoundId m_aims_sound = 0;                                 // +0x68
    bool m_is_shaken_long = false;                                   // +0x70, by the second of two

 private:
    void throw_wave();                                               // @ 0x00434454
    void end_action();                                               // or right into another attack. In 0x0043498C and 0x00433838
    void step_laser(float delta);                                    // as the next, in 0x0043498C
    void step_shake(float delta);
    void aim_at(const CEntity& her, const Vector3& from, float delta);
    void end_laser();
    void light(bool on) const;                                       // @ 0x004335FC
    void fade(float to) const;                                       // some of the way in each step. @ 0x004336F8
    void blink() const;                                              // @ 0x00433B04
    void draw_together(float left) const;                            // the two rings where it aims, by the share of the time left. @ 0x004341BC
    void lay_to_aim(const Vector3& from) const;                      // @ 0x00433D94
    CLookAtPosControl* head() const;
};

}  // namespace msr::game
