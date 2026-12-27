// The nodes of behavior trees of what flies along a path of its level, as the drivels do: it stays over or under Samus, or flees to the path's far end. docs/ai.md.
#pragma once
#include "game/behavior/behaviors.h"
#include "game/world/enemy_movement.h"

namespace msr::game {

// So much faster than its settings say, until something says otherwise. vtable 0x006E1F98
class CSpeedModifierAction : public CBaseAction {
 public:
    static constexpr uint32_t k3dsSize = 0x1C;
    static CClass s_class;   // @ 0x0077DA50
    static void declare(Declare<CSpeedModifierAction>& d);           // @ 0x0028A9B4
    const CClass* get_class() const override { return &s_class; }
    void begin() override;                                           // @ 0x0028AA08
    BehaviorStatus run(float) override { return BehaviorStatus::kSuccess; }   // @ 0x0028A9A4
    BehaviorStatus abort() override { return BehaviorStatus::kAborted; }      // @ 0x0028A9AC

    float m_speed = 1.0f;                            // +0x18, times its settings'
};

// It turns to Samus, the more the farther off she is, by the angles and the speeds that its settings have for how it moves. vtable 0x006E143C
class CRotateToPlayer : public CBaseAction {
 public:
    static constexpr uint32_t k3dsSize = 0x24;
    static CClass s_class;   // @ 0x0077DE98
    static void declare(Declare<CRotateToPlayer>& d);                // @ 0x0027D22C
    const CClass* get_class() const override { return &s_class; }
    BehaviorStatus run(float delta) override;                        // @ 0x0027D070, 0x0027D284
    BehaviorStatus abort() override { return BehaviorStatus::kAborted; }   // @ 0x0027D224

    bool m_goes_on = true;                           // +0x18
    // +0x1C not kept, 4 bytes: nothing found uses it. +0x20 not kept, 4 bytes: its movement's settings
};

// Its target is over or under its path, with nothing of the level between. vtable 0x006E3284
class CIsTargetUnderPathCondition : public CBaseCondition {
 public:
    static constexpr uint32_t k3dsSize = 0x2C;
    static CClass s_class;   // @ 0x007808E0
    static void declare(Declare<CIsTargetUnderPathCondition>& d);    // @ 0x002971EC
    const CClass* get_class() const override { return &s_class; }
    bool holds() const override;                                     // @ 0x00297364

    enum class Side : int32_t { kNone = 0, kBelow = 1, kAbove = 2, kBoth = 3 };

    Side m_side = Side::kBelow;                      // +0x1C, of the path, by its lowest or its highest place: where the target must be
    bool m_on_screen = false;                        // +0x20, the place of the path that is over it must be
    float m_wider = 0;                               // +0x24, the path counts as so much longer to both sides
    float m_higher = 0;                              // +0x28, and up and down

 private:
    bool sees_from(float x, float y) const;          // its target. @ 0x00297714
};

// To the end of its path that is farther from Samus. Fails when something stops it. vtable 0x006E38AC
class CGotoFarthestPathSideFromPlayer : public CGotoAction,   // +0x00
                                        public StepListener { // +0x4C, there three words: itself and its function
 public:
    static constexpr uint32_t k3dsSize = 0x5C;
    static CClass s_class;   // @ 0x0077D688
    static void declare(Declare<CGotoFarthestPathSideFromPlayer>& d);   // @ 0x0029A418
    const CClass* get_class() const override { return &s_class; }
    CGotoFarthestPathSideFromPlayer() = default;                     // @ 0x0029AAC8
    ~CGotoFarthestPathSideFromPlayer() override { listen_to(nullptr); }
    void begin() override;                                           // @ 0x0029A740
    BehaviorStatus run(float delta) override;                        // @ 0x0029A1EC
    BehaviorStatus abort() override { return BehaviorStatus::kAborted; }   // @ 0x0029A3F8
    void ends(BehaviorStatus how) override;                          // it stands. @ 0x0029A5F8
    void stepped(How how) override { if (how == How::kStopped) m_stopped = true; }   // @ 0x0029A400

    bool m_looks = true;                             // +0x18
    float m_there_within = 10.0f;                    // +0x1C; the file's usual one is 25
    Vector3 m_offset{0, 0, 0};                       // +0x20
    StringId m_offset_name{""};                      // +0x2C, a value's that is added
    bool m_looks_to_player = false;                  // +0x30, not where it goes
    float m_speed = 1.0f;                            // +0x34, a share of it
    StringId m_speed_name{""};                       // +0x38, a value's that is used instead
    Vector3 m_goal{0, 0, 0};                         // +0x3C
    bool m_stopped = false;                          // +0x48
    ObjectRef m_moves;                               // +0x58, the movement that tells it

 private:
    void listen_to(CEnemyMovement* moves);
};

// Along a path of its preset, to stay over or under Samus, faster and faster. It changes to a better path as CFollowPathAction does. vtable 0x006E1C20
// Not kept: that its movement asks it whether it may do something (+0x6C, 12 bytes, and +0x78); it says yes (0x002842C0).
class CFollowInPathAction : public CGotoAction {
 public:
    static constexpr uint32_t k3dsSize = 0x7C;
    static CClass s_class;   // @ 0x0077D358
    static void declare(Declare<CFollowInPathAction>& d);            // @ 0x002842CC
    const CClass* get_class() const override { return &s_class; }
    void begin() override;                                           // @ 0x0028484C
    BehaviorStatus run(float delta) override;                        // @ 0x00283BF4
    // It may go on alone, to where Samus was last over its path, while both it and she are far from there. @ 0x00283F4C
    BehaviorStatus abort() override;
    void ends(BehaviorStatus how) override;                          // it stands. @ 0x002845AC

    using Along = WithinOrder::Along;

    float m_change_after = 10.0f;                    // +0x18, seconds, to another of its paths
    String m_type{"Loop"};                           // +0x1C, which nothing found reads
    float m_speed = 1.0f;                            // +0x30, times its settings'
    StringId m_action{""};                           // +0x34, that it begins with
    bool m_goes_to_last = false;                     // +0x38, when it is stopped
    // +0x3C not kept, 4 bytes: the number of the next. +0x44 not kept, 4 bytes: of its preset
    const LevelPath* m_path = nullptr;               // +0x40
    float m_time = 0;                                // +0x48, seconds on that path
    float m_share = 0;                               // +0x4C, of its speed
    float m_brakes_at = -1.0f;                       // +0x50, that near to being level with her; below 0: it doesn't
    float m_by_brake = 0;                            // +0x54, 1 over that
    bool m_across = false;                           // +0x58, its path goes by left and right rather than up and down
    Along m_along = Along::kAcross;                  // +0x5C
    Vector3 m_goal{0, 0, 0};                         // +0x60, level with her

 private:
    void aim();                                      // m_goal; in 0x0028484C and 0x00283BF4
    float to_goal(const Vector3& from) const;        // by left and right, or by height; in 0x00283BF4 and 0x00283F4C
    void take(const LevelPath& path);                // finds m_across. @ 0x00284534
    bool target_is_over() const;                     // between the ends of the path that its AI would choose, by left and right. @ 0x0028417C
};

}  // namespace msr::game
