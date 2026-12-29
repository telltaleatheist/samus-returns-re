#include "game/world/movement.h"

#include <cmath>
#include <optional>

#include "crt/arm_float.h"
#include "crt/float_math.h"
#include "game/collision/collider.h"
#include "game/collision/plane.h"
#include "game/graphics/animation_tree.h"
#include "game/reflection/declare.h"
#include "game/world/action_tags.h"
#include "game/world/animation_component.h"
#include "game/world/entity.h"
#include "game/world/life_component.h"
#include "game/world/player_in_water.h"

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
    if (is_slowed(*entity)) delta = canonical(delta * g_slowed_time);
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
    push = {0, 0, 0};
    push_leaves = {1, 1, 1};
    push_seconds = 0;
}

void CMovementComponent::renew() {
    CComponent::renew();
    stop(true);
    seconds_in_air = seconds_on_ground = 0;
    kept_touch.m_collider = nullptr;
    kept_touch.m_contact.m_says = 0;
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

float CMovementComponent::motion_speed() const {
    static const uint32_t kFactor = name_hash("Factor");
    const float speed = settings_of_it().motion_speed;
    const ActionCall::Span* const tweak = action_tag(*entity, "Tweak Motion Speed");
    if (!tweak || !tweak->arguments) return speed;
    float factor = 1.0f;
    tweak->arguments->get(kFactor, &factor);
    return canonical(speed * factor);
}

void CMovementComponent::push_to(const Vector3& to, float seconds) {
    const Vector3 from = entity->place.place();
    const float rate = 1.0f / seconds;
    push = {canonical((to.x - from.x) * rate), canonical((to.y - from.y) * rate), canonical((to.z - from.z) * rate)};
    push_leaves = {0, 0, 0};
    push_seconds = seconds;
}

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

bool CMovementComponent::goes_through_creatures() const {
    const CLifeComponent* const life = life_of(*entity);
    return through_creatures || entity->is_going || (life && life->cannot_be_hurt());
}

Vector3 CMovementComponent::along_floor(bool in_air, const Touch& floor) {
    const Vector3& toward = floor.m_contact.m_toward;
    const Vector3 up = !in_air && floor.m_collider ? Vector3{-toward.x, -toward.y, -toward.z} : Vector3{0, 1, 0};
    return {canonical(up.y - up.z * 0.0f), canonical(up.z * 0.0f - up.x), canonical(up.x * 0.0f - up.y * 0.0f)};
}

Vector3 CMovementComponent::looking_angles(const Vector3&) const { return angles_along(look); }

Vector3 CMovementComponent::angles_along(const Vector3& way) {
    const float across = canonical(std::sqrt(way.x * way.x + way.z * way.z));
    return {crt::f32_atan2(-way.y, across), crt::f32_atan2(way.x, way.z), 0};
}

// What the action moves is asked for by the whole time, as own_seconds() slows it.
void CMovementComponent::go_by_action(float delta, ObjectPlace& to, Vector3& raw, Vector3& carried, Matrix& turn, Vector3& new_look) {
    new_look = look;
    CAnimationComponent* const its = animation_of(*entity);
    if (!its || !its->m_tree) return;                // FIX (A): the original reads through null
    std::optional<Matrix> kept, ahead;
    if (its->mA8) kept = its->m_motion, its->forget_motion();
    Matrix motion = kept.value_or(scale_matrix(1, 1, 1));
    const AnimationTree& tree = *its->m_tree;
    const bool waits = tree.m144 && tree.m144->m_playing.m04 != 0;   // @ 0x005B3870
    // Left out: what a player's own movement (+0x14C) says of the place instead of the tree, vtable +0x12C. Samus's says nothing (0x002CAD10).
    const uint32_t parts = waits ? 0 : (tree.m148 ? kMotionPlace : 0u) | (tree.m149 ? kMotionTurn : 0u);
    if (parts) ahead = its->motion_ahead(is_slowed(*entity) ? canonical(g_slowed_time_back * delta) : delta, true, true, parts), motion = product(motion, *ahead);
    if (tree.m144) its->mAC = canonical(tree.m144->m_playing.m10 + delta);   // @ 0x003540EC
    carry(delta, to, kept || ahead ? &motion : nullptr, raw, carried);
    turn_by_action(to, kept ? &*kept : nullptr, parts & kMotionTurn ? &*ahead : nullptr, turn, new_look);
}

void CMovementComponent::carry(float delta, ObjectPlace& to, const Matrix* motion, Vector3& raw, Vector3& carried) {
    Vector3 moved{0, 0, 0}, along{0, 0, 0};
    if (motion) {
        moved = msr::turned(to.matrix(), {motion->rows[0][3], motion->rows[1][3], motion->rows[2][3]});
        along = project(along_floor(in_air, kept_touch), moved);
    }
    const CComponent* const ai = entity->way(Way::kAI);
    if (ai && ai->goes_by_motion_speed() && !action_has(*entity, "Ignore Motion Speed")) {
        if (const float by = motion_speed(); 0 < by) {
            const auto part = [&](float of) { return canonical(canonical(canonical(of * how_much) * by) * delta); };
            const Vector3 goes{part(way.x), part(way.y), part(way.z)};
            moved = {canonical(moved.x + goes.x), canonical(moved.y + goes.y), canonical(moved.z + goes.z)};
            along = {canonical(along.x + goes.x), canonical(along.y + goes.y), canonical(along.z + goes.z)};
        }
    }
    if (whole(push_seconds) > 0x34000000) {              // 1.2e-7
        const float now = delta < push_seconds ? delta : push_seconds;
        const auto pushed = [&](const Vector3& by) {
            const auto part = [now](float action, float leaves, float way) { return canonical(canonical(action * leaves) + canonical(way * now)); };
            return Vector3{part(by.x, push_leaves.x, push.x), part(by.y, push_leaves.y, push.y), part(by.z, push_leaves.z, push.z)};
        };
        moved = pushed(moved), along = pushed(along);
        push_seconds = canonical(push_seconds - delta);
    }
    raw = {canonical(raw.x + moved.x), canonical(raw.y + moved.y), canonical(raw.z + moved.z)};
    carried = {canonical(carried.x + along.x), canonical(carried.y + along.y), canonical(carried.z + along.z)};
}

// On the ground, when the action says so, what goes to the side goes along the floor, and what goes up away from it.
Vector3 CMovementComponent::project(const Vector3& along, const Vector3& moved) const {
    static const StringId kProject("Project Displacement On Floor");
    static const uint32_t kX = name_hash("X"), kY = name_hash("Y");
    const CAnimationComponent& its = *animation_of(*entity);
    if (in_air || !kept_touch.m_collider || !its.m_tree->m148) return moved;
    NamedValues* const says = its.tag(kProject);
    if (!says) return moved;
    bool x = false, y = false;
    says->get(kX, &x), says->get(kY, &y);
    Vector3 out{moved.x, 0, moved.z};
    if (x) out = {canonical(along.x * moved.x), canonical(along.y * moved.x), canonical(moved.z + canonical(along.z * moved.x))};
    if (!y) return {out.x, canonical(out.y + moved.y), out.z};
    const Vector3 up{canonical(0.0f * along.z - along.y), canonical(along.x - 0.0f * along.z), canonical(0.0f * along.y - 0.0f * along.x)};
    return {canonical(out.x + canonical(up.x * moved.y)), canonical(out.y + canonical(up.y * moved.y)), canonical(out.z + canonical(up.z * moved.y))};
}

// An action that turns it has the say; without one it looks at once where it should.
void CMovementComponent::turn_by_action(ObjectPlace& to, const Matrix* kept, const Matrix* ahead, Matrix& turn, Vector3& new_look) const {
    const bool keeps = keeps_its_angles();
    bool turns = false;
    if (kept && (keeps || ahead)) turn = product(turn, *kept), turns = true;
    if (!keeps && ahead) {
        turn = product(turn, *ahead), turns = true;
    } else if (!keeps) {
        const Vector3 is = to.angles(), wanted = looking_angles(is);
        constexpr float kSame = 0x1.0624dep-10f;     // 0.001, at 0x006C85A0
        const auto off = [](float a, float b) { return canonical(a - kSame) > b || canonical(a + kSame) < b; };
        if (off(wanted.x, is.x) || off(wanted.y, is.y) || off(wanted.z, is.z)) {
            Matrix now = to.matrix();
            now.rows[0][3] = now.rows[1][3] = now.rows[2][3] = 0;
            turn = product(inverse(now), turn_by(wanted));   // 0x00204F44
        } else {
            turn = scale_matrix(1, 1, 1);
        }
    }
    if (turns) new_look = {crt::lt_or_nan(product(to.matrix(), turn).rows[0][2], 0) ? -1.0f : 1.0f, 0, 0};
    turn.rows[0][3] = turn.rows[1][3] = turn.rows[2][3] = 0;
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

void tell_movement(CEntity& entity, const StringId& function, float value) {
    static const StringId kMovement("MOVEMENT");
    FunctionCall call;
    call.part = kMovement;
    call.function = function;
    call.m30 = true;
    call.arguments.write(&value, sizeof value);
    entity.call(call);
}

}  // namespace msr::game
