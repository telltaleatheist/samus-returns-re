// How a Zeta Metroid moves: along the floor, up walls and along the ceiling. docs/zeta.md.
#pragma once
#include <cstdint>
#include <limits>

#include "game/world/enemy_movement.h"

namespace msr::game {

// vtable 0x006D6EC8
class CCharClassZetaMovement : public CCharClassEnemyMovement {
 public:
    static constexpr uint32_t k3dsSize = 0xEC;
    static CClass s_class;   // @ 0x0078D264
    static void declare(Declare<CCharClassZetaMovement>&) {}         // @ 0x003A4A64
    const CClass* get_class() const override { return &s_class; }

    // Along the ceiling its own, and none on a wall. @ 0x005BBD28
    WalkingActions walking_actions(const CEntity& own) const override;
};

// vtable 0x006CD364
class CZetaMovement : public CEnemyMovement {
 public:
    static constexpr uint32_t k3dsSize = 0x3FC;
    static CClass s_class;   // @ 0x0078D474
    static void declare(Declare<CZetaMovement>&) {}                  // @ 0x002B281C
    const CClass* get_class() const override { return &s_class; }

    enum class Surface : int32_t { kNone, kFloor, kWall, kCeiling };   // what it is on
    enum class OnWall : uint8_t { kNot, kUpright, kUpsideDown };       // and how it stands on a wall

    CZetaMovement() { is_limited = false, takes_class_scale = true; }  // @ 0x002B2768
    void renew() override;                                           // @ 0x002B27F0
    void step(float delta) override;                                 // @ 0x002B29D4
    void add_gravity() override;                                     // its action may say how much. @ 0x002B25E8
    void find_ground_height(StepFrame& frame) override;              // and an action may put it on its arena's floor or ceiling. @ 0x002B23FC
    Vector3 down() const override;                                   // up on the ceiling, and nowhere on a wall. @ 0x005A8A7C
    Vector3 looking_angles(const Vector3& now) const override;       // it stays with its feet where they are. @ 0x002B2930
    ActionAsked fall_end() const override;                           // @ 0x002B2890

    // As its action says, or, once that is over, what it goes over to; without a word of it, by where its feet are. @ 0x005A8AFC
    Surface surface_now() const;
    OnWall on_wall() const;                                          // @ 0x005A8AB4
    void find_surface(float delta);                                  // @ 0x002B2848

    // +0x3E4 not kept, 12 bytes: its settings once more, and whom to tell of a contact
    Surface surface_before = Surface::kNone;                         // +0x3F0
    Surface surface = Surface::kNone;                                // +0x3F4
    float off_floor_for = std::numeric_limits<float>::max();         // +0x3F8, seconds
};

}  // namespace msr::game
