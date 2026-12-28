// What the Grapple Beam takes hold of: a block, a creature or a place to hang from. docs/grapple-beam.md
#pragma once
#include <cstdint>

#include "game/world/actor_class.h"
#include "game/world/component.h"

namespace msr::game {

class CGrappleBeamComponent;
struct Touch;

// Swing: a ceiling that she swings from. Hang: a side that she is drawn to, and hangs at. Movable: a block that she pulls to one side or the other. PullOff: one that she pulls off.
enum class GrappleKind : uint32_t { kNone = 0, kSwing = 1, kHang = 2, kMovable = 3, kPullOff = 4, kEnemy = 5 };

// vtable 0x006DEA0C
class CCharClassGrapplePointComponent : public CCharClassComponent {
 public:
    static constexpr uint32_t k3dsSize = 0x3C;
    static CClass s_class;   // @ 0x0078F594
    static void declare(Declare<CCharClassGrapplePointComponent>& d);   // @ 0x0042FC0C
    const CClass* get_class() const override { return &s_class; }

    GrappleKind m_kind = GrappleKind::kSwing;        // +0x30
    bool m_glows = true;                             // +0x34, its effect "glow" is on from the start
    StringId m_drag_action{""};                      // +0x38, of hers, as she pulls it
};

// Left out: what the save remembers of it: a block that was moved or pulled off (its vtable +0x2C and +0x4C, 0x003A58DC, 0x003A5D7C).
// vtable 0x006D7080
class CGrapplePointComponent : public CComponent {
 public:
    static constexpr uint32_t k3dsSize = 0x58;
    static CClass s_class;   // @ 0x0078F710
    static void declare(Declare<CGrapplePointComponent>& d);         // @ 0x003A5B30
    const CClass* get_class() const override { return &s_class; }

    void begin_play() override;                                      // @ 0x003A69FC, with 0x003A6AC8

    GrappleKind kind() const;                                        // as its actor file says
    const char* kind_name() const;                                   // @ 0x005E5CB4
    void set_kind_name(const char*) {}                               // nothing. @ 0x005E5D14

    // The beam holds it, or no longer; its script is told. Left out: where the dust comes from under a block that she pulls along. @ 0x003A5ECC, 0x003A615C
    void taken_by(CGrappleBeamComponent& beam);
    void let_go();
    Vector3 where_held() const;                                      // where the beam ends that holds it. @ 0x005BBDAC

    ObjectRef m_holder;                              // +0x30, the beam
    // +0x34 not kept, 32 bytes: its name and place for the save, how far it was moved, and the middle of its colliders
};

CGrapplePointComponent* grapple_point_of(const CEntity& entity);     // its part "GRAPPLEPOINT", or null

constexpr uint32_t kAnyGrappleKind = 0x3F;                           // a bit for each kind. @ 0x0076FF84
// Whether the beam takes hold of the point where a line from her touches it. @ 0x003982C0
bool can_take_hold(const Vector3& from, const Touch& touch, const CGrapplePointComponent& point, uint32_t kinds);
bool grapple_reaches(const CEntity& samus, const Vector3& at);       // from her muzzle. @ 0x00398430

}  // namespace msr::game
