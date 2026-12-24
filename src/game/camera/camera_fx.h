// What shakes the camera. A script makes the presets when the game starts, and the game plays one by its name.
// docs/game-object.md, "The camera's presets", has the functions that play them, which aren't ported.
#pragma once
#include <cstdint>

#include "game/base/string.h"
#include "game/base/string_id.h"
#include "game/math/vector3.h"
#include "game/reflection/class.h"

namespace msr::game {

// vtable 0x006E0A78
class CCameraFX : public CTypedObject {
 public:
    static constexpr uint32_t k3dsSize = 0x18;
    static CClass s_class;   // @ 0x0079A238
    static void declare(Declare<CCameraFX>& d);
    const CClass* get_class() const override { return &s_class; }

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

    StringId function;           // +0x24, a curve
    float distance = 0;          // +0x28
    float twist = 0;             // +0x2C
    Vector3 drawn{0, 0, 0};      // +0x30, at random up to the distance (0x0035D758)
    float drawn_twist = 0;       // +0x3C
};

// vtable 0x006D7FD8
class CCameraFX_RotationShake : public CCameraFX_Shake {
 public:
    static constexpr uint32_t k3dsSize = 0x40;
    static CClass s_class;   // @ 0x0079A468
    static void declare(Declare<CCameraFX_RotationShake>& d);
    const CClass* get_class() const override { return &s_class; }

    float amplitude = 0;             // +0x24, in degrees
    String function{"SqooooooszI"};  // +0x28, a curve
    bool centered = false;           // +0x3C
};

}  // namespace msr::game
