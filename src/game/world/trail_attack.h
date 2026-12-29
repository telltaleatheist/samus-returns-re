// The attack of a creature that leaves a trail behind it (trail_collision.h). docs/attacks.md, "The tsumuri's trail".
#pragma once
#include <cstdint>

#include "game/math/vector3.h"
#include "game/world/attack.h"
#include "game/world/attack_settings.h"
#include "game/world/enemy_movement.h"
#include "game/world/entity.h"

namespace msr::game {

struct HeldEffect;

// To the joint "DC_FX" of the creature, that its trail comes out of. In 0x00274CB4, 0x00275114, 0x003D6ED8 and 0x003D7338
void put_at_trail_joint(HeldEffect& effect, const CEntity& creature);

// vtable 0x006D5D00
class CCharClassTrailAttack : public CCharClassAttack {
 public:
    static constexpr uint32_t k3dsSize = 0x9C;
    static CClass s_class;   // @ 0x0077BF28
    static void declare(Declare<CCharClassTrailAttack>& d);          // @ 0x003958DC
    const CClass* get_class() const override { return &s_class; }

    StringId m_actor{""};                            // +0x84, the trail's class
    StringId m_effect{"acidtrail"};                  // +0x88
    float m_length = 2000.0f;                        // +0x8C, that it may get, as far as its creature goes
    float m_lasts = 3.0f;                            // +0x90, seconds until it begins to go
    float m_goes_at = 100.0f;                        // +0x94, so fast, from its beginning on
    float m_reached_for = -1.0f;                     // +0x98, seconds that the target must have been within reach; below 0 for any
};

// vtable 0x006CC74C
class CTrailAttack : public CAttack,                // +0x00
                     public StepListener {           // +0x4C, there three words: itself and its function
 public:
    static constexpr uint32_t k3dsSize = 0x5C;
    static CClass s_class;   // @ 0x0077C5B8
    static void declare(Declare<CTrailAttack>&) {}                   // @ 0x002750D8
    const CClass* get_class() const override { return &s_class; }

    void take_settings(const CCharClassAttack* its) override;        // @ 0x002756F8
    void begins() override;                                          // @ 0x00275540
    void step(float delta) override;                                 // @ 0x0027533C
    void ends() override;                                            // @ 0x002752C8
    void event_148() override;                                       // the trail begins where it is. @ 0x0027527C
    void stepped(How how) override;                                  // @ 0x002750C0

    virtual void is_over() {}                                        // the trail is as long as it may be, the creature was stopped, or the trail is gone. vtable +0x44. @ 0x00274CB0
    virtual void make_trail(const Vector3& at, const float* lasts, const float* goes_at);   // null: its settings say it. vtable +0x48. @ 0x00274CB4
    virtual void extend(const Vector3& by, bool turned, const CEntity& creature);   // to there, seen from its beginning. vtable +0x4C. @ 0x00275114
    virtual void end_effect();                                       // no more is born. vtable +0x50. @ 0x002750DC

    const CCharClassTrailAttack* m_its_trail = nullptr;   // +0x10
    Vector3 m_began{0, 0, 0};                        // +0x14
    Vector3 m_last{0, 0, 0};                         // +0x20, its place a step ago
    float m_gone = 0;                                // +0x34, how far since it began
    EntityHandle m_trail;                            // +0x38
    bool m_stopped = true;                           // +0x3C
    bool m_leaves = false;                           // +0x3D
    Vector3 m_angles{0, 0, 0};                       // +0x40, a step ago
    ObjectRef m_moves;                               // +0x58, the movement that it listens to

 private:
    void listen_to(CEnemyMovement* moves);
};

// vtable 0x006DF1F8
class CCharClassTsumuriAcidDroolAttack : public CCharClassTrailAttack {
 public:
    static constexpr uint32_t k3dsSize = 0x9C;
    static CClass s_class;   // @ 0x0078B688
    static void declare(Declare<CCharClassTsumuriAcidDroolAttack>&) {}   // @ 0x004330F4
    const CClass* get_class() const override { return &s_class; }
    CCharClassTsumuriAcidDroolAttack() { m_actor = StringId("tsumuriaciddrool"); }   // @ 0x004330F8
};

}  // namespace msr::game
