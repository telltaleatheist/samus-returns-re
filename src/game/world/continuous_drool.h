// The part of a creature that leaves a trail of acid behind it (trail_collision.h) for as long as its action says so, with no attack of its own. docs/attacks.md, "The acid tsumuri's trail".
#pragma once
#include <cstdint>

#include "game/base/string_id.h"
#include "game/math/vector3.h"
#include "game/world/component.h"
#include "game/world/entity.h"

namespace msr::game {

class CTrailCollision;

// vtable 0x006DF9C0
class CCharClassContinuousDroolComponent : public CCharClassComponent {
 public:
    static constexpr uint32_t k3dsSize = 0x3C;
    static CClass s_class;   // @ 0x0078B82C
    static void declare(Declare<CCharClassContinuousDroolComponent>& d);   // @ 0x0043F6F8
    const CClass* get_class() const override { return &s_class; }

    StringId m_effect{""};                           // +0x30, of the trail's actor
    StringId m_actor{""};                            // +0x34, the trail's class
    float m_begins_anew_after = -1.0f;               // +0x38, seconds, with another trail; not above 0: never
};

// vtable 0x006DA404
class CContinuousDroolComponent : public CComponent {
 public:
    static constexpr uint32_t k3dsSize = 0x70;
    static CClass s_class;   // @ 0x0078B9B8
    static void declare(Declare<CContinuousDroolComponent>&) {}      // @ 0x003D6ED4
    const CClass* get_class() const override { return &s_class; }

    void take_settings(CCharClassComponent* settings, bool its_own) override;   // @ 0x003D78F0
    void put_away() override;                                        // @ 0x003D6E2C
    void step(float delta) override;                                 // @ 0x003D762C

    const CCharClassContinuousDroolComponent* m_its = nullptr;   // +0x30
    // +0x34 not kept, 8 bytes: handles to two of its entity's parts, which nothing found reads (0x003D6B84)
    EntityHandle m_trail;                            // +0x3C
    Vector3 m_began{0, 0, 0};                        // +0x40
    Vector3 m_angles{0, 0, 0};                       // +0x4C, a step ago
    bool m_leaves = false;                           // +0x58
    float m_anew_in = -1.0f;                         // +0x5C, seconds
    float m_goes_at = 0;                             // +0x60, so fast the trail goes again; its action says it
    float m_went_at = 0;                             // +0x64, a step ago
    float m_lasts = 0;                               // +0x68, seconds until it begins to go; its action says that too
    float m_not_for = 0.15f;                         // +0x6C, seconds, once it is in play

 private:
    bool action_says();                              // whether it leaves one now
    void stop();                                     // no more of the trail is made; what there is goes on
    void make_trail();                               // @ 0x003D6ED8
    void extend();                                   // to where it is. @ 0x003D7338
};

}  // namespace msr::game
