#include "game/camera/camera_fx.h"

#include <bit>
#include <cmath>

#include "crt/arm_float.h"
#include "crt/random.h"
#include "game/camera/camera_controller.h"
#include "game/engine/easing.h"
#include "game/engine/game_steps.h"
#include "game/math/directions.h"
#include "game/math/vector2.h"
#include "game/reflection/declare.h"
#include "game/world/entity.h"
#include "game/world/entity_lists.h"

namespace msr::game {
namespace {

using crt::canonical;

constexpr float kLongestStep = 0x1.111112p-5f;      // 0.0333, at 0x002D49A8
constexpr float kEachRandom = 0x1.0002p-15f;        // 1 / 32767, at 0x0035DB3C

Vector3 cross(const Vector3& a, const Vector3& b) {
    return {canonical(canonical(a.y * b.z) - canonical(a.z * b.y)), canonical(canonical(a.z * b.x) - canonical(a.x * b.z)), canonical(canonical(a.x * b.y) - canonical(a.y * b.x))};
}

void add(Vector3& to, const Vector3& way, float a, float b, float c = 1.0f) {
    const auto by = [&](float each) { return canonical(canonical(canonical(each * a) * b) * c); };
    to = {canonical(to.x + by(way.x)), canonical(to.y + by(way.y)), canonical(to.z + by(way.z))};
}

// How strong it is after that much of its time.
float strength(float passed, float time, const char* curve) {
    const float share = canonical(passed / time);
    return follow_curve(share <= 0 ? 0.0f : crt::lt_or_nan(share, 1.0f) ? share : 1.0f, curve);
}

// A bow: across at the top, down on a slant, across at the bottom, and up on the other slant. @ 0x0037F510
void bow(float share, float& across, float& up) {
    constexpr float kRound = 0x1.3504f4p+2f, kSlant = 0x1.6a09e6p+0f, kBottom = 0x1.3504f4p+1f, kUpAgain = 0x1.b504f4p+1f;   // 2 + 2 roots of 2, the root of 2, 1 and 2 more
    float at = canonical(canonical(share * kRound) - canonical(kSlant * 0.5f));
    if (at < 0) at = canonical(at + kRound);
    const auto side = [](float of) { return canonical(canonical(of - 0.5f) * 2.0f); };
    if (std::bit_cast<int32_t>(at) <= 0x3F800000) {
        across = side(at), up = 1.0f;
    } else if (at > kBottom && at <= kUpAgain) {
        across = side(canonical(at - kBottom)), up = -1.0f;
    } else {
        across = up = side(canonical(canonical(at - (at > kBottom ? kUpAgain : 1.0f)) / kSlant));
    }
}

}  // namespace

constinit CClass CCameraFX::s_class = a_class<CCameraFX, CTypedObject>("CCameraFX");
constinit CClass CCameraFX_Shake::s_class = a_class<CCameraFX_Shake, CCameraFX>("CCameraFX_Shake");
constinit CClass CCameraFX_CrossShake::s_class = a_class<CCameraFX_CrossShake, CCameraFX_Shake>("CCameraFX_CrossShake");
constinit CClass CCameraFX_MotionShake::s_class = a_class<CCameraFX_MotionShake, CCameraFX_Shake>("CCameraFX_MotionShake");
constinit CClass CCameraFX_RandShake::s_class = a_class<CCameraFX_RandShake, CCameraFX_Shake>("CCameraFX_RandShake");
constinit CClass CCameraFX_RotationShake::s_class = a_class<CCameraFX_RotationShake, CCameraFX_Shake>("CCameraFX_RotationShake");

// @ 0x0059C2F4
void CCameraFX::declare(Declare<CCameraFX>& d) { d.field<&CCameraFX::id>("m_sID", ""); }

// @ 0x002D491C
void CCameraFX_Shake::declare(Declare<CCameraFX_Shake>& d) { d.field<&CCameraFX_Shake::time>("m_fTime", 0.0f); }

// @ 0x0037F47C
void CCameraFX_CrossShake::declare(Declare<CCameraFX_CrossShake>& d) {
    using C = CCameraFX_CrossShake;
    d.field<&C::distance>("m_fDistance", 0.0f);
    d.field<&C::iterations>("m_fIterations", 0);
}

// @ 0x00391F98
void CCameraFX_MotionShake::declare(Declare<CCameraFX_MotionShake>& d) {
    using C = CCameraFX_MotionShake;
    d.field<&C::distance>("m_fDistance", 0.0f);
    d.field<&C::function>("m_sFunction", "SqooooooszI");
}

// @ 0x0035D898
void CCameraFX_RandShake::declare(Declare<CCameraFX_RandShake>& d) {
    using C = CCameraFX_RandShake;
    d.field<&C::function>("m_sFunction", "");
    d.field<&C::distance>("m_fDistance", 0.0f);
    d.field<&C::twist>("m_fTwist", 0.0f);
}

// @ 0x003B3620
void CCameraFX_RotationShake::declare(Declare<CCameraFX_RotationShake>& d) {
    using C = CCameraFX_RotationShake;
    d.field<&C::amplitude>("m_fAmplitude", 0.0f);
    d.field<&C::function>("m_sFunction", "SqooooooszI");
    d.field<&C::centered>("m_bCentered", false);
}

void CCameraFX_Shake::step(float delta, CameraStand&) {
    time_passed = canonical((crt::ge_or_nan(delta, kLongestStep) ? kLongestStep : delta) + time_passed);
    if (time >= 0 && time_passed > time) is_over = true;
}

// `iterations` is a whole number that is read as a float, so it is as good as 0 and the share always 0: it stands still, a little off.
void CCameraFX_CrossShake::step(float delta, CameraStand& stand) {
    if (!is_over) {
        const float rounds = canonical(time_passed / canonical(time / std::bit_cast<float>(iterations)));
        float across = 0, up = 0;
        bow(canonical(rounds - static_cast<float>(crt::to_s32(rounds))), across, up);
        if (distance > 0) {
            const Vector3 side = cross(stand.direction, {0, 1, 0}), above = cross(side, stand.direction);
            add(stand.position, side, across, distance);
            add(stand.position, above, up, distance);
        }
    }
    CCameraFX_Shake::step(delta, stand);
}

void CCameraFX_MotionShake::step(float delta, CameraStand& stand) {
    if (!is_over) {
        const float curve = function.empty() ? 1.0f : strength(time_passed, time, function.c_str());
        if (distance > 0) {
            const Vector3 along = stand.direction, side = cross(along, {0, 1, 0}), above = cross(side, along);
            add(stand.position, side, direction.x, distance, curve);
            add(stand.position, above, direction.y, distance, curve);
            add(stand.position, along, direction.z, distance, curve);
        }
    }
    CCameraFX_Shake::step(delta, stand);
}

// Four random numbers of the game's one sequence, in this order: x, y, z, the twist.
void CCameraFX_RandShake::draw(float curve) {
    const auto share = [] { return canonical(static_cast<float>(crt::random() & 0x7FFF) * kEachRandom); };
    const auto off = [&] { return canonical(canonical(-distance + canonical(share() * canonical(distance + distance))) * curve); };
    drawn.x = off(), drawn.y = off(), drawn.z = off();
    drawn_twist = canonical(canonical(twist + canonical(share() * canonical(-twist - twist))) * curve);
}

// What is drawn here is drawn anew before it is used.
void CCameraFX_RandShake::start() {
    CCameraFX_Shake::start();
    draw(function.empty() ? 1.0f : follow_curve(canonical(time_passed / time), function.c_str()));
}

void CCameraFX_RandShake::step(float delta, CameraStand& stand) {
    if (!is_over && !(crt::gt_or_nan(time, 0) && crt::gt_or_nan(time_passed, time))) {
        draw(function.empty() ? 1.0f : follow_curve(canonical(time_passed / time), function.c_str()));
        stand.position = {canonical(stand.position.x + drawn.x), canonical(stand.position.y + drawn.y), canonical(stand.position.z + drawn.z)};
        stand.roll = canonical(stand.roll + drawn_twist);
    }
    CCameraFX_Shake::step(delta, stand);
}

void CCameraFX_RotationShake::step(float delta, CameraStand& stand) {
    const float curve = is_over || !*function.c_str() ? 1.0f : strength(time_passed, time, function.c_str());
    if (!is_over && amplitude > 0) {
        const Vector3 about = one_long({-direction.y, -direction.x, direction.z});
        const float most = canonical(amplitude * curve);
        const auto angle = [most](float each) { return canonical(canonical(canonical(each * most) * 0x1.921fb6p+1f) * 0x1.6c16c2p-8f); };
        const Vector3 looks = angles_to(stand.direction);
        const Vector3 way = turned(turned(Vector3{0, 0, 1}, {angle(about.x), angle(about.y), angle(about.z)}), looks);
        const CEntity* const player = centered ? game_entities().m_player.get() : nullptr;
        if (player) {                                // as far from her as before, on the other line
            const Vector3 at = stand.position, &along = stand.direction, her = player->place.place();
            const Vector3 on{canonical(at.x + canonical(along.x * 500.0f)), canonical(at.y + canonical(along.y * 500.0f)), canonical(at.z + canonical(along.z * 500.0f))};
            const Vector3 near = nearest_on_line(at, on, {her.x, canonical(player->mC8 + her.y), her.z});
            const float x = canonical(near.x - at.x), y = canonical(near.y - at.y), z = canonical(near.z - at.z);
            const float far = canonical(std::sqrt(canonical(canonical(canonical(x * x) + canonical(y * y)) + canonical(z * z))));
            stand.position = {canonical(near.x - canonical(way.x * far)), canonical(near.y - canonical(way.y * far)), canonical(near.z - canonical(way.z * far))};
        }
        stand.direction = way;
    }
    CCameraFX_Shake::step(delta, stand);
}

}  // namespace msr::game
