// The controller MANICMINERBOTSTUN, which has the camera while the Diggernaut is stunned. docs/diggernaut.md, "The ring's camera".
#pragma once
#include <cstdint>

#include "game/camera/camera_controller.h"
#include "game/world/entity.h"

namespace msr::game {

// With an arm left it stands to one side of the machine or the other, by where Samus is; high above the machine it gives way to the camera that comes after it. Without arms it goes to the ring's middle while she is on the ring.
// vtable 0x006DD4D4
class CManicMinerBotStunCameraCtrl : public CCameraCtrl {
 public:
    static constexpr uint32_t k3dsSize = 0xCC;
    static CClass s_class;   // @ 0x0079108C
    static void declare(Declare<CManicMinerBotStunCameraCtrl>&) {}   // @ 0x0041A60C
    const CClass* get_class() const override { return &s_class; }

    CManicMinerBotStunCameraCtrl() = default;                        // @ 0x0041A810

    void begin(CameraObject& camera) override;                       // @ 0x0041A710
    void end() override;                                             // @ 0x0041A7A4
    void aim(float delta, bool jumps) override;                      // @ 0x0041A614
    void take_field() override;                                      // and where it wants to stand. @ 0x00419D38
    bool is_over() const override { return m_is_over; }              // @ 0x00419CEC

    void watch(CEntity* machine);                                    // @ 0x0041A4D0

    EntityHandle m_machine;                          // +0x9C
    bool m_is_over = false;                          // +0xA0
    float m_next_share = 0;                          // +0xA4, of the camera that comes after it
    float m_for = 0;                                 // +0xA8, seconds, until it is in the middle for the first time
    bool m_lost_right = false;                       // +0xAC, the machine's arm
    bool m_lost_left = false;                        // +0xAD
    float m_share = 0;                               // +0xB0, how far it is in the middle
    Vector3 m_goes_to{0, 0, 0};                      // +0xB4
    Vector3 m_looks_to{0, 0, 0};                     // +0xC0

 private:
    float find_share(const CEntity& her, const CEntity& machine, bool both) const;
    float hold_back(float share, bool both);         // in its first two seconds
    void find_next_share(float above);
};

}  // namespace msr::game
