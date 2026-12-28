#include "game/world/arachnus_shots.h"

#include <bit>
#include <cmath>
#include <numbers>

#include "crt/arm_float.h"
#include "crt/float_math.h"
#include "game/collision/collider.h"
#include "game/collision/find_contact.h"
#include "game/collision/shape.h"
#include "game/collision/space.h"
#include "game/engine/game_steps.h"
#include "game/reflection/declare.h"
#include "game/world/ai_component.h"
#include "game/world/collision_component.h"
#include "game/world/entity.h"
#include "game/world/entity_lists.h"
#include "game/world/fx_component.h"
#include "game/world/level_shapes.h"
#include "game/world/life_component.h"
#include "game/world/model_component.h"
#include "game/world/script_component.h"

namespace msr::game {

using crt::canonical;

constinit CClass CArachnusEnergyWaveMovement::s_class = a_class<CArachnusEnergyWaveMovement, CProjectileMovement>("CArachnusEnergyWaveMovement");
constinit CClass CCharClassArachnusFireSplash::s_class = a_class<CCharClassArachnusFireSplash, CCharClassProjectileMovement>("CCharClassArachnusFireSplash");
constinit CClass CArachnusFireSplash::s_class = a_class<CArachnusFireSplash, CProjectileMovement>("CArachnusFireSplash");

namespace {

void tell(const CEntity& who, const char* function) {
    if (CScriptComponent* const script = script_of(who)) script->call_own(function);
}
// Who threw it hears where. @ 0x0036C3C0, 0x0036C43C
void tell_shooter(const CProjectileMovement& shot, const char* function, const Vector3& at) {
    const CEntity* const whose = shot.m_shooter.get();
    if (CScriptComponent* const script = whose ? script_of(*whose) : nullptr) script->call_own(function, {at.x, at.y, at.z});
}

}  // namespace

void CArachnusEnergyWaveMovement::start() {
    CProjectileMovement::start();
    m_follows_shooter = false;
}

void CArachnusEnergyWaveMovement::renew() {
    CProjectileMovement::renew();
    m_fades_at = m_ends_at = 0;
}

void CArachnusEnergyWaveMovement::step(float delta) {
    constexpr float kGoesIn = 0.3f;
    CProjectileMovement::step(delta);
    if (m_fades_at == m_ends_at) return;
    const bool to_left = m_fades_at > m_ends_at;
    const float here = entity->place.place().x;
    if (to_left ? here < m_ends_at : here > m_ends_at) {
        if (!(entity->seconds_left < 0)) return;
        entity->seconds_left = kGoesIn;              // 0x00593180
        if (CComponent* const colliders = entity->way(Way::kCollision)) colliders->enable(false);
    } else if (to_left ? here < m_fades_at : here > m_fades_at) {
        if (auto* const effects = dynamic_cast<CFXComponent*>(entity->way(Way::kFX))) effects->activate(StringId("wave"), false, false);
    }
}

HitResult CArachnusEnergyWaveMovement::strike(CEntity& whom) {
    HitResult result = HitResult::kNothing;
    if (CLifeComponent* const life = life_of(whom)) {
        Hit hit = m_hit;
        result = life->hit(hit);
    }
    tell(*entity, "OnCollision");
    return result;
}

bool CArachnusEnergyWaveMovement::hit_entity(const Touch& touch, CEntity& whom) {
    m_hit.m_edge = ShapeListener::kNoEdge;
    m_hit.m_contact = {.m_at = touch.m_contact.m_at, .m_toward = way, .m_normal = {0, 0, 0}, .m_share = 0, .m_says = Contact::kAt | Contact::kToward};
    m_hit.m_touched = touch.m_collider.get();
    strike(whom);
    return false;
}

void CCharClassArachnusFireSplash::declare(Declare<CCharClassArachnusFireSplash>& d) {
    using C = CCharClassArachnusFireSplash;
    d.property<&C::m_blast_radius>("m_fExplosionRadius", 60.0f);
    d.property<&C::m_spreads>("m_bUseShockWave", true);
    d.property<&C::m_spreads_to>("m_fShockWaveRadius", 75.0f);
    d.property<&C::m_spreads_for>("m_fShockWaveInitTime", 0.15f);
    d.property<&C::m_burns_for>("m_fShockWaveTime", 0.5f);
}

void CArachnusFireSplash::declare(Declare<CArachnusFireSplash>& d) { d.field<&CArachnusFireSplash::m_floor_effect>("m_sFloorCollisionFX", ""); }

void CArachnusFireSplash::pre_begin_play() {
    CProjectileMovement::pre_begin_play();
    if (auto* const life = dynamic_cast<CItemLifeComponent*>(entity->way(Way::kLife))) life->m_rule = &m_rule;
}

void CArachnusFireSplash::renew() {
    CProjectileMovement::renew();
    m_burnt_for = 0;
    m_burns = false;
}

void CArachnusFireSplash::take_step(float delta) {
    if (!m_burns) CProjectileMovement::take_step(delta);
    if (m_burns) burn(delta);
}

bool CArachnusFireSplash::breaks(Hit& hit) {
    bool breaks = true;
    if (CLifeComponent* const life = entity->is_going ? nullptr : life_of(*entity)) {
        life->lose(hit.m_damage);
        breaks = !(0 < life->m_life);
    }
    const Vector3& toward = hit.m_contact.m_toward;
    show_hit(hit.m_contact.m_at, {0, 0, hit.m_contact.m_says & Contact::kToward ? crt::f32_atan2(toward.y, toward.x) : 0.0f}, {2, 2, 2}, StringId(""));
    return breaks;
}

bool CArachnusFireSplash::hit_entity(const Touch& touch, CEntity& whom) {
    const CLifeComponent* const life = m_shooter.get() == &whom ? nullptr : life_of(whom);
    if (!life || life->cannot_be_hurt()) return false;
    burst(&whom, touch);
    tell_shooter(*this, "OnProjectileEntityCollision", touch.m_contact.m_at);
    return true;
}

bool CArachnusFireSplash::hit_blocks(const Touch& touch) {
    burst(nullptr, touch);
    return true;
}

bool CArachnusFireSplash::hit_wall(const Touch& touch) {
    constexpr float kFlat = 0.98f;
    const Vector3 &normal = touch.m_contact.m_normal, &at = touch.m_contact.m_at;
    const float up = canonical(canonical(canonical(normal.x * 0.0f) + normal.y) + canonical(normal.z * 0.0f));
    if (!its() || !its()->m_spreads || !(std::bit_cast<int32_t>(up) > std::bit_cast<int32_t>(kFlat))) {   // FIX (A): without its settings the original reads through null
        burst(nullptr, touch);
        return true;
    }
    m_burns_at = {at.x, at.y, entity->place.place().z};
    m_burns = true;
    entity->show(false);
    show_hit(at, {0, 0, 0}, {1, 1, 1}, m_floor_effect);
    tell_shooter(*this, "OnProjectileScenarioCollision", at);
    return false;
}

void CArachnusFireSplash::burst(CEntity* whom, const Touch& touch) {
    if (whom) hurt(*whom);
    if (g_level_shapes && its()) {
        const Vector3 at = entity->place.place();
        CircleShape circle;
        circle.m_middle = {at.x, at.y};
        circle.m_radius = its()->m_blast_radius;
        EightTouches touches;
        g_level_shapes->m_space.test_shape(layers(), circle, place_and_scale({0, 0, 0}, {1, 1, 1}), &touches);
        for (uint32_t i = 0; i < touches.m_count; ++i) {
            const Collider* const met = touches.m_touches[i].m_collider.get();
            CEntity* const near = met && met->m_whose == Whose::kEntitys && met->m_part ? met->m_part->entity : nullptr;
            if (near && near != whom) hurt(*near);
        }
    }
    if (whom) {
        const Vector3 back{-m_velocity.x, -m_velocity.y, -m_velocity.z};
        const float far = canonical(std::sqrt(canonical(canonical(canonical(back.x * back.x) + canonical(back.y * back.y)) + canonical(back.z * back.z))));
        const float by = canonical(1.0f / canonical(far + 0.0001f));
        const float turn = crt::f32_atan2(canonical(back.y * by), canonical(back.x * by));
        show_hit(touch.m_contact.m_at, {0, 0, canonical(turn - std::numbers::pi_v<float> / 2)}, {1, 1, 1}, StringId(""));
    }
    tell(*entity, "OnDestroy");
}

// Whoever stands within it, no higher than 50 above, is hurt.
void CArachnusFireSplash::burn(float delta) {
    constexpr float kHigh = 50.0f;
    entity->place.put_at(m_burns_at);
    entity->was_placed = true;
    m_burnt_for = canonical(m_burnt_for + delta);
    const float all = its()->m_spreads_for;
    const float wide = m_burnt_for < all ? canonical(canonical(its()->m_spreads_to * m_burnt_for) / all) : its()->m_spreads_to;
    if (canonical(all + its()->m_burns_for) <= m_burnt_for) return game_entities().delete_later(*entity);
    CEntity* const her = target_of(*entity);
    const auto* const moves = her ? dynamic_cast<const CMovementComponent*>(her->way(Way::kMovement)) : nullptr;
    if (!moves || moves->in_air) return;
    const Vector3 foot = foot_of(*her);
    const float from = canonical(m_burns_at.x - wide), to = canonical(m_burns_at.x + wide);
    constexpr float kNearly = 0.001f;
    const bool within = foot.x >= canonical(from - kNearly) && foot.x <= canonical(to + kNearly);
    if (within && canonical(std::fabs(canonical(foot.y - m_burns_at.y)) - kHigh) <= 0) hurt(*her);
}

}  // namespace msr::game
