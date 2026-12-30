// The nodes of the behavior tree of Area 10's Metroids, and one that is in no tree. docs/larva.md.
#pragma once
#include <cstdint>

#include "game/behavior/base_condition.h"
#include "game/behavior/behaviors.h"
#include "game/combat/hit.h"
#include "game/math/vector2.h"
#include "game/world/nav_mesh.h"
#include "game/world/scenario.h"

namespace msr::game {

struct NavigationOrder;

// Flies after its target on ways around walls, and the faster the longer that lasts.
// Within 100 it takes hold of her and drains her until a bomb hits it; the others circle over her meanwhile. Left out: that it ends the Spider Boost, and then doesn't heed bombs for a while.
// Not kept: that its movement asks it whether it may do something; it says yes (0x002860FC). vtable 0x006E1C74
class CFollowTargetAction : public CGotoAction {
 public:
    static constexpr uint32_t k3dsSize = 0x1078;
    static CClass s_class;   // @ 0x0077D470
    static void declare(Declare<CFollowTargetAction>& d);            // @ 0x00286108
    const CClass* get_class() const override { return &s_class; }

    CFollowTargetAction() = default;                                 // @ 0x002872FC
    void begin() override;                                           // @ 0x002868FC
    BehaviorStatus run(float delta) override;                        // @ 0x00285B9C
    BehaviorStatus abort() override { return BehaviorStatus::kAborted; }   // @ 0x00285FC0
    void ends(BehaviorStatus how) override;                          // it stands where it is. @ 0x002865D8

    enum class State : uint8_t { kBegins = 1, kFollows = 2, kDrains = 3, kCircles = 4 };   // that: another one drains her

    float m_change_after = 10.0f;                    // +0x18, seconds, to another way; nothing reads it
    String m_joint{""};                              // +0x1C, of her model, that it wants to get hold of; +0x30: its name
    float m_above = 50.0f;                           // +0x34, how far over her it flies to
    float m_above_without_joint = 17.0f;             // +0x38, and so much more when her model has none of that name
    LevelPath m_way;                                 // +0x3C, there; of one line
    float m_speed = 0;                               // +0xF8C, now
    float m_change_a_second = 0;                     // +0xF90, of that
    Vector2 m_goal{0, 0};                            // +0xF94
    State m_state = State::kBegins;                  // +0xF9C
    // +0xFB0 not kept, 4 bytes: the level's polygons
    uint16_t m_own_polygon = NavMesh::kNowhere;      // +0xFB4
    uint16_t m_goal_polygon = NavMesh::kNowhere;     // +0xFB6
    Hit m_hit;                                       // +0xFB8, by which it drains her
    float m_hurts_every = 0.5f;                      // +0x1034, seconds
    float m_since_hurt = 0;                          // +0x1038
    StringId m_damage{"fDamageMetroidDefault"};      // +0x103C, a tunable number's name
    float m_first_speed = 2.5f;                      // +0x1040, times its settings'
    float m_first_change = 7.0f;                     // +0x1044
    float m_speed_now = 0;                           // +0x1048, as long as she is in view it grows
    float m_change_now = 0;                          // +0x104C
    float m_grows_after = 0;                         // +0x1050, seconds
    float m_for = 0;                                 // +0x1054, seconds in view
    float m_speed_draining = 25.0f;                  // +0x1058
    float m_circles_for = 0;                         // +0x105C, seconds
    uint16_t m_keeps_off = 0;                        // +0x1060, the layers of what it keeps off
    bool m_turns_first = false;                      // +0x1064, there a number: it has circled, and comes once its action for turning is over
    float m_heeds_no_bomb = 0;                       // +0x1068, seconds that are left
    float m_ignores_bombs = 1.5f;                    // +0x106C, seconds
    bool m_is_ready = false;                         // +0x1070, it begins at once
    StringId m_is_ready_name{""};                    // +0x1074, a value that says so in its place

 private:
    void set_off();                                  // @ 0x00285124
    void follow(float delta);                        // @ 0x00285A08
    void take_hold();                                // parts of 0x00285B9C
    void begin_to_circle();
    void circle(float delta);
    void drain(float delta);                         // @ 0x002855EC
    void hurt(CEntity& her);                         // @ 0x00285FC8
    void let_go(bool hit);                           // @ 0x00287278
    void go_to(const Vector2& there);                // a new way when one is needed. @ 0x00284D30
    void say_how(NavigationOrder& order) const;      // @ 0x0028547C
    bool find_way_there(const Vector2& from, float radius, bool through_blocks);   // to m_goal
};

// Its target is within the shape of its spawn point, and near, or seen: it was in view for long enough and no wall is between. vtable 0x006E3124
class CCanMetroidAttackCondition : public CBaseCondition {
 public:
    static constexpr uint32_t k3dsSize = 0x24;
    static CClass s_class;   // @ 0x0077F654
    static void declare(Declare<CCanMetroidAttackCondition>& d);     // @ 0x002965EC
    const CClass* get_class() const override { return &s_class; }
    bool holds() const override;                                     // @ 0x00296680

    float m_in_view_for = 1.0f;                      // +0x1C, seconds
    StringId m_in_view_for_name{""};                 // +0x20, a value that says it in its place

 private:
    bool sees_player() const;                        // @ 0x005A5B00
};

// While its target is near it plays "relax", but while it is frozen or stunned, or dies. Goes on for as long as it is let. vtable 0x006E3398
class CForceRelaxWhenTargetIsClose : public CBaseAction {
 public:
    static constexpr uint32_t k3dsSize = 0x18;
    static CClass s_class;   // @ 0x0077E6C0
    static void declare(Declare<CForceRelaxWhenTargetIsClose>&) {}   // @ 0x00297EE8
    const CClass* get_class() const override { return &s_class; }
    BehaviorStatus run(float delta) override;                        // @ 0x00297DE8
    BehaviorStatus abort() override { return BehaviorStatus::kAborted; }   // @ 0x00297EE0
};

// It has chosen an attack. In no tree of the cartridge. vtable 0x006E2BF8
class CHasAttackOrderCondition : public CBaseCondition {
 public:
    static constexpr uint32_t k3dsSize = 0x1C;
    static CClass s_class;   // @ 0x0077EE2C
    static void declare(Declare<CHasAttackOrderCondition>&) {}       // @ 0x00291070
    const CClass* get_class() const override { return &s_class; }
    bool holds() const override;                                     // @ 0x00291074
};

}  // namespace msr::game
