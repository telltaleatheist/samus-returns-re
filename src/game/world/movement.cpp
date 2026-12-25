#include "game/world/movement.h"

#include <cmath>

#include "crt/arm_float.h"
#include "game/collision/plane.h"
#include "game/reflection/declare.h"
#include "game/world/action_tags.h"
#include "game/world/entity.h"

namespace msr::game {

using crt::canonical;
using plane::whole;

constinit CClass CCharClassMovementComponent::s_class = a_class<CCharClassMovementComponent, CCharClassComponent>("CCharClassMovementComponent");

// @ 0x003FF600
void CCharClassMovementComponent::declare(Declare<CCharClassMovementComponent>& d) {
    using C = CCharClassMovementComponent;
    d.property<&C::motion_speed>("m_fMotionSpeed", 0.0f);
    d.property<&C::friction>("m_fPhysicsVelocityFriction", 0.0f);
}

constinit CClass CMovementComponent::s_class = an_abstract_class<CMovementComponent, CComponent>("CMovementComponent");

void CMovementComponent::declare(Declare<CMovementComponent>& d) { d.read_only<&CMovementComponent::is_flying>("bIsFlying"); }   // @ 0x00344698

const CCharClassMovementComponent& CMovementComponent::settings_of_it() const {
    static const CCharClassMovementComponent kPlain;
    return settings && is_a(*settings, &CCharClassMovementComponent::s_class) ? static_cast<const CCharClassMovementComponent&>(*settings) : kPlain;
}

void CMovementComponent::start() { farthest = interval > 0 ? canonical(entity->mC0 / interval) : 0x1.e43e92p63f; }   // that from 0x00343C54

void CMovementComponent::left(ScenarioEntities&) { kept_touch.m_collider = {}, kept_touch.m_contact.m_says = 0; }

void CMovementComponent::take_step(float delta) {
    last_way = way;
    last_look = look;
    last_how_much = how_much;
    was_in_air = in_air;
    constexpr int32_t kHardly = 0x34000000;              // 1.2e-7
    if (const float friction = settings_of_it().friction; whole(friction) > kHardly && whole(speed.x * speed.x + speed.y * speed.y + speed.z * speed.z) > kHardly) {
        const float lost = canonical(friction * delta), share = 1.0f < lost ? 1.0f : lost;
        set_speed({canonical(speed.x - canonical(speed.x * share)), canonical(speed.y - canonical(speed.y * share)),
                   canonical(speed.z - canonical(speed.z * share))});
    }
    float& seconds = in_air ? seconds_in_air : seconds_on_ground;
    (in_air ? seconds_on_ground : seconds_in_air) = 0;
    seconds = canonical(seconds + delta);
}

void CMovementComponent::step(float delta) {
    CComponent::step(delta);
    // Left out: Samus's own time while the game's is slowed (0x002DD0C0, asked while the game object's +0x128 is above 0).
    take_step(delta);
    speed = {canonical(speed.x + canonical(added.x * delta)), canonical(speed.y + canonical(added.y * delta)), canonical(speed.z + canonical(added.z * delta))};
    added = more_speed = {0, 0, 0};
}

bool CMovementComponent::falls() const { return has_gravity && !(entity->actor_class && action_has(*entity, "Ignore Gravity")); }

void CMovementComponent::add_gravity() {
    if (!falls() || is_flying()) return;
    added = {canonical(added.x + canonical(kDown.x * gravity)), canonical(added.y + canonical(kDown.y * gravity)),
             canonical(added.z + canonical(kDown.z * gravity))};
}

void CMovementComponent::stop(bool) {
    how_much = 0;
    speed = more_speed = added = real_speed = {0, 0, 0};
    m80 = true;
    in_air = false;
    gravity = kGravity;
}

void CMovementComponent::ask_for(const Vector3* to, const Vector3* to_look, const float* much) {
    if (to) way = *to;
    if (to_look) look = *to_look;
    if (much) how_much = *much;
}

void CMovementComponent::keep_touch(const Touch& given) {
    kept_touch = given;
    if (given.m_collider) keep_ground(given);
}

void CMovementComponent::start_over_from_here() {
    origin = entity->place.place();
    real_speed = {0, 0, 0};
    real_speed_length = 0;
}

bool CMovementComponent::goes_through_all() const { return entity->actor_class && (through_all || action_has(*entity, "Ignore Collision")); }
bool CMovementComponent::keeps_its_angles() const { return action_has(*entity, "Ignore Rotation"); }
// FIX (A): one that no entity has isn't. The original's getter (0x005E58CC) reads through null.
bool CMovementComponent::is_flying() const { return entity && action_has(*entity, "Flying"); }
// Left out: the factor of the action's "Tweak Motion Speed".
float CMovementComponent::motion_speed() const { return settings_of_it().motion_speed; }

void CMovementComponent::set_speed(const Vector3& to) {
    speed = to;
    if (whole(speed.y) > whole(kSpeedUp)) leave_ground();
}

void CMovementComponent::leave_ground() {
    if (in_air) return;
    in_air = true;
    air_changed();
}

void CMovementComponent::count_through_creatures(float delta) {
    float& left = through_creatures_seconds;
    if (left > 0) left = canonical(left - delta), left = left > 0 ? left : 0;
    through_creatures = left > 0 || action_has(*entity, "Ghost Time");
}

// Left out: what its life says, that nothing can hurt it for a time (0x005A9960).
bool CMovementComponent::goes_through_creatures() const { return through_creatures || entity->is_going; }

Vector3 CMovementComponent::along_floor(bool in_air, const Touch& floor) {
    const Vector3& toward = floor.m_contact.m_toward;
    const Vector3 up = !in_air && floor.m_collider ? Vector3{-toward.x, -toward.y, -toward.z} : Vector3{0, 1, 0};
    return {canonical(up.y - up.z * 0.0f), canonical(up.z * 0.0f - up.x), canonical(up.x * 0.0f - up.y * 0.0f)};
}

void CMovementComponent::find_real_speed(float delta) {
    real_speed = {0, 0, 0};
    if (delta > 0) {
        const Vector3 at = entity->place.place();
        const float by = canonical(1.0f / delta);
        real_speed = {canonical(canonical(at.x - origin.x) * by), canonical(canonical(at.y - origin.y) * by), canonical(canonical(at.z - origin.z) * by)};
    }
    real_speed_length = canonical(std::sqrt(real_speed.x * real_speed.x + real_speed.y * real_speed.y + real_speed.z * real_speed.z));
}

void CMovementComponent::placed(const Vector3&) { start_over_from_here(); }

void CMovementComponent::turned(const Vector3& angles) {     // inline at 0x001D7288
    origin_angles = angles;
    look = {angles.y > 0 ? 1.0f : -1.0f, 0, 0};
}

// Left out: "OriginPos" and "OriginAng", which give and take an address, and "ConfrontedTo", whether it and another entity look at each other.
int32_t CMovementComponent::call(FunctionCall& given) {
    static const StringId kHowMuch("fSpeed"), kIsOnAir("IsOnAir"), kGravityEnabled("GravityEnabled"), kCurrentPos("CurrentPos"),
        kGroundHeight("LastValidZDepth"), kInitialAng("InitialAng"), kNavigation("SetSpecificNavigationParameters"), kDirX("DirX"), kViewDirX("ViewDirX"),
        kPosX("PosX"), kAngY("AngY");
    const StringId& name = given.function;
    MemoryStream& values = given.arguments;
    const auto take = [&values](void* to, uint32_t size) { return values.read(to, size) ? 1 : 0; };
    const auto give = [&values](const auto& value) { return values.write(&value, sizeof value) ? 1 : 0; };
    if (given.m30) {                                     // it is told something
        values.move_to(0);
        if (name == kHowMuch) return take(&how_much, 4);
        if (name == kGravityEnabled) {
            uint8_t on = has_gravity;
            const int32_t taken = take(&on, 1);
            has_gravity = on != 0;
            return taken;
        }
        if (name == kGroundHeight) return take(&last_ground_height, 4);
        if (name == kDirX) return take(&way.x, 4);
        if (name == kViewDirX) return take(&look.x, 4);
        if (name == kInitialAng) {
            Vector3 angles{0, 0, 0};
            take(&angles, sizeof angles);
            entity->face(angles);
            return 1;
        }
    } else {
        if (name == kIsOnAir) return give(in_air);
        if (name == kGravityEnabled) return give(has_gravity);
        if (name == kCurrentPos) return give(entity->place.place());
        if (name == kGroundHeight) return give(last_ground_height);
        if (name == kDirX) return give(way.x);
        if (name == kViewDirX) return give(look.x);
        if (name == kPosX) return give(entity->place.place().x);
        if (name == kAngY) return give(entity->place.angles().y);
    }
    if (name == kNavigation) {
        values.move_to(0);
        take(&entity->mC0, 4);
        take(&entity->mCC, sizeof entity->mCC);
        return 1;
    }
    return CComponent::call(given);
}

}  // namespace msr::game
