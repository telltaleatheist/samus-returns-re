// The stronger drivel and its one attack: it flies along its path over Samus and drops bombs of acid, a stride apart, and each that meets the ground leaves a cloud there. docs/attacks.md, "The stronger drivel's bombs".
#pragma once
#include <cstdint>

#include "game/world/ai_component.h"
#include "game/world/attack.h"
#include "game/world/attack_settings.h"
#include "game/world/hornoad_spit.h"

namespace msr::game {

// vtable 0x006E0160
class CCharClassDrivelStrongerAcidBombAttack : public CCharClassAttack {
 public:
    static constexpr uint32_t k3dsSize = 0xAC;
    static CClass s_class;   // @ 0x00783968
    static void declare(Declare<CCharClassDrivelStrongerAcidBombAttack>&) {}   // @ 0x00448D20
    const CClass* get_class() const override { return &s_class; }
    // It begins with a bomb, or by flying on when its target is no farther than m_flies_first. FIX (A): without a target the original reads through null. @ 0x005CB040
    StringId action(const CEntity& own) const override;

    // +0x84 not kept, 4 bytes: 2000, which nothing found reads
    float m_flies_first = 0;                         // +0x88, by left and right. FIX (A): nothing in the original sets it, so that it is what was in that memory before
    float m_above_for = 2.0f;                        // +0x8C, seconds that its target may be above its path until it lets go of it
    float m_from_edge = 65.0f;                       // +0x90, how far from an end of the ground below a bomb must fall
    float m_ahead = 68.0f;                           // +0x94, where it looks for that ground
    StringId m_actor{"drivelstrongacidbomb"};        // +0x98, the class of a bomb
    Vector3 m_offset{0, 0, 0};                       // +0x9C, where it begins, from the joint
    StringId m_swings{"attackacidbombing"};          // +0xA8, the action with which a bomb falls
};

// vtable 0x006DDD84
class CDrivelStrongerAcidBombAttack : public CAttack {
 public:
    static constexpr uint32_t k3dsSize = 0x30;
    static CClass s_class;   // @ 0x007839F4
    static void declare(Declare<CDrivelStrongerAcidBombAttack>&) {}            // @ 0x00420024
    const CClass* get_class() const override { return &s_class; }

    void take_settings(const CCharClassAttack* its) override;                  // @ 0x00420894
    void begins() override;                                                    // @ 0x004207CC
    void step(float delta) override;                                           // @ 0x004206AC
    void ends() override { m_knows_path = false; }                             // @ 0x004203B0
    bool may_be_chosen(const AttackAsked& asked, int32_t preset) const override;   // only while its target is under its path. @ 0x005C5E08
    void event_148() override;                                                 // a bomb falls. @ 0x00420028

    const CCharClassDrivelStrongerAcidBombAttack* m_its_bomb = nullptr;        // +0x2C
    float m_was_at = 0;                              // +0x10, by left and right
    float m_left = 0;                                // +0x14, how far it flies on until the next
    struct Reach {
        float m_least = 0, m_most = 0;               // by left and right
        float m_highest = 0;                         // its highest point
    };
    Reach m_reach;                                   // +0x18, of its path, since it began
    bool m_knows_path = false;                       // +0x24
    float m_was_above = 0;                           // +0x28, seconds that its target has been over that

 private:
    bool find_reach(Reach* reach) const;                                       // of the path that it would choose now. @ 0x005C5F5C
    // Its target is between the ends of the path, and not above it, or above it for no longer than it may be. `above`: how long; null: no time at all. @ 0x005C5E90
    bool is_under(const Reach& reach, float delta, float* above) const;
    void draw_next();
    void swing();                                                              // but not over the end of the ground. @ 0x004203BC
};

// vtable 0x006DFD88
class CCharClassDrivelStrongerAIComponent : public CCharClassBehaviorTreeAIComponent {
 public:
    static constexpr uint32_t k3dsSize = 0x1E0;
    static CClass s_class;   // @ 0x00783A80
    static void declare(Declare<CCharClassDrivelStrongerAIComponent>& d);      // @ 0x00444120
    const CClass* get_class() const override { return &s_class; }
    CCharClassDrivelStrongerAIComponent() { m_follows = Follows::kGround; }    // though it flies. @ 0x004440A0
    void set_defaults() override;                                              // @ 0x00443D78
    void add_presets() override { ++m_presets; }                               // as CCharClassHornoadAIComponent's. @ 0x00443FFC
    void add_attacks() override;                                               // @ 0x00443D98
    Struck struck(const CEntity& own) const override;                          // nothing that it does can be countered. @ 0x005CAD0C

    // +0x5C not kept, 1 byte: set, and nothing found reads it
    int32_t m_most_drools = 5;                       // +0x124, bombs and clouds of it at a time
    float m_least_between = 250.0f;                  // +0x128, how far it flies from one bomb to the next
    float m_most_between = 300.0f;                   // +0x12C
    float m_turn_distance = 300.0f;                  // +0x130, for its behavior tree
    CCharClassDrivelStrongerAcidBombAttack m_bomb;   // +0x134
};

// vtable 0x006DB474
class CDrivelStrongerAIComponent : public CBehaviorTreeAIComponent {
 public:
    static constexpr uint32_t k3dsSize = 0x914;
    static CClass s_class;   // @ 0x00783B0C
    static void declare(Declare<CDrivelStrongerAIComponent>&) {}               // @ 0x003F2D3C
    const CClass* get_class() const override { return &s_class; }
    void take_settings(CCharClassComponent* settings, bool its_own) override;  // @ 0x003F2D40
    void renew() override;                                                     // @ 0x003F2D24
    bool goes_by_motion_speed() const override;                                // while it flies. @ 0x005C2AC0
    void came_from_point() override;                                           // its tree has only that one value, and not what its file says. @ 0x003F2DBC

    bool may_drop() const;                                                     // @ 0x005C2AA4
    void drool_is_gone(bool drops_at_once);                                    // one less. @ 0x003F2DA4

    const CCharClassDrivelStrongerAIComponent* m_its_drivel = nullptr;         // +0x8D8
    int32_t m_drools = 0;                            // +0x8DC, how many bombs and clouds of it there are; a bomb that leaves neither harm nor cloud stays counted
    bool m_drops_at_once = true;                     // +0x8E0, as the last cloud is gone, wherever it is
    CDrivelStrongerAcidBombAttack m_bomb;            // +0x8E4
};

CDrivelStrongerAIComponent* drivel_stronger_of(const CEntity* entity);          // its AI, or null

// vtable 0x006E013C
class CCharClassDrivelStrongAcidBombMovement : public CCharClassProjectileMovement {
 public:
    static constexpr uint32_t k3dsSize = 0x7C;
    static CClass s_class;   // @ 0x00793494
    static void declare(Declare<CCharClassDrivelStrongAcidBombMovement>& d);   // @ 0x00448B98
    const CClass* get_class() const override { return &s_class; }

    StringId m_drool{"drivelaciddrool"};             // +0x74, the class of the cloud that it leaves
    StringId m_cloud{"acidtrail"};                   // +0x78, the effect of that one
};

// vtable 0x006DDC4C
class CDrivelStrongAcidBombMovement : public CBurstingMovement {
 public:
    static constexpr uint32_t k3dsSize = 0x35C;
    static CClass s_class;   // @ 0x00793514
    static void declare(Declare<CDrivelStrongAcidBombMovement>& d);            // @ 0x0041F774
    const CClass* get_class() const override { return &s_class; }

    CDrivelStrongAcidBombMovement() = default;                                 // in 0x0041F66C
    void take_settings(CCharClassComponent* settings, bool its_own) override;  // @ 0x0041FF94
    // It bursts on whoever can be hurt, flies through its drivel's target when they can't, and leaves a cloud at anyone else. @ 0x0041F6E0
    bool hit_entity(const Touch& touch, CEntity& whom) override;
    bool hit_blocks(const Touch& touch) override;                              // @ 0x0041F85C
    bool hit_wall(const Touch& touch) override;                                // @ 0x0041F844

    const CCharClassDrivelStrongAcidBombMovement* m_its_own = nullptr;         // +0x358

 private:
    void leave_cloud(const Touch& touch);            // unless its drivel has as many as it may, this one among them. @ 0x0041F468
    void burst(CEntity& whom, const Touch& touch);   // @ 0x0041F874
};

// How a cloud is turned: as the ground lies, or upright where that is steeper than 60 degrees. In 0x0041F468
Vector3 angles_of_cloud(const Contact& met);

}  // namespace msr::game
