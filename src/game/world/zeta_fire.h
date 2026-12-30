// The attacks with fire of the third form of a Metroid, and how its balls of fire fly. docs/zeta.md, "Its fire".
#pragma once
#include <cstdint>
#include <vector>

#include "game/base/handle.h"
#include "game/world/animation_component.h"
#include "game/world/init_selector_attack.h"
#include "game/world/item_life.h"
#include "game/world/projectile_movement.h"
#include "game/world/zeta_attacks.h"

namespace msr::game {

// Who is told as actions end, by one animation part at a time: `last` is the one that did so far. Null: by none.
void tell_from(CAnimationComponent* animation, ObjectRef& last, ActionEndListener& who);

// vtable 0x006DE480
class CCharClassZetaFireBallMovement : public CCharClassProjectileMovement {
 public:
    static constexpr uint32_t k3dsSize = 0x78;
    static CClass s_class;   // @ 0x00794568
    static void declare(Declare<CCharClassZetaFireBallMovement>& d);   // @ 0x0042CF78
    const CClass* get_class() const override { return &s_class; }

    CCharClassZetaFireBallMovement() = default;                      // @ 0x0042CFD8

    enum class Kind : int32_t { kNone, kNormal, kBouncing };
    Kind m_kind = Kind::kNormal;                     // +0x74. @ 0x005E7F38, 0x005E7F64
};

// vtable 0x006D68F4. A plain one ends at whatever it meets; one that bounces is thrown back by walls, and flies on through whom it hurts.
class CZetaFireBallMovement : public CProjectileMovement {
 public:
    static constexpr uint32_t k3dsSize = 0x34C;
    static CClass s_class;   // @ 0x007945E8
    static void declare(Declare<CZetaFireBallMovement>&) {}          // @ 0x003A0FC8
    const CClass* get_class() const override { return &s_class; }

    CZetaFireBallMovement() = default;                               // @ 0x003A12A4
    void start() override;                                           // @ 0x003A0CC4
    void pre_begin_play() override;                                  // it decides from now on what a hit does to it. @ 0x003A0D34
    void begin_play() override;                                      // @ 0x003A126C
    void renew() override;                                           // @ 0x003A0EA4
    void take_step(float delta) override;                            // @ 0x003A0E6C
    bool hit_entity(const Touch& touch, CEntity& whom) override;     // @ 0x003A0ECC
    bool hit_wall(const Touch& touch) override;                      // @ 0x003A0FCC
    bool breaks(Hit& hit);                                           // what is left of its life says it. @ 0x003A0D90

    // +0x334 not kept, 4 bytes: 50, how far a push goes that nothing gives it
    float m_shows_again = 0;                         // +0x348, seconds until a hit of its own is seen again

 private:
    CCharClassZetaFireBallMovement::Kind kind() const;
    // In the original its life part keeps the object and the function.
    struct Rule : BreakRule {
        CZetaFireBallMovement* its;
        explicit Rule(CZetaFireBallMovement* its) : its(its) {}
        bool breaks(Hit& hit) override { return its->breaks(hit); }
    };
    Rule m_rule{this};                               // ours alone: what its life part asks
};

// Balls of fire, one after the other, to where she will be: on the floor, a wall or the ceiling, each with actions of its own. In the original part of the two attacks that burst. @ 0x0042DDD8
class ZetaBurst : public ActionEndListener {
 public:
    static constexpr uint32_t k3dsSize = 0x2E0;
    static constexpr uint32_t kSteps = 20;           // of hers that it looks back on
    static constexpr int32_t kBalls = 3;

    ~ZetaBurst() override { listen_to(nullptr); }                    // @ 0x0042DE58
    void begin(CEntity& own);                                        // @ 0x0042DBF8
    void step(const CEntity& own);                                   // it watches her. @ 0x0042DA0C
    void shoot(CEntity& own);                                        // @ 0x0042D64C
    void end() { listen_to(nullptr); }                               // @ 0x0042D99C
    bool action_ended(const Action& ended) override;                 // @ 0x0042D3E0
    static StringId first_action(const CEntity& own);                // where it is. In 0x005C7CCC

    // Where to, if she is there and not behind it.
    struct Aim {
        static constexpr uint32_t k3dsSize = 0x1C;
        bool m_is_there = false;                     // +0x00
        Vector3 m_at{0, 0, 0};                       // +0x04
        Vector3 m_way{0, 0, 0};                      // +0x10
    };
    Aim aim(CEntity& own) const;                               // @ 0x005C7D14

    CEntity* m_own = nullptr;                        // +0x00, there the attack
    // +0x04 not kept, 4 bytes: that it aims ahead of her, which it always does
    int32_t m_left = 0;                              // +0x08, balls
    Aim m_aim;                                       // +0x0C
    // +0x28 not kept, 4 bytes: that it is about to shoot, which nothing found reads
    // +0x2C not kept, 8 bytes: whether the next is known, and when it was
    Vector3 m_last_place{0, 0, 0};                   // +0x34, hers
    // +0x40 not kept, 12 bytes: her speed there
    std::vector<Vector3> m_speeds;                   // +0x4C, hers, the last at the end; there with the time and the place of each
    ObjectRef m_listened;                            // +0x2DC, the animation part that tells it; there the end of a listener at +0x2D0

 private:
    void listen_to(CAnimationComponent* animation);
};

// vtable 0x006DF26C
class CCharClassZetaBouncingFireAttack : public CCharClassZetaAttack {
 public:
    static constexpr uint32_t k3dsSize = 0x90;
    static CClass s_class;   // @ 0x0078C318
    static void declare(Declare<CCharClassZetaBouncingFireAttack>&) {}   // @ 0x004333F0
    const CClass* get_class() const override { return &s_class; }

    CCharClassZetaBouncingFireAttack() = default;                    // @ 0x004333F4
};

// vtable 0x006DDBFC
class CCharClassZetaCloseFireAttack : public CCharClassZetaAttack {
 public:
    static constexpr uint32_t k3dsSize = 0x90;
    static CClass s_class;   // @ 0x0078C3A4
    static void declare(Declare<CCharClassZetaCloseFireAttack>&) {}  // @ 0x0041F3B0
    const CClass* get_class() const override { return &s_class; }

    CCharClassZetaCloseFireAttack() = default;                       // @ 0x0041F3B4
};

// vtable 0x006DC4B8
class CCharClassZetaFireArcAttack : public CCharClassZetaAttack {
 public:
    static constexpr uint32_t k3dsSize = 0x90;
    static CClass s_class;   // @ 0x0078C430
    static void declare(Declare<CCharClassZetaFireArcAttack>&) {}    // @ 0x00401C00
    const CClass* get_class() const override { return &s_class; }

    CCharClassZetaFireArcAttack() = default;                         // @ 0x00401C04
};

// vtable 0x006DFEB8
class CCharClassZetaGroundFireBurstAttack : public CCharClassInitSelectorAttack {
 public:
    static constexpr uint32_t k3dsSize = 0xB0;
    static CClass s_class;   // @ 0x0078C4BC
    static void declare(Declare<CCharClassZetaGroundFireBurstAttack>&) {}   // @ 0x00444B3C
    const CClass* get_class() const override { return &s_class; }

    CCharClassZetaGroundFireBurstAttack() = default;                 // @ 0x00444B40

    uint32_t m_surfaces = 0;                         // +0xAC, as CCharClassZetaAttack::m_surfaces
};

// vtable 0x006DDC24
class CCharClassZetaFireBurstAttack : public CCharClassZetaAttack {
 public:
    static constexpr uint32_t k3dsSize = 0x90;
    static CClass s_class;   // @ 0x0078C5D4
    static void declare(Declare<CCharClassZetaFireBurstAttack>&) {}  // @ 0x0041F42C
    const CClass* get_class() const override { return &s_class; }

    CCharClassZetaFireBurstAttack() { m_on_screen = false; }         // @ 0x0041F430
};

// Slow balls that bounce through the arena, from the ceiling; after that it hangs there exhausted, and the Grapple Beam can take hold of it. vtable 0x006D8CD4
class CZetaBouncingFireAttack : public CZetaAttack,          // +0x00
                                public ActionEndListener {   // +0x18
 public:
    static constexpr uint32_t k3dsSize = 0x30;
    static CClass s_class;   // @ 0x0078C804
    static void declare(Declare<CZetaBouncingFireAttack>&) {}        // @ 0x003BDB00
    const CClass* get_class() const override { return &s_class; }

    CZetaBouncingFireAttack() = default;                             // @ 0x003BE0E0
    ~CZetaBouncingFireAttack() override { listen_to(nullptr); }      // @ 0x003BE190
    void begins() override;                                          // @ 0x003BDF20
    void step(float delta) override;                                 // @ 0x003BDE90
    void ends() override;                                            // @ 0x003BDDD4
    void event_142() override;                                       // a ball. @ 0x003BDBB4
    bool may_be_chosen(const AttackAsked& asked, int32_t preset) const override;   // @ 0x005BD824
    StringId action(CEntity&) const override { return StringId("attackbouncingfire"); }   // @ 0x005BD8D0
    bool action_ended(const Action& ended) override;                 // @ 0x003BDB04

    // +0x14 not kept, 4 bytes: its settings once more (0x003BE0A8)
    ObjectRef m_listened;                            // +0x24, there the end of the listener
    float m_exhausted_for = 0;                       // +0x28, seconds left
    int32_t m_ball = 0;                              // +0x2C, that comes next

 private:
    void listen_to(CAnimationComponent* animation);
};

// Fire from its mouth, near by. vtable 0x006D5664
class CZetaCloseFireAttack : public CZetaAttack {
 public:
    static constexpr uint32_t k3dsSize = 0x18;
    static CClass s_class;   // @ 0x0078C890
    static void declare(Declare<CZetaCloseFireAttack>&) {}           // @ 0x0038C1BC
    const CClass* get_class() const override { return &s_class; }

    CZetaCloseFireAttack() = default;                                // @ 0x0038C1F8
    bool may_be_chosen(const AttackAsked& asked, int32_t preset) const override;   // with room for it. @ 0x005B9328
    // +0x14 not kept, 4 bytes: its settings once more (0x0038C1C0)
};

// Seven balls one beside the other, from the ceiling, from one side to the other. vtable 0x006D2B64
class CZetaFireArcAttack : public CZetaAttack,          // +0x00
                           public ActionEndListener {   // +0x90
 public:
    static constexpr uint32_t k3dsSize = 0xA0;
    static constexpr uint32_t kBalls = 7;
    static CClass s_class;   // @ 0x0078C91C
    static void declare(Declare<CZetaFireArcAttack>&) {}             // @ 0x0034F258
    const CClass* get_class() const override { return &s_class; }

    CZetaFireArcAttack() = default;                                  // @ 0x0034FBBC
    ~CZetaFireArcAttack() override { listen_to(nullptr); }           // @ 0x0034FC28
    void take_settings(const CCharClassAttack* its) override;        // @ 0x0034FB64
    void begins() override;                                          // @ 0x0034F9B4
    void ends() override;                                            // @ 0x0034F670
    void event_142() override;                                       // a ball. @ 0x0034F3EC
    bool may_be_chosen(const AttackAsked& asked, int32_t preset) const override;   // @ 0x005B32C0
    StringId action(CEntity&) const override;                        // @ 0x005B3394
    bool action_ended(const Action& ended) override;                 // @ 0x0034F25C

    // The last two would go to the one side and then back; nothing chooses them.
    enum class Plan : int32_t { kNone, kLeftToRight, kRightToLeft, kThereAndBack, kBackAndThere };
    enum class Side : int32_t { kNone, kLeftToRight, kRightToLeft };
    // +0x14 not kept, 4 bytes: its settings once more
    Plan m_plan = Plan::kNone;                       // +0x18, of the next
    Side m_goes = Side::kNone;                       // +0x1C
    std::vector<Vector3> m_from;                     // +0x20, where each ball begins; there with a fixed room for seven
    int32_t m_turned_back = 0;                       // +0x78
    uint32_t m_ball = 0;                             // +0x7C, that comes next
    float m_first = 0;                               // +0x80, the angle of the first, from straight down
    float m_apart = 0;                               // +0x84, from one to the next
    float m_between = 0;                             // +0x88, seconds of the action from one to the next
    // +0x8C not kept, 4 bytes: that it is about to begin, which nothing found reads
    ObjectRef m_listened;                            // +0x9C, there the end of the listener

 private:
    void listen_to(CAnimationComponent* animation);
    void aim();                                                      // so that one of them goes to her. @ 0x0034F6F4
};

// Three balls from a wall or the ceiling to where she will be. vtable 0x006D56B0
class CZetaFireBurstAttack : public CZetaAttack {
 public:
    static constexpr uint32_t k3dsSize = 0x2F8;
    static CClass s_class;   // @ 0x0078C9A8
    static void declare(Declare<CZetaFireBurstAttack>&) {}           // @ 0x0038C290
    const CClass* get_class() const override { return &s_class; }

    CZetaFireBurstAttack() = default;                                // @ 0x0038C2EC, 0x0038C344
    void begins() override { m_burst.begin(*m_entity); }             // @ 0x0042DBDC
    void step(float) override { m_burst.step(*m_entity); }           // @ 0x0042DA00
    void ends() override { m_burst.end(); }                          // @ 0x0038C294
    void event_142() override { m_burst.shoot(*m_entity); }          // @ 0x0042D620
    StringId action(CEntity& own) const override { return ZetaBurst::first_action(own); }   // @ 0x005C7CCC

    // +0x14 not kept, 4 bytes: its settings once more (0x0038C2B4)
    ZetaBurst m_burst;                               // +0x18
};

// The same from the floor, where it may jump back first. vtable 0x006DBEF0
class CZetaGroundFireBurstAttack : public CInitSelectorAttack {
 public:
    static constexpr uint32_t k3dsSize = 0x304;
    static CClass s_class;   // @ 0x0078CA34
    static void declare(Declare<CZetaGroundFireBurstAttack>&) {}     // @ 0x003FC088
    const CClass* get_class() const override { return &s_class; }

    CZetaGroundFireBurstAttack() = default;                          // @ 0x003FC118, 0x003FC174
    void take_settings(const CCharClassAttack* its) override;        // @ 0x003FC0E0
    void begins() override { m_burst.begin(*m_entity); }             // @ 0x003FC0C4
    void step(float) override { m_burst.step(*m_entity); }           // @ 0x003FC0B8
    void ends() override { m_burst.end(); }                          // @ 0x003FC098
    void event_142() override { m_burst.shoot(*m_entity); }          // @ 0x003FC08C
    bool may_be_chosen(const AttackAsked& asked, int32_t preset) const override;   // @ 0x005C376C

    ZetaBurst m_burst;                               // +0x20
    const CCharClassZetaGroundFireBurstAttack* m_its_burst = nullptr;   // +0x300
};

}  // namespace msr::game
