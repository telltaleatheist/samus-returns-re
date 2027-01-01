// What is seen of an entity goes to where it is bit by bit. docs/smoothing.md.
#pragma once
#include <cstdint>

#include "game/math/vector3.h"
#include "game/world/component.h"

namespace msr {
class NamedValues;
}

namespace msr::game {

// Order 3500, so after the movement and before the model. vtable 0x006D8464
class CInterpolationComponent : public CComponent {
 public:
    static constexpr uint32_t k3dsSize = 0x84;
    static CClass s_class;   // @ 0x0079B344
    static void declare(Declare<CInterpolationComponent>&) {}        // @ 0x003B774C
    const CClass* get_class() const override { return &s_class; }

    enum class How : int32_t {
        kEased,                                      // nearer in each step, by a share of what is left
        kBetweenSteps,                               // between the last two places of a movement that doesn't step as often as this
        kAtOnce,
        kInAction                                    // only of the turn, and only for an action to ask for: from the first to the last frame of its tag
    };

    CInterpolationComponent() = default;                             // @ 0x003B849C
    void renew() override;                                           // @ 0x003B76F8
    void step(float delta) override;                                 // @ 0x003B78D4
    int32_t call(FunctionCall& given) override;                      // "Pos" and "Ang": three numbers in the call itself, for which the original has a pointer in it. @ 0x003B8264
    void happened(int16_t kind, NamedValues& with);                  // of an action: 21, how its place is eased for a time; 22, its turn. vtable +0x74. @ 0x003B77E0
    void placed(const Vector3& at) override { m_place = at; }        // inline in 0x001D73E0
    void turned(const Vector3& angles) override { m_angles = angles; }   // inline in 0x001D7200
    void ease_place_for(float seconds, float speed);                 // as it is now after that. Inline in 0x003A66B0

    Vector3 m_place{0, 0, 0};                        // +0x30, seen
    Vector3 m_angles{0, 0, 0};                       // +0x3C, seen; radians
    float m_place_seconds = 0;                       // +0x48, left until m_how_after counts
    float m_turn_seconds = 0;                        // +0x4C, the same
    How m_how = How::kBetweenSteps;                  // +0x50
    How m_how_after = How::kBetweenSteps;            // +0x54
    float m_speed = 1.0f;                            // +0x58, how much of what is left it goes in a second
    How m_how_turned = How::kBetweenSteps;           // +0x5C
    How m_how_turned_after = How::kBetweenSteps;     // +0x60; set, but m_how_after is taken in its place
    float m_turn_speed = 1.0f;                       // +0x64
    int32_t m_turns_since = -1;                      // +0x68, the first frame of the tag that turns it; -1 without one
    Vector3 m_turns_from{0, 0, 0};                   // +0x6C
    float m_depth_seconds = 0;                       // +0x78, for which its depth is the next; nothing found sets them
    float m_depth = 0;                               // +0x7C
    bool m_has_stepped = false;                      // +0x80

 private:
    void step_place(float delta, float between, const Vector3& from, const Vector3& to);
    bool step_turn(float delta, float between);      // false when it stays, and isn't brought within half a turn
    float between_steps() const;                     // how far it is from the last step of the movement to the next, 0 to 1. vtable +0x80. @ 0x003B7750
    Vector3 around_as_asked(Vector3 to, const Vector3& from, const NamedValues* asked) const;
};

// Never made; preserved. Samus's, by its name, and the same as the other in all it does. vtable 0x006D4F0C
class CPlayerInterpolation final : public CInterpolationComponent {
 public:
    static CClass s_class;   // @ 0x0079B3D0
    static void declare(Declare<CPlayerInterpolation>&) {}           // @ 0x00382A00
    const CClass* get_class() const override { return &s_class; }    // @ 0x005B8FC4; made @ 0x003829C0
};

CInterpolationComponent* interpolation_of(const CEntity& entity);    // or null
// Where it is seen, and turned as it is seen, for who looks at it: its own place and angles without the part.
Vector3 seen_place(const CEntity& entity);                           // ours looks each time, the original only once it was placed again. @ 0x0019B350
Vector3 shown_place(const CEntity& entity);                          // the same, but its own while the part is off. @ 0x005E2FA0
Vector3 shown_angles(const CEntity& entity);                         // @ 0x005E2F40
bool shows_its_turn(const CEntity& entity, float within);            // it is seen turned as it is, about y. Inline in 0x005B7974, 0x005BFDEC and more

}  // namespace msr::game
