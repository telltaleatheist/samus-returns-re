// What a drivel lets fall and the stronger hornoads spit: a drop of acid that bursts at whatever it meets. docs/attacks.md, "The drivel's acid".
#pragma once
#include <cstdint>

#include "game/world/item_life.h"
#include "game/world/projectile_movement.h"

namespace msr::game {

// vtable 0x006D5CB4
class CCharClassHornoadSpit : public CCharClassProjectileMovement {
 public:
    static constexpr uint32_t k3dsSize = 0x74;
    static CClass s_class;   // @ 0x00793744
    static void declare(Declare<CCharClassHornoadSpit>&) {}          // @ 0x00395790
    const CClass* get_class() const override { return &s_class; }

    CCharClassHornoadSpit() = default;                               // in 0x00395744
};

// Ours alone: what a drop that bursts has in common with the stronger drivel's bomb, which are two classes with the same code in the original. It has no class of its own to be found by.
class CBurstingMovement : public CProjectileMovement {
 public:
    float m_stands_for = 2.0f;                       // +0x348, seconds; nothing found reads it, nor the next two
    float m_bursts_from = 4.0f;                      // +0x34C, seconds
    float m_bursts_until = 5.0f;                     // +0x350
    float m_burst_radius = 100.0f;                   // +0x354, whom it hurts as it bursts; the file's usual one is 60

 protected:
    template <class T> static void declare_burst(Declare<T>& d) {
        d.template field<&T::m_stands_for>("m_fTimeStopped", 0.5f);
        d.template field<&T::m_bursts_from>("m_fMinTimeToExplode", 2.0f);
        d.template field<&T::m_bursts_until>("m_fMaxTimeToExplode", 3.5f);
        d.template field<&T::m_burst_radius>("m_fExplosionRadius", 60.0f);
    }
    void hurt_around(const CEntity* but);            // everyone near. In 0x0027241C, 0x0041F874
    // It is seen, turned away from whom it met or back along its way, and its script is told. `always_moves`: see find_edge. @ 0x00271F2C, and in 0x0041F874
    void show_burst(HitResult result, const CEntity* whom, const Contact& contact, const Collider* touched, bool always_moves);

 private:
    // One that is kept off bursts at the edge of what kept it off: the shield, her blow or the shape that it touched. Where its way meets none of that, the place stays, or with `always_moves` is the middle.
    void find_edge(const Collider& touched, bool always_moves, Vector3& at) const;
};

// vtable 0x006CC4C0
class CHornoadSpit : public CBurstingMovement {
 public:
    static constexpr uint32_t k3dsSize = 0x358;
    static CClass s_class;   // @ 0x007937C4
    static void declare(Declare<CHornoadSpit>& d);                   // @ 0x00271E2C
    const CClass* get_class() const override { return &s_class; }

    CHornoadSpit() = default;                                        // in 0x00271C94
    void pre_begin_play() override;                                  // it decides from now on whether a hit breaks it. @ 0x00271D00
    bool breaks(Hit& hit);                                           // once no life is left; but any hit has it burst. @ 0x00271D5C
    bool hit_entity(const Touch& touch, CEntity& whom) override;     // anyone but who spat it, who can be hurt. @ 0x00271DD4
    bool hit_blocks(const Touch& touch) override;                    // @ 0x00271F14
    bool hit_wall(const Touch& touch) override;                      // @ 0x00271EFC

 private:
    // In the original its life part keeps the object and the function.
    struct Rule : BreakRule {
        CHornoadSpit* its;
        explicit Rule(CHornoadSpit* its) : its(its) {}
        bool breaks(Hit& hit) override { return its->breaks(hit); }
    };
    Rule m_rule{this};                               // ours alone: what its life part asks

    void burst(CEntity* whom, const Touch& touch);   // it hurts them, and, unless they keep it off, everyone near. @ 0x0027241C
};

// Such an actor, whose that is, with its movement, or null. In 0x00395AC4, 0x00334408, 0x003BD658
CProjectileMovement* make_shot(CEntity& whose, const StringId& actor, const Vector3& at, const Vector3& way, const Vector3& angles);
// Where something is right before that place, where it begins, it bursts at once.
void look_before_shot(CProjectileMovement& shot, const Vector3& at);
// Both.
void let_spit_fly(CEntity& whose, const StringId& actor, const Vector3& at, const Vector3& way, const Vector3& angles);

}  // namespace msr::game
