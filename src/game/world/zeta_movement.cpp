#include "game/world/zeta_movement.h"

#include <bit>

#include "crt/arm_float.h"
#include "game/base/named_values.h"
#include "game/reflection/declare.h"
#include "game/world/animation_component.h"
#include "game/world/entity.h"
#include "game/world/zeta_ai.h"

namespace msr::game {

using crt::canonical;
using Surface = CZetaMovement::Surface;

constinit CClass CCharClassZetaMovement::s_class = a_class<CCharClassZetaMovement, CCharClassEnemyMovement>("CCharClassZetaMovement");
constinit CClass CZetaMovement::s_class = a_class<CZetaMovement, CEnemyMovement>("CZetaMovement");

namespace {
constexpr const char* kSurfaceTag = "Zeta Surface Type";

NamedValues* tag_of(const CEntity& entity, const char* name) {       // its action's, or null
    const CAnimationComponent* const its = animation_of(entity);     // FIX (A): the original reads through null without one
    return its ? its->tag(StringId(name)) : nullptr;
}

Surface said_by(NamedValues& tag, const CEntity& entity) {
    int32_t is = -1;
    tag.get(name_hash(animation_of(entity)->is_over() ? "TransitionToSurfaceType" : "SurfaceType"), &is);
    return Surface(is + 1);
}
}  // namespace

WalkingActions CCharClassZetaMovement::walking_actions(const CEntity& own) const {
    static const StringId kNothing(""), kRelax("relaxceilingright"), kFront("runceiling"), kBack("backceiling");
    const auto* const moves = dynamic_cast<const CZetaMovement*>(own.way(Way::kMovement));
    switch (moves ? moves->surface_now() : Surface::kFloor) {        // FIX (A): the original reads through null without one
        case Surface::kWall: return {&kNothing, &kNothing, &kNothing, &kNothing, &kNothing, &kNothing, &kNothing};
        case Surface::kCeiling: return {&kRelax, &kFront, &kBack, &kNothing, &kNothing, &kNothing, &kNothing};
        default: return CCharClassEnemyMovement::walking_actions(own);   // FIX (A): for no surface the original reads before its table
    }
}

void CZetaMovement::renew() {
    CEnemyMovement::renew();
    surface = surface_before = Surface::kNone;
    off_floor_for = std::numeric_limits<float>::max();
    is_limited = false;
}

Surface CZetaMovement::surface_now() const {
    constexpr int32_t kAlong = 0x3F666666;                           // 0.9, and below 0 the same
    if (NamedValues* const tag = tag_of(*entity, kSurfaceTag)) return said_by(*tag, *entity);
    const float up = canonical(-entity->place.matrix().rows[1][1]);
    if (std::bit_cast<int32_t>(up) > kAlong) return Surface::kCeiling;
    return std::bit_cast<uint32_t>(up) > (uint32_t(kAlong) | 0x80000000u) ? Surface::kFloor : Surface::kWall;
}

CZetaMovement::OnWall CZetaMovement::on_wall() const {
    if (surface_now() != Surface::kWall) return OnWall::kNot;
    const float looks_up = entity->place.matrix().rows[1][2];
    return looks_up > 0 ? OnWall::kUpright : looks_up < 0 ? OnWall::kUpsideDown : OnWall::kNot;
}

void CZetaMovement::find_surface(float delta) {
    if (const Surface now = surface_now(); surface != now) surface_before = surface, surface = now;
    off_floor_for = surface == Surface::kFloor ? 0 : canonical(off_floor_for + delta);
}

void CZetaMovement::step(float delta) {
    CEnemyMovement::step(delta);
    find_surface(delta);
}

Vector3 CZetaMovement::down() const {
    const Surface now = surface_now();
    return now == Surface::kFloor ? kDown : now == Surface::kCeiling ? Vector3{0, 1, 0} : Vector3{0, 0, 0};
}

void CZetaMovement::add_gravity() {
    if (!falls() || is_flying()) return;
    const Vector3 its_down = down();
    float by = gravity;
    if (NamedValues* const tweak = tag_of(*entity, "Tweak Gravity")) tweak->get_number(StringId("Gravity"), &by);
    added = {canonical(added.x + canonical(its_down.x * by)), canonical(added.y + canonical(its_down.y * by)), canonical(added.z + canonical(its_down.z * by))};
}

void CZetaMovement::find_ground_height(StepFrame& frame) {
    constexpr float kHalf = 101.0f;
    CEnemyMovement::find_ground_height(frame);
    NamedValues* const tag = tag_of(*entity, kSurfaceTag);
    bool snaps = false;
    if (!tag || !tag->get(name_hash("SnapToSurface"), &snaps) || !snaps) return;
    const Surface now = said_by(*tag, *entity);
    if (now != Surface::kFloor && now != Surface::kCeiling) return;
    const auto* const ai = dynamic_cast<const CZetaAIComponent*>(entity->way(Way::kAI));
    if (!ai || !(ai->m_arena.most.x > ai->m_arena.least.x) || !(ai->m_arena.most.y > ai->m_arena.least.y)) return;   // FIX (A): the original reads through null without one
    Vector3 place = frame.to.place();
    place.y = now == Surface::kCeiling ? canonical(ai->m_arena.most.y - kHalf) : canonical(ai->m_arena.least.y + kHalf);
    frame.to.put_at(place);
}

Vector3 CZetaMovement::looking_angles(const Vector3& now) const {
    const Matrix stands = turn_by(now);
    const Vector3 up{stands.rows[0][1], stands.rows[1][1], stands.rows[2][1]};
    const Vector3 side{canonical(up.y * look.z - up.z * look.y), canonical(up.z * look.x - up.x * look.z), canonical(up.x * look.y - up.y * look.x)};
    return angles_of({{{side.x, up.x, look.x, 0}, {side.y, up.y, look.y, 0}, {side.z, up.z, look.z, 0}, {0, 0, 0, 1}}}, now.z);
}

ActionAsked CZetaMovement::fall_end() const {
    static const StringId kThrown("yankfallend"), kDead("deathfallend");
    ActionAsked asked = CEnemyMovement::fall_end();
    if (asked.name == kThrown) asked.name = StringId(crt::gt_or_nan(entity->place.matrix().rows[0][2], 0) ? "yankfallendright" : "yankfallendleft");
    else if (asked.name == kDead) asked.name = StringId("death"), asked.frame = 11;
    return asked;
}

}  // namespace msr::game
