// How a thing moves that only its action moves, or that hangs on another: no walls, no ground, no weight. docs/enemy-movement.md, "The dummy".
#pragma once
#include <cstdint>

#include "game/world/entity.h"
#include "game/world/movement.h"

namespace msr::game {

// vtable 0x006D8028
class CCharClassDummyMovement : public CCharClassMovementComponent {
 public:
    static constexpr uint32_t k3dsSize = 0x3C;
    static CClass s_class;   // @ 0x0078E840
    static void declare(Declare<CCharClassDummyMovement>& d);        // @ 0x003B449C
    const CClass* get_class() const override { return &s_class; }

    bool can_fall() const { return m_can_fall; }                     // @ 0x005E5D18
    void set_can_fall(bool on) { m_can_fall = on; }                  // @ 0x005E5D20

    bool m_can_fall = true;                          // +0x38, below where it began
};

// vtable 0x006CD630
class CDummyMovement : public CMovementComponent {
 public:
    static constexpr uint32_t k3dsSize = 0x198;
    static CClass s_class;   // @ 0x00799C48
    static void declare(Declare<CDummyMovement>&) {}                 // @ 0x002B6D2C
    const CClass* get_class() const override { return &s_class; }

    CDummyMovement() = default;                                      // @ 0x002B6F80
    void begin_play() override { m_began_at = entity->place.place(); }   // @ 0x002B6F4C
    void renew() override;                                           // @ 0x002B6CEC
    void take_step(float delta) override;                            // @ 0x002B6A50
    void go(float delta, const Vector3* motion);                     // the same once it is known how its action carries it; null: not at all. Inside 0x002B6A50
    // It stays so far from that one from now on: as far as it is, or as given. Nothing ported calls it. @ 0x002B6E00
    void hang_on(CEntity& on, const Vector3* off);

    EntityHandle m_on;                               // +0x178
    Vector3 m_off{0, 0, 0};                          // +0x17C
    // +0x188 not kept, 4 bytes: its settings once more
    Vector3 m_began_at{0, 0, 0};                     // +0x18C

 private:
    Vector3 place_on(float delta);                                   // vtable +0xF0. @ 0x002B6D30
    Vector3 place_by_speed(float delta) const;                       // vtable +0xF4. @ 0x002B6DCC
};

}  // namespace msr::game
