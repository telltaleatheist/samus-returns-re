// Where a creature goes: its AI gives the order, and this part tells its movement the way in each step. docs/ai.md, "Where it goes".
#pragma once
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <vector>

#include "game/world/actor_class.h"
#include "game/world/component.h"

namespace msr::game {

class CEnemyMovement;
struct LevelPath;

// vtable 0x006DE938
class CCharClassAINavigationComponent : public CCharClassComponent {
 public:
    static constexpr uint32_t k3dsSize = 0x4C;
    static CClass s_class;   // @ 0x0078D58C
    static void declare(Declare<CCharClassAINavigationComponent>& d);   // @ 0x0042F6D0
    const CClass* get_class() const override { return &s_class; }

    // How one that follows a path looks up or down as it goes; the names say by what
    enum class LooksUp : int32_t { kNever, kAsItGoes, kTheOtherWay, kUp, kDown, kHorizontal };

    LooksUp m_looks_up = LooksUp::kNever;            // +0x30
    float m_full_look_up_at = 150.0f;                // +0x34
    float m_most_look_up = 1.0f;                     // +0x38
    float m_reached_at = 25.0f;                      // +0x3C, a point of its path
    float m_looks_ahead = 120.0f;                    // +0x40, on its path
    float m_looks_after_action = 3.0f;               // +0x44, as many times that far when an action let it go that had it move; no name in the file
    float m_way_begins = 0.5f;                       // +0x48, such a share of that far off a way to a path begins; no name in the file
};

// How to follow a path, and which. What isn't given is as its settings say.
struct PathOrder {
    enum class Type : int32_t { kNone, kOnce, kPingPong, kLoop };

    std::optional<const LevelPath*> path;            // +0x2C of the order
    std::optional<Type> type;                        // +0x34
    std::optional<float> reached_at;                 // +0x3C
    std::optional<float> looks_ahead;                // +0x44
    std::optional<float> change_a_second;            // +0x4C, of the share of its speed; 1 when it isn't given
    std::optional<CCharClassAINavigationComponent::LooksUp> looks_up;   // +0x54
    std::optional<float> full_look_up_at;            // +0x5C
    std::optional<float> most_look_up;               // +0x64
    std::optional<Vector3> begins_toward;            // +0x6C, else to the side that it looks to
    std::optional<float> radius_offset;              // +0x7C, how much farther its way to the path keeps off walls than its own size
    std::optional<bool> looks_to_path;               // +0x81, on that way, else to where it goes; true when it isn't given
    std::optional<bool> ignores_collision;           // +0x83, while it is near the line
};

// How to stay within a path, over or under Samus. What isn't given is as said.
struct WithinOrder {
    enum class Along : int32_t { kNone = 0, kAcross = 1, kUpAndDown = 2, kAsItLies = 3 };   // as it lies: the way that the path is longer

    std::optional<const LevelPath*> path;            // +0x2C of the order
    // +0x34 not kept, 5 bytes: a number that nothing found gives
    std::optional<Along> along;                      // +0x3C; as it lies when it isn't given
    std::optional<bool> to_place;                    // +0x41, it goes to the next, not to be level with Samus
    std::optional<Vector3> place;                    // +0x44
};

// How to steer along a path. What isn't given is off or 0, but for what is said.
struct SteerOrder {
    std::optional<float> turns_back_by;              // +0x88, how much harder it brakes to turn back than it speeds up; 1 when it isn't given
    std::optional<float> turns_back_below;           // +0x90, the cosine of the angle from its way to the place
    std::optional<bool> turns_at_once;               // +0x95, back, without braking first
    std::optional<bool> ends;                        // +0x97, at the path's last place; true when it isn't given
    std::optional<bool> keeps_off;                   // +0x99, what its movement's stopping_too says
    std::optional<float> keeps_off_beyond;           // +0x9C, while it is farther than that from the place; the square
    std::optional<float> keeps_off_by;               // +0xA4, how hard, as many times what it speeds up by
    std::optional<bool> keeps_off_others;            // +0xA9
    std::optional<uint16_t> others;                  // +0xAC, the layers of those
    std::optional<float> keeps_off_others_by;        // +0xB0
    std::optional<bool> brakes_before;               // +0xB5, a place that it doesn't head for yet
    std::optional<bool> is_slow_after;               // +0xB7, one that it was sent on from: at half its speed
    std::optional<float> brakes_by;                  // +0xBC, as many times what it speeds up by
    std::optional<float> brakes_within;              // +0xC4, of the place; the square
    std::optional<bool> stops_at_last;               // +0xC9, the path's last place, and doesn't fly on; true when it isn't given
    std::optional<bool> keeps_to_line;               // +0xCB, between two places, from one on that is at a narrow polygon
    std::optional<float> keeps_to_line_by;           // +0xD0, how hard, and as many times faster it may change then; 1 when it isn't given
    std::optional<float> speed_off_line;             // +0xD8, the share of its speed that it has beside the line; 1 when it isn't given
};

// What its AI wants. vtables 0x006E441C, to stand 0x006E4794, to follow a path 0x006E47C4, to stay within one 0x006E4C38, and to steer along one 0x006E4C84
struct NavigationOrder {
    enum class Kind : int32_t { kAny = 0, kStand = 1, kFollowPath = 2, kWithinPath = 3, kSteer = 4, kNone = 5 };

    std::optional<Vector3> look;                     // +0x04
    std::optional<float> how_much;                   // +0x14, of its speed, 0 to 1
    std::optional<std::function<void(CEntity&)>> when_there;   // +0x1C, to call once: at the end of its path, or, for one that stands, when it has come to rest
    Kind kind = Kind::kAny;                          // +0x28
    std::optional<Vector3> place;                    // +0x2C, of one to stand: where
    PathOrder follow;                                // +0x2C, of one to follow a path, or to steer along it
    WithinOrder within;                              // +0x2C, of one to stay within a path
    SteerOrder steer;                                // +0x88, of one to steer
};

// One of the ways to go. @ 0x00326D18
class NavigationMode {
 public:
    using Kind = NavigationOrder::Kind;
    explicit NavigationMode(Kind kind) : m_kind(kind) {}
    virtual ~NavigationMode() = default;

    virtual void begins(Kind /*before*/) {}                          // vtable +0x08. @ 0x006BCD84
    virtual void ends(Kind /*next*/) {}                              // vtable +0x0C. @ 0x006BCD80
    virtual void step(float delta);                                  // vtable +0x10. @ 0x00326CC0
    // All of an order, or only what it says. vtable +0x1C. @ 0x00326BD0
    virtual void take(const NavigationOrder& order, bool all);
    // Whether it may go from one place to another, and as far as it may. vtable +0x20. @ 0x00326CA0
    virtual bool may_go(const Vector3& from, const Vector3& to, Vector3* out) const;

    // An action that had it stay has ended, and moved it this fast. vtable +0x24. @ 0x00326BC8
    virtual void released(const Vector3& /*speed*/) {}

    Kind m_kind;                                     // +0x08
    CEntity* m_entity = nullptr;                     // +0x0C
    Vector3 m_place{0, 0, 0};                        // +0x10, where it goes
    Vector3 m_look{0, 0, 0};                         // +0x1C
    float m_how_much = 0;                            // +0x28
    std::function<void(CEntity&)> m_when_there;      // +0x2C, of the last order that gave one
    const CCharClassAINavigationComponent* m_its = nullptr;   // +0x34
    NavigationOrder m_order;                         // +0x38

 protected:
    void is_there_now();                             // calls that function, once. In 0x003FC430 and 0x00407458
};

// It goes to a place and stays there. vtable 0x006DBF3C. @ 0x003FC5E8
class StandingMode : public NavigationMode {
 public:
    StandingMode() : NavigationMode(Kind::kStand) {}
    void step(float delta) override;                                 // @ 0x003FC430
    void take(const NavigationOrder& order, bool all) override;      // @ 0x003FC194
    bool may_go(const Vector3& from, const Vector3& to, Vector3* out) const override;   // @ 0x003FC2E0

    NavigationOrder m_to_stand;                      // +0x64, of the orders of its own kind
};

// vtable 0x006D6A5C
class CAINavigationComponent : public CComponent {
 public:
    using Kind = NavigationOrder::Kind;
    static constexpr uint32_t k3dsSize = 0x2438;
    static CClass s_class;   // @ 0x0078D500
    static void declare(Declare<CAINavigationComponent>& d);
    const CClass* get_class() const override { return &s_class; }

    CAINavigationComponent() = default;                              // @ 0x003A2070
    void pre_begin_play() override;                                  // @ 0x003A1618
    void renew() override;                                           // @ 0x003A1B80
    void step(float delta) override;                                 // @ 0x003A1C68
    void turned(const Vector3& angles) override;                     // that it looks to that side; in 0x001D7200

    void order(const NavigationOrder& given, bool all);              // @ 0x001E2360
    const NavigationMode* mode() const { return m_mode; }
    const NavigationMode* mode(Kind kind) const;                     // that one, whether it goes by it now or not; null without it

    bool m_has_order = false;                        // +0x2D
    Vector3 m_place{0, 0, 0};                        // +0x30, where it goes
    Vector3 m_way{0, 0, 0};                          // +0x3C, and the way there
    Vector3 m_look{0, 0, 0};                         // +0x48
    float m_how_much = 0;                            // +0x54
    bool m_is_held = false;                          // +0x2401, its action has it stay
    StringId m_joint{""};                            // +0x2404, which that action names: how fast it moves is how the creature goes on. Empty for none
    Vector3 m_joint_at{0, 0, 0};                     // +0x2408, where it was at first
    float m_held_for = 0;                            // +0x2414, seconds since then

 protected:
    void step_modes(float delta);                                    // @ 0x006A9A1C
    NavigationMode* m_mode = nullptr;                // +0x60

 private:
    void change_mode();                                              // to the next, if it has that. @ 0x001A0B54
    void hold();                                                     // whether it is held; in 0x003A1C68

    std::vector<std::unique_ptr<NavigationMode>> m_modes;   // +0x68
    Kind m_next = Kind::kNone;                       // +0x8C
    bool m_is_stepping = false;                      // +0x90, the change waits. +0x91 not kept, 1 byte: always; nothing found sets it
};

// The navigation of a creature, or null.
CAINavigationComponent* navigation_of(const CEntity& entity);

}  // namespace msr::game
