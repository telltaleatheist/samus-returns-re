// The controller ANIMATED: a file moves the camera, eased in and out of what moved it before and what does next. docs/scene.md,
// "A file that moves the camera".
#pragma once
#include <cstdint>

#include "game/base/string.h"
#include "game/base/string_id.h"
#include "game/camera/boundary_camera.h"
#include "game/world/entity.h"

namespace msr::script { struct Properties; }

namespace msr::game {

struct KeptCameraAnimation;

// vtable 0x006D2BB0
class CAnimatedCameraCtrl : public CCameraBoundaryCtrl {
 public:
    static constexpr uint32_t k3dsSize = 0x3A8;
    static CClass s_class;   // @ 0x00799FFC
    static void declare(Declare<CAnimatedCameraCtrl>&) {}            // @ 0x003509A8
    const CClass* get_class() const override { return &s_class; }

    CAnimatedCameraCtrl();                                           // @ 0x00350F58
    ~CAnimatedCameraCtrl() override;                                 // @ 0x0035112C

    // That file is what moves it from now on, as the options say, which a script gives. When it has the camera it starts at once.
    // around: whom it is played around, or null: then the options may name it. @ 0x00185954
    void take_file(const script::Properties& options, const StringId& file, CEntity* around = nullptr, const CameraCalls& calls = {});
    void stop();                                                     // @ 0x00163DB8, if it is under way

    void begin(CameraObject& camera) override;                       // @ 0x00350D60
    void end() override;                                             // @ 0x00350EF4
    void look_for() override;                                        // @ 0x00350054
    void look_at_followed(bool jumps) override;                      // @ 0x003509C0
    void step(float delta) override;                                 // @ 0x00350A9C
    bool eases_push() const override { return true; }                // @ 0x003509B8
    bool is_over() const override { return m_state == kOver; }       // @ 0x0034FFF8
    Ear ear() const override { return m_ear; }                       // @ 0x005B33E4

    enum State : uint16_t { kGoingThere = 0, kPlaying = 1, kOver = 2, kNotStarted = 0x7FFF };
    // How a share from 0 to 1 goes.
    enum Curve : int32_t { kSmooth, kLinear, kEaseInOutQuadratic, kEaseOutCubic, kEaseOutQuadratic, kEaseInQuadratic };

    // +0x154 not kept, 4 bytes: whether the file is its own; always
    KeptCameraAnimation* m_animation = nullptr;   // +0x158, its own
    StringId m_file;                         // +0x15C
    bool m_by_hand = false;                  // +0x160, "ManuallyControlled": its time doesn't pass
    float m_file_time = 0;                   // +0x164, seconds into the file
    float m_since = 0;                       // +0x168, seconds since the file was given
    float m_exit_time = -1.0f;               // +0x16C, "ExitInterpTime": how long before the end it begins to go to the next controller's place
    bool m_exit_keeps_place = false;         // +0x170, "ExitInterpStoringValues": it goes from where it was then
    Curve m_enter_curve = kSmooth;           // +0x174, "InitInterpCurve"
    Curve m_exit_curve = kSmooth;            // +0x178, "ExitInterpCurve"
    float m_enter_time = -1.0f;              // +0x17C, "InitInterpTime": how long it takes to go from where it was to the file's place
    String m_at_start;                       // +0x180, "StartCallback", a script's function
    void (*m_first)() = nullptr;             // +0x220, there two words: a function of the game's for the same
    String m_at_end;                         // +0x228, "EndCallback"
    void (*m_then)() = nullptr;              // +0x2C8, there two words: a function of the game's for the same
    // +0x2D0 not kept, 1 byte: "HideGUI", which nothing was seen to read
    uint32_t m_which = 0;                    // +0x2D4, of the file's cameras
    bool m_goes_there = true;                // +0x2D8, "RawChange" the other way round
    float m_enter_factor = -1.0f;            // +0x2DC, "InitInterpFactor": how much faster it goes there each second
    float m_duration = -1.0f;                // +0x2E0, "Duration", if the file is longer; -1: the whole file
    // +0x2E4 not kept, 1 byte: "ExitWantsToForceEntitiesInFOV"
    bool m_next_eases = false;               // +0x2E5, "ResetInterpOnPossess": at the end every controller eases again
    Vector3 m_offset{0, 0, 0};               // +0x2E8, "AnimPosOffsetX", Y and Z
    EntityHandle m_around;                   // +0x2F4, whom it is played around
    Vector3 m_turn{0, 0, 0};                 // +0x2F8, angles: how the file's places are turned for that
    Vector3 m_target{0, 0, 0};               // +0x304, where the file's camera looks
    // +0x310 not kept, 4 bytes: not known
    uint16_t m_state = kNotStarted;          // +0x314
    CameraStand m_from;                      // +0x318, where it was when the file started
    StringId m_action;                       // +0x33C, what whom it is played around did as it began
    bool m_has_exit = false;                 // +0x340, m_exit_from is kept
    CameraStand m_exit_from;                 // +0x344
    bool m_has_next = false;                 // +0x368, m_next is kept
    CameraStand m_next;                      // +0x36C, where the next controller wants to be
    bool m_stays = false;                    // +0x390, m_ground doesn't change any more, as another action began
    Vector3 m_ground{0, 0, 0};               // +0x394, where its joint "DC_Floor" is: the file's places are from there
    Ear m_ear = Ear::kNearPlayer;             // +0x3A0, "SoundListener", which no file gives: so the level is heard from where the file has the camera
    bool m_next_moves = false;               // +0x3A1, "UpdateGoalParamsOnExitInterpolation": m_next is looked for again in every step
    bool m_loops = false;                    // +0x3A2, "LoopAnim"
    bool m_time_of_other = false;            // +0x3A3, "UseRelativeAnimTime": its time is that of m_around's action, and without one it stands
    StringId m_sub_area;                     // +0x3A4, whose parts stay on while it plays

 private:
    void let_go();                           // of the file
    void take_side(const script::Properties& options, CEntity& around);   // which of the file's cameras, and how it is turned. Inline in take_file
    void find_ground(CEntity& around);       // inline in look_for
    void forget_ground();                    // inline in two
    void start();                            // @ 0x001A8F5C
    void finish();                           // @ 0x001A9218
    void play_now();                         // inline in both and the step: no more going there
    float length() const;                    // inline in two
};

// From one to the other by a sine, fast at first.
float by_sine(float share, float from, float to);
Vector3 by_sine(float share, const Vector3& from, const Vector3& to);

// How wide a camera sees that sees `high`, both in degrees, on a screen of 5 by 3. @ 0x005838A0
float field_across(float high);

}  // namespace msr::game
