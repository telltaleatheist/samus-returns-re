#include "game/world/ridley_ai.h"

#include <algorithm>
#include <cmath>
#include <numbers>

#include "crt/arm_float.h"
#include "crt/arm_int.h"
#include "crt/random.h"
#include "game/collision/collider.h"
#include "game/combat/damage_source.h"
#include "game/engine/game_steps.h"
#include "game/graphics/animation_nodes.h"
#include "game/graphics/held_model.h"
#include "game/reflection/declare.h"
#include "game/tunables/metroid_tunables.h"
#include "game/world/action_tags.h"
#include "game/world/ai_navigation.h"
#include "game/world/animation_component.h"
#include "game/world/audio_component.h"
#include "game/world/baby_ai.h"
#include "game/world/baby_creation.h"
#include "game/world/collision_component.h"
#include "game/world/enemy_life.h"
#include "game/world/enemy_movement.h"
#include "game/world/entity.h"
#include "game/world/entity_lists.h"
#include "game/world/grab_component.h"
#include "game/world/model_component.h"
#include "game/world/spawn_point.h"

namespace msr::game {

using crt::canonical;

constinit CClass CCharClassRidleyAIComponent::s_class = a_class<CCharClassRidleyAIComponent, CCharClassBossAIComponent>("CCharClassRidleyAIComponent");
constinit CClass CRidleyAIComponent::s_class = a_class<CRidleyAIComponent, CBossAIComponent>("CRidleyAIComponent");
constinit CClass CRidleyAttackComponent::s_class = a_class<CRidleyAttackComponent, CAIAttackComponent>("CRidleyAttackComponent");

namespace {

const StringId kShowsLoss[] = {StringId("MP_CharacterMtl00_01"), StringId("MP_CharacterMtl00_03")};

constexpr float kFades = 0.75f;                      // seconds that his colors change for

float drawn() { return canonical(static_cast<float>(crt::random() & 0x7FFF) * 0x1.0002p-15f); }   // 1 / 32767

float share(float x) { return x > 0 ? x < 1.0f ? x : 1.0f : 0.0f; }

DrawnModel* model_of(const CEntity& entity) {
    CComponent* const updater = entity.way(Way::kModelUpdater);
    return updater ? updater->drawn_model() : nullptr;
}

CEntity* find_baby() {
    static const StringId kBaby("Baby Hatchling");
    return game_entities().find(kBaby, EntityLists::kAsScripts);
}

void set_scale(CEntity& of, const Vector3& scale) {
    auto* const updater = dynamic_cast<CModelUpdaterComponent*>(of.way(Way::kModelUpdater));
    if (!updater || !updater->m_held) return;
    of.place.take_scale(scale);
    updater->m_held->set_scale(scale);
}

const CMovementComponent* movement_of(const CEntity& entity) { return dynamic_cast<const CMovementComponent*>(entity.way(Way::kMovement)); }
bool flies(const CEntity& entity) {
    const CMovementComponent* const moves = movement_of(entity);
    return moves && moves->is_flying();
}

}  // namespace

const CRidleyAIComponent* ridley() {
    const CEntity* const boss = game_entities().m_boss.get();
    return boss ? dynamic_cast<const CRidleyAIComponent*>(boss->way(Way::kAI)) : nullptr;
}

void CCharClassRidleyAIComponent::declare(Declare<CCharClassRidleyAIComponent>& d) {
    using C = CCharClassRidleyAIComponent;
    d.property<&C::m_least_flying>("m_fFlyingChaseMinDistance", 700.0f);
    d.property<&C::m_most_flying>("m_fFlyingChaseMaxDistance", 1000.0f);
    d.property<&C::m_least_flying_high>("m_fFlyingOverGroundChaseMinDistance", 900.0f);
    d.property<&C::m_most_flying_high>("m_fFlyingOverGroundChaseMaxDistance", 1100.0f);
    d.property<&C::m_high_from>("m_fTargetOnGroundDist", 720.0f);
    d.property<&C::m_flies_at>("m_fMinFlyngDistToFloor", 800.0f);
    d.property<&C::m_least_flies_2>("m_fMinTimeToLandingStage2", 20.0f);
    d.property<&C::m_most_flies_2>("m_fMaxTimeToLandingStage2", 25.0f);
    d.property<&C::m_least_walks_2>("m_fMinTimeToTakeOffStage2", 20.0f);
    d.property<&C::m_most_walks_2>("m_fMaxTimeToTakeOffStage2", 25.0f);
    d.property<&C::m_least_flies_3>("m_fMinTimeToLandingStage3", 20.0f);
    d.property<&C::m_most_flies_3>("m_fMaxTimeToLandingStage3", 25.0f);
    d.property<&C::m_least_walks_3>("m_fMinTimeToTakeOffStage3", 20.0f);
    d.property<&C::m_most_walks_3>("m_fMaxTimeToTakeOffStage3", 25.0f);
    d.property<&C::m_walks_after_forced>("m_fMinTimeWalkingAfterForcedFlying", 10.0f);
    d.property<&C::m_forced_after>("m_fTimeOverTargetOnGroundDistToForceFlying", 0.5f);
    d.property<&C::m_stage_2_from>("m_fStage2LifePct", 0.8f);
    d.property<&C::m_stage_3_from>("m_fStage3LifePct", 0.5f);
    d.property<&C::m_drained_first>("m_fDrainedLifeAPct", 0.66f);
    d.property<&C::m_drained_second>("m_fDrainedLifeBPct", 0.33f);
    d.property<&C::m_sweep_least_to_wall>("m_fTailSweepMinDistToWall", 2500.0f);
    d.property<&C::m_sweep_stops_from_wall>("m_fTailSweepStopDistToWall", 1000.0f);
    d.property<&C::m_sweep_goes_past>("m_fTailSweepOvertakeDist", 1200.0f);
    d.property<&C::m_shock_wave_radius>("m_fTailPricksAdvancedShockwaveRadius", 650.0f);
    d.property<&C::m_fire_balls_air_speed>("m_fFireBallsAirSpeed", 1250.0f);
    d.property<&C::m_fire_balls_ground_speed>("m_fFireBallsGroundSpeed", 2000.0f);
    d.property<&C::m_grab_stops_from_wall>("m_fGrabStopDistToWall", 1000.0f);
    d.property<&C::m_grab_goes_past>("m_fGrabOvertakeDist", 1200.0f);
    d.field<&C::m_sweep_forced_from>("m_fStage2ForceTailSweepLife", 1000.0f);
    d.field<&C::m_hurt_sound_1>("m_sDamageSound01", "");
    d.field<&C::m_hurt_sound_2>("m_sDamageSound02", "");
    d.field<&C::m_least_between_sounds>("m_fDamageSoundMinBetweenTime", 3.0f);
    d.field<&C::m_most_between_sounds>("m_fDamageSoundMaxBetweenTime", 4.5f);
}

void CCharClassRidleyAIComponent::after_reading() {
    CCharClassBossAIComponent::after_reading();
    m_chooses_ahead = true;
}

float CCharClassRidleyAIComponent::preset_from(int32_t preset) const { return preset == 1 ? m_stage_2_from : preset == 2 ? m_stage_3_from : 0.0f; }

Bounds3 CCharClassRidleyAIComponent::fight_box(const CEntity& own) const {
    Bounds3 box = CCharClassBossAIComponent::fight_box(own);
    if (!flies(own)) return box;
    const Vector3 at = own.place.place(), low{at.x, canonical(at.y - canonical(m_flies_at + 50.0f)), at.z};
    box.least = {std::min(box.least.x, low.x), std::min(box.least.y, low.y), std::min(box.least.z, low.z)};
    box.most = {std::max(box.most.x, low.x), std::max(box.most.y, low.y), std::max(box.most.z, low.z)};
    return box;
}

StringId CCharClassRidleyAIComponent::turn_action(const CEntity& own) const { return StringId(flies(own) ? "airturn180" : "turn180"); }

void CCharClassRidleyAIComponent::chase_distances(const CEntity& own, float* least, float* most) const {
    CCharClassBossAIComponent::chase_distances(own, least, most);
    const auto* const ai = flies(own) ? dynamic_cast<const CRidleyAIComponent*>(own.way(Way::kAI)) : nullptr;
    const CEntity* const target = ai ? target_of(own) : nullptr;
    if (!target) return;
    const bool high = canonical(m_high_from + ai->m_room.least.y) < target->place.place().y;
    *least = high ? m_least_flying_high : m_least_flying;
    *most = high ? m_most_flying_high : m_most_flying;
}

void CRidleyAIComponent::pre_begin_play() {
    CBossAIComponent::pre_begin_play();
    const DrawnModel* const drawn = model_of(*entity);
    if (!drawn) return;
    for (int i = 0; i < 2; ++i) drawn->mix_color(kShowsLoss[i], 0, m_unhurt[i]);
}

void CRidleyAIComponent::begin_play() {
    CBossAIComponent::begin_play();
    const CSpawnPointComponent* const point = entity->way(Way::kLife) ? point_of(*entity) : nullptr;
    if (Collider* const area = point ? point->m_area.get() : nullptr) {
        if (area->m_bounds_are_old) area->find_bounds();
        m_room = area->m_bounds;
    }
    if (auto* const colliders = dynamic_cast<CCollisionComponent*>(entity->way(Way::kCollision))) {
        static const StringId kUsual("Character"), kFlying("Character_Flying");
        m_usual = colliders->find(kUsual);
        m_flying = colliders->find(kFlying);
    }
    auto* const moves = m_flying ? dynamic_cast<CCharacterMovement*>(entity->way(Way::kMovement)) : nullptr;
    if (moves) moves->use_collider(m_flying);
    CEntity* const baby = find_baby();
    if (!baby || !model_of(*baby)) return;
    m_babys_scale = baby->place.scale();
    set_scale(*baby, {1, 1, 1});
}

void CRidleyAIComponent::renew() {
    CBossAIComponent::renew();
    m_shown_loss = 0;
    for (auto& each : m_colors) std::fill(std::begin(each), std::end(each), 0.0f);
    m_cries_again_in = m_flashes_for = m_flashed_for = 0;
}

void CRidleyAIComponent::put_away() {
    CBossAIComponent::put_away();
    CEntity* const baby = find_baby();
    if (!baby) return;
    set_scale(*baby, m_babys_scale);
    if (auto* const updater = dynamic_cast<CModelUpdaterComponent*>(baby->way(Way::kModelUpdater))) updater->unlink();
    if (CAnimationComponent* const its = animation_of(*baby)) start_action(*baby, its->m_default.c_str(), kAgain);
}

void CRidleyAIComponent::step(float delta) {
    CBossAIComponent::step(delta);
    step_looks(delta);
}

void CRidleyAIComponent::step_looks(float delta) {
    if (m_cries_again_in > 0) m_cries_again_in = std::max(canonical(m_cries_again_in - delta), 0.0f);
    show_loss(false);
    if (!(m_flashes_for > 0)) return;
    m_flashed_for = canonical(m_flashed_for + delta);
    const CComponent* const life = entity->way(Way::kEnemyLife);
    const auto* const its = life ? dynamic_cast<const CCharClassEnemyLifeComponent*>(life->settings) : nullptr;
    if (its) show_flash(crt::to_u32(canonical(m_flashed_for / its->m_flash_for)) % 2 == 0);
    m_flashes_for = canonical(m_flashes_for - delta);
    if (m_flashes_for > 0) return;
    m_flashed_for = m_flashes_for = 0;
    show_flash(false);
}

float CRidleyAIComponent::factor(uint32_t kinds) const {
    const auto& all = CTunableCharClassRidleyAIComponent::s_tunable;
    const CGrabComponent* const holds = grab_of(*entity);
    const bool held = holds && holds->is_in_grab();
    const auto of = [held](float usual, float in_grab) { return held ? in_grab : usual; };
    if (kinds & kPlasmaBeam) {
        if (kinds & kWeaponBoost) return g_time_speed == 1.0f ? of(all.plasma_beam_boost, all.grab_plasma_beam_boost) : of(all.plasma_beam_boost_phase, all.grab_plasma_beam_boost_phase);
        return kinds & kChargeBeam ? of(all.plasma_beam_charge, all.grab_plasma_beam_charge) : of(all.plasma_beam, all.grab_plasma_beam);
    }
    if (kinds & kIceBeam) return kinds & kChargeBeam ? of(all.charged_ice_beam, all.grab_charged_ice_beam) : of(all.ice_beam, all.grab_ice_beam);
    if (kinds & kSuperMissile) return of(all.super_missile, all.grab_super_missile);
    if (kinds & kMissile) return of(all.missile, all.grab_missile);
    if (kinds & kSpiderImpulse) return of(all.spider_impulse, all.grab_spider_impulse);
    if (kinds & kBomb) return of(all.bomb, all.grab_bomb);
    return kinds & kPowerBomb ? of(all.power_bomb, all.grab_power_bomb) : 1.0f;
}

HitResult CRidleyAIComponent::met_hit(Hit& hit) {
    static const StringId kOpen[] = {StringId("head"), StringId("chest"), StringId("firesweephead")};
    hit.m_damage = canonical(hit.m_damage * factor(hit.m_kinds));
    if (const HitResult answer = CBossAIComponent::met_hit(hit); answer != HitResult::kNothing) return answer;
    if (hit.m_kinds & (kPowerBomb | kBomb | kScrewAttack)) return HitResult::kCannotBeHurt;
    if (hit.m_kinds & (kMissile | kGrappleBeam | kSpiderImpulse)) return HitResult::kNoHarm;
    const auto* const colliders = dynamic_cast<const CCollisionComponent*>(entity->way(Way::kCollision));
    if (!hit.m_touched || !colliders) return HitResult::kNothing;
    return std::find(std::begin(kOpen), std::end(kOpen), colliders->kind_of(*hit.m_touched)) == std::end(kOpen) ? HitResult::kNoHarm : HitResult::kNothing;
}

void CRidleyAIComponent::was_hurt(const Hit& hit) {
    CBossAIComponent::was_hurt(hit);
    if (m_cries_again_in != 0) return;
    const CCharClassRidleyAIComponent& its = settings();
    sound_of(*entity, drawn() < 0.5f ? its.m_hurt_sound_1 : its.m_hurt_sound_2, {.volume = 1, .near = 400, .far = 3000, .pitch = 1.1f});
    m_cries_again_in = canonical(its.m_least_between_sounds + canonical(drawn() * canonical(its.m_most_between_sounds - its.m_least_between_sounds)));
}

void CRidleyAIComponent::died(const Hit& hit) {
    static const StringId kHasBaby("BABYHATCHLINGCREATION");
    CBossAIComponent::died(hit);
    show_loss(true);
    log_once("Ridley dies without his last scene, and the way to the end stays shut, as that isn't ported");
    const CEntity* const her = game_entities().m_player.get();
    const auto* const has = her ? dynamic_cast<const CBabyHatchlingCreationComponent*>(her->part(kHasBaby)) : nullptr;
    if (CBabyHatchlingAIComponent* const mind = has ? baby_ai_of(has->m_baby.get()) : nullptr) mind->CComponent::enable(false);
}

void CRidleyAIComponent::happened(int16_t kind, NamedValues* arguments) {
    constexpr float kSide = std::numbers::pi_v<float> / 2;
    CBossAIComponent::happened(kind, arguments);
    if (kind == 44) {
        DrawnModel* const drawn = model_of(*entity);
        for (int i = 0; drawn && i < 2; ++i) drawn->change_mix_color(kShowsLoss[i], 0, m_colors[i], kFades);
    }
    if (kind != 157) return;
    entity->place.take_angles({0, entity->place.angles().y > 0 ? kSide : -kSide, 0});
    entity->was_turned = true;
}

bool CRidleyAIComponent::goes_by_motion_speed() const {
    const auto* const moves = dynamic_cast<const CEnemyMovement*>(entity->way(Way::kEnemyMovement));
    return !moves || moves->state != CEnemyMovement::State::kWalking || !entity->way(Way::kAnimation) || action_has(*entity, "Landing");
}

bool CRidleyAIComponent::flashes(float seconds) {
    if (m_flashes_for == 0) {
        m_flashed_for = 0;
        show_flash(true);
    }
    m_flashes_for = seconds;
    return true;
}

void CRidleyAIComponent::preset_changed() {
    CBossAIComponent::preset_changed();
    show_loss(true);
    log_once("Ridley comes to his next stage without the scene for it, as that isn't ported, and never lands");
}

void CRidleyAIComponent::ignored_changed() {
    CAINavigationComponent* const navigation = m_ignored ? nullptr : navigation_of(*entity);
    if (!navigation) return;
    NavigationOrder order;
    order.kind = NavigationOrder::Kind::kStand;
    order.look = Vector3{entity->place.angles().y < 0 ? -1.0f : 1.0f, 0, 0};
    order.how_much = 0;
    order.place = entity->place.place();
    navigation->order(order, true);
}

void CRidleyAIComponent::show_loss(bool anyway) {
    constexpr float kShows = 0.8f;
    if (!anyway && (!entity->way(Way::kAnimation) || action_has(*entity, "Ignore Color Change"))) return;
    const CLifeComponent* const life = life_of(*entity);
    if (m_preset < 0 || m_preset >= settings().m_presets || !life || !entity->way(Way::kModelUpdater)) return;
    float loss = 1.0f;
    if (!is_dead(entity)) {
        const float most = life->most(), from = settings().preset_from(m_preset);
        const float ends_at = m_preset + 1 < settings().m_presets ? canonical(settings().preset_from(m_preset + 1) * most) : 0.0f;
        const float begins_at = from > 0 ? canonical(from * most) : most;
        loss = canonical(1.0f - canonical(canonical(life->life() - ends_at) / canonical(begins_at - ends_at)));
    }
    loss = canonical(loss * kShows);
    const float before = m_shown_loss;
    if (!(before < canonical(loss - 0.001f)) && !(canonical(loss + 0.001f) < before)) return;
    m_shown_loss = loss;
    DrawnModel* const drawn = model_of(*entity);
    for (int i = 0; i < 2; ++i) {
        const float much = i == 0 ? loss : canonical(loss * 0.5f);
        const float (&unhurt)[4] = m_unhurt[i];
        float (&now)[4] = m_colors[i];
        now[0] = unhurt[0], now[3] = unhurt[3];
        for (const int each : {1, 2}) now[each] = share(canonical(unhurt[each] + canonical(canonical(1.0f - unhurt[each]) * much)));
        if (!drawn) continue;
        if (m_shown_loss < before) drawn->change_mix_color(kShowsLoss[i], 0, now, kFades);
        else drawn->set_mix_color(kShowsLoss[i], 0, now);
    }
}

void CRidleyAIComponent::show_flash(bool on) {
    static const struct { StringId material; uint32_t which; } kFlash[] = {
        {kShowsLoss[0], 2}, {StringId("MP_CharacterMtl00_02"), 2}, {kShowsLoss[1], 2}, {StringId("MP_RidleyMtl00_01"), 0}};
    DrawnModel* const drawn = model_of(*entity);
    if (!drawn) return;
    float color[4] = {1, 1, 1, 1};                   // one of a material that isn't there is the last one's
    for (const auto& each : kFlash) {
        drawn->mix_color(each.material, each.which, color);
        color[3] = on ? 0.0f : 1.0f;
        drawn->set_mix_color(each.material, each.which, color);
    }
}

HitResult CRidleyAttackComponent::hurt(CEntity& who, Hit& hit, Collider* theirs) {
    constexpr float kSide = std::numbers::pi_v<float> / 2;
    const CGrabComponent* const holds = grab_of(who);
    if (holds && ((holds->m_state == CGrabComponent::State::kIsAsked && holds->m_asked.get() == entity) || holds->is_in_grab())) return HitResult::kCannotBeHurt;
    if (action_has(*entity, "Ridley Tail Attack")) hit.m_turns_to = Vector3{0, entity->place.angles().y > 0 ? -kSide : kSide, 0};
    hit.m_kinds |= kAntiScrewAttack;
    return CAIAttackComponent::hurt(who, hit, theirs);
}

}  // namespace msr::game
