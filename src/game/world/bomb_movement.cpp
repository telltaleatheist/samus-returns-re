#include "game/world/bomb_movement.h"

#include "crt/arm_float.h"
#include "game/engine/game_steps.h"
#include "game/reflection/declare.h"
#include "game/world/entity_lists.h"

namespace msr::game {

using crt::canonical;

namespace {

bool is_something(float x) {
    constexpr float kHardly = 1e-5f;
    return crt::gt_or_nan(canonical(x - kHardly), 0) || crt::lt_or_nan(canonical(x + kHardly), 0);
}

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
        m_radius = next <= m_farthest ? next : m_farthest;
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

// Left out: its effect (0x001A058C), and the sound that its script makes ("OnExplosion", 0x0020F0F0).
void CBombMovement::go_off() {
    m_went_off = true;
    if (CComponent* const model = entity->way(Way::kModelUpdater)) model->set_visible(false);
}

}  // namespace msr::game
