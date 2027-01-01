// The AI that the creatures share whom Samus fights in a place of their own: the Metroids and the others with a fight's camera and doors. docs/alpha.md.
#pragma once
#include <cstdint>
#include <optional>
#include <vector>

#include "game/base/list.h"
#include "game/base/string.h"
#include "game/base/string_id.h"
#include "game/collision/boxes.h"
#include "game/world/ai_component.h"
#include "game/world/enemy_life.h"
#include "game/world/entity.h"

namespace msr::game {

class MetroidFactors;
struct Block;
struct LevelPoint;
// The cameras of its death.
struct DeathCameras {
    static constexpr uint32_t k3dsSize = 0x30;
    struct Camera {
        static constexpr uint32_t k3dsSize = 0x14;
        int32_t m_frame = 0;                         // +0x00, that it begins at; -1: as far as the creature's action is
        bool m_comes = false;                        // +0x04, from where the camera is, else it is there at once
        float m_factor = 0;                          // +0x08, "InitInterpFactor"
        float m_comes_for = 0;                       // +0x0C, seconds
        StringId m_file;                             // +0x10
    };
    bool m_is_named = false;                         // +0x00, which nothing found asks for
    bool m_other_way = false;                        // +0x01, "InvertAng"
    bool m_other_side = false;                       // +0x02, "InvertSide"
    float m_goes_for = 1.0f;                         // +0x04, seconds
    Camera m_from_afar;                              // +0x08
    Camera m_close;                                  // +0x1C
};

// vtable 0x006DA094
class CCharClassBossAIComponent : public CCharClassBehaviorTreeAIComponent {
 public:
    static constexpr uint32_t k3dsSize = 0x194;
    static CClass s_class;   // @ 0x007836C4
    static void declare(Declare<CCharClassBossAIComponent>& d);      // @ 0x003D23FC
    const CClass* get_class() const override { return &s_class; }

    void set_defaults() override;                                    // in the constructor. @ 0x003D2B60
    void after_reading() override;                                   // @ 0x003D23D4
    virtual void name_death_cameras() {}                             // of each kind. vtable +0x5C
    bool asks_about(const CEntity&, const Hit&) const override { return true; }   // @ 0x005C00F4
    virtual Bounds3 fight_box(const CEntity& own) const;             // of that creature, what the fight's camera keeps in view. vtable +0x2C. @ 0x005BAA4C

    virtual const DeathCameras& death_cameras(const CEntity& /*own*/) const { return m_death_cameras; }   // for how it dies. vtable +0x58. @ 0x005C00EC

    DeathCameras m_death_cameras;                    // +0x124
    bool m_camera_in_view = true;                    // +0x154, the fight's camera only begins with it in view
    float m_missiles = 0;                            // +0x158, what it gives when it dies: so many
    float m_super_missiles = 0;                      // +0x15C
    float m_power_bombs = 0;                         // +0x160
    float m_special_energy = 0;                      // +0x164
    float m_energy = 0;                              // +0x168
    int32_t m_camera_from = 0;                       // +0x16C, the frame that its death's camera begins at
    float m_camera_comes_for = 0;                    // +0x170, seconds
    float m_camera_goes_for = 0;                     // +0x174
    bool m_gets_angry = false;                       // +0x178
    bool m_leaves_turns_itself = false;              // +0x179
    bool m_shows_life = false;                       // +0x17A, by the colors of its model
    float m_recovers = -1.0f;                        // +0x17C, of its life in a second, while Samus is away; below 0: nothing
    bool m_death_stops_input = true;                 // +0x180
    bool m_death_guards_player = true;               // +0x181, nothing hurts her then
    float m_missile_sound_chance = 0.6f;             // +0x184
    float m_missile_sound_pause = 1.0f;              // +0x188, seconds
    StringId m_missile_sound_1{""};                  // +0x18C
    StringId m_missile_sound_2{""};                  // +0x190
};

// A script makes a fight of it: until it says that the creature is no placeholder, that does nothing and nothing touches it. The fight begins when Samus is in its place and it is in view: its doors
// lock, and once all are its camera, BOSS, comes. Until then no hit takes any of its life. The fight ends when one of the two leaves its place.
// Some get angry as they come to another stage: they play an action for it, at once or as soon as they may.
// vtable 0x006CF048
class CBossAIComponent : public CBehaviorTreeAIComponent {
 public:
    static constexpr uint32_t k3dsSize = 0xA84;
    static CClass s_class;   // @ 0x0078101C
    static void declare(Declare<CBossAIComponent>& d);               // @ 0x002E82D4
    const CClass* get_class() const override { return &s_class; }

    void pre_begin_play() override;                                  // the colors that it has unhurt. @ 0x002E6F04
    void renew() override;                                           // @ 0x002E7284
    void begin_play() override;                                      // the names under which its fight is kept. @ 0x002E98F8
    void put_away() override;                                        // @ 0x002E7B58
    void step(float delta) override;                                 // @ 0x002E941C
    void was_hurt(const Hit& hit) override;                          // by a missile it may cry. @ 0x002E97EC
    HitResult met_hit(Hit& hit) override;                            // @ 0x002E98E0
    void died(const Hit& hit) override;                              // Samus can neither act nor be hurt until it is put away. @ 0x002E9274
    void attack_ended(const CAttack* attack) override;               // @ 0x002E6DD0
    bool can_be_blocked() const override { return false; }           // @ 0x005ABC24
    bool shown_placeholder() const override { return m_placeholder; }
    bool flashes(float seconds) override;                            // when it shows its life; else its life part has it flash. @ 0x002E7228
    // Gives its model in a scene the colors for so much life gone, in so many seconds; below 0: those that it has. In 0x0035A700
    void color_as_own(const CEntity& other, float gone, float seconds);

    void add_camera(const char* name);                               // @ 0x002E7070
    void set_camera(MemoryStream& given);                            // whether at once. @ 0x002E71E4
    virtual void block_was_uncovered(const Block& /*block*/) {}       // or broken, of the last boss that came out. vtable +0x198. @ 0x002E7280
    virtual void bomb_laid(CEntity& /*bomb*/) {}                     // by the ball, of the last boss that came out. vtable +0x16C. @ 0x002E6DCC
    virtual bool camera_shows_more() const { return true; }          // than Samus, above and below her, in its fight. vtable +0x170. @ 0x002E9030
    virtual std::optional<float> camera_floor() const;        // vtable +0x178. @ 0x005ABC8C
    // The Grapple Beam holds its point and she begins to pull; she is at another stage of that; she ended it, or it did. vtable +0x188, +0x18C, +0x190. @ 0x002E8D18, 0x002E86D0, 0x002E8E30
    virtual void pull_begins(CEntity& /*her*/) {}
    virtual void pulled(CEntity& /*her*/, int32_t /*stage*/, int32_t /*before*/) {}
    virtual void pull_ends(CEntity& /*her*/, bool /*finished*/) {}
    virtual bool is_grappled() const { return false; }               // from then on until it has come to itself again. vtable +0x194. @ 0x005ABB00
    void add_floor(const char* landmark);                            // @ 0x002E8D20
    void add_ceiling(const char* landmark);                          // @ 0x002E8E60
    void add_door(const char* name);                                 // @ 0x002E6D8C
    void add_door_until_death(const char* name);                     // @ 0x002E8D6C

    bool target_in_arena() const;                                    // Samus is between the ends of its arena. @ 0x002E8DAC

    struct Door {
        EntityHandle m_door;                         // +0x00, in the original its life part
        bool m_until_death = false;                  // +0x04, once shut it opens only when the boss is dead
    };
    List<Door> m_doors;                              // +0x8D8, a list with a fixed room in the original
    String m_left_landmark;                          // +0x8FC, where its arena ends
    String m_right_landmark;                         // +0x910
    float m_arena_margin = 0;                        // +0x924
    std::optional<Vector3> m_arena_left;             // +0x928, those two places, when there are any. @ 0x005ABC2C
    std::optional<Vector3> m_arena_right;            // +0x938. @ 0x005ABC5C
    float m_at_end_for = 0;                          // +0x948, seconds that it is nearer to the end on its target's side than the margin
    String m_camera;                                 // +0x94C, the level's camera for the fight
    const LevelPoint* m_floor = nullptr;             // +0x960, the camera's, while it has the fight
    const LevelPoint* m_ceiling = nullptr;           // +0x964
    bool m_is_inside = false;                        // +0x968, the shape of its spawn point
    float m_inside_for = 0;                          // +0x96C, seconds
    float m_outside_for = 0;                         // +0x970
    bool m_target_inside = false;                    // +0x974, and it too
    float m_target_inside_for = 0;                   // +0x978, seconds
    float m_target_inside_ever = 0;                  // +0x97C, all together
    float m_target_outside_for = 0;                  // +0x980
    int32_t m_angry_at = -1;                         // +0x984, the stage that it is still to get angry at; -1: none
    StringId m_found{""};                            // +0x988, on the blackboard in the level's section: this fight has begun once
    struct LifeColor {
        static constexpr uint32_t k3dsSize = 0x18;   // there also which of the names it goes by
        uint32_t m_material = 0;                     // +0x04
        float m_whole[4] = {1, 1, 1, 1};             // +0x08, with all its life
    };
    float m_shown_gone = -1.0f;                      // +0x98C, how much of its life its colors say is gone
    float m_colors_fade_for = 0;                     // +0x990, seconds, when they go back
    std::vector<LifeColor> m_life_colors;            // +0x994, room for eight in the original
    float m_since_attack = 0;                        // +0xA58, seconds since its last one ended
    bool m_fights = false;                           // +0xA5C
    float m_fights_for = 0;                          // +0xA60, seconds
    bool m_waits_for_door = false;                   // +0xA64
    StringId m_life_name{""};                        // +0xA68, on the blackboard that is forgotten with the level: how much life it had when Samus left it
    StringId m_time_name{""};                        // +0xA6C, and when that was
    float m_cries_in = 0;                            // +0xA70, seconds, after a missile hurt it
    float m_cry_pause = 0;                           // +0xA74, seconds since the last one; the original counts them and then looks only whether they are below 0
    float m_flashes_for = 0;                         // +0xA78, seconds left
    float m_flashed_for = 0;                         // +0xA7C
    // +0xA80 not kept, 4 bytes: its settings once more

 protected:
    void preset_changed() override;                                  // @ 0x002E8CCC
    virtual StringId angry_action() const { return StringId("angry"); }   // unless the one at play names another. vtable +0x180. @ 0x005ABC18
    virtual bool may_get_angry() const { return true; }              // vtable +0x19C. @ 0x005ABB08
    virtual void got_angry() {}                                      // its action has begun. vtable +0x184. @ 0x002E880C
    // How much of its life in this stage is gone, 0 to 1. Only its colors ask. vtable +0x1AC. @ 0x002E8E34
    virtual float life_gone() const;
    virtual bool changes_layer() const { return false; }             // of its arena, and is about to: then its fight pauses. vtable +0x1B0
    virtual void fight_changed();                                    // it began or ended. vtable +0x1B4. @ 0x002E79BC
    virtual float most_life() const;                                 // that it recovers to. vtable +0x1A4. @ 0x002E746C
    virtual bool begins_whole() const { return false; }              // the next one of it, though it isn't dead. In what vtable +0x1A8 has
    virtual bool was_found() const;                                  // vtable +0x1A0. @ 0x005ABB10
    void is_found();                                                 // the blackboard keeps that, and its husk goes out. @ 0x002E7488
    void share_fight(CEntity* other) const;                          // of a boss that is two creatures: the other fights as it does. In 0x0037D42C and 0x003C2E78

 private:
    const CCharClassBossAIComponent& settings() const { return *static_cast<const CCharClassBossAIComponent*>(own()); }
    bool get_angry(float seconds, int32_t stage);                    // whether it did; else it is to, later. `seconds` to pass over in, below 0 the action's own. @ 0x002E6A78
    void still_get_angry();                                          // in 0x002E941C and 0x002E97EC
    void keep_door(const char* name, bool until_death);              // @ 0x002E6C5C
    void colors_begin_again();
    void step_colors(float delta, bool fades);                       // @ 0x002E86D4
    void show_colors(float gone, float seconds, const CEntity& on) const;   // @ 0x005ABCCC
    void step_flash(float delta);
    void show_flash(bool on) const;                                  // @ 0x002E70B0
    void cry();                                                      // or not, by chance. In 0x002E941C
    void look_for_player(float delta);                               // @ 0x002E9034
    bool is_at_end() const;                                          // in 0x002E941C
    void ask_for_fight(bool wanted, bool at_once);                   // @ 0x002E7E78
    void set_fights(bool on);                                        // @ 0x002E6DF4
    void lock_doors(bool at_once);
    void unlock_doors();                                             // those that wait for its death only then
    static void give_her_back();                                     // in 0x002E7B58
    void find_names();                                               // inline at 0x002E98F8 and 0x002E7488
    void forget_life();                                              // it begins whole. In 0x002E9174, 0x002E8810
    void keep_life();                                                // for when she comes back. @ 0x002E88C4
    void recover();                                                  // what it has gained since then. @ 0x002E89BC
};

// The AI of the last boss that came out, or null.
CBossAIComponent* last_boss();

// Of a grown Metroid's numbers in the balance file the one that a hit's harm is multiplied by: by its kinds, and by where it is hit or that Samus holds it. In 0x00312728 and 0x002FC21C
enum class MetroidPart { kCore, kMouth, kHeld };
float metroid_factor(const MetroidFactors& all, uint32_t kinds, MetroidPart part);

// How the player keeps out of the reach of a Metroid on the floor: in a Space Jump's spin for longer than a second, or as a Spider Ball on what is above her for longer than two.
// In 0x005ACB14 and 0x005AEBD8
bool spins_for_long(const CEntity& her);
bool clings_above(const CEntity& her);

// vtable 0x006D1514
class CBossLifeComponent : public CEnemyLifeComponent {
 public:
    static constexpr uint32_t k3dsSize = 0xF4;
    static CClass s_class;   // @ 0x0079091C
    static void declare(Declare<CBossLifeComponent>&) {}             // @ 0x00329DAC
    const CClass* get_class() const override { return &s_class; }
    CBossLifeComponent() = default;                                  // in 0x00329D64
    Passes lets_through(uint32_t, const Collider*) const override { return Passes::kNo; }   // @ 0x00329DA4
};

}  // namespace msr::game
