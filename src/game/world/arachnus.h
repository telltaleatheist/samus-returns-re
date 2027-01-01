// Arachnus on his feet: how he goes after Samus and rolls up again, his death, and the Spring Ball that he leaves. The ball makes him and gives him his place (arachnus_ball.h). docs/area2.md, "Arachnus".
#pragma once
#include <cstdint>

#include "game/base/string_id.h"
#include "game/world/arachnus_attacks.h"
#include "game/world/boss_ai.h"

namespace msr::game {

// vtable 0x006DD998
class CCharClassArachnusAIComponent : public CCharClassBossAIComponent {
 public:
    static constexpr uint32_t k3dsSize = 0x3CC;
    static CClass s_class;   // @ 0x0078277C
    static void declare(Declare<CCharClassArachnusAIComponent>& d);  // @ 0x0041D8A4
    const CClass* get_class() const override { return &s_class; }

    void set_defaults() override;                                    // in the constructor. @ 0x0041E008
    void after_reading() override;                                   // @ 0x0041D88C
    void add_presets() override { ++m_presets; }                     // @ 0x0041D5B4
    void add_attacks() override;                                     // @ 0x0041D714, with 0x0041DAC8, 0x0041DCB0
    void name_death_cameras() override;                              // @ 0x0041DED4
    // What meets his back, but for her spin. @ 0x005C5AB8
    bool ignores(const CEntity& own, const Hit& hit) const override;
    Bounds3 fight_box(const CEntity& own) const override;            // @ 0x005C5B18

    CCharClassArachnusEnergyWaveAttack m_wave;       // +0x194
    CCharClassArachnusFireSplashAttack m_fire;       // +0x250
    CCharClassArachnusStompAttack m_stomp;           // +0x31C
    StringId m_to_ball{""};                          // +0x3B4, how he rolls up
    int32_t m_attacks_to_ball = 1;                   // +0x3B8, after so many attacks. @ 0x005E7EC4
    float m_least_to_stomp = 5.0f;                   // +0x3BC, seconds until a stomp comes in place of that. @ 0x005E7EB4
    float m_most_to_stomp = 15.0f;                   // +0x3C0. @ 0x005E7EA4
    StringId m_death_camera{""};                     // +0x3C4
    StringId m_death_close_camera{""};               // +0x3C8
};

// He and the ball are never both there: whichever isn't is turned off. vtable 0x006D4940
class CArachnusAIComponent : public CBossAIComponent {
 public:
    static constexpr uint32_t k3dsSize = 0xAF8;
    static CClass s_class;   // @ 0x007826F0
    static void declare(Declare<CArachnusAIComponent>&) {}           // @ 0x0037D3D0
    const CClass* get_class() const override { return &s_class; }

    CArachnusAIComponent() = default;                                // @ 0x0037EDD8
    void take_settings(CCharClassComponent* settings, bool its_own) override;   // @ 0x0037EBD8
    void renew() override;                                           // @ 0x0037D414
    void begin_play() override;                                      // the Spring Ball is there only once he was beaten. @ 0x0037E908
    void step(float delta) override;                                 // @ 0x0037E77C
    void turned_on() override;                                       // @ 0x0037ECA4
    void happened(int16_t kind, NamedValues* arguments) override;    // of an action: 92, he is the ball; 98, Samus turns to him; 189, the Spring Ball falls. @ 0x0037D4F8
    HitResult met_hit(Hit& hit) override;                            // @ 0x0037E8E4
    void attack_ended(const CAttack* attack) override;               // @ 0x0037D278
    void order_attacks(AttackAsked& asked, int32_t preset, bool) const override { order_varied(asked, preset, 2, 3); }   // @ 0x0037DA10
    bool may_be_held(const Grab&, const CEntity&) const override { return true; }   // @ 0x005B89F0, 0x005B89F8
    void hold_ends() override {}                                     // @ 0x0037EDD4
    // The ball made him, so he has no spawn point of his own: its counts.
    Collider* spawn_shape() const override;                          // @ 0x0037D49C
    StringId spawn_route() const override;                           // @ 0x005A0A34
    void died(const Hit& hit) override;                              // @ 0x0037DE10

    bool may_attack_again() const { return m_attacks_made < settings().m_attacks_to_ball; }   // without a stomp. In 0x005BFFC4, 0x005C002C, 0x005B8A0C
    void become_ball();                                              // where he stands, turned as he is. @ 0x0037DA28
    void drop_spring_ball();                                         // out of his mouth, and where it lies is kept. In 0x0037D4F8
    static void death_begins();                                      // that camera has him: Samus can't act, and what is seen aslant is seen as far. @ 0x006B7A48
    static void death_was_shown();                                   // the camera of his death is over. @ 0x0037DBAC

    CArachnusEnergyWaveAttack m_wave;                // +0xA88
    CArachnusFireSplashAttack m_fire;                // +0xAAC
    CArachnusStompAttack m_stomp;                    // +0xAD4
    EntityHandle m_ball;                             // +0xAE8, what he is rolled up
    int32_t m_attacks_made = 0;                      // +0xAEC, since he got on his feet
    float m_until_stomp = 0;                         // +0xAF0, seconds
    EntityHandle m_spring_ball;                      // +0xAF4

 protected:
    void fight_changed() override;                                   // @ 0x0037D42C
    bool was_found() const override { return true; }                 // his camera waits for nothing. @ 0x005B89E8

 private:
    const CCharClassArachnusAIComponent& settings() const { return *static_cast<const CCharClassArachnusAIComponent*>(own()); }
    void draw_stomp();                                               // when the next one comes. In 0x0037D278 and 0x0037E908
    bool roll_up();                                                  // whether the action for it began. The same
    bool make_room(CEntity& her);                                    // for the camera of his death; whether anything was moved. In 0x0037DE10
    void show_death(bool close);                                     // in it
};

}  // namespace msr::game
