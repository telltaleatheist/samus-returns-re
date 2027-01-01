#include "game/world/bomb_movement.h"

#include <cmath>
#include <vector>

#include "crt/arm_float.h"
#include "crt/float_math.h"
#include "game/camera/camera_presets.h"
#include "game/collision/collider.h"
#include "game/collision/find_contact.h"
#include "game/collision/shape.h"
#include "game/collision/space.h"
#include "game/engine/fades.h"
#include "game/engine/game_object.h"
#include "game/engine/game_steps.h"
#include "game/graphics/held_effect.h"
#include "game/graphics/shared_effects.h"
#include "game/reflection/declare.h"
#include "game/world/ball_movement.h"
#include "game/world/blocks.h"
#include "game/world/collision_component.h"
#include "game/world/diggernaut_ai.h"
#include "game/world/entity_lists.h"
#include "game/world/fx_component.h"
#include "game/world/level_shapes.h"
#include "game/world/life_component.h"
#include "game/world/scenario_entities.h"
#include "game/world/script_component.h"

namespace msr::game {

using crt::canonical;

namespace {

bool is_something(float x) {
    constexpr float kHardly = 1e-5f;
    return crt::gt_or_nan(canonical(x - kHardly), 0) || crt::lt_or_nan(canonical(x + kHardly), 0);
}

// Hardly one long.
Vector3 way_to(const Vector3& from, const Vector3& to) {
    const Vector3 away{canonical(to.x - from.x), canonical(to.y - from.y), canonical(to.z - from.z)};
    const float square = canonical(canonical(canonical(away.x * away.x) + canonical(away.y * away.y)) + canonical(away.z * away.z));
    const float part = canonical(1.0f / canonical(canonical(std::sqrt(square)) + 0.0001f));
    return {canonical(away.x * part), canonical(away.y * part), canonical(away.z * part)};
}

Matrix whole_place(const Collider& of) { return of.m_shape ? product(of.m_place, of.m_shape->m_place) : of.m_place; }   // 0x001FDFD0
float angle_of(const Matrix& its) { return crt::f32_atan2(its.rows[1][1], its.rows[0][1]); }   // of its upward side

constexpr uint32_t kBlastLayers = kHittableEnemyNoAutoaim | kHittableProp | kHittableEnemy | kHittablePlayer;
constexpr uint32_t kWaveLayers = kBlastLayers & ~kHittablePlayer;

constexpr float kWhite[3] = {1, 1, 1}, kFlashAlpha = 0.15f;

}  // namespace

constinit CClass CBombMovement::s_class = a_class<CBombMovement, CWeaponMovement>("CBombMovement");
constinit CClass CPowerBombMovement::s_class = a_class<CPowerBombMovement, CBombMovement>("CPowerBombMovement");

// @ 0x002A5288
void CBombMovement::declare(Declare<CBombMovement>& d) { d.field<&CBombMovement::m_effect>("m_sCollisionFX", ""); }

void CBombMovement::renew() {
    CWeaponMovement::renew();
    set_speed({0, 0, 0});
    added = {0, 0, 0};
    m_went_off = m_is_held = false;
    m_radius = m_waited = m_stayed = m_turns = m_ground_angle = 0;
    m_rides = {};
}

void CBombMovement::entered(ScenarioEntities& to) {
    CWeaponMovement::entered(to);
    to.m_in_flight.push_back(this);
    to.m_bombs.push_back(this);
}

void CBombMovement::left(ScenarioEntities& from) {
    std::erase(from.m_bombs, this);
    std::erase(from.m_in_flight, this);
    CWeaponMovement::left(from);
}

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
    count_down(delta);
}

void CBombMovement::count_down(float delta) {
    if (m_went_off) {
        m_waited = m_waits_for;
    } else {
        const float before = m_waited;
        m_waited = canonical(before + delta);
        if (!(m_waits_for > before) || crt::gt_or_nan(m_waits_for, m_waited)) return go_round();
        m_waited = m_waits_for;
        go_off();
        if (!m_went_off) return go_round();          // a power bomb
    }
    static const StringId kAura("BlueAura");
    constexpr float kAuraStays = 0.14f;
    const float stayed = m_stayed;
    m_stayed = canonical(stayed + delta);
    if (auto* const effects = dynamic_cast<CFXComponent*>(entity->way(Way::kFX)); effects && stayed < kAuraStays && m_stayed >= kAuraStays) effects->enable(kAura, false, false);
    if (m_radius < m_farthest) {
        const float next = canonical(canonical(canonical(m_farthest * delta) / m_grows_for) + m_radius);
        m_radius = crt::le_or_nan(next, m_farthest) ? next : m_farthest;
        blast(m_radius, kBlastLayers, &CBombMovement::blast_meets);
    }
    if (m_stayed >= m_stays_for) game_entities().delete_later(*entity);
    go_round();
}

void CBombMovement::ride(Collider* ground) {
    m_rides = ground ? Handle<Collider>(ground) : Handle<Collider>();
    if (ground) m_ground_angle = angle_of(whole_place(*ground));
}

void CBombMovement::go_round() {
    const Collider* const ground = m_rides.get();
    if (!ground) return;
    const Matrix its = whole_place(*ground);
    const float angle = angle_of(its), by = canonical(angle - m_ground_angle);
    m_ground_angle = angle;
    const Vector3 at = entity->place.place();
    const float x = canonical(at.x - its.rows[0][3]), y = canonical(at.y - its.rows[1][3]);
    const float far = canonical(std::sqrt(canonical(canonical(canonical(x * x) + canonical(y * y)) + 0.0f)));
    const float part = canonical(1.0f / canonical(far + 0.0001f));
    const float now = canonical(crt::f32_atan2(canonical(y * part), canonical(x * part)) + by);
    const float across = canonical(crt::f32_cos(now) * far), up = canonical(crt::f32_sin(now) * far);
    entity->place.put_at({canonical(its.rows[0][3] + across), canonical(its.rows[1][3] + up), at.z});
    entity->was_placed = true;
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

void CBombMovement::blast(float radius, uint32_t layers, void (CBombMovement::*meets)(CEntity&, const Touch&)) {
    if (!g_level_shapes) return;
    const Vector3 at = entity->place.place();
    CircleShape circle;
    circle.m_radius = radius;
    NearestOfEachOfTwelve touches(at);
    g_level_shapes->m_space.test_shape(layers, circle, place_and_scale(at, {1, 1, 1}), &touches);
    for (uint32_t i = 0; i < touches.m_count; ++i) {
        const Touch& touch = touches.m_touches[i];
        const Collider* const its = touch.m_collider.get();
        if (!its) continue;
        if (its->m_whose == Whose::kEntitys) (this->*meets)(*its->m_part->entity, touch);
        else if (BlockGroup* const group = g_level_blocks ? g_level_blocks->group_of(*its) : nullptr) blast_blocks(*group, at, radius, touch);
    }
}

void CBombMovement::blast_blocks(BlockGroup& group, const Vector3& at, float radius, const Touch&) {
    if (g_block_rules.m_hits_are_locked) return;
    for (Block* const block : group.within({at.x, at.y}, radius))
        if (block->m_kind != BlockKind::kBaby) g_level_blocks->set_state(*block, breaks(block->m_kind) ? BlockState::kBroken : BlockState::kStanding, false);
}

bool CBombMovement::breaks(BlockKind kind) const { return kind <= BlockKind::kBomb; }

// The one who plays isn't hurt, but a ball is thrown.
void CBombMovement::blast_meets(CEntity& whom, const Touch& touch) {
    if (&whom != game_entities().m_player.get()) return blast_hits(whom, touch);
    if (m_met.has(whom, touch.m_collider.get())) return;
    m_met.add(whom, touch.m_collider.get());
    if (auto* const ball = dynamic_cast<CMorphBallMovement*>(whom.way(Way::kMovement))) ball->thrown_by_bomb(entity->place.place());
}

// Whom it hurt it doesn't hurt again; one that it did no harm is hit in each step.
void CBombMovement::go_off_now(CEntity* hurts) {
    if (m_went_off) return;
    go_off();
    CLifeComponent* const life = hurts ? life_of(*hurts) : nullptr;
    if (!life) return;
    const Vector3 at = entity->place.place(), toward = way_to(at, hurts->place.place());
    Hit hit = m_hit;
    hit.m_touched = nullptr;
    hit.m_edge = ShapeListener::kNoEdge;
    hit.m_contact = {at, toward, {-toward.x, -toward.y, -toward.z}, 0, Contact::kAt | Contact::kNormal | Contact::kToward};
    life->hit(hit);
}

void CBombMovement::blast_hits(CEntity& whom, const Touch& touch) {
    CLifeComponent* const life = life_of(whom);
    if (!life || m_met.has(whom, touch.m_collider.get())) return;
    const Vector3 toward = way_to(entity->place.place(), whom.place.place());
    Hit hit = m_hit;
    hit.m_touched = touch.m_collider.get();
    hit.m_edge = ShapeListener::kNoEdge;
    hit.m_contact = {touch.m_contact.m_at, toward, touch.m_contact.m_says & Contact::kNormal ? touch.m_contact.m_normal : Vector3{-toward.x, -toward.y, -toward.z}, 0,
                     Contact::kAt | Contact::kNormal | Contact::kToward};
    if (life->lets_through(hit.m_kinds, hit.m_touched) != Passes::kUnmet && life->hit(hit) == HitResult::kHurt) m_met.add(whom, touch.m_collider.get());
}

void CBombMovement::go_off() {
    m_went_off = true;
    if (!m_effect.empty()) shared_effects().fire(m_effect, entity->place.place(), entity->place.angles(), entity->drift_factor, {1, 1, 1});
    if (CComponent* const model = entity->way(Way::kModelUpdater)) model->set_visible(false);
    if (CScriptComponent* const script = script_of(*entity)) script->call_own("OnExplosion");
}

// @ 0x00347CB4
void CPowerBombMovement::declare(Declare<CPowerBombMovement>& d) {
    using C = CPowerBombMovement;
    d.field<&C::m_farthest_reach>("m_fExplosionMaxRadius", 1500.0f);
    d.field<&C::m_reach_speed>("m_fExplosionSpeed", 1500.0f);
    d.field<&C::m_alerts_ball_within>("m_fRadiusToAlertMorphball", 75.0f);
}

void CPowerBombMovement::renew() {
    CBombMovement::renew();
    m_reach = 0;
    m_waits = m_grows = true;
}

void CPowerBombMovement::put_away() { g_game->m_second_fade.fade_in(0, 0, kFlashAlpha, kWhite); }

// No step of a movement's own once it went off: the wave stays where it began.
void CPowerBombMovement::take_step(float delta) {
    if (m_waits) return CBombMovement::take_step(delta);
    m_waited = canonical(m_waited + delta);
    if (!m_grows) {
        m_reach = canonical(m_reach - canonical(m_reach_speed * canonical(delta * 2.0f)));
        if (m_reach < 0) game_entities().delete_later(*entity);
        return;
    }
    m_reach = canonical(m_reach + canonical(m_reach_speed * delta));
    if (m_reach > m_farthest_reach) {
        m_grows = false;
        g_game->m_second_fade.fade_in(0, 0.5f, kFlashAlpha, kWhite);
    }
    blast(m_reach, kWaveLayers, &CBombMovement::blast_hits);
}

bool CPowerBombMovement::breaks(BlockKind kind) const { return kind <= BlockKind::kBomb || kind == BlockKind::kPowerBomb; }

// It asks only for the one who plays, where it went off, and leaves a ball that rolls alone. One that holds on by the Spider Ball
// flies off.
void CPowerBombMovement::blast_meets(CEntity& whom, const Touch& touch) {
    const CEntity* const player = game_entities().m_player.get();   // FIX (A): the original reads through null without one
    auto* const ball = player ? dynamic_cast<CMorphBallMovement*>(player->way(Way::kMovement)) : nullptr;
    if (!ball || m_met.has(whom, touch.m_collider.get())) return;
    m_met.add(whom, touch.m_collider.get());
    ball->begin_boost();
}

// The wreck of the Diggernaut falls apart, wherever it goes off.
void CPowerBombMovement::go_off() {
    g_game->m_second_fade.fade_out(1.0f, kFlashAlpha, kWhite, false);
    static const StringId kExplosion("explosion");
    const float scale = canonical(m_farthest_reach * 0.001f);
    if (!m_effect.empty()) {
        if (HeldEffect* const effect = shared_effects().fire(m_effect, entity->place.place(), entity->place.angles(), entity->drift_factor, {1, 1, 1})) {
            effect->m_object.set_can_be_unseen(false);
            effect->m_object.set_scale({scale, scale, scale});
        }
    }
    auto* const effects = dynamic_cast<CFXComponent*>(entity->way(Way::kFX));
    if (HeldEffect* const its = effects ? effects->effect(kExplosion) : nullptr; its && its->m_marks >> 24 == HeldEffect::kOfParticles >> 24) {
        let_emit(*its, true);
        effects->switch_on(*its, true, true);
        its->m_object.set_scale({scale, scale, scale});
    }
    shake_camera(StringId("POWER_BOMB"), {0, 0, 0});
    m_waits = false;
    blast(m_reach, kHittablePlayer, &CBombMovement::blast_meets);
    if (CComponent* const model = entity->way(Way::kModelUpdater)) model->set_visible(false);
    if (CScriptComponent* const script = script_of(*entity)) script->call_own("OnExplosion");
    static const StringId kDiggernaut("manicminerbot");
    const CEntity* const boss = game_entities().m_boss.get();
    if (!boss || !boss->actor_class || boss->actor_class->name != kDiggernaut) return;
    if (auto* const ai = dynamic_cast<CManicMinerBotAIComponent*>(boss->way(Way::kAI))) ai->falls_apart();
}

}  // namespace msr::game
