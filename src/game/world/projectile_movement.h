// How something flies that was fired as an actor of its own: Samus's missiles. docs/shots.md, "The missiles".
#pragma once
#include <cstdint>
#include <vector>

#include "game/base/handle.h"
#include "game/base/string.h"
#include "game/base/string_id.h"
#include "game/combat/hit.h"
#include "game/combat/met.h"
#include "game/world/entity.h"
#include "game/world/movement.h"

namespace msr::game {

class Collider;
class NearestTouches;

// vtable 0x006D92EC
class CCharClassWeaponMovement : public CCharClassComponent {
 public:
    static constexpr uint32_t k3dsSize = 0x6C;
    static CClass s_class;   // @ 0x00793414
    static void declare(Declare<CCharClassWeaponMovement>& d);
    const CClass* get_class() const override { return &s_class; }

    const char* damage_name() const { return m_damage_name.c_str(); }    // 0x005E6970
    void set_damage_name(const char* name) { m_damage_name.set(name); }   // 0x005E6978
    const char* source_names() const { return m_source_names.c_str(); }   // 0x005E6AA0
    void add_source(const char* names);              // the kinds are added to those already there. 0x005E6AA8, @ 0x003C5500

    enum class DamageType : int32_t { kUnknown, kElectric, kFire, kBlood, kSteam, kNone };
    enum class LightningReaction : int32_t { kNone, kPush, kImpact, kLoop, kNoAnimation, kInhibits };
    enum class Strength : int32_t { kDefault, kMedium, kHard, kSuperHard, kNone };

    String m_damage_name;                            // +0x34, of a tunable number; the missiles name none
    String m_source_names;                           // +0x48
    uint32_t m_kinds = 0;                            // +0x5C, a DamageSource for each
    DamageType m_type = DamageType::kUnknown;        // +0x60; nothing ported looks at the next
    LightningReaction m_lightning = LightningReaction::kInhibits;   // +0x64
    Strength m_strength = Strength::kDefault;        // +0x68
};

// vtable 0x006DCFA0
class CCharClassProjectileMovement : public CCharClassWeaponMovement {
 public:
    static constexpr uint32_t k3dsSize = 0x74;
    static CClass s_class;   // @ 0x00793B80
    static void declare(Declare<CCharClassProjectileMovement>& d);
    const CClass* get_class() const override { return &s_class; }

    StringId m_camera_effect{""};                    // +0x6C, what shakes the camera as it hits
    bool m_looks_before = false;                     // +0x70, "UseCheckBeforeCast"
};

// vtable 0x006CECF0. The original gives it no create function.
class CWeaponMovement : public CMovementComponent {
 public:
    static CClass s_class;   // @ 0x007944DC
    static void declare(Declare<CWeaponMovement>& d);
    const CClass* get_class() const override { return &s_class; }

    CWeaponMovement() = default;                                     // @ 0x002E35EC
    void take_settings(CCharClassComponent* settings, bool its_own) override;   // @ 0x002E3454
    void start() override;                                           // @ 0x00343BF8
    void renew() override;                                           // without what the class it derives from does. @ 0x002E27F4
    virtual void set_shooter(CEntity* shooter);                      // vtable +0xF0. @ 0x002E3354
    virtual void set_speed_params(MemoryStream& given);              // vtable +0xF4, the speed along its way. @ 0x002E271C
    void set_collision_params(const char* layers);                   // @ 0x002E2ED8

    // It meets one of a level's blocks: breaks it, or uncovers it, as a shot does. @ 0x002E3234
    void hit_block_of(const Touch& touch);
    // It meets someone, but nobody twice in a flight. kNo: it ends there; kUnmet: it doesn't touch them, or no more. @ 0x002E305C, with 0x002E2980
    Passes hit_whom(const Touch& touch, CEntity& whom);
    virtual HitResult strike(CEntity& whom) { return hurt(whom); }   // vtable +0xF8, it hurts them and shows it
    HitResult hurt(CEntity& whom);                                   // vtable +0xFC, which all have from here. @ 0x002E2758

    // Left out: the scenario's list of them (its +0x544), which they enter and leave (0x002E2F28, 0x002E3028) and which nothing ported goes through.

    EntityHandle m_shooter;                          // +0x178
    Vector3 m_added_speed{0, 0, 0};                  // +0x17C, the shooter's
    Hit m_usual_hit;                                 // +0x188, as its settings say; at the start of each flight the next is the same
    Hit m_hit;                                       // +0x204, what it does to whom it hits
    uint16_t m_layers = 0;                           // +0x280, that it hits
    uint32_t m_breaks = 0;                           // +0x284, a bit for each BlockKind
    AllMet m_met;                                    // +0x288, whom it hit already. @ 0x002E254C, 0x002E2980
    // +0x2A0 not kept, 8 bytes: the one before and after it in the scenario's list
    // +0x2A8 not kept, 4 bytes: its settings once more
};

// vtable 0x006D4028.
class CProjectileMovement : public CWeaponMovement {
 public:
    static constexpr uint32_t k3dsSize = 0x348;
    static CClass s_class;   // @ 0x00793C8C
    static void declare(Declare<CProjectileMovement>& d);
    const CClass* get_class() const override { return &s_class; }

    CProjectileMovement() = default;                                 // @ 0x0036CA50
    void start() override;                                           // @ 0x0036A724
    void pre_begin_play() override { find_collider(); }              // @ 0x0036A7C0
    void begin_play() override { fly_with(how_much); }               // @ 0x0036C9A8
    void renew() override;                                           // @ 0x0036AA1C
    void take_step(float delta) override;                            // @ 0x0036A820
    void set_shooter(CEntity* shooter) override;                     // @ 0x0036C874

    virtual void color_trail() {}                                    // vtable +0x104, as it is fired. @ 0x0036C4BC
    virtual void remember_place(float delta);                        // vtable +0x108, where it was. @ 0x0036BA08
    virtual void go_on(float delta, Vector3& to);                    // vtable +0x10C. @ 0x0036AB28
    virtual Vector3 flying_angles() const;                           // vtable +0x110, along its way. @ 0x0036A730
    virtual bool is_over(float delta);                               // vtable +0x12C, its time, or too far and out of sight. @ 0x0036C22C

    // vtable +0x120, on its way to that place: it ends at what is there. @ 0x0036C374
    virtual void meet(const Vector3& to);
    // vtable +0xF8. Its gun hears of it. Left out: the rumble, and what its own script is told ("OnCollision"). @ 0x0036C5AC
    HitResult strike(CEntity& whom) override;
    // vtable +0x124: the effect of a hit, `name` or, if that is empty, its own; none at all without one of its own. Then the camera shakes. @ 0x0036AD98
    virtual void show_hit(const Vector3& at, const Vector3& angles, const Vector3& scale, const StringId& name);
    virtual void did_no_harm(const Vector3& at, const Vector3& angles);   // vtable +0x128, the effect of a hit that does nothing. @ 0x0036AC98
    virtual bool hit_entity(const Touch& touch, CEntity& whom);      // vtable +0x11C, it stands where it hit if it ends there; who shot it hears where its way began in any case. @ 0x0036AF6C
    // vtable +0x114, +0x118. Both end it.
    virtual bool hit_blocks(const Touch& touch);                     // @ 0x0036C320
    virtual bool hit_wall(const Touch& touch);                       // it stands there from now on. @ 0x0036BA68
    // Whether something ends it on the way from one place to the other. By its collider, or, without one or when that isn't asked for, by a line twice as
    // long. `looks`: what its collider touches where it begins counts too, if it goes into that; its settings may say so as well. @ 0x0036B2B0
    // Left out: a push with a length of its own (+0x304 to +0x334), which only what enemies fire is given.
    bool hits(const Vector3& from, const Vector3& to, bool looks, bool by_collider);

    float m_farthest = -1.0f;                        // +0x2AC, from the shooter; below 0: any
    float m_seconds = -1.0f;                         // +0x2B0, that it lasts; from 0 down: as long as it likes
    StringId m_hit_effect{""};                       // +0x2B4
    StringId m_no_harm_effect{""};                   // +0x2B8
    StringId m_shield_effect{""};                    // +0x2BC; nothing ported plays it
    float m_effect_turn = 0;                         // +0x2C0
    float m_effect_scale = 1.0f;                     // +0x2C4
    float m_falls_by = 0;                            // +0x2C8, "Gravity", in a second
    StringId m_collider_name{""};                    // +0x2CC
    Handle<Collider> m_collider;                     // +0x2D0
    Vector3 m_velocity{0, 0, 0};                     // +0x2D4
    Vector3 m_shooter_was_at{0, 0, 0};               // +0x2E0
    ObjectRef m_gun;                                 // +0x2EC, a CGun, which hears of a hit; what enemies fire has none
    float m_trail_color[4]{1, 1, 1, 1};              // +0x2F0, which only what a missile gun fires uses
    // +0x300 not kept, 1 byte: whether there is one
    // +0x304 not kept, 12 bytes: 0 in each flight, not known
    Vector3 m_push{0, 0, 0};                         // +0x310, a push that dies away; nothing ported gives it one
    // +0x31C not kept, 4 bytes: 0 in each flight, not known
    float m_push_speed = 0;                          // +0x320
    float m_push_lost = 0;                           // +0x324, the share of it lost in a second
    // +0x328 not kept, 16 bytes: 0 in each flight. +0x334: how far its push goes, for what hits() leaves out
    float m_left = -1.0f;                            // +0x338, of its seconds
    bool m_follows_shooter = true;                   // +0x33C, its speed is added in each step
    bool m_faces_way = true;                         // +0x33D
    // +0x33E not kept, 2 bytes: whether it has the next
    uint16_t m_begins_on = 0;                        // +0x340, the layers that count where each step begins, whatever its settings say; 0: it has none of its own
    // +0x344 not kept, 4 bytes: its settings once more

 protected:
    // The script of who shot it hears where: "OnProjectileEntityCollision", "OnProjectileScenarioCollision". @ 0x0036C3C0, 0x0036C43C
    void tell_shooter(const char* function, const Vector3& at) const;
    void fly_with(float speed);                      // along its way
    Vector3 m_way_from{0, 0, 0};                     // ours alone: where the way that hits() looks along begins, which the original hands on
    Vector3 m_way_there{0, 0, 0};                    // ours alone: and how far it goes
    uint16_t layers() const;                         // with those of whoever is on another side. @ 0x005B6DCC, and inline in 0x0036B2B0

 private:
    void find_collider();
    // Of the contacts the first that ends it. `inside`: where it is, so that only what it goes into counts. @ 0x0036BC28
    bool ends_at(const NearestTouches& all, bool inside, const Vector2& along);
};

// vtable 0x006CF674. It leaves the gun slowly, and then its own drive takes it to full speed.
class CMissileMovement : public CProjectileMovement {
 public:
    static constexpr uint32_t k3dsSize = 0x370;
    static CClass s_class;   // @ 0x00793A68
    static void declare(Declare<CMissileMovement>& d);
    const CClass* get_class() const override { return &s_class; }

    CMissileMovement();                                              // @ 0x002F405C
    void start() override;                                           // @ 0x002F4040
    void begin_play() override { fly_with(m_slow); }                 // @ 0x002F47F8
    void renew() override;                                           // @ 0x002F437C
    void step(float delta) override;                                 // @ 0x002F47E4
    void take_step(float delta) override;                            // @ 0x002F41CC
    void meet(const Vector3& to) override;                           // @ 0x002F4738
    void did_no_harm(const Vector3& at, const Vector3& angles) override;   // it bounces, if it has an action for that. @ 0x002F43F0
    // The speed, and after it, if the file has them, the slow one and the two times. @ 0x002F4150
    void set_speed_params(MemoryStream& given) override;

    void entered(ScenarioEntities& to) override;                     // the Diggernaut's vortex finds it there. @ 0x002F45FC
    void left(ScenarioEntities& from) override;                      // @ 0x002F4674

    void color_trail() override;                                     // @ 0x002F4790

    bool m_is_at_full_speed = false;                 // +0x348
    float m_flown = 0;                               // +0x34C, seconds
    StringId m_trail_effect{"trail"};                // +0x350
    StringId m_burst_effect{"burstmodel"};           // +0x354, the flame behind it, larger once the drive has started
    StringId m_ignition_effect{"ignition"};          // +0x358
    bool m_bounces = false;                          // +0x35C, and flies no more: its action deletes it at its end
    float m_slow = 800.0f;                           // +0x360, its speed at first
    float m_slow_until = 0.2f;                       // +0x364, seconds
    float m_full_from = 0.4f;                        // +0x368, seconds
    bool m_stands_still = false;                     // +0x36C, nor meets anything: the Diggernaut's vortex or the roar of the Metroid Queen has it

    void show_effects(bool on);                      // of its flight. In 0x002F437C and 0x002F43F0; false: @ 0x001C5BEC
};

// vtable 0x006D670C. It flies as a missile does.
class CSuperMissileMovement : public CMissileMovement {
 public:
    static constexpr uint32_t k3dsSize = 0x370;
    static CClass s_class;   // @ 0x00793AF4
    static void declare(Declare<CSuperMissileMovement>&) {}          // @ 0x003A09F8
    const CClass* get_class() const override { return &s_class; }

    CSuperMissileMovement();                                         // @ 0x003A0960
};

// Whether the place of one with a model that is in view is on the screen. @ 0x001BE718, asked with 0
bool stands_on_screen(const CEntity& entity);
// Whether a corner of its box is, of one that isn't a player: there it is the box of what can be hit. The same, asked with 1
bool is_partly_on_screen(const CEntity& entity);
// Whether all four corners are. The same, asked with 2
bool is_all_on_screen(const CEntity& entity);
// Whether three of the middles of its box's four sides are, of such a one. The same, asked with 3
bool is_mostly_on_screen(const CEntity& entity);

}  // namespace msr::game
