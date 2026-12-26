#include "game/world/bomb_movement.h"

#include <cmath>

#include "crt/arm_float.h"
#include "game/collision/collider.h"
#include "game/collision/find_contact.h"
#include "game/collision/shape.h"
#include "game/collision/space.h"
#include "game/engine/game_steps.h"
#include "game/reflection/declare.h"
#include "game/world/ball_movement.h"
#include "game/world/blocks.h"
#include "game/world/collision_component.h"
#include "game/world/entity_lists.h"
#include "game/world/level_shapes.h"
#include "game/world/life_component.h"

namespace msr::game {

using crt::canonical;

namespace {

bool is_something(float x) {
    constexpr float kHardly = 1e-5f;
    return crt::gt_or_nan(canonical(x - kHardly), 0) || crt::lt_or_nan(canonical(x + kHardly), 0);
}

constexpr uint32_t kBlastLayers = 0x14A0;

}  // namespace

constinit CClass CBombMovement::s_class = a_class<CBombMovement, CWeaponMovement>("CBombMovement");

// @ 0x002A5288
void CBombMovement::declare(Declare<CBombMovement>& d) { d.field<&CBombMovement::m_effect>("m_sCollisionFX", ""); }

void CBombMovement::renew() {
    CWeaponMovement::renew();
    set_speed({0, 0, 0});
    added = {0, 0, 0};
    m_went_off = m_is_held = false;
    m_radius = m_waited = m_stayed = m_turns = 0;
}

// Left out: it goes round with ground that turns itself (its last part), and an effect that ends 0.14 seconds after it went off (0x001C5C40).
void CBombMovement::take_step(float delta) {
    CMovementComponent::take_step(delta);
    if (m_is_held) {
        if (!m_went_off) return;
        m_stayed = canonical(m_stayed + delta);
        if (m_stayed >= m_stays_for) game_entities().delete_later(*entity);
        return;
    }
    if (is_something(speed.x) || is_something(speed.y) || is_something(speed.z)) {
        const Vector3 at = entity->place.place();
        entity->place.put_at({canonical(at.x + canonical(speed.x * delta)), canonical(at.y + canonical(speed.y * delta)), canonical(at.z + canonical(speed.z * delta))});
        entity->was_placed = true;
    }
    if (is_something(m_turns)) {
        const Vector3 angles = entity->place.angles();
        entity->place.take_angles({canonical(angles.x + 0.0f), canonical(angles.y + 0.0f), canonical(angles.z + canonical(m_turns * delta))});
        entity->was_turned = true;
    }
    if (m_went_off) {
        m_waited = m_waits_for;
    } else {
        const float before = m_waited;
        m_waited = canonical(before + delta);
        if (!(m_waits_for > before) || crt::gt_or_nan(m_waits_for, m_waited)) return;
        m_waited = m_waits_for;
        go_off();
    }
    m_stayed = canonical(m_stayed + delta);
    if (m_radius < m_farthest) {
        const float next = canonical(canonical(canonical(m_farthest * delta) / m_grows_for) + m_radius);
        m_radius = crt::le_or_nan(next, m_farthest) ? next : m_farthest;
        blast(kBlastLayers);
    }
    if (m_stayed >= m_stays_for) game_entities().delete_later(*entity);
}

void CBombMovement::where_laid(const CEntity& by, Vector3* at, Vector3* angles) const {
    constexpr float kDown = 0x1.51eb86p-2f;          // 0.33
    *at = by.place.place();
    *angles = {0, 0, 0};
    const float down = canonical(by.mC0 * kDown);
    if (const Touch& under = static_cast<const CMovementComponent*>(by.way(Way::kMovement))->kept_touch; under.m_collider) {
        const Vector3& toward = under.m_contact.m_toward;
        *at = {canonical(at->x + canonical(toward.x * down)), canonical(at->y + canonical(toward.y * down)), canonical(at->z + canonical(toward.z * down))};
    } else {
        at->y = canonical(at->y - down);
    }
    at->z = canonical(canonical(by.mC0 + entity->mC0) + at->z);
}

void CBombMovement::blast(uint32_t layers) {
    if (!g_level_shapes) return;
    const Vector3 at = entity->place.place();
    CircleShape circle;
    circle.m_radius = m_radius;
    NearestOfEachOfTwelve touches(at);
    g_level_shapes->m_space.test_shape(layers, circle, place_and_scale(at, {1, 1, 1}), &touches);
    for (uint32_t i = 0; i < touches.m_count; ++i) {
        const Touch& touch = touches.m_touches[i];
        const Collider* const its = touch.m_collider.get();
        if (!its) continue;
        if (its->m_whose == Whose::kEntitys) blast_meets(*its->m_part->entity, touch);
        else if (BlockGroup* const group = g_level_blocks ? g_level_blocks->group_of(*its) : nullptr) blast_blocks(*group, at, touch);
    }
}

void CBombMovement::blast_blocks(BlockGroup& group, const Vector3& at, const Touch&) {
    if (g_block_rules.m_hits_are_locked) return;
    for (Block* const block : group.within({at.x, at.y}, m_radius))
        if (block->m_kind != BlockKind::kBaby) g_level_blocks->set_state(*block, breaks(block->m_kind) ? BlockState::kBroken : BlockState::kStanding, false);
}

bool CBombMovement::breaks(BlockKind kind) const { return kind <= BlockKind::kBomb; }

// The one who plays isn't hurt, but a ball is thrown.
void CBombMovement::blast_meets(CEntity& whom, const Touch& touch) {
    if (&whom != game_entities().m_player.get()) return blast_hits(whom, touch);
    if (has_met(whom)) return;
    m_met.push_back(EntityHandle(&whom));
    if (auto* const ball = dynamic_cast<CMorphBallMovement*>(whom.way(Way::kMovement))) ball->thrown_by_bomb(entity->place.place());
}

// Whom it hurt it doesn't hurt again; one that it did no harm is hit in each step.
void CBombMovement::blast_hits(CEntity& whom, const Touch& touch) {
    CLifeComponent* const life = life_of(whom);
    if (!life || has_met(whom)) return;
    const Vector3 &from = entity->place.place(), &to = whom.place.place();
    const Vector3 away{canonical(to.x - from.x), canonical(to.y - from.y), canonical(to.z - from.z)};
    const float square = canonical(canonical(canonical(away.x * away.x) + canonical(away.y * away.y)) + canonical(away.z * away.z));
    const float part = canonical(1.0f / canonical(canonical(std::sqrt(square)) + 0.0001f));
    const Vector3 toward{canonical(away.x * part), canonical(away.y * part), canonical(away.z * part)};
    Hit hit = m_hit;
    hit.m_touched = touch.m_collider.get();
    hit.m_edge = ShapeListener::kNoEdge;
    hit.m_contact = {touch.m_contact.m_at, toward, touch.m_contact.m_says & Contact::kNormal ? touch.m_contact.m_normal : Vector3{-toward.x, -toward.y, -toward.z}, 0,
                     Contact::kAt | Contact::kNormal | Contact::kToward};
    if (life->lets_through(hit.m_kinds) != Passes::kUnmet && life->hit(hit) == HitResult::kHurt) m_met.push_back(EntityHandle(&whom));
}

// Left out: its effect (0x001A058C), and the sound that its script makes ("OnExplosion", 0x0020F0F0).
void CBombMovement::go_off() {
    m_went_off = true;
    if (CComponent* const model = entity->way(Way::kModelUpdater)) model->set_visible(false);
}

}  // namespace msr::game
