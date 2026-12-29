// What the Grapple Beam takes hold of: a block, a creature or a place to hang from. docs/grapple-beam.md
#pragma once
#include <cstdint>

#include "game/world/actor_class.h"
#include "game/world/component.h"

namespace msr::game {

class Blackboard;
class CBossAIComponent;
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

// Left out: that a block which she moves is seen to glide (in 0x003A66B0).
// vtable 0x006D7080
class CGrapplePointComponent : public CComponent {
 public:
    static constexpr uint32_t k3dsSize = 0x58;
    static CClass s_class;   // @ 0x0078F710
    static void declare(Declare<CGrapplePointComponent>& d);         // @ 0x003A5B30
    const CClass* get_class() const override { return &s_class; }

    void pre_begin_play() override;                                  // @ 0x003A58DC
    void begin_play() override;                                      // @ 0x003A69FC, with 0x003A6AC8
    void player_is_reset(Blackboard& kept) override;                 // one that was pulled off is gone. @ 0x003A5D7C

    GrappleKind kind() const;                                        // as its actor file says
    const char* kind_name() const;                                   // @ 0x005E5CB4
    void set_kind_name(const char*) {}                               // nothing. @ 0x005E5D14

    // The beam holds it, or no longer; its script is told. @ 0x003A5ECC, 0x003A615C
    void taken_by(CGrappleBeamComponent& beam);
    void let_go();
    void pull_begins(CEntity& samus);                                // a creature hears of it, as of the next two. @ 0x003A57E8
    void pulled_at(CEntity& samus, int32_t stage, int32_t before);   // her action is at another stage: in the first dust is seen. @ 0x003A5B8C
    void pull_ends(CEntity& samus, bool finished);                   // finished, it comes off or is a tile nearer to her, and the save keeps it. @ 0x003A5964
    Vector3 grabbed_at(const Vector3& from, float side) const;       // where dust is seen at one that moved from there, beside its place. In 0x003A66B0
    static float grabbed_turn(float angle, float side);               // and how it is turned about the upright, by half a turn to the left
    Vector3 hangs_at() const;                                        // where she hangs from it. @ 0x004361AC
    Vector3 where_held() const;                                      // where the beam ends that holds it. @ 0x005BBDAC

    ObjectRef m_holder;                              // +0x30, the beam
    StringId m_used_name;                            // +0x34, of what the save keeps of it
    Vector3 m_at_first;                              // +0x38, where the level's file has it
    int32_t m_used = 0;                              // +0x44, what the save has there: 1 for one that came off, or how many tiles it was moved to the right, -1 to 1
    // +0x48 not kept, 4 bytes: the middle of its colliders
    float m_bottom = 0;                              // +0x4C, of its colliders as play begins
    // +0x50 not kept, 8 bytes: its settings once more

 private:
    CBossAIComponent* creature() const;                              // of a point that is one's, or null
    bool has_room(float side) const;                                 // for a tile more to that side. @ 0x005BBF58
    void move_toward(const CEntity& samus);                          // @ 0x003A66B0
    void keep_used(int32_t used);                                    // @ 0x003A61D0
};

CGrapplePointComponent* grapple_point_of(const CEntity& entity);     // its part "GRAPPLEPOINT", or null

constexpr uint32_t kAnyGrappleKind = 0x3F;                           // a bit for each kind. @ 0x0076FF84
// Whether the beam takes hold of the point where a line from her touches it. @ 0x003982C0
bool can_take_hold(const Vector3& from, const Touch& touch, const CGrapplePointComponent& point, uint32_t kinds);
bool grapple_reaches(const CEntity& samus, const Vector3& at);       // from her muzzle. @ 0x00398430

}  // namespace msr::game
