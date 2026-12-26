// The controller "death", which has the camera from Samus's death on: it looks at her from the front, no farther away than the camera was. docs/checkpoints.md, "What is seen of it".
#pragma once
#include "game/camera/camera_controller.h"

namespace msr::game {

// vtable 0x006CF344
class CDeathCameraCtrl : public CCameraCtrl {
 public:
    static constexpr uint32_t k3dsSize = 0x9C;
    static CClass s_class;   // @ 0x0078EAFC
    static void declare(Declare<CDeathCameraCtrl>&) {}               // @ 0x002EEA3C
    const CClass* get_class() const override { return &s_class; }

    CDeathCameraCtrl() = default;                                    // @ 0x002EECB4

    void begin(CameraObject& camera) override;                       // @ 0x002EEA40
    bool is_over() const override;                                   // as soon as she lives. @ 0x002EE9B8

    static constexpr float kAway = 0x1.a073acp+10f;                  // 1665.8, how far from her at most
};

}  // namespace msr::game
