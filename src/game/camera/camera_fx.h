// What shakes the camera. A script makes the presets when the game starts, and the game plays one by its name (camera_presets.h).
// docs/game-object.md, "The camera's presets".
#pragma once
#include <cstdint>

#include "game/base/string.h"
#include "game/base/string_id.h"
#include "game/math/vector3.h"
#include "game/reflection/class.h"

namespace msr::game {

struct CameraStand;

// vtable 0x006E0A78
class CCameraFX : public CTypedObject {
 public:
    static constexpr uint32_t k3dsSize = 0x18;
    static CClass s_class;   // @ 0x0079A238
    static void declare(Declare<CCameraFX>& d);
    const CClass* get_class() const override { return &s_class; }

    // Moves where the camera stands, for this picture only.
    virtual void step(float /*delta*/, CameraStand& /*stand*/) {}    // vtable +0x14. @ 0x0059C348
    virtual bool over() const { return true; }                       // vtable +0x18. @ 0x0059C27C
    virtual void start() {}                                          // vtable +0x1C, from the beginning. @ 0x0059C2F0
    virtual void forget_direction() {}                               // vtable +0x20. @ 0x0059C344

    StringId id;                 // +0x08
    Vector3 direction{0, 0, 0};  // +0x0C, given when it is played (0x0026EFC0)
};

// vtable 0x006CE0F8
class CCameraFX_Shake : public CCameraFX {
 public:
    static constexpr uint32_t k3dsSize = 0x24;
    static CClass s_class;   // @ 0x0079A4F4
    static void declare(Declare<CCameraFX_Shake>& d);
    const CClass* get_class() const override { return &s_class; }

    void step(float delta, CameraStand& stand) override;             // its time, at most a 30th of a second. @ 0x002D4968
    bool over() const override { return is_over; }                   // @ 0x002D48A0, 0x0037F420, 0x00391F2C, 0x0035D6D8, 0x003B35AC
    void start() override { time_passed = 0, is_over = false; }      // @ 0x002D4904
    void forget_direction() override { direction = {0, 0, 0}; }      // @ 0x002D4950

    float time = 0;              // +0x18
    float time_passed = 0;       // +0x1C
    bool is_over = false;        // +0x20
};

// vtable 0x006D4B4C
class CCameraFX_CrossShake : public CCameraFX_Shake {
 public:
    static constexpr uint32_t k3dsSize = 0x2C;
    static CClass s_class;   // @ 0x0079A2C4
    static void declare(Declare<CCameraFX_CrossShake>& d);
    const CClass* get_class() const override { return &s_class; }

    void step(float delta, CameraStand& stand) override;             // @ 0x0037F5D8

    float distance = 0;          // +0x24
    int32_t iterations = 0;      // +0x28. Playing it reads this as a float (0x0037F60C)
};

// vtable 0x006D5BDC
class CCameraFX_MotionShake : public CCameraFX_Shake {
 public:
    static constexpr uint32_t k3dsSize = 0x2C;
    static CClass s_class;   // @ 0x0079A350
    static void declare(Declare<CCameraFX_MotionShake>& d);
    const CClass* get_class() const override { return &s_class; }

    void step(float delta, CameraStand& stand) override;             // @ 0x00392030

    float distance = 0;                // +0x24
    StringId function{"SqooooooszI"};  // +0x28, a curve
};

// vtable 0x006D32E8
class CCameraFX_RandShake : public CCameraFX_Shake {
 public:
    static constexpr uint32_t k3dsSize = 0x40;
    static CClass s_class;   // @ 0x0079A3DC
    static void declare(Declare<CCameraFX_RandShake>& d);
    const CClass* get_class() const override { return &s_class; }

    void step(float delta, CameraStand& stand) override;             // @ 0x0035D96C
    void start() override;                                           // @ 0x0035D758

    StringId function;           // +0x24, a curve
    float distance = 0;          // +0x28
    float twist = 0;             // +0x2C
    Vector3 drawn{0, 0, 0};      // +0x30, at random up to the distance (0x0035D758)
    float drawn_twist = 0;       // +0x3C

 private:
    void draw(float curve);
};

// vtable 0x006D7FD8
class CCameraFX_RotationShake : public CCameraFX_Shake {
 public:
    static constexpr uint32_t k3dsSize = 0x40;
    static CClass s_class;   // @ 0x0079A468
    static void declare(Declare<CCameraFX_RotationShake>& d);
    const CClass* get_class() const override { return &s_class; }

    void step(float delta, CameraStand& stand) override;             // @ 0x003B3704

    float amplitude = 0;             // +0x24, in degrees
    String function{"SqooooooszI"};  // +0x28, a curve
    bool centered = false;           // +0x3C, about the player instead of the camera
};

}  // namespace msr::game
