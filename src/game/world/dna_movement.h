// How a dead Metroid's DNA hangs in the air, turns and flies to Samus. docs/alpha.md, "Its DNA".
#pragma once
#include <cstdint>

#include "game/world/movement.h"

namespace msr::game {

// vtable 0x006D56FC
class CADNMovementComponent : public CMovementComponent {
 public:
    static constexpr uint32_t k3dsSize = 0x24C;
    static CClass s_class;   // @ 0x0077B47C
    static void declare(Declare<CADNMovementComponent>&) {}
    const CClass* get_class() const override { return &s_class; }

    CADNMovementComponent() = default;                               // @ 0x0038CF44
    void begin_play() override;                                      // Samus is told of it. @ 0x0038CEE8, 0x002716C4
    void renew() override;                                           // @ 0x0038C67C
    void turned_on() override;                                       // what creatures drop doesn't grow old while it is there. @ 0x0038CF00
    void turned_off() override;                                      // @ 0x0038C448
    void take_step(float delta) override;                            // @ 0x0038C4C8

    void go();                                                       // to her. @ 0x0038CB80
    void find_way();                                                 // to her hand. @ 0x0038C820

    enum class State : int32_t { kHangs = 1, kFlies = 2, kIsThere = 3 };

    // +0x178 not kept, 168 bytes: its states' machine and the three states, but for
    State m_state = State::kHangs;                   // +0x180, there a pointer to one of them
    // +0x220 not kept, 28 bytes: how long it has been there and flown, which nothing seen reads, and a creature that nothing seen tells it
    Vector3 m_way{0, 0, 0};                          // +0x23C, as long as 1
    float m_far = 0;                                 // +0x248, how far from her hand it was when it went

 private:
    void fly(float delta);                           // @ 0x0038CBA8
};

// The DNA's own movement, or null.
CADNMovementComponent* dna_movement_of(const CEntity* dna);

}  // namespace msr::game
