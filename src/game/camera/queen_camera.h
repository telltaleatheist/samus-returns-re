// The controller QUEENGRAPPLE, which has the camera from when the Grapple Beam holds the Metroid Queen's mouth until she has come to herself again. docs/queen.md, "Her mouth".
#pragma once
#include <cstdint>
#include <memory>

#include "game/camera/camera_controller.h"
#include "game/graphics/camera_animation.h"
#include "game/world/entity.h"

namespace msr::game {

// It stands to one side of Samus and looks toward the Queen's mouth. With the Queen at the back of the room it turns over to the camera behind it the farther Samus goes away; once she has walked
// ahead it stands still while the beam pulls. Inside her a file moves it, by how far the ball's action is. vtable 0x006D8680
class CQueenGrappleCameraCtrl : public CCameraCtrl {
 public:
    static constexpr uint32_t k3dsSize = 0xC4;
    static CClass s_class;   // @ 0x00791B28
    static void declare(Declare<CQueenGrappleCameraCtrl>&) {}        // @ 0x003B97D4
    const CClass* get_class() const override { return &s_class; }

    CQueenGrappleCameraCtrl() = default;                             // @ 0x003B9F70

    void begin(CameraObject& camera) override;                       // @ 0x003B9AFC
    void end() override;                                             // @ 0x003B9EAC
    void take_field() override;                                      // and where it wants to stand. @ 0x003B8ECC
    bool is_over() const override { return m_is_over; }              // @ 0x003B8E80

    void watch(CEntity* queen) { m_queen = EntityHandle(queen); }    // @ 0x003B9DB0

    EntityHandle m_queen;                            // +0x9C
    bool m_is_over = false;                          // +0xA0
    Vector3 m_from{0, 0, 0};                         // +0xA4, where Samus was as it began; only across is asked for
    std::unique_ptr<KeptCameraAnimation> m_file;     // +0xB0, for the ball inside
    // +0xB4 not kept, 1 byte: that m_floor stays as it is; nothing sets it but to false
    Vector3 m_floor{0, 0, 0};                        // +0xB8, the ball's joint "DC_Floor": the file's places are from there

 private:
    void look_inside(const CEntity& ball, CameraStand& stand);       // how the file has it. @ 0x003B97D8
};

}  // namespace msr::game
