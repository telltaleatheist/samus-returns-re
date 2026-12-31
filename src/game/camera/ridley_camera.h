// The controller RIDLEYPRESETCHANGE, which has the camera as Ridley comes to a new stage, until his scene takes it. docs/ridley.md, "The stages".
#pragma once
#include <cstdint>

#include "game/camera/boundary_camera.h"
#include "game/collision/boxes.h"
#include "game/world/entity.h"

namespace msr::game {

// While time goes slowly it keeps all the drops that fly out of him in view; then it goes back to where the camera that comes after it wants to be. vtable 0x006DDFEC
class CRidleyPresetChangeCameraCtrl : public CCameraBoundaryCtrl {
 public:
    static constexpr uint32_t k3dsSize = 0x1CC;
    static CClass s_class;   // @ 0x00791BB4
    static void declare(Declare<CRidleyPresetChangeCameraCtrl>&) {}  // @ 0x00421994
    const CClass* get_class() const override { return &s_class; }

    CRidleyPresetChangeCameraCtrl() = default;                       // @ 0x00421EDC

    void begin(CameraObject& camera) override;                       // @ 0x00421D6C
    void end() override;                                             // @ 0x00421DCC
    void step(float delta) override;                                 // @ 0x00421C44
    bool is_over() const override { return !m_enabled || m_is_over; }   // @ 0x0042115C
    void start_over() override;                                      // @ 0x00421178
    void look_for() override;                                        // @ 0x00421240
    void come_nearer(float delta, bool jumps) override;              // @ 0x00421A10
    void look_at_followed(bool jumps) override;                      // @ 0x00421B50
    Vector3 target_offset() const override;                          // @ 0x00421934, 0x00421954, 0x00421974
    Vector3 eye_offset() const override;                             // @ 0x00421998, 0x004219B8, 0x004219D8

    void watch(CEntity* ridley) { m_ridley = EntityHandle(ridley); }   // ours alone: the original asks for the fight's boss

    EntityHandle m_ridley;                           // ours alone: whom it tells that he was shown
    bool m_is_over = false;                          // +0x154, nothing sets it but to false: his scene's camera has it leave
    // +0x158 not kept, 24 bytes: six numbers, 0, that nothing was seen to read
    Vector3 m_to_middle{0, 0, 0};                    // +0x170, from Samus to the middle of the drops
    Bounds3 m_drops{{0, 0, 0}, {0, 0, 0}};           // +0x17C, what was around them the last time
    bool m_saw_drops = false;                        // +0x194
    bool m_goes_back = false;                        // +0x195
    CameraStand m_from{{0, 0, 0}, {0, 0, 0}, 0, 0, 0};   // +0x198, where it wanted to be as it began to go back
    float m_aeion_before = 0;                        // +0x1BC
    bool m_aeion_is_full = false;                    // +0x1C0
    float m_share = 0;                               // +0x1C4, of the way back
    bool m_was_shown = false;                        // +0x1C8, Ridley was told so

 private:
    void show_drops(const CEntity& her);
    void go_back();
    void tell_ridley();
};

}  // namespace msr::game
