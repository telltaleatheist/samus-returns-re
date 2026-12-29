// The gunzoos, machines that fly along a rail and sweep it with a laser that reaches across. docs/attacks.md, "The gunzoo's laser".
#pragma once
#include <cstdint>

#include "game/behavior/behaviors.h"
#include "game/combat/hit.h"
#include "game/sound/sound_id.h"
#include "game/world/attack.h"
#include "game/world/attack_settings.h"
#include "game/world/enemy_movement.h"
#include "game/world/robot_ai.h"

namespace msr::game {

class CGunzooAIComponent;
struct HeldEffect;

// Where one looks and fires: up or down from a rail that lies, to the left or right from one that stands.
enum class GunzooSide : uint8_t { kUp = 0, kDown = 1, kLeft = 2, kRight = 3 };

// vtable 0x006CE554
class CGunzooMovement : public CEnemyMovement {
 public:
    static constexpr uint32_t k3dsSize = 0x3F8;
    static CClass s_class;   // @ 0x0078694C
    static void declare(Declare<CGunzooMovement>&) {}                // @ 0x002D6B1C
    const CClass* get_class() const override { return &s_class; }

    void begin_play() override;                                      // @ 0x002D6BC8
    void air_changed() override {}                                   // @ 0x002D6B18
    void set_angles(Vector3& angles) override;                       // by its side; its script hears of a new one. @ 0x002D6C1C
    // Nor past the place that its navigation has it go to. @ 0x002D6B20
    bool may_go(const Vector3& from, const Vector3& to, Vector3* out) const override;

    bool m_keeps_angles = false;                     // +0x3E4, those that it had; nothing found sets it
    Vector3 m_angles{0, 0, 0};                       // +0x3E8
    GunzooSide m_side = GunzooSide::kRight;          // +0x3F4
    GunzooSide m_told = GunzooSide::kRight;          // +0x3F5, of which its script heard
};

// vtable 0x006DC27C
class CCharClassGunzooLaserAttack : public CCharClassAttack {
 public:
    static constexpr uint32_t k3dsSize = 0x11C;
    static CClass s_class;   // @ 0x00786708
    static void declare(Declare<CCharClassGunzooLaserAttack>&) {}    // @ 0x003FE3B0
    const CClass* get_class() const override { return &s_class; }
    CCharClassGunzooLaserAttack() { m_hit.m_damage = 100.0f, m_hit.m_kinds = kLaser; }   // @ 0x003FE324

    Hit m_hit;                                       // +0x84
    float m_prepares = 1.0f;                         // +0x100, seconds
    float m_cools = 1.0f;                            // +0x104, seconds
    float m_shoots = 1.0f;                           // +0x108, seconds at least
    // +0x10C not kept, 4 bytes: m_until_shot of the AI's settings, which nothing found reads
    float m_reach = 500.0f;                          // +0x110
    float m_goes = 1.0f;                             // +0x114, of its speed, while it fires
    float m_until_turn = 0.5f;                       // +0x118, seconds that she must be on its other side
};

// vtable 0x006D1CBC
class CGunzooLaserAttack : public CAttack {
 public:
    static constexpr uint32_t k3dsSize = 0x48;
    static CClass s_class;   // @ 0x007867A8
    static void declare(Declare<CGunzooLaserAttack>& d);             // @ 0x003325AC
    const CClass* get_class() const override { return &s_class; }

    void take_settings(const CCharClassAttack* its) override;        // @ 0x003337DC
    void begins() override;                                          // @ 0x003336DC
    void step(float delta) override;                                 // @ 0x003331E8
    void ends() override;                                            // @ 0x00331EDC
    bool may_be_chosen(const AttackAsked& asked, int32_t preset) const override;   // @ 0x005B074C
    void event_148() override { fire(); }                            // @ 0x00333118
    // To the end of its rail where it wasn't sent before. Only in the state kOtherEnd, which is never reached; preserved. @ 0x00332A60
    void go_to_other_end();

    // It opens; it fires on the way to her end of the rail; it fires on the way to the other; it cools; it closes; it waits until it is seen to have turned round.
    enum class State : int32_t { kOpens = 0, kFires = 1, kFiresBack = 2, kCools = 3, kCloses = 4, kTurns = 5 };

    const CCharClassGunzooLaserAttack* m_its_own = nullptr;          // +0x10
    float m_prepares = 0;                            // +0x14, seconds left
    float m_cools = 0;                               // +0x18, the same
    float m_shoots = 0;                              // +0x1C, the same
    bool m_is_there = false;                         // +0x20, at the end of the rail that it was sent to
    // +0x21 not kept, 1 byte: 0
    bool m_fires = false;                            // +0x22
    State m_state = State::kOpens;                   // +0x24
    StringId m_laser_effect{"lasertarget"};          // +0x28, which nothing found uses
    StringId m_charge_effect{"charge"};              // +0x2C
    StringId m_charged_effect{"maxcharge"};          // +0x30
    StringId m_shot_effect{"laser"};                 // +0x34
    sound::SoundId m_hums = 0;                       // +0x38
    GunzooSide m_wanted = GunzooSide::kDown;         // +0x40, where she is
    GunzooSide m_end = GunzooSide::kUp;              // +0x41, of the rail, that it was sent to
    float m_wrong_for = 0;                           // +0x44, seconds that she has been on its other side

 private:
    CGunzooAIComponent* gunzoo() const;              // whose it is, or null
    CGunzooMovement* moves() const;                  // the same
    void change_to(State to);                        // the second half of 0x003331E8
    void fire();                                     // from now on, if it doesn't yet
    void charge();                                   // is seen and heard to. @ 0x003320E4
    void stop_charging();                            // @ 0x00331F28
    void go_to(const Vector3& there);                // @ 0x00333814
    void stand();                                    // where it is. @ 0x00332040
    GunzooSide side_of_target() const;               // @ 0x003327CC
    Vector3 end_toward_target() const;               // of its rail; nothing without one. @ 0x00332880
    bool is_near() const;                            // the target. @ 0x00332234
    void aim(Vector3* from, Vector3* way) const;     // @ 0x005B07B8
    bool meets(const Vector3& from, const Vector3& way, Vector3* to, CEntity** who) const;   // what is in the way. @ 0x005B0920
    void show(float delta, const Vector3& from, const Vector3& to, bool meets);              // @ 0x00331C58
    void hit(CEntity& who);                          // @ 0x00332394
};

// vtable 0x006DC21C
class CCharClassGunzooAIComponent : public CCharClassRobotAIComponent {
 public:
    static constexpr uint32_t k3dsSize = 0x264;
    static CClass s_class;   // @ 0x00786834
    static void declare(Declare<CCharClassGunzooAIComponent>& d);    // @ 0x003FE03C
    const CClass* get_class() const override { return &s_class; }
    CCharClassGunzooAIComponent() { m_follows = Follows::kNothing; }   // @ 0x003FDFC4
    void set_defaults() override;                                    // @ 0x003FDC88
    void add_presets() override { ++m_presets; }                     // @ 0x003FDF20
    void add_attacks() override;                                     // @ 0x003FDCA0
    ElectrifiedReaction reaction_to_armor(const Hit& hit) const override;   // @ 0x005C39E8

    float m_rail_length = 100.0f;                    // +0x128, which nothing found reads
    CCharClassGunzooLaserAttack m_laser;             // +0x12C, which gets all of the next
    float m_prepares = 1.0f;                         // +0x248
    float m_cools = 1.0f;                            // +0x24C
    float m_reach = 500.0f;                          // +0x250
    float m_goes = 1.0f;                             // +0x254
    float m_shoots = 1.0f;                           // +0x258
    float m_until_shot = 0.3f;                       // +0x25C, which nothing found reads
    float m_until_turn = 0.5f;                       // +0x260
};

// vtable 0x006D1B44
class CGunzooAIComponent : public CRobotAIComponent {
 public:
    static constexpr uint32_t k3dsSize = 0x944;
    static CClass s_class;   // @ 0x007868C0
    static void declare(Declare<CGunzooAIComponent>&) {}             // @ 0x0033131C
    const CClass* get_class() const override { return &s_class; }

    void take_settings(CCharClassComponent* settings, bool its_own) override;   // @ 0x00331AA4
    void begin_play() override;                                      // @ 0x00331754
    void step(float delta) override;                                 // @ 0x00331698
    bool goes_by_motion_speed() const override { return true; }      // @ 0x005B0738

    void light_rail(bool on);                                        // @ 0x00331270

    // +0x8DC not kept, 4 bytes: its settings once more
    bool m_lies = false;                             // +0x8E0, its rail, or it stands
    bool m_target_inside = false;                    // +0x8E1, where it was spawned
    HeldEffect* m_rail = nullptr;                    // +0x8E4
    HeldEffect* m_top = nullptr;                     // +0x8E8, the rail's end above or to the right
    HeldEffect* m_bottom = nullptr;                  // +0x8EC
    Vector3 m_way{0, 0, 0};                          // +0x8F0, its last speed that was one
    CGunzooLaserAttack m_laser;                      // +0x8FC

 private:
    void take_rail(const LevelPath& path);           // its path. @ 0x0033105C
    void place_rail();                               // @ 0x00331320
};

// Follows a path, and begins the way that it went before. vtable 0x006E2824
class CGunzooFollowPathAction : public CFollowPathAction {
 public:
    static constexpr uint32_t k3dsSize = 0x48;
    static CClass s_class;   // @ 0x0077E74C
    static void declare(Declare<CGunzooFollowPathAction>&) {}        // @ 0x0028FAEC
    const CClass* get_class() const override { return &s_class; }

 protected:
    void follow() override;                                          // @ 0x0028FAF0
};

}  // namespace msr::game
