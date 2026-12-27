#include "game/world/alpha_ai.h"

#include <algorithm>
#include <cmath>
#include <string>

#include "crt/arm_float.h"
#include "crt/arm_int.h"
#include "game/collision/collider.h"
#include "game/collision/find_contact.h"
#include "game/collision/space.h"
#include "game/combat/damage_source.h"
#include "game/reflection/declare.h"
#include "game/tunables/metroid_tunables.h"
#include "game/world/action_tags.h"
#include "game/world/collision_component.h"
#include "game/world/component.h"
#include "game/world/entity.h"
#include "game/world/level_shapes.h"
#include "game/world/movement.h"

namespace msr::game {

using crt::canonical;

constinit CClass CCharClassBaseAlphaAIComponent::s_class = an_abstract_class<CCharClassBaseAlphaAIComponent, CCharClassBossAIComponent>("CCharClassBaseAlphaAIComponent");
constinit CClass CCharClassAlphaAIComponent::s_class = a_class<CCharClassAlphaAIComponent, CCharClassBaseAlphaAIComponent>("CCharClassAlphaAIComponent");
constinit CClass CBaseAlphaAIComponent::s_class = a_class<CBaseAlphaAIComponent, CBossAIComponent>("CBaseAlphaAIComponent");
constinit CClass CAlphaAIComponent::s_class = a_class<CAlphaAIComponent, CBaseAlphaAIComponent>("CAlphaAIComponent");

namespace {
constexpr Choices<CCharClassAlphaAIComponent::Type>::Choice kTypeNames[] = {
    {"Newborn", CCharClassAlphaAIComponent::Type::kNewborn}, {"Normal", CCharClassAlphaAIComponent::Type::kNormal}, {"Evolved", CCharClassAlphaAIComponent::Type::kEvolved},
};
constexpr Choices<CCharClassAlphaAIComponent::Type> kTypes{kTypeNames, CCharClassAlphaAIComponent::Type::kUnknown};
}  // namespace

void CCharClassBaseAlphaAIComponent::declare(Declare<CCharClassBaseAlphaAIComponent>& d) {
    using C = CCharClassBaseAlphaAIComponent;
    d.field<&C::m_mine>("m_sElectricMineCharClass", "alphaelectricmine");
    d.field<&C::m_mine_offset>("m_vElectricMineOffset", {0.0f, 0.0f, 0.0f});
    d.field<&C::m_mines_most_pause>("m_fElectricMinesMaxTimeBetween", 1.0f);
    d.field<&C::m_mines_most_distance>("m_fElectricMinesMaxDistanceBetween", 300.0f);
    d.field<&C::m_mines_least_distance>("m_fElectricMinesMinDistanceBetween", 150.0f);
    d.field<&C::m_mines_effect>("m_sElectricMinesElectricFX", "lightningcharge");
    d.field<&C::m_mines_apart>("m_fElectricMinesMinDistanceBetweenSameBurst", 80.0f);
    d.field<&C::m_ram_wall_distance>("m_fAerialRammingMinWallDist", 300.0f);
    d.field<&C::m_ram_slope_distance>("m_fAerialRammingMinSlopeDist", 150.0f);
}

void CCharClassAlphaAIComponent::declare(Declare<CCharClassAlphaAIComponent>& d) {
    using C = CCharClassAlphaAIComponent;
    d.choice<&C::m_type, kTypes>("m_eType", "Normal");
    d.property<&C::m_stagger>("m_fStaggerImpulse", 500.0f);
    d.property<&C::m_frozen_for>("m_fFrozenTime", 10.0f);
    d.property<&C::m_frozen_speed>("m_fFrozenMotionSpeedModifier", 0.6f);
    d.property<&C::m_frozen_charged_for>("m_fFrozenChargedTime", 6.0f);
    d.property<&C::m_frozen_charged_speed>("m_fFrozenChargedMotionSpeedModifier", 0.3f);
    d.property<&C::m_frozen_charged_damage>("m_fFrozenChargedMaxDamage", 450.0f);
    d.property<&C::m_fight_box>("m_vCombatBoundingBoxOffset", {150.0f, 150.0f, 0.0f});
    d.property<&C::m_death_impulse>("m_fDeathImpulse", 800.0f);
    d.field<&C::m_death_camera>("m_sDeathCamera", "actors/characters/alpha/cameras/death.bccam");
    d.field<&C::m_death_close_camera>("m_sDeathCloseCamera", "actors/characters/alpha/cameras/deathclose.bccam");
    d.property<&C::m_hit_speed_chance>("m_fImpactSpeedModifierProbability", 0.0f);
    d.property<&C::m_hit_speed>("m_fImpactSpeedModifier", 2.0f);
    d.property<&C::m_hit_speed_for>("m_fImpactSpeedModifierTime", 0.56f);
    d.field<&C::m_hit_speed_curve>("m_sImpactSpeedModifierFunction", "2ais");
    d.field<&C::m_plasma_effect>("m_sPlasmaProtectionFX", "");
    d.field<&C::m_missile_plasma_effect>("m_sMissilePlasmaProtectionFX", "");
    d.property<&C::m_mines_after>("m_fTimeSinceLastAttackToForceMinesAttacks", 2.5f);
}

void CCharClassAlphaAIComponent::set_defaults() {
    CCharClassBaseAlphaAIComponent::set_defaults();
    m_follows = Follows::kGround;
    m_struck_only_ahead = true;
}

void CCharClassAlphaAIComponent::after_reading() {
    CCharClassBaseAlphaAIComponent::after_reading();
    m_chooses_ahead = true;
}

Struck CCharClassAlphaAIComponent::struck(const CEntity& own) const { return action_has(own, "Alpha Allow Push") ? Struck::kPushed : Struck::kBlocked; }

Bounds3 CCharClassAlphaAIComponent::fight_box(const CEntity& own) const {
    Bounds3 box = CCharClassBaseAlphaAIComponent::fight_box(own);
    const auto& rows = own.place.m_matrix.rows;
    const auto take_in = [](float& least, float& most, float at, float around) {
        for (const float end : {canonical(at + around), canonical(at - around)}) least = std::min(least, end), most = std::max(most, end);
    };
    take_in(box.least.x, box.most.x, rows[0][3], m_fight_box.x);
    take_in(box.least.y, box.most.y, rows[1][3], m_fight_box.y);
    take_in(box.least.z, box.most.z, rows[2][3], m_fight_box.z);
    return box;
}

void CBaseAlphaAIComponent::declare(Declare<CBaseAlphaAIComponent>& d) { d.function<&CBaseAlphaAIComponent::add_mine_path>("AddElectricMinesLogicPath"); }

void CBaseAlphaAIComponent::renew() {
    CBossAIComponent::renew();
    m_mine_paths.clear();
}

// FIX (A): a preset below 0 is passed over.
void CBaseAlphaAIComponent::add_mine_path(float preset, const char* path) {
    const int32_t number = crt::to_s32(preset);
    if (!own() || number < 0 || number >= own()->m_presets || !is_level_path(path)) return;
    m_mine_paths[uint32_t(number)].append(String(path));
}

void CAlphaAIComponent::declare(Declare<CAlphaAIComponent>& d) {
    using C = CAlphaAIComponent;
    d.property<&C::m_uses_group_edges>("m_bUseSpawnGroupEdges", true);
    d.property<&C::m_mines_if_hanging>("m_bCanUseMinesIfHangInNeutralZone", true);
    d.function<&C::set_layer_shape>("SetMultiLayerArenaPoly");
    d.function<&C::add_layer_path>("AddMultiLayerArenaLogicPath");
    d.function<&C::add_layer_mine_path>("AddMultiLayerArenaElectricMinesLogicPath");
    d.function<&C::add_layer_idle_path>("AddMultiLayerArenaIdleLogicPath");
}

namespace {
void not_there(const char* what) { log_once(std::string("An arena of several layers isn't ported, so a script asks for this in vain: ") + what); }
}  // namespace

void CAlphaAIComponent::set_layer_shape(float, const char*) { not_there("SetMultiLayerArenaPoly"); }
void CAlphaAIComponent::add_layer_path(float, const char*) { not_there("AddMultiLayerArenaLogicPath"); }
void CAlphaAIComponent::add_layer_mine_path(float, const char*) { not_there("AddMultiLayerArenaElectricMinesLogicPath"); }
void CAlphaAIComponent::add_layer_idle_path(float, const char*) { not_there("AddMultiLayerArenaIdleLogicPath"); }

void CAlphaAIComponent::renew() {
    CBaseAlphaAIComponent::renew();
    m_uses_group_edges = true;
    m_ground.m_collider = {};
}

bool CAlphaAIComponent::goes_by_motion_speed() const {
    const auto* const moves = dynamic_cast<const CMovementComponent*>(entity->way(Way::kMovement));
    return moves && moves->is_flying();
}

// By the weapon, for a part of it that can be hurt. Left out, as that isn't ported: the factors while Samus's melee holds it (0x005A991C). @ 0x0030B218
float CAlphaAIComponent::factor(const Hit& hit, bool in_head) const {
    const MetroidFactors& all = static_cast<const CCharClassAlphaAIComponent*>(own())->m_type == CCharClassAlphaAIComponent::Type::kEvolved ? static_cast<const MetroidFactors&>(CTunableCharClassAlphaEvolvedAIComponent::s_tunable)
                                                                                            : CTunableCharClassAlphaAIComponent::s_tunable;
    const auto of = [&all, in_head](float MetroidFactors::* core, float MetroidFactors::* head) { return all.*(in_head ? head : core); };
    using F = MetroidFactors;
    const bool usual = g_time_speed == 1.0f;
    if (hit.m_kinds & kWeaponBoost) {
        if (hit.m_kinds & kPlasmaBeam) return usual ? of(&F::core_plasma_beam_boost, &F::mouth_plasma_beam_boost) : of(&F::core_plasma_beam_boost_phase, &F::mouth_plasma_beam_boost_phase);
        if (hit.m_kinds & kSpazerBeam) return usual ? of(&F::core_spazer_beam_boost, &F::mouth_spazer_beam_boost) : of(&F::core_spazer_beam_boost_phase, &F::mouth_spazer_beam_boost_phase);
        if (hit.m_kinds & kWaveBeam) return usual ? of(&F::core_wave_beam_boost, &F::mouth_wave_beam_boost) : of(&F::core_wave_beam_boost_phase, &F::mouth_wave_beam_boost_phase);
        return 1.0f;
    }
    if (hit.m_kinds & kIceBeam) return hit.m_kinds & kChargeBeam ? of(&F::core_charged_ice_beam, &F::mouth_charged_ice_beam) : of(&F::core_ice_beam, &F::mouth_ice_beam);
    if (hit.m_kinds & kSuperMissile) return of(&F::core_super_missile, &F::mouth_super_missile);
    return hit.m_kinds & kMissile ? of(&F::core_missile, &F::mouth_missile) : 1.0f;
}

// Only its core and its head can be hurt, and there beams do nothing without ice, a missile or a boost of Samus's in them.
HitResult CAlphaAIComponent::met_hit(Hit& hit) {
    static const StringId kCore("core"), kHead("head");
    if (entity->sleeps) entity->sleeps = m_may_sleep = false;
    const auto* const colliders = dynamic_cast<const CCollisionComponent*>(entity->way(Way::kCollision));
    const StringId part = colliders && hit.m_touched ? colliders->kind_of(*hit.m_touched) : StringId("");
    const bool in_core = part == kCore, in_head = part == kHead;
    if (in_core || in_head) hit.m_damage = canonical(hit.m_damage * factor(hit, in_head));
    if (hit.m_kinds & kSpinAttack) return HitResult::kHurt;
    if (!in_core && !in_head) return HitResult::kCannotBeHurt;
    if (const HitResult answer = CBaseAlphaAIComponent::met_hit(hit); answer != HitResult::kNothing) return answer;
    return hit.m_kinds & (kIceBeam | kMissile | kSuperMissile | kWeaponBoost) ? HitResult::kNothing : HitResult::kCannotBeHurt;
}

void CAlphaAIComponent::was_hurt(const Hit& hit) {
    CBaseAlphaAIComponent::was_hurt(hit);
    auto* const moves = dynamic_cast<CMovementComponent*>(entity->way(Way::kMovement));
    if (!moves || !moves->is_flying() || is_dead(entity) || !(hit.m_kinds & kMissile) || !action_has(*entity, "Alpha Allow Missile Stagger")) return;
    if (!start_action(*entity, "stagger", 2)) return;
    const float fast = static_cast<const CCharClassAlphaAIComponent*>(own())->m_stagger;
    moves->set_speed({canonical(hit.m_contact.m_toward.x * fast), canonical(hit.m_contact.m_toward.y * fast), 0});
}

void CAlphaAIComponent::died(const Hit& hit) {
    CBaseAlphaAIComponent::died(hit);
    auto* const moves = dynamic_cast<CMovementComponent*>(entity->way(Way::kMovement));
    if (!moves) return;
    float x = 0, y = 0;
    if (hit.m_contact.m_says & Contact::kToward) {
        x = hit.m_contact.m_toward.x, y = hit.m_contact.m_toward.y;
    } else if (const CEntity* const target = target_of(*entity)) {   // FIX (A): the original reads through null without one
        const Vector3 own = entity->place.place(), its = target->place.place();
        x = canonical(own.x - its.x), y = canonical(own.y - its.y);
        const float one = canonical(1.0f / canonical(canonical(std::sqrt(canonical(canonical(x * x) + canonical(y * y)))) + 0.0001f));
        x = canonical(x * one), y = canonical(y * one);
    }
    const float fast = static_cast<const CCharClassAlphaAIComponent*>(own())->m_death_impulse;
    moves->set_speed({canonical(x * fast), canonical(y * fast), 0});
}

void CAlphaAIComponent::step(float delta) {
    constexpr float kDown = 5000.0f;                 // 0x0030C2D4
    if (g_level_shapes && !is_dead(entity)) {
        const Vector3 at = entity->place.place();
        const Vector2 from{at.x, at.y}, to{at.x, canonical(at.y - kDown)};
        NearestTouch below(at);
        const bool any = g_level_shapes->m_space.test_line(kGeneric, {from, to, {canonical(to.x - from.x), canonical(to.y - from.y)}}, &below);
        if (any && (m_ground.m_collider.get() != below.m_touch.m_collider.get() || m_ground.m_edge != below.m_touch.m_edge)) {
            m_ground = below.m_touch;
            find_path_along_ground();
        }
    }
    CBaseAlphaAIComponent::step(delta);
}

}  // namespace msr::game
