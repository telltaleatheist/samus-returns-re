#include "game/world/rock_icicle.h"

#include <cmath>

#include "crt/arm_float.h"
#include "crt/random.h"
#include "game/collision/collider.h"
#include "game/collision/find_contact.h"
#include "game/collision/plane.h"
#include "game/collision/space.h"
#include "game/reflection/declare.h"
#include "game/world/action_tags.h"
#include "game/world/audio_component.h"
#include "game/world/collision_component.h"
#include "game/world/enemy_life.h"
#include "game/world/entity.h"
#include "game/world/frozen_component.h"
#include "game/world/level_shapes.h"
#include "game/world/spawn_point.h"

namespace msr::game {

using crt::canonical;

constinit CClass CCharClassRockIcicleAIComponent::s_class = a_class<CCharClassRockIcicleAIComponent, CCharClassBehaviorTreeAIComponent>("CCharClassRockIcicleAIComponent");
constinit CClass CRockIcicleAIComponent::s_class = a_class<CRockIcicleAIComponent, CBehaviorTreeAIComponent>("CRockIcicleAIComponent");
constinit CClass CRockIcicleMovement::s_class = a_class<CRockIcicleMovement, CEnemyMovement>("CRockIcicleMovement");

namespace {

constexpr const char* kBreaks = "in";

void breaks(const CEntity& own) {
    if (!plays_action(own, kBreaks)) start_action(own, kBreaks);
}

}  // namespace

void CCharClassRockIcicleAIComponent::set_defaults() {
    CCharClassBehaviorTreeAIComponent::set_defaults();
    m_leaves_path = true;
    m_same_from_both_sides = true;
}

// As a chute leech's.
Struck CCharClassRockIcicleAIComponent::struck(const CEntity& own) const {
    if (is_frozen(own)) return m_struck_frozen;
    if (auto* const life = dynamic_cast<CEnemyLifeComponent*>(own.way(Way::kEnemyLife))) life->m_died_specially = true;
    return Struck::kImpact;
}

// Without ground that near it keeps the place that it had.
void CRockIcicleAIComponent::entered(ScenarioEntities&) {
    constexpr float kDown = 1000.0f;                 // from 0x003AF958
    const Vector3 at = entity->place.place();
    const Vector2 from{at.x, at.y}, to{at.x, canonical(at.y - kDown)};
    NearestTouch below(at);
    if (g_level_shapes && g_level_shapes->m_space.test_line(kGeneric, {from, to, plane::minus(to, from)}, &below)) m_ground = below.m_touch.m_contact.m_at;
    auto* const moves = dynamic_cast<CCharacterMovement*>(entity->way(Way::kMovement));
    Collider* const its = moves ? moves->collider() : nullptr;
    if (its && its->m_bounds_are_old) its->find_bounds();
    m_half_height = its ? canonical(canonical(its->m_bounds.most.y - its->m_bounds.least.y) * 0.5f) : 0;
    m_landed = false;
}

// Its top, by which it hangs, hurts and is hit only once it is well below its spawn point.
void CRockIcicleAIComponent::step(float delta) {
    static const StringId kTop("bodytop");
    constexpr int32_t kBelow = 0x42960000, kNear = 0x40A00000;   // 75 and 5, compared as whole numbers; from 0x003AFB58, 0x003AFB60
    CBehaviorTreeAIComponent::step(delta);
    const CSpawnPointComponent* const point = entity->way(Way::kLife) ? point_of(*entity) : nullptr;
    auto* const colliders = point ? dynamic_cast<CCollisionComponent*>(entity->way(Way::kCollision)) : nullptr;
    if (Collider* const top = colliders ? colliders->find(kTop) : nullptr)
        top->m8A = plane::whole(canonical(point->entity->place.place().y - entity->place.place().y)) > kBelow;
    const float above = canonical(entity->place.place().y - m_ground.y);
    if (!m_landed && plane::whole(canonical(above - m_half_height)) <= kNear) {
        m_landed = true;
        static const StringId kFirst("actors/rockicicle/rockicicle_in_01.wav"), kSecond("actors/rockicicle/rockicicle_in_02.wav");
        const float drawn = canonical(static_cast<float>(crt::random() & 0x7FFF) * 0x1.0002p-15f);
        sound_of(*entity, drawn >= 0.5f ? kSecond : kFirst, {.volume = 1, .near = 200, .far = 1150, .pitch = 1, .ends_with_entity = false});
    }
    if (plane::whole(above) <= kNear) breaks(*entity);
}

void CRockIcicleAIComponent::met(const Touch& touch) const {
    CBehaviorTreeAIComponent::met(touch);
    breaks(*entity);
}

bool CRockIcicleAIComponent::goes_by_motion_speed() const {
    const auto* const moves = dynamic_cast<const CMovementComponent*>(entity->way(Way::kMovement));
    return moves && moves->is_flying();
}

bool CRockIcicleMovement::may_go(const Vector3& from, const Vector3& to, Vector3* out) const {
    constexpr int32_t kHardly = 0x3A83126F;          // 0.001, compared as a whole number; from 0x0036E0F0
    const bool may = CEnemyMovement::may_go(from, to, out);
    const auto* const ai = dynamic_cast<const CRockIcicleAIComponent*>(entity->way(Way::kAI));
    if (!ai) return may;
    const float down = canonical(ai->m_ground.y - from.y), aside = canonical(ai->m_ground.x - from.x);
    float share;
    if (plane::whole(std::fabs(down)) > kHardly) share = canonical(canonical(to.y - from.y) / down);
    else if (plane::whole(std::fabs(aside)) > kHardly) share = canonical(canonical(to.x - from.x) / aside);
    else return may;
    if (plane::whole(share) <= plane::kOne) return may;
    *out = ai->m_ground;
    return false;
}

}  // namespace msr::game
