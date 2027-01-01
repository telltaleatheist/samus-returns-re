// The AI of the Diggernaut that Samus fights in Area 7. docs/diggernaut.md. The machine that hunts her in Area 4 is another actor (diggernaut_chase.h).
#pragma once
#include <cstdint>
#include <initializer_list>

#include "game/base/string_id.h"
#include "game/sound/sound_id.h"
#include "game/world/ai_attack_component.h"
#include "game/world/boss_ai.h"
#include "game/world/diggernaut_drills.h"
#include "game/world/diggernaut_lasers.h"
#include "game/world/diggernaut_ring.h"
#include "game/world/diggernaut_rocks.h"
#include "game/world/diggernaut_vortex.h"

namespace msr::game {

struct JointControl;

// What all attacks of the machine have in common: a preset for each stage, off or as likely as any other, near and far. In 0x0043FA74
void fill_attack(CCharClassAttack& attack, const char* name, const char* action, std::initializer_list<bool> stages);

// vtable 0x006DFA5C
class CCharClassManicMinerBotAIComponent : public CCharClassBossAIComponent {
 public:
    static constexpr uint32_t k3dsSize = 0x7CC;
    static CClass s_class;   // @ 0x00787B74
    static void declare(Declare<CCharClassManicMinerBotAIComponent>& d);   // @ 0x0043FDB4
    const CClass* get_class() const override { return &s_class; }

    void after_reading() override;                                   // its number is of the constructor. @ 0x004417F4
    void name_death_cameras() override;                              // @ 0x00440768
    void add_presets() override { m_presets += 3; }                  // its stages; none begins by how much life is left. @ 0x0043FD44
    void add_attacks() override;                                     // @ 0x0043FA74
    Bounds3 fight_box(const CEntity& own) const override;            // with much room, and most while it is stunned. @ 0x005CAAC0
    Struck struck(const CEntity&) const override { return Struck::kBlocked; }   // @ 0x005CAAB8
    ElectrifiedReaction reaction_to_armor(const Hit& hit) const override;   // its turning laser doesn't throw it. @ 0x005CABFC

    float head_life(int32_t stage) const;            // at first. A whole number. @ 0x005CAA18
    float head_life_again(int32_t stage) const;      // once it was used up. The same. @ 0x005CAA68

    CCharClassManicMinerBotWhippingDrillsAttack m_whipping_drills;   // +0x194
    CCharClassManicMinerBotRotatingDrillsAttack m_rotating_drills;   // +0x23C
    CCharClassManicMinerBotCrushingDrillsAttack m_crushing_drills;   // +0x2C0
    CCharClassManicMinerBotRotatingLaserAttack m_turning_laser_1;    // +0x348
    CCharClassManicMinerBotRotatingLaserAttack m_turning_laser_2;    // +0x3E4
    CCharClassManicMinerBotMultiplePiercingLaserAttack m_piercing_lasers;   // +0x480
    CCharClassManicMinerBotAbsorptionVortexAttack m_vortex;          // +0x508
    CCharClassManicMinerBotRockThrowingAttack m_rocks;               // +0x5AC
    CCharClassManicMinerBotRockThrowingAttack m_rocks_and_laser;     // +0x67C
    StringId m_bumped_effect;                        // +0x74C
    float m_drill_wave_after = 0;                    // +0x750, seconds
    int32_t m_laser_rounds_1 = 0;                    // +0x754
    int32_t m_laser_rounds_2 = 0;                    // +0x758
    float m_vortex_bomb_speed = 0;                   // +0x75C
    float m_rock_speed = 0;                          // +0x760
    float m_rock_apart = 0;                          // +0x764
    float m_rock_wave_every = 0;                     // +0x768, seconds
    float m_rock_laser_speed = 0;                    // +0x76C
    float m_rock_laser_prepares = 0;                 // +0x770, seconds
    float m_rock_laser_hurts = 0;                    // +0x774, seconds
    float m_head_life_1 = 0;                        // +0x778, of the head in that stage
    float m_head_life_1_again = 0;                  // +0x77C
    float m_head_life_2 = 0;                        // +0x780
    float m_head_life_2_again = 0;                  // +0x784
    float m_head_life_3 = 0;                        // +0x788
    float m_head_life_3_again = 0;                  // +0x78C
    float m_spins = 0;                               // +0x790, of the head while it is stunned in the last stage
    float m_spin_seconds = 0;                        // +0x794, for one of them
    int32_t m_least_attacks_1 = 0;                   // +0x798, in that stage, before the one that leaves the head open
    int32_t m_most_attacks_1 = 0;                    // +0x79C
    int32_t m_least_attacks_2 = 0;                   // +0x7A0
    int32_t m_most_attacks_2 = 0;                    // +0x7A4
    int32_t m_least_attacks_3 = 0;                   // +0x7A8
    int32_t m_most_attacks_3 = 0;                    // +0x7AC
    float m_bomb_goes_to = 220;                      // +0x7B0, so far from the ring's middle
    StringId m_stunned_sound;                        // +0x7B4
    StringId m_lightning_sound_1;                    // +0x7B8
    StringId m_lightning_sound_2;                    // +0x7BC
    StringId m_head_turns_sound;                     // +0x7C0
    StringId m_death_camera;                         // +0x7C4
    StringId m_death_close_camera;                   // +0x7C8
};

// Its head has a life of its own in each of three stages, and all that hits it counts for that alone. Used up, the machine lies stunned for a while with the drills of its arms on the floor; a bomb in one blows
// that arm off, and the next stage begins.
// In the last stage a ring turns around its head meanwhile, whose three contacts bombs blow off one by one; with the last one it dies. That part is in diggernaut_ring.cpp.
// vtable 0x006DA848
class CManicMinerBotAIComponent : public CBossAIComponent {
 public:
    static constexpr uint32_t k3dsSize = 0xF08;
    static CClass s_class;   // @ 0x00787C74
    static void declare(Declare<CManicMinerBotAIComponent>& d);      // @ 0x003DAF40
    const CClass* get_class() const override { return &s_class; }

    void take_settings(CCharClassComponent* its, bool its_own) override;   // @ 0x003DEBC0
    bool camera_shows_more() const override { return false; }        // @ 0x003DC9CC
    void pre_begin_play() override;                                  // @ 0x003D9404
    void renew() override;                                           // @ 0x003DA038
    void begin_play() override;                                      // @ 0x003DE640
    void put_away() override;                                        // @ 0x003DA818
    void step(float delta) override;                                 // @ 0x003DCF68
    HitResult met_hit(Hit& hit) override;                            // @ 0x003DD86C
    void has_hurt(CEntity& who, const Hit& hit) override;            // @ 0x003DA0D4
    void happened(int16_t kind, NamedValues* arguments) override;    // @ 0x003DB64C
    void attack_begun(const CAttack& attack) override;               // @ 0x003D94F4
    void bomb_laid(CEntity& bomb) override;                          // near one of the ring's places it is drawn in there. @ 0x003D8F60
    void died(const Hit& hit) override;                              // the ring and its arms are let go, and all bombs go off. @ 0x003DCC0C
    // After so many attacks one comes in which it can be hurt, if any may, and no turning laser before that; in the last stage no vortex either. In the first stage no rocks until its drills were whipped and turned. @ 0x003DBFD4
    void order_attacks(AttackAsked& asked, int32_t preset, bool by_distance) const override;
    CAttack* next_after(const CAttack& attack) const;                // as if that one were over, whichever way it looks. @ 0x003DAFF0
    bool goes_over_from(const CAttack& attack);                      // ends that one and begins the next in the same step, if that is another one. In 0x00443320 and 0x00442E1C

    const CCharClassManicMinerBotAIComponent& settings() const { return *static_cast<const CCharClassManicMinerBotAIComponent*>(own()); }
    void dead_scene_ends();                                          // "OnDeadCutsceneEnd", which the level's script calls. @ 0x003DAD48
    void falls_apart();                                              // as a Power Bomb goes off, wherever. The wall goes with it. @ 0x003DA914
    bool is_stunned() const { return m_state == State::kStunned; }

    enum class State : uint8_t { kNone = 0, kActs = 1, kStunned = 2 };   // the first is 3 there
    State m_state = State::kNone;                    // +0xA8C
    State m_wanted = State::kNone;                   // +0xAB8
    bool m_state_steps = false;                      // +0xABC, then it changes only after that
    // +0xABD not kept, 1 byte: that it changes only within a step, which nothing found sets
    float m_head_life = -1.0f;                       // +0xB0C, below 0: that of its stage isn't given yet
    float m_stunned_for = 0;                         // +0xB10, seconds
    int32_t m_attacks_before_open = 0;               // +0xB14, of m_attacks_begun, until the one that leaves its head open
    int32_t m_attacks_begun = 0;                     // +0xB18, since that
    bool m_lost_left = false;                        // +0xB1C, that arm
    bool m_lost_right = false;                       // +0xB1D
    float m_drills_pass_for = 0;                     // +0xB20, seconds left in which its drills on the floor stop no one, as they hurt her
    int32_t m_last_stuns = 0;                        // +0xB28, how often it was stunned in the last stage
    DiggernautRing m_ring;                           // +0xB24, +0xB2C to +0xBA4, +0xBAC to +0xBBC, +0xC10 to +0xC30, +0xC3C
    bool m_has_whipped = false;                      // +0xBA8, its drills
    bool m_has_turned_drills = false;                // +0xBA9
    EntityHandle m_power_bomb;                       // +0xBEC, the item that is hidden until it is dead
    float m_own_light[4] = {1, 1, 1, 1};             // +0xBF0, that its first material has when it isn't stunned
    float m_own_ring_light[4] = {1, 1, 1, 1};        // +0xC00, and its second
    sound::SoundId m_stunned_sound = 0;              // +0xC34
    CManicMinerBotWhippingDrillsAttack m_whipping_drills;   // +0xC44
    CManicMinerBotRotatingDrillsAttack m_rotating_drills;   // +0xC6C
    CManicMinerBotCrushingDrillsAttack m_crushing_drills;   // +0xC90
    CManicMinerBotRotatingLaserAttack m_turning_laser_1;    // +0xCA8
    CManicMinerBotRotatingLaserAttack m_turning_laser_2;    // +0xCF8
    CManicMinerBotMultiplePiercingLaserAttack m_piercing_lasers;   // +0xD48
    CManicMinerBotAbsorptionVortexAttack m_vortex;          // +0xD78
    CManicMinerBotRockThrowingAttack m_rocks;               // +0xE20
    CManicMinerBotRockThrowingAttack m_rocks_and_laser;     // +0xE94

 protected:
    void preset_changed() override;                                  // @ 0x003DC6AC

 private:
    void change_to(State state);                                     // at once, or after the state's step. Inline there
    void take_wanted();                                              // @ 0x006A7D14
    void step_state(float delta);                                    // @ 0x006A7E08
    void stun_begins();                                              // @ 0x003D9CF8
    void step_stunned(float delta);                                  // @ 0x003D9854
    void stun_ends();                                                // @ 0x003D9618
    float stun_seconds() const;                                      // two rounds of its action, after it went down. @ 0x005C1314
    void burst_bombs_at_arms() const;                                // as they come down on them. @ 0x003DC45C
    void wait_for_bombs() const;                                     // it holds a drill open for the bomb in it. @ 0x003DB354
    void set_lightning(bool on, bool shown);                         // around its ring, which hurts her. @ 0x003DC700
    void harm_head(float by);                                        // @ 0x003D92B8
    HitResult hit_stunned(const Hit& hit);                           // in 0x003DD86C
    void lose_arm(bool left);                                        // the same
    HitResult hit_ring(const Hit& hit);                              // the same
    void step_lightning(float delta);                                // of the ring: it warns, and comes and goes. In 0x003D9854
    void hold_ring() const;                                          // where the camera has it. The same
    void turn_ring(float delta);                                     // by a sixth, and then it rests. In 0x003DCF68
    void step_drills(float delta);                                   // those on the floor stop her again. The same
    void find_ring();                                                // where its contacts are. The same
    void darken_contacts(float delta);                               // @ 0x003DC9E0
    void contact_bursts(const Vector3& at, const Vector3& from);     // @ 0x003DAAA8
    void contact_holds(const Vector3& at, const Vector3& from) const;   // the bomb was at one that has none of the small ring's behind it. @ 0x003DC30C
    void step_ring(float delta);                                     // a contact's explosion, and its end once all are gone. In 0x003DCF68
    void ring_happened(int16_t kind);                                // its camera begins, and she looks at it. In 0x003DB64C
    // What its death's scene says; all but 243 never come: they are its actor's, which has no AI, and the level's script does the same. 141: it is
    // kept that it is dead, and she hears no buttons, until 190. 191: where she stands. 189: the Power Bomb is there. 225: the wreck. The same
    void death_happened(int16_t kind);
    void place_her_after_scene() const;              // for 191
    void wreck_comes();                              // the wall has it, and an arm of it is solid. In 0x003DAD48 too
    void draw_attacks(int32_t least, int32_t most);                  // in 0x003DE640 and 0x003D94F4
    JointControl* joint_control(const StringId& name) const;         // of its tree, or null
    void begin_stunned_sound(float volume);
    int32_t stage() const { return m_preset; }
};

// vtable 0x006DDEB4
class CManicMinerBotAttackComponent : public CAIAttackComponent {
 public:
    static constexpr uint32_t k3dsSize = 0x1EC;
    static CClass s_class;   // @ 0x00787D50
    static void declare(Declare<CManicMinerBotAttackComponent>&) {}  // @ 0x00420C5C
    const CClass* get_class() const override { return &s_class; }
    HitResult hurt(CEntity& who, Hit& hit, Collider* theirs) override;   // through the Screw Attack too; not a collider named as its own stunned head, which nobody it hurts has. @ 0x00420D30
    Vector3 turns_to(const CEntity& who, const Hit& hit) const;      // the way that who it hurt is turned. @ 0x00420C60
};

}  // namespace msr::game
