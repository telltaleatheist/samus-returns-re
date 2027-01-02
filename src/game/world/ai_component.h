// The AI part of a creature: what it knows from step to step, and the state that says what it does. docs/ai.md.
#pragma once
#include <cstdint>
#include <optional>

#include "game/base/list.h"
#include "game/base/string.h"
#include "game/base/string_id.h"
#include "game/combat/damage_source.h"
#include "game/combat/hit.h"
#include "game/engine/blackboard.h"
#include "game/math/matrix.h"
#include "game/world/actor_class.h"
#include "game/world/ai_states.h"
#include "game/world/attack.h"
#include "game/world/component.h"
#include "game/world/electric_area.h"
#include "game/world/ground_path.h"

namespace msr {
class NamedValues;
}

namespace msr::game {

class CMovementComponent;
struct Grab;
struct LevelPoint;
struct LevelPath;
struct LevelShape;
struct Touch;

// What becomes of a creature that touches the lightning armor.
enum class ElectrifiedReaction : int32_t { kNone, kPush, kImpact, kLoop, kNoAction, kNoneFromHer, kUnset };

// What a blow of Samus's melee does to a creature or a thing.
enum class Struck : int32_t {
    kNothing = 0,
    kPushed = 1,
    kCrazy = 2,                                      // it was in time against an attack, which throws the creature back
    kImpact = 3,                                     // it is a hit
    kBlocked = 4,
    kCountered = 5,                                  // a boss: its attack is over, and she may take hold of it
};

// One of three, each time another. Every class of the original has names of its own for them.
const StringId& any_flesh_sound();                   // weapons/singleshot_fleshimpact
const StringId& any_shield_sound();                  // weapons/singleshot_shieldimpact. A door's too: 0x005B00E0, its shield's: 0x005BF49C

// Left out: the attacks' presets by name (+0x34). vtable 0x006D5C08
class CCharClassAIComponent : public CCharClassComponent {
 public:
    static CClass s_class;   // @ 0x00783484
    static void declare(Declare<CCharClassAIComponent>& d);   // @ 0x003922FC
    const CClass* get_class() const override { return &s_class; }

    virtual void add_states(AIStateMachine& to, CEntity& creature) const;   // vtable +0x24. @ 0x005BA960
    virtual StringId turn_action(const CEntity& /*own*/) const { return StringId("turn180"); }   // that turns it round. vtable +0x38. @ 0x005BA794
    virtual void add_presets() {}                    // vtable +0x50, the ways in which it may attack. @ 0x004384C4
    virtual void add_attacks() {}                    // vtable +0x54, the settings of its attacks. @ 0x004384C0
    // Of a hit on its creature: whether the AI is asked what it does, and whether it does no harm. Some creatures have their own. vtable +0x30, +0x34. @ 0x005BABA4, 0x005BA7A4
    virtual bool asks_about(const CEntity& /*own*/, const Hit& hit) const { return !(hit.m_kinds & kScrewAttack); }
    virtual bool ignores(const CEntity& /*own*/, const Hit&) const { return false; }

    // How far from its target that creature stays as it goes after it, where neither its attack nor its tree says so. vtable +0x44. @ 0x005BAA30
    virtual void chase_distances(const CEntity& /*own*/, float* least, float* most) const { *least = m_least_chase, *most = m_most_chase; }

    // What a blow does to its creature. vtable +0x3C. @ 0x005BAA44
    virtual Struck struck(const CEntity& /*own*/) const { return Struck::kNothing; }
    // The same when she strikes back at that hit of its: in the original one function, with a null there for any other blow.
    virtual Struck struck_for(const CEntity& own, const Hit& /*hit*/) const { return struck(own); }

    // What becomes of its creature if that hit of its is stopped by the lightning armor; kUnset as kNone. vtable +0x40. @ 0x005BABB4
    virtual ElectrifiedReaction reaction_to_armor(const Hit& /*hit*/) const { return m_electrified_reaction; }

    // The file that a beam's hit is heard as, by the shot's kinds (a DamageSource for each): one that hurts its creature, vtable +0x48, and one that is kept off, +0x4C.
    virtual const StringId& hit_sound(uint32_t /*kinds*/) const { return any_flesh_sound(); }       // @ 0x005BA5E8
    virtual const StringId& shield_sound(uint32_t /*kinds*/) const { return any_shield_sound(); }   // @ 0x005BA7B0

    // The share of its life at which that preset begins; 0 or less: it never does. In the original each preset has its own (a CEnemyPreset's +0x0C, -1; asked at 0x005A41B4).
    virtual float preset_from(int32_t /*preset*/) const { return 0; }

    int32_t m_presets = 0;                           // +0x30, how many

    bool m_leaves_path = true;                       // +0x54, it may go past the ends of the path that it walks along
    float m_past_path = 0;                           // +0x58, how far, where it may not
    float m_short_distance = -1.0f;                  // +0x60
    float m_long_distance = -1.0f;                   // +0x64
    bool m_waits_for_turn = true;                    // +0x68, among those that may attack (attack_turns.h); no name in the file
    bool m_sleeps_out_of_view = true;                // +0x69, until it is in view for the first time
    bool m_same_from_both_sides = false;             // +0x8C, what it plays goes by left and right, whichever way it looks
    StringId m_life{""};                             // +0x90, a tunable number's name
    StringId m_defeated_class{""};                   // +0x94
    bool m_dies_of_spider_boost = true;              // +0x98, a hit of that alone takes all its life; no name in the file
    enum class Follows : uint8_t { kNothing = 0, kGround = 1, kWalls = 2 };   // what it walks along, on a path. On ground its target is as far off as by left and right alone
    Follows m_follows = Follows::kNothing;           // +0x99
    float m_least_chase = 150.0f;                    // +0x9C
    float m_most_chase = 442.0f;                     // +0xA0
    bool m_electric_area = false;                    // +0xA4
    float m_electric_area_most = -1.0f;              // +0xA8
    bool m_uses_target_place = false;                // +0xAC
    bool m_melee_height = false;                     // +0xAD
    bool m_melee_camera = true;                      // +0xAE
    float m_melee_camera_z = 1400.0f;                // +0xB0
    float m_melee_camera_for = -1.0f;                // +0xB4
    float m_counter_camera_z = 1200.0f;              // +0xB8
    StringId m_lock_node{""};                        // +0xBC
    Struck m_struck_frozen = Struck::kImpact;        // +0xC0, what a blow does to it while it is frozen; no name in the file
    bool m_through_blocks = false;                   // +0xC4, its ways go through what blocks fill; no name in the file, and one class turns it on (0x0043F43C)
    StringId m_crazy_end_action{"crazyend"};         // +0xC8
    ElectrifiedReaction m_electrified_reaction = ElectrifiedReaction::kPush;   // +0xCC
    StringId m_electrified_end_action{"electrifiedpushend"};                   // +0xD4
    bool m_hears_all_blocks = false;                 // +0xD8, its path is made anew when any block changes its polygon; no name in the file, and one class turns it on
    StringId m_crazy_node{""};                       // +0xDC
    Vector3 m_crazy_place{0, 0, 0};                  // +0xE0
    Vector3 m_crazy_angles{0, 0, 0};                 // +0xEC
    StringId m_electrified_node{""};                 // +0xF8
    Vector3 m_electrified_place{0, 0, 0};            // +0xFC
    Vector3 m_electrified_angles{0, 0, 0};           // +0x108
    // No names in the file for these two. The autrack turns the second on, and no class that is ported the first.
    bool m_struck_only_ahead = false;                // +0x114, a blow must come from in front of Samus, not from behind her by a little
    bool m_struck_only_ahead_hanging = false;        // +0x115, the same while she hangs
    float m_reaches_hanging = 0;                     // +0x118, so much higher it can reach her while she hangs; no name in the file

 protected:
    // An action with the tag "Allow Crazy" makes the difference, or that it is frozen.
    Struck struck_by_action(const CEntity& own) const;
};

// vtable 0x006DF5B0
class CCharClassBehaviorTreeAIComponent : public CCharClassAIComponent {
 public:
    static constexpr uint32_t k3dsSize = 0x124;
    static CClass s_class;   // @ 0x00783638
    static void declare(Declare<CCharClassBehaviorTreeAIComponent>& d);        // @ 0x00438584
    const CClass* get_class() const override { return &s_class; }

    void add_states(AIStateMachine& to, CEntity& creature) const override;     // @ 0x005C967C

    ~CCharClassBehaviorTreeAIComponent() override;                             // @ 0x00438620
    void after_reading() override;                                             // @ 0x00438520

    bool m_chooses_ahead = false;                    // +0x11C, its state chooses the next attack before the tree asks; no name in the file
    bool m_all_choose = false;                       // +0x11D, when its state begins, all who wait for a turn choose at once; only an Omega asks for it
    StringId m_tree;                                 // +0x120, the file's path
};

// vtable 0x006CC11C
class CAIComponent : public CComponent,        // +0x00
                     public NavListener {      // +0x800, there a second at +0x808: one for what opens, one for what closes
 public:
    static CClass s_class;   // @ 0x0079A674
    static void declare(Declare<CAIComponent>& d);                   // @ 0x00256D28
    const CClass* get_class() const override { return &s_class; }

    CAIComponent() = default;                                        // @ 0x0025C504
    ~CAIComponent() override;                                        // @ 0x0025C898
    void start() override;                                           // @ 0x002557C4
    void pre_begin_play() override;                                  // @ 0x00255B68
    void renew() override;                                           // @ 0x00256560
    void put_away() override;                                        // @ 0x00256BD8
    void begin_play() override;                                      // @ 0x0025C1AC
    void step(float delta) override;                                 // @ 0x0025B630
    void turned_on() override;                                       // @ 0x0025C318
    void turned_off() override;                                      // @ 0x00255894
    // vtable +0x150: a spawn point has made it. Its script hears of it; so do its settings (their vtable +0x28), none of which does anything. @ 0x0025C400
    virtual void came_from_point();

    const CCharClassAIComponent* own() const { return m_own; }

    // What scripts tell it.
    void add_landmark(const char* name, const char* place);          // @ 0x00255A14
    void add_preset_path(float preset, const char* path);            // of the level, for one of its attacks' presets. @ 0x00257A54, 0x00257AFC
    void add_idle_path(const char* path);                            // @ 0x00256898
    void add_value(MemoryStream& given);                             // the name's first letter says of what kind. @ 0x002571C4
    void use_polygons(bool on) { m_uses_polygons = on; }             // @ 0x00259D98
    // Whether it is one still, which a boss alone can be. @ 0x005E3E20, 0x005A079C
    virtual bool shown_placeholder() const { return false; }
    void set_placeholder(bool on);                                   // with the part of its model that marks one. @ 0x005E3E44, 0x00256084

    // Its movement stands on the ground. vtable +0x14C. @ 0x0025BC54
    virtual void on_ground_again() { m49 = m_path_is_old = true; }
    // The path along the ground where it stands, and its movement onto that. Without one the path stays old. vtable +0x10C.
    // Left out: along the edges of polygons for one that keeps to the ground (0x00259DC0), which none asks for. @ 0x002590FC
    virtual void find_path_along_ground();

    // A block closed or opened a polygon of the level's: one that its path goes by, or any for some, makes that path old, and it looks for its ground again. @ 0x002BB3F8
    void polygon_changed(uint16_t number) override;

    // What it stands on: its movement's, or null without one. vtable +0x114. @ 0x005A303C
    virtual const Touch* ground_touch() const;
    // Within the shape that its spawn point has for it, by its place, and with `whole` by its collider; true when there is no shape. @ 0x0025B0FC
    bool is_inside_spawn_shape(const CEntity& who, bool whole) const;
    // Of its spawn point: that shape, or null, and the name of the route on which its path along the ground stays.
    virtual Collider* spawn_shape() const;                           // vtable +0x12C. @ 0x00257B94
    virtual StringId spawn_route() const;                            // vtable +0x110. @ 0x005A0A68

    virtual bool may_hurt() const { return true; }                   // vtable +0x144, who touches it. @ 0x005A3050

    // Its creature is hit; what isn't kNothing is the hit's answer. Here it wakes. vtable +0x9C. @ 0x0025BC1C
    virtual HitResult met_hit(Hit& hit);
    // And was hurt by it. vtable +0xA4. Left out: that its state hears of it (the state's vtable +0x48), which does nothing in any that is ported. @ 0x0025BBA0
    virtual void was_hurt(const Hit& /*hit*/) { m_since_hurt = 0; }

    // Its creature shows for so long that it was hurt; false: not in a way of its own. vtable +0x160; a boss has its own. @ 0x00255EF4
    virtual bool flashes(float /*seconds*/) { return false; }

    // The Beam Burst did, or was kept off by its shield, and it lives. vtable +0x148. @ 0x00259564, 0x002E8D1C
    virtual void met_beam_burst(const Hit& /*hit*/, bool /*kept_off*/) {}

    // Its creature did: what is seen of its being crazy ends. vtable +0x118. @ 0x0025B5A8
    virtual void died(const Hit& hit);
    void show_crazy();                                               // @ 0x00255EFC

    // What its action sets off, of which its state hears. But at 7 its attack goes on with another action, "Action" from "Frame" on, if it may follow (may_follow);
    // and at 25 a script's "CallbackName" is called while its state is of the class "AIState". vtable +0x74. @ 0x00258084
    virtual void happened(int16_t kind, NamedValues* arguments);
    virtual bool may_attack() const { return m1A0; }                 // vtable +0x88. @ 0x002560C8
    virtual void attack_begun(const CAttack& /*attack*/) {}          // vtable +0xAC. @ 0x00255EA8
    virtual void attack_ended(const CAttack* /*attack*/) { m810 = 0; }   // vtable +0xB0. @ 0x00255AB8
    virtual void movement_changed() {}                               // its movement is in another state. vtable +0x154. @ 0x002594E8
    virtual float speed_factor() const { return m_speed_factor; }    // of its settings' speed. vtable +0x8C. @ 0x005A1AD0
    virtual bool may_change_path() const { return true; }            // for a better one. vtable +0x108. @ 0x005A057C
    virtual void has_hurt(CEntity& who, const Hit& hit);             // someone, by its attack; until its next step. vtable +0xC4. @ 0x00256BA8
    virtual void took_life(float /*much*/, CEntity& /*of*/, const Hit& /*hit*/) {}   // its touch hurt them. A function that it gives its attack part there
    virtual bool can_be_blocked() const { return true; }             // its attack, by a blow. vtable +0xA8. @ 0x005A0A20
    // It is thrown back by a blow in time, or pushed by another one: then its action is "crazypush", soon after the last push "pushshort", or "push", with "left" or
    // "right" before the name when there is one for that side. vtable +0xE0, +0xE4. One that flies may be brought to her height.
    // @ 0x00255ACC, 0x00255E28
    virtual void thrown_back(CEntity& by, uint32_t blow);
    virtual void pushed(CEntity& by) { if (push(by)) m2C8 = 0, go_to_height_of(by); }
    const char* side_away_from(const Vector2& toward) const;         // "left" or "right"; for one on walls as it stands there. @ 0x005A0584
    // It is thrown from who struck it, if it isn't frozen: its action is "impact", with "left" or "right" before the name when there is one for that side; without, it flies off
    // from one who came toward it. In 0x002560EC
    void struck_away(CEntity& by);
    void go_to_height_of(const CEntity& her);                        // @ 0x00258418
    // What the Lightning Armor of the player does to it as it touches her: it is pushed (vtable +0xF0), thrown away (+0xF4), or shocked, for some seconds (+0xF8); and hurt.
    // `touch`: of its collider, or none. @ 0x0025803C, 0x002560D4, 0x00255CE8
    virtual void armor_pushes(CEntity& by, float seconds, float damage, const Touch& touch) { push(by), shocked(by, seconds, damage, touch); }
    virtual void armor_throws(CEntity& by);
    virtual void shocked(CEntity& by, float seconds, float damage, const Touch& touch);
    virtual void push_begins(CEntity& /*by*/) {}                     // before its action for being pushed does. vtable +0xFC. @ 0x00256080
    virtual void struck(CEntity& by) { struck_away(by), m2CC = 0; }   // a blow that hits it. vtable +0xE8. @ 0x00255E08
    virtual void blocked(CEntity& /*by*/) { m2CC = 0; }              // a blow, by its creature. vtable +0xEC. @ 0x002584D4
    virtual void countered(CEntity& /*by*/) {}                       // a blow ended its attack. vtable +0x13C. @ 0x00255AC8
    // Samus pulls at it with the Grapple Beam: how far across she is to go in so many seconds, that she doesn't stand in its way. vtable +0x128. @ 0x0025B5A4
    virtual void push_away(float /*seconds*/, const CEntity& /*her*/, float& /*across*/) const {}
    // Whether the player may take hold of it in that way, once it is countered. vtable +0xD4. @ 0x005A2B70
    virtual bool may_be_held(const Grab& /*kind*/, const CEntity& /*by*/) const { return false; }
    // And by that shot of hers, asked only of one that may. vtable +0xD0; there it is told what may_be_held is too, and says no when that does. @ 0x005A3058
    virtual bool may_be_held_by(const Hit& /*hit*/) const { return true; }
    void enable(bool on) override;                                   // while the player holds one, some of them can't be turned off. @ 0x002594F0
    // The player has hold of it from now on, or no more, or it of her. vtable +0xD8, +0xDC. @ 0x00255AC4, 0x0025C3FC
    virtual void hold_begins() {}
    virtual void hold_ends() {}
    virtual void met(const Touch& touch) const;                      // its movement did. vtable +0xC0. @ 0x00258400
    void met_wall(const Touch& touch) const;                         // what stops it from the side. vtable +0xBC. @ 0x00259568

    CAttack* attack_named(const String& name) const;                 // of its own, or null. @ 0x005A3F74
    // Puts those of its attacks in asked.m_may that may begin now, with that preset. Whether there is one. vtable +0x120. @ 0x00257BE4
    virtual bool find_attacks(AttackAsked& asked, int32_t preset) const;
    // Puts first the one that comes next, by chance; by_distance: then those last whose distance is wrong. vtable +0x124.
    // An Omega's own prefers one attack to others (omega_ai.h). @ 0x00258794
    virtual void order_attacks(AttackAsked& asked, int32_t preset, bool by_distance) const;
    // Another order: by chance alone, without one that was each of its last `in_a_row`; and first one that isn't among so many of the last ones as its settings say, or else `left_out`. @ 0x005A1DA8
    void order_varied(AttackAsked& asked, int32_t preset, uint32_t in_a_row, uint32_t left_out) const;
    CAttack* choose_attack(AttackAsked& asked, bool by_distance) const;   // of those that may begin; null without one. @ 0x00256CC4
    // The attack that it chose isn't to come any more: it is given up, or it was at play and is over. vtable +0x98. @ 0x00256B58
    virtual void let_attack_go(bool given_up = true);
    bool keeps_attack() const;                                       // or is it let go when none is at play. @ 0x0017FEA4
    // Counts how long it waits for the attack that it chose, and after that one's m_abuse_time chooses again. @ 0x00256930, and 0x00259B00 for the other
    void wait_for_attack(float delta);
    // It chooses an attack to come if it has none and none is at play. Whether it did. @ 0x0015CBC8
    bool choose_ahead();
    float rank(float distance) const;                                // among those that wait for a turn: the least goes first. @ 0x0017FF20
    float distance_for_attacks(const CEntity& target) const;         // how far off it is. In 0x00283610, 0x00371BEC
    void remember(const CAttack& attack);                            // it is over; the last ten are kept. @ 0x0025794C

    // Its movement turns it round. vtable +0x158. @ 0x0025B61C
    void turned_round() { ++m810; }
    // Whether an attack goes on with another action, as an event of its own says: by chance, the preset, how far off and how high its target is, whether that can be hurt, and how near the path's end is. @ 0x005A2448
    bool may_follow(NamedValues& says) const;

    // One of its preset's paths: of those that its target is over or under the one whose middle is nearest to it, else the one with the nearest middle, else any.
    // Null without one. @ 0x005A22F8
    const LevelPath* choose_path() const;
    const LevelPath* choose_of(const List<String>& names) const;     // the same of any paths. @ 0x005A0984
    const LevelPath* choose_idle_path() const;                       // any of those; null without one. In 0x005A54CC
    // Where its path along the ground ends to that side; none for one that doesn't walk along the ground, or without a path. @ 0x005A04F4, 0x005A0714
    std::optional<float> path_end(bool to_left) const;
    const LevelPoint* landmark(const String& name) const;            // the level's point that a script gave it by that name, or else of that name. @ 0x005A0384
    const LevelPath* path_in_front() const;                          // the one whose middle is nearest, on the side that it looks to. @ 0x005A51CC
    bool target_is_over(const LevelPath& path) const;                // or under it; false for a path of several lines. @ 0x005A0424

    // How far its target is along its path, below 0 behind it, whichever way is shorter; `only_ahead`: only that way. The greatest number when that doesn't get there, or when it isn't within reach,
    // but for `unreached_too`. vtable +0xC8, +0xCC. @ 0x005A23B8, 0x005A1714
    virtual float path_distance(bool only_ahead, bool unreached_too) const;
    float path_distance_to(const Vector2& there, bool only_ahead, bool unreached_too) const;   // the second alone, to any place
    // The same to its target's feet or its top, whichever is nearer: of creatures on walls. @ 0x005B6750, 0x005B7170
    float path_distance_to_feet_or_top(bool only_ahead, bool unreached_too) const;
    Vector3 looks_along(const CMovementComponent& movement) const;   // on walls the way that it stands; the movement's own, vtable +0xD8. @ 0x005A8FDC, and a CSideEnemyMovement's
    void limit_path(float after, float before);      // how long its path is at most, which is made anew. @ 0x002590C4
    virtual bool sees(Sight how, const SightLine& line = {}) const;  // its target. vtable +0x11C. @ 0x005A39D4
    virtual void thawed() {}                         // vtable +0x138. @ 0x0025C1A4

    // The seconds it stays electrified from now on, 0 for none. @ 0x002592F8
    void electrify(float seconds);

    // The next preset, once it has as little life left as that asks for. Whether it did. A preset could have it
    // forget its last attacks (its +0x10, 0x005A4110), and none does. @ 0x00257F68, inline at 0x0025B630, 0x002570F0
    bool next_preset();

    void begin_preset(int32_t which);                // that one, if there is one, whatever life is left. @ 0x00256C50

    // The values that its behavior tree works with are in this section.
    static uint32_t section();                                       // 0x00718D20

    struct Landmark {
        String name;                                 // +0x00
        String place;                                // +0x14
    };

    // vtable +0x14 keeps them. @ 0x0025C2B4
    void take_settings(CCharClassComponent* settings, bool its_own) override;

    virtual const List<String>& paths_of_preset() const;             // vtable +0x100. @ 0x005A0AB8
    virtual const List<String>& idle_paths() const { return m_idle_paths; }   // vtable +0x104

    // Whether there is a target, and whether it could be reached; for one that goes along the ground, whether it is above a line of its path, and
    // no higher than the two are tall, with that line's number. For one that goes along walls the nearest line counts, and there the target must be in front of it, not past the path's ends.
    // vtable +0x168. @ 0x00259580
    virtual void look_for_target(bool* reached, bool* there, int32_t* on_side);

 protected:
    static bool is_level_path(const char* name);
    virtual void preset_changed() {}                                 // vtable +0x94
    virtual void ignored_changed() {}                                // vtable +0x164. @ 0x00256D24

 private:
    bool push(CEntity& by);                                          // whether it had an action for it. @ 0x0025BC64
    int32_t nearest_path(const List<String>& names) const;           // -1 for none. @ 0x005A1AFC

 public:
    bool m_placeholder = true;                       // +0x2D
    bool m_reached = false;                          // +0x2E, its target
    float m_reached_for = 0;                         // +0x30, seconds
    float m_unreached_for = 0;                       // +0x34
    bool m_target_there = false;                     // +0x38
    int32_t m_target_side = -1;                      // +0x3C, of the path, that the target is nearest to
    float m_there_for = 0;                           // +0x40
    float m_not_there_for = 0;                       // +0x44
    bool m_was_impacted = false;                     // +0x48, since its last step
    bool m49 = false;                                // +0x49, m1B4 does
    GroundPath m_path;                               // +0x4C, that it walks along
    float m198 = 0;                                  // +0x198, seconds since it was taken into use
    bool m1A0 = true;                                // +0x1A0
    float m1A4 = 0;                                  // +0x1A4, seconds left
    float m_since_hurt = -1.0f;                      // +0x1A8, seconds since a hit hurt it, below 0 while none did, as the next
    float m_since_impact = -1.0f;                    // +0x1AC, since a hit, whatever it did
    float m_before_impact = -1.0f;                   // +0x1B0, that before the last hit
    float m1B4 = -1.0f;                              // +0x1B4
    float m1B8 = -1.0f;                              // +0x1B8
    AIStateMachine* m_states = nullptr;              // +0x1BC, its own
    int32_t m_preset = 0;                            // +0x1C0, of the attack it is at
    CAttack* m_chosen = nullptr;                     // +0x1C4, the attack that is to come next
    bool m_is_other = false;                         // +0x1C8, that one came in place of another that it waited for too long
    float m_waited = 0;                              // +0x1CC, seconds since it chose, the time at play included; taken back only by a step that finds none chosen
    // +0x1D0 not kept, 1 byte: whether that one began, which nothing found reads
    float m1D4 = 0;                                  // +0x1D4, seconds left in which its rank is multiplied by the next; nothing ported sets it
    float m1D8 = 0;                                  // +0x1D8
    List<AttackDone> m_done;                         // +0x1DC, its last ten attacks, there the last first, here the last at the end
    bool m_may_sleep = false;                        // +0x21C, until its first step
    bool m_ignored = false;                          // +0x21D, it does nothing
    bool m_ignored_for_time = false;                 // +0x21E
    float m_ignored_for = 0;                         // +0x220, seconds left
    bool m_tells_point = true;                       // +0x224, of its death
    float m228 = 0;                                  // +0x228
    Vector3 m_began_at{0, 0, 0};                     // +0x22C
    Blackboard m_values;                             // +0x238
    float m_most_after = -1.0f;                      // +0x2B8, how long its path is at most, as GroundAsked has it
    float m_most_before = -1.0f;                     // +0x2BC
    bool m_path_is_limited = false;                  // +0x2C0, by its tree
    float m2C4 = -1.0f;                              // +0x2C4, seconds since a blow threw it back, as m_since_hurt
    float m2C8 = -1.0f;                              // +0x2C8, since one pushed it
    float m2CC = -1.0f;                              // +0x2CC
    float m_since_electrified = -1.0f;               // +0x2D0
    float m_electrified_for = -1.0f;                 // +0x2D4, seconds left, none at first
    List<List<String>> m_preset_paths;               // +0x2D8, for each preset names of paths; the original has room for 3 presets with 8 names each
    List<String> m_idle_paths;                       // +0x4C8, for 8 names
    List<Landmark> m_landmarks;                      // +0x56C, a list with a fixed room in the original
    float m_speed_factor = 1.0f;                     // +0x7F0, that its tree asks for
    float m_on_screen_for = 0;                       // +0x7F4
    float m_off_screen_for = 0;                      // +0x7F8
    bool m_uses_polygons = false;                    // +0x7FC
    int32_t m810 = 0;                                // +0x810, how often it turned round
    const CCharClassAIComponent* m_own = nullptr;    // +0x814
    List<CAttack*> m_attacks;                        // +0x818, a list with a fixed room in the original; each is its class's own
    StringId m_forced_attack{""};                    // +0x8B8
    int32_t m_forced_preset = 0;                     // +0x8BC
    bool m8C0 = false;                               // +0x8C0, only within a step
    bool m_no_attacks = false;                       // +0x8C1
    float m8C4 = 0;                                  // +0x8C4, seconds left
    bool m8C8 = false;                               // +0x8C8, it is after its target
    float m8CC = -1.0f;                              // +0x8CC, seconds since that ended
    bool m_path_is_old = false;                      // +0x880, it is made anew at the next step
    bool m_keeps_path = false;                       // +0x881, or not: a glowfly says so as it lands
    bool m_uses_electric_ground = false;             // ours alone: its settings may go before it does
    ElectricArea m_electric;                         // +0x884, for a creature that electrifies its path
    uint32_t m_thrown_by = 0;                        // +0x8D0, the last blow that threw it back, as CAbilityComponent::m_blow
    bool m_shows_crazy = false;                      // +0x8D4, its effect is there
};

// vtable 0x006D9178
class CBehaviorTreeAIComponent : public CAIComponent {
 public:
    static CClass s_class;   // @ 0x0077C6D0
    static void declare(Declare<CBehaviorTreeAIComponent>& d);
    const CClass* get_class() const override { return &s_class; }
    void came_from_point() override { CAIComponent::came_from_point(), take_values_of_tree(); }   // @ 0x005C9614

 protected:
    void take_values_of_tree();                                      // its values are those of its tree's file. In 0x005C9614
};

// Whom it is after: the player, for one that isn't the player. Left out: another that its own part for it names (+0x198). @ 0x0019E80C
CEntity* target_of(const CEntity& entity);
const LevelPath* level_path(const char* name);       // of the level that is loaded, or null. @ 0x0059D734
const LevelShape* level_shape(const char* name);     // the same. @ 0x0059DA4C

}  // namespace msr::game
