// What moves the camera: it follows Samus, looks at a boss, plays a file. A camera has twelve, of which the first at play moves it. docs/scene.md,
// "The game's own camera".
#pragma once
#include <cstdint>

#include "game/base/string_id.h"
#include "game/math/vector3.h"
#include "game/reflection/class.h"

namespace msr::game {

class CCameraComponent;
class CEntity;
struct CameraObject;

// What the game itself wants to be called as a file begins to move the camera, and at its end; null for nothing.
struct CameraCalls {
    void (*at_start)() = nullptr;
    void (*at_end)() = nullptr;
};

// How a camera stands and looks.
struct CameraStand {
    static constexpr uint32_t k3dsSize = 0x24;
    Vector3 position{0, 0, 0};    // +0x00
    Vector3 direction{0, 0, 0};   // +0x0C
    float field = 45.0f;          // +0x18, how wide it sees, in degrees
    float roll = 0;               // +0x1C
    float depth = 0;              // +0x20, CameraView's m44, 1 at least
};

// vtable 0x006CBC30
class CCameraCtrl : public CTypedObject {
 public:
    static constexpr uint32_t k3dsSize = 0x9C;
    static CClass s_class;   // @ 0x0079A088
    static void declare(Declare<CCameraCtrl>& d);
    const CClass* get_class() const override { return &s_class; }

    CCameraCtrl() = default;                                         // @ 0x0024D170

    // It belongs to that part from now on, and stands and wants to stand there. @ 0x0024C400
    void set_up(CCameraComponent& of, const StringId& its_name, const Vector3& position, const Vector3& direction);

    // It gets the camera, and stands as that does. If it doesn't ease, the camera jumps to where it wants to be. vtable +0x18. @ 0x0024CF88
    virtual void begin(CameraObject& camera);
    virtual void end();                                              // it has the camera no more. vtable +0x1C. @ 0x0024D14C
    virtual void aim(float delta, bool jumps);                       // looks for where it wants to be. vtable +0x20. @ 0x0024CF18
    virtual void take_field();                                       // its part's field and roll. vtable +0x24. @ 0x0024C640
    virtual void step(float delta);                                  // vtable +0x28. @ 0x0024CD5C
    virtual bool is_over() const { return !m_enabled; }              // vtable +0x2C. @ 0x0024C5A4
    virtual void came() {}                                           // among those at play. vtable +0x34. @ 0x0024C638
    virtual void went() {}                                           // from there. vtable +0x38. @ 0x0024C66C
    virtual void jump_next() {}                                      // in its next step. vtable +0x3C. @ 0x0024D144
    virtual void jump();                                             // to where it wants to be. vtable +0x40. @ 0x0024CCA0
    virtual void start_over() {}                                     // vtable +0x44. @ 0x0024C5BC
    virtual void want_position(const Vector3& to) { m_wanted.position = to; }     // vtable +0x4C. @ 0x0024C61C
    virtual void want_direction(const Vector3& to) { m_wanted.direction = to; }   // vtable +0x50. @ 0x0024C600
    // Where the level is heard from meanwhile: between it and the player, where it stands, or at what it looks at. vtable +0x58. @ 0x0059FE44
    enum class Ear : uint8_t { kNearPlayer = 0, kAtCamera = 1, kAtTarget = 2 };
    virtual Ear ear() const { return Ear::kNearPlayer; }
    virtual void ease(float share);                                  // by that share of the way, 1: all of it. vtable +0x5C. @ 0x0024CB64

    // It stands as its camera does. Inline at 0x001C6B84, 0x0024CF88
    void stand_as(CameraObject& camera);
    // The camera stands as it does, at once; its field and roll only when asked. Inline at the same two
    void place_camera(bool with_field) const;

    // How it goes to where it wants to be.
    enum Pace : uint8_t { kInRounds = 0, kByTime = 1, kAtOnce = 2 };

    bool m_enabled = true;                   // +0x08, m_bEnabled
    CameraObject* m_camera = nullptr;        // +0x0C, null while it has none
    StringId m_name;                         // +0x10, a String in the original
    int32_t m_rank = 0;                      // +0x24, the highest at play has the camera
    float m_time = 0;                        // +0x28, seconds since it got the camera
    float m_seen_field = 0;                  // +0x2C, the camera's field when CCameraBoundaryCtrl last asked
    bool m_has_camera = false;               // +0x30
    bool m_yields = false;                   // +0x31, one that takes the camera from it ends it
    CameraStand m_now;                       // +0x34
    CameraStand m_wanted;                    // +0x58
    bool m_eases = true;                     // +0x7C, when it gets the camera
    uint8_t m_pace = kByTime;                // +0x7D
    float m_since_round = 1.0f;              // +0x80
    float m_round = 0x1.333334p-3f;          // +0x84, 0.15 seconds, between two looks for where it wants to be
    float m_share = 0;                       // +0x88, of the way, in this step
    CCameraComponent* m_part = nullptr;      // +0x8C, a handle in the original
    ObjectRef m_level_camera;                // +0x90, the level's camera it was last asked for by, or null
    float m_own_interp = -1.0f;              // +0x94
    float m_interp = -1.0f;                  // +0x98, how fast it goes; 0 or less: as its part says

 protected:
    // How deep it looks: as far as the player is away, less 500. Or as far as another, less so much; 1 without one.
    float wanted_depth() const;
    float wanted_depth(const CEntity* whose, float less) const;      // left out: one that is set (the part's +0x38). @ 0x0024CADC, 0x002E9D80
};

}  // namespace msr::game
