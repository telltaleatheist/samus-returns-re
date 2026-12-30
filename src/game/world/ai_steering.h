// A creature flies along a path as something heavy does: its navigation's mode 4. docs/ai.md, "Steering".
#pragma once
#include "game/world/ai_path_following.h"

namespace msr::game {

// Its speed turns toward the next place little by little; it brakes to turn back and before corners, and keeps off what is on some layers.
// The path, and the way to it, are those of the mode that it derives from. vtable 0x006DFEE0. @ 0x004461B8
class SteeringMode : public FollowingMode {
 public:
    SteeringMode() : FollowingMode(Kind::kSteer) {}
    void begins(Kind before) override;                               // @ 0x00445EF8
    void step(float delta) override;                                 // @ 0x00445BF4
    void take(const NavigationOrder& order, bool all) override;      // @ 0x00445438, 0x00445F28

    // It goes against the way that it is to go, by the cosine of the angle between, and not slowly; never on a path of more than two places. @ 0x00444CDC
    bool turns_back(float below) const;

    NavigationOrder m_to_steer;                      // +0x1090, of the orders of its own kind
    Vector2 m_speed{0, 0};                           // +0x1170, as a share of its speed
    Vector2 m_wanted_speed{0, 0};                    // +0x1178

 private:
    void steer(float delta, const Vector2& here);    // @ 0x00444E2C
    // Off each thing on those layers that its collider "SteeringRepulsion", a circle, touches: the nearer it is the harder. @ 0x004456B8
    void keep_off(float delta, float strength, const Vector2& here, uint16_t layers);
};

}  // namespace msr::game
