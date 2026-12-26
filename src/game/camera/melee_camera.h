// The controller MELEE, which has the camera after a blow that struck back: it draws near, so that Samus and whom she struck fill the picture, and time nearly
// stands still for a moment. docs/scene.md, "When a blow strikes back".
#pragma once
#include <cstdint>

#include "game/base/string_id.h"
#include "game/camera/boundary_camera.h"
#include "game/world/entity.h"

namespace msr::game {

// SYNCRONIZEDBLOCK, and what MELEE has from it. It holds the player and one other in the picture. vtable 0x006DD7E8
class CSynchronizedBlockCameraCtrl : public CCameraBoundaryCtrl {
 public:
    static constexpr uint32_t k3dsSize = 0x1CC;
    static CClass s_class;   // @ 0x00792340
    static void declare(Declare<CSynchronizedBlockCameraCtrl>&) {}   // @ 0x0041B880
    const CClass* get_class() const override { return &s_class; }

    CSynchronizedBlockCameraCtrl() = default;                        // @ 0x0041BC20

    void begin(CameraObject& camera) override;                       // @ 0x0041BA70
    void end() override;                                             // @ 0x0041BB54
    void step(float delta) override;                                 // @ 0x0041B9EC
    bool is_over() const override;                                   // its time is, or the player turned round and went back past where it began. @ 0x0041B2DC
    void start_over() override;                                      // @ 0x0041B3A4
    void look_for() override;                                        // @ 0x0041B468
    void come_nearer(float delta, bool jumps) override;              // @ 0x0041B8AC
    Vector3 target_offset() const override { return m_offset; }      // @ 0x0041B76C, 0x0041B774, 0x0041B77C
    Vector3 eye_offset() const override;                             // @ 0x0041B884, 0x0041B88C, 0x0041B894

    // Room around the two in the picture, on the side that the player faces and on the other.
    struct Room {
        static constexpr uint32_t k3dsSize = 0xC;
        float across = 0;                    // +0x00
        float up = 0;                        // +0x04. Facing right, the room above is m_ahead's; facing left, m_behind's
        // +0x08 not kept, 4 bytes: written only
    };

    EntityHandle m_other;                    // +0x154. @ 0x0041B784
    Vector3 m_looks_along{0, 0, 0};          // +0x158, the way the camera looked when it began
    // +0x164 not kept, 12 bytes: where the camera stood then
    StringId m_shake;                        // +0x170, what shakes it (camera_presets.h)
    Vector3 m_shakes_along{0, 0, 0};         // +0x174
    float m_slow_for = 0;                    // +0x180, seconds; above 0 time slows down when it begins
    float m_slow_speed = 0;                  // +0x184, to that
    StringId m_slow_curve;                   // +0x188
    bool m_time_is_up = false;               // +0x18C
    Room m_ahead;                            // +0x190
    Room m_behind;                           // +0x19C
    float m_time_left = 0;                   // +0x1A8, seconds; 0 or less: no end
    float m_least_distance = -1.0f;          // +0x1AC, below 0: none
    float m_began_at = 0;                    // +0x1B0, where the player was, across
    Vector3 m_faced{0, 0, 0};                // +0x1B4, and the player's angles
    Vector3 m_offset{0, 0, 0};               // +0x1C0, from the player to the middle of the two
};

// vtable 0x006CF5B4
class CMeleeCameraCtrl : public CSynchronizedBlockCameraCtrl {
 public:
    static constexpr uint32_t k3dsSize = 0x1D0;
    static CClass s_class;   // @ 0x00791118
    static void declare(Declare<CMeleeCameraCtrl>&) {}               // @ 0x002F3FE8
    const CClass* get_class() const override { return &s_class; }

    CMeleeCameraCtrl() = default;                                    // @ 0x002F4010

    void end() override;                                             // @ 0x002F3FF8
    // Also once she isn't locked on anyone and her action has no "Melee Camera Allowed", or the charge that the blow gave her is gone without a shot.
    bool is_over() const override;                                   // @ 0x002F3EEC

    bool m_no_shot = true;                   // +0x1CC, since the blow; a shot while she is locked clears it (0x002F3FEC)
};

}  // namespace msr::game
