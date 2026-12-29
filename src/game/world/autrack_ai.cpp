#include "game/world/autrack_ai.h"

#include <bit>
#include <cmath>
#include <memory>

#include "crt/arm_float.h"
#include "crt/float_math.h"
#include "crt/random.h"
#include "game/collision/collider.h"
#include "game/collision/find_contact.h"
#include "game/collision/plane.h"
#include "game/engine/game_steps.h"
#include "game/graphics/animation_nodes.h"
#include "game/graphics/held_effect.h"
#include "game/graphics/model_in_pass.h"
#include "game/graphics/screen_point.h"
#include "game/graphics/shared_effects.h"
#include "game/reflection/declare.h"
#include "game/sound/game_sounds.h"
#include "game/world/action_tags.h"
#include "game/world/actor_actions.h"
#include "game/world/animation_component.h"
#include "game/world/attack_component.h"
#include "game/world/audio_component.h"
#include "game/world/entity.h"
#include "game/world/entity_lists.h"
#include "game/world/fx_component.h"
#include "game/world/level_shapes.h"
#include "game/world/life_component.h"
#include "game/world/player_movement.h"
#include "game/world/projectile_movement.h"
#include "game/world/scenario.h"
#include "game/world/script_component.h"

namespace msr::game {

using crt::canonical;

constinit CClass CCharClassAutrackEnergyShotAttack::s_class = a_class<CCharClassAutrackEnergyShotAttack, CCharClassAttack>("CCharClassAutrackEnergyShotAttack");
constinit CClass CAutrackEnergyShotAttack::s_class = a_class<CAutrackEnergyShotAttack, CAttack>("CAutrackEnergyShotAttack");
constinit CClass CCharClassAutrackAIComponent::s_class = a_class<CCharClassAutrackAIComponent, CCharClassRobotAIComponent>("CCharClassAutrackAIComponent");
constinit CClass CAutrackAIComponent::s_class = a_class<CAutrackAIComponent, CRobotAIComponent>("CAutrackAIComponent");
constinit CClass CCharClassAutrackBlackAIComponent::s_class = a_class<CCharClassAutrackBlackAIComponent, CCharClassAutrackAIComponent>("CCharClassAutrackBlackAIComponent");
constinit CClass CAutrackBlackAIComponent::s_class = a_class<CAutrackBlackAIComponent, CAutrackAIComponent>("CAutrackBlackAIComponent");

namespace {

constexpr float kWholeTurn = 0x1.921fb6p2f;
constexpr uint32_t kWalls = 9;                       // what the line to her must not meet

const StringId& hum() { static const StringId kFile("actors/autrack/autrack_loop.wav"); return kFile; }   // @ 0x00724938

CFXComponent* effects_of(const CEntity& entity) { return dynamic_cast<CFXComponent*>(entity.way(Way::kFX)); }
bool is_shot(const Hit& hit) { static const StringId kShot("fDamageAutrackShot"); return hit.m_damage_name == kShot; }   // @ 0x00724E94, 0x00724748

float length(float x, float y, float z) { return canonical(std::sqrt(canonical(canonical(canonical(x * x) + canonical(y * y)) + canonical(z * z)))); }
float sign(float of) { return of > 0 ? 1.0f : of < 0 ? -1.0f : 0.0f; }

bool is_free(const Vector2& from, const Vector2& to) {
    return !g_level_shapes->m_space.test_line(kWalls, Line{from, to, {canonical(to.x - from.x), canonical(to.y - from.y)}}, nullptr);
}

struct Aim {
    Vector2 from{0, 0}, to{0, 0};                    // its muzzle, and she
    Vector3 way{0, 0, 0};                            // where the muzzle points
};
// Whether nothing is between its muzzle and her: her place, or else the top of what can be hit of her, or else its bottom. FIX (A): not without a level or her, or
// a movement of hers, which the original reads through null. @ 0x005BF00C
bool sees(const CEntity& own, Aim* aim) {
    static const StringId kMuzzle("DC_Shot");
    const CEntity* const her = game_entities().m_player.get();
    if (!g_level_shapes || !her) return false;
    Vector3 from = own.place.place();
    if (own.way(Way::kAnimation)) {
        CComponent* const model = own.way(Way::kModelUpdater);
        DrawnModel* const drawn = model ? model->drawn_model() : nullptr;
        if (Matrix joint; drawn && drawn->joint_place(kMuzzle, joint)) {   // @ 0x0019DFBC
            from = {joint.rows[0][3], joint.rows[1][3], joint.rows[2][3]};
            aim->way = {-joint.rows[0][2], -joint.rows[1][2], -joint.rows[2][2]};
        }
    }
    aim->from = plane::xy(from), aim->to = plane::xy(her->place.place());
    if (is_free(aim->from, aim->to)) return true;
    const auto* const hers = dynamic_cast<const CPlayerMovement*>(her->way(Way::kPlayerMovement));
    Collider* const box = hers ? hers->m_hittable : nullptr;
    if (!box) return false;
    if (box->m_bounds_are_old) box->find_bounds();
    aim->to = {canonical(canonical(box->m_bounds.least.x + box->m_bounds.most.x) * 0.5f), canonical(box->m_bounds.most.y - 0.1f)};
    if (is_free(aim->from, aim->to)) return true;
    aim->to.y = canonical(box->m_bounds.least.y + 0.2f);
    return is_free(aim->from, aim->to);
}

}  // namespace

void CAutrackEnergyShotAttack::declare(Declare<CAutrackEnergyShotAttack>& d) {
    using C = CAutrackEnergyShotAttack;
    d.field<&C::m_laser_effect>("m_sLaserFX", "lasertarget");
    d.field<&C::m_charge_effect>("m_sChargeFX", "charge");
    d.field<&C::m_charged_effect>("m_sMaxChargeFX", "maxcharge");
    d.field<&C::m_shot_effect>("m_sShotFX", "laser");
}

void CAutrackEnergyShotAttack::take_settings(const CCharClassAttack* its) {
    CAttack::take_settings(its);
    if (its) m_its_own = dynamic_cast<const CCharClassAutrackEnergyShotAttack*>(its);
}

bool CAutrackEnergyShotAttack::may_be_chosen(const AttackAsked& asked, int32_t preset) const {
    Aim aim;
    return CAttack::may_be_chosen(asked, preset) && asked.m_own && sees(*asked.m_own, &aim) && is_mostly_on_screen(*m_entity);
}

void CAutrackEnergyShotAttack::light_laser(bool on) {
    if (CFXComponent* const effects = effects_of(*m_entity)) effects->enable(m_laser_effect, on, false);
}

void CAutrackEnergyShotAttack::show_laser() {
    CFXComponent* const effects = effects_of(*m_entity);
    if (!effects) return;                            // FIX (A): the original looks for the effect through null
    if (!m_laser) m_laser = effects->effect(m_laser_effect);
    effects->enable(m_laser_effect, true, false);
    if (auto* const script = dynamic_cast<CScriptComponent*>(m_entity->way(Way::kScript))) script->call_own("OnAnalogAimingLaserCreated");
}

void CAutrackEnergyShotAttack::charge() {
    if (CFXComponent* const effects = effects_of(*m_entity)) effects->enable(m_charge_effect, true, false);
    if (!look_at_sound(m_hums)) m_hums = sound_of(*m_entity, hum(), {.volume = 0.3f, .near = 500, .far = 1500, .pitch = 0.8f, .fade_in = 1, .loops = true});
}

void CAutrackEnergyShotAttack::stop_charging() {
    m_charged = 0;
    end_sound_of(*m_entity, hum(), 0);
    m_hums = 0;
    CFXComponent* const effects = effects_of(*m_entity);
    if (!effects) return;
    effects->enable(m_charge_effect, false, false);
    effects->enable(m_charged_effect, false, false);
}

void CAutrackEnergyShotAttack::aim_laser(const Vector2& from, const Vector3& way) {
    constexpr float kFar = 300.0f, kWide = 2.0f;
    Vector3 to{canonical(from.x + canonical(way.x * kFar)), canonical(from.y + canonical(way.y * kFar)), canonical(0.0f + canonical(way.z * kFar))};
    NearestTouch first({from.x, from.y, 0});
    const Vector2 end = plane::xy(to);
    if (g_level_shapes && g_level_shapes->m_space.test_line(kWalls, Line{from, end, {canonical(end.x - from.x), canonical(end.y - from.y)}}, &first)) to = first.m_touch.m_contact.m_at;
    if (m_laser) m_laser->m_object.set_scale({length(canonical(to.x - from.x), canonical(to.y - from.y), canonical(to.z - 0.0f)), kWide, kWide});   // FIX (A): the original doesn't ask whether there is one
}

void CAutrackEnergyShotAttack::fire() {
    static const StringId kOne("actors/autrack/autrack_shoot_01.wav"), kOther("actors/autrack/autrack_shoot_02.wav"), kBurst("actors/characters/autrack/fx/explosion.bcptl");
    m_since_shot = m_shows_shot = 0;
    const bool other = (crt::random() & 0x7FFF) % 2 != 0;
    sound_of(*m_entity, other ? kOther : kOne, {.volume = 1, .near = 500, .far = 50000, .pitch = 1});
    const Vector3 here = m_entity->place.place();
    const float x = canonical(m_target.x - here.x), y = canonical(m_target.y - here.y), z = canonical(0.0f - here.z), far = length(x, y, z);
    const float share = canonical(1.0f / canonical(far + 0x1.a36e2ep-14f));
    float angle = crt::f32_atan2(canonical(y * share), canonical(x * share));
    if (angle < 0) angle = canonical(angle + kWholeTurn);
    shared_effects().fire(kBurst, {m_target.x, m_target.y, 0}, {0, 0, angle}, m_entity->drift_factor, {1, 1, 1});
    CFXComponent* const effects = effects_of(*m_entity);
    HeldEffect* const shot = effects ? effects->effect(m_shot_effect) : nullptr;
    if (!shot) return;                               // FIX (A): the original asks only once it has told the effect something
    shot->m_object.set_can_be_unseen(false);
    effects->enable(m_shot_effect, true, false);
    shot->m_object.set_scale({far, 5.0f, 5.0f});
    shot->m_object.fade_to(0, 0.4f, 1.0f, true, true);
}

void CAutrackEnergyShotAttack::hit(CEntity& her) {
    auto* const life = dynamic_cast<CLifeComponent*>(her.way(Way::kLife));
    if (!life) return;
    static const StringId kName("fDamageAutrackShot");   // @ 0x00724930
    Hit hit = m_its_own->m_hit;
    const Vector3 its = m_entity->place.place(), at = her.place.place();
    const Vector3 off{canonical(its.x - at.x), canonical(its.y - at.y), canonical(its.z - at.z)};
    const float share = canonical(1.0f / canonical(length(off.x, off.y, off.z) + 0x1.a36e2ep-14f));
    const Vector3 way{canonical(off.x * share), canonical(off.y * share), canonical(off.z * share)};
    hit.m_by = m_entity;
    hit.m_damage_name = kName;
    hit.m_edge = ShapeListener::kNoEdge;
    hit.m_contact = {at, way, {-way.x, -way.y, -way.z}, 0, Contact::kAt | Contact::kNormal | Contact::kToward};
    hit.m_damage = attack_damage(m_its_own->m_damage.c_str());
    life->hit(hit);
}

// FIX (A): without settings of its kind, her or a part for its actions the original reads through null; so in step and ends.
void CAutrackEnergyShotAttack::begins() {
    if (!m_its_own) return;
    m_charged = m_without = 0;
    m_since_shot = m_shows_shot = m_its_own->m_shot_shows;
    m_looks = m_its_own->m_closed;
    if (CAnimationComponent* const animation = animation_of(*m_entity)) {
        animation->hold(true);
        animation->set_time(m_looks, false);
    }
    if (const CEntity* const her = game_entities().m_player.get()) m_target = plane::xy(her->place.place());
    show_laser();
    m_angles = m_entity->place.angles();
}

void CAutrackEnergyShotAttack::ends() {
    if (CAnimationComponent* const animation = animation_of(*m_entity)) animation->hold(false);
    light_laser(false);
    stop_charging();
    m_laser = nullptr;
}

void CAutrackEnergyShotAttack::step(float delta) {
    CEntity* const her = game_entities().m_player.get();
    CAnimationComponent* const animation = animation_of(*m_entity);
    if (!m_its_own || !her || !animation) return;
    const CCharClassAutrackEnergyShotAttack& its = *m_its_own;
    Aim aim;
    const bool sees_her = sees(*m_entity, &aim), partly = is_partly_on_screen(*m_entity), mostly = is_mostly_on_screen(*m_entity);
    const bool in_view = is_on_screen({aim.from.x, aim.from.y, 0}) || mostly;

    m_since_shot = canonical(m_since_shot + delta);
    if (m_shows_shot < its.m_shot_shows) m_shows_shot = canonical(m_shows_shot + delta);
    else start_action(*m_entity, "analogrelax");
    if (its.m_until_charging <= m_since_shot) {
        if (!sees_her) {
            light_laser(false);
        } else {
            m_target = aim.to;
            if (partly && m_since_shot > its.m_until_charging) {
                constexpr float kAlmost = 0.666f, kHigher = 0x1.99999cp-2f;   // 0.4, as 1.2 less 0.8 comes to
                charge();
                if (m_charged < its.m_charges_for) m_charged = canonical(m_charged + delta);
                if (look_at_sound(m_hums)) set_sound_pitch(m_hums, canonical(canonical(canonical(m_charged * kHigher) / its.m_charges_for) + 0.8f));
                if (m_charged > canonical(its.m_charges_for - kAlmost))
                    if (CFXComponent* const effects = effects_of(*m_entity)) effects->enable(m_charged_effect, true, false);
                if (in_view) show_laser(), aim_laser(aim.from, aim.way);
                else light_laser(false);
            }
        }
    }

    // Its head is where the action of aiming is as far as she is round it.
    float angle = canonical(crt::f32_atan2(canonical(m_target.y - aim.from.y), canonical(m_target.x - aim.from.x)) + 0x1.921fb6p0f);
    angle = canonical(angle + canonical(sign(m_angles.y) * m_angles.x));
    if (angle < 0) angle = canonical(angle + kWholeTurn);
    if (std::bit_cast<int32_t>(angle) > std::bit_cast<int32_t>(kWholeTurn)) angle = canonical(angle - kWholeTurn);
    const Action* const aims = animation->action_in("FullBody");
    const float whole = aims ? aims->seconds : 0;
    float wanted = canonical(canonical(whole * angle) * 0x1.45f306p-3f);
    if (m_angles.y < 0) wanted = canonical(whole - wanted);

    bool gives_up = false;
    if (!in_view && !partly) {
        m_without = canonical(m_without + delta);
        gives_up = m_without >= its.m_waits_off_screen;
    }
    if (!sees_her) {
        m_without = canonical(m_without + delta);
        gives_up = gives_up || m_without >= its.m_waits_unseen;
    } else if (in_view) {
        m_without = 0;
        if (m_charged >= its.m_charges_for && std::fabs(canonical(wanted - m_looks)) < canonical(delta * 0.5f)) {
            stop_charging();
            light_laser(false);
            fire();
            start_action(*m_entity, "analogshot", kOnlyAfter);
            hit(*her);
        }
    }
    if (gives_up) {
        static const StringId kMoves("actors/autrack/autrack_move_loop.wav");
        wanted = its.m_closed;
        stop_charging();
        if (!look_at_sound(m_moves)) m_moves = sound_of(*m_entity, kMoves, {.volume = 0.3f, .near = 500, .far = 1500, .pitch = 0.8f, .fade_in = 1, .loops = true});
        if (its.m_closed == m_looks) {
            m_without = 0;
            light_laser(false);
            if (auto* const sounds = dynamic_cast<EntitySounds*>(m_entity->way(Way::kAudio)); sounds && look_at_sound(m_moves)) sounds->stop_later(m_moves, 0, 0);
            m_moves = 0;
            start_action(*m_entity, "close", kOnlyAfter);
            return;
        }
    }
    const float off = canonical(wanted - m_looks), most = canonical((g_time_speed == 1.0f ? its.m_turns : its.m_turns_slowed) * delta);
    m_looks = crt::le_or_nan(std::fabs(off), most) ? wanted : canonical(m_looks + canonical(sign(off) * most));
    animation->set_time(m_looks, false);
}

void CCharClassAutrackAIComponent::declare(Declare<CCharClassAutrackAIComponent>& d) {
    using C = CCharClassAutrackAIComponent;
    d.property<&C::m_turns>("m_fMaxAngularSpeed", 1.3f);
    d.property<&C::m_turns_slowed>("m_fMaxAngularSpeedWhenPhaseDisplacement", 0.5f);
    d.property<&C::m_charges_for>("m_fTimeCharging", 3.0f);
    d.property<&C::m_waits_unseen>("m_fTimeAbortingWhenNotInLOS", 2.0f);
    d.property<&C::m_waits_off_screen>("m_fTimeAbortingWhenNotInFustrum", 10.0f);
    d.property<&C::m_until_charging>("m_fTimeToStartCharge", 0.4f);
    d.property<&C::m_shot_shows>("m_fTimeToStopShot", 0.18f);
    d.property<&C::m_shot_damage>("m_fShotDamage", 100.0f);
    d.field<&C::m_damage>("m_sLaserAttackDamageName", "");
}

void CCharClassAutrackAIComponent::set_defaults() {
    CCharClassRobotAIComponent::set_defaults();
    m_leaves_path = m_same_from_both_sides = true;
}

Struck CCharClassAutrackAIComponent::struck_for(const CEntity& own, const Hit& hit) const { return is_shot(hit) ? Struck::kNothing : struck(own); }

ElectrifiedReaction CCharClassAutrackAIComponent::reaction_to_armor(const Hit& hit) const { return is_shot(hit) ? ElectrifiedReaction::kNoneFromHer : m_electrified_reaction; }

void CCharClassAutrackAIComponent::add_attacks() {
    m_shot.m_name = StringId("ENERGYSHOT");
    m_shot.m_action = StringId("analogrelax");
    m_shot.m_flying = CCharClassAttack::Flying::kNot;
    m_shot.m_after_2C8 = 0;
    m_shot.m_turns = m_turns;
    m_shot.m_turns_slowed = m_turns_slowed;
    m_shot.m_charges_for = m_charges_for;
    m_shot.m_waits_unseen = m_waits_unseen;
    m_shot.m_waits_off_screen = m_waits_off_screen;
    m_shot.m_until_charging = m_until_charging;
    m_shot.m_shot_shows = m_shot_shows;
    m_shot.m_hit.m_damage = m_shot_damage;
    m_shot.m_damage = m_damage;
    m_shot.m_least_distance = 0;
    m_shot.m_most_distance = 1500.0f;
    auto preset = std::make_unique<CAttackPreset_Default>();
    preset->set_defaults();
    preset->m_least_pause = preset->m_most_pause = 0;
    preset->m_near = preset->m_medium = preset->m_far = 1.0f;
    preset->m_abused_near = preset->m_abused_medium = preset->m_abused_far = 1.0f;
    m_shot.add_preset(std::move(preset));
}

void CAutrackAIComponent::take_settings(CCharClassComponent* its, bool its_own) {
    CRobotAIComponent::take_settings(its, its_own);
    m_attacks.append(&m_shot);
    const auto* const own = dynamic_cast<const CCharClassAutrackAIComponent*>(its);
    m_shot.take_settings(own ? &own->m_shot : nullptr);
}

bool CAutrackAIComponent::goes_by_motion_speed() const { return entity->way(Way::kMovement) && action_has(*entity, "Flying"); }

HitResult CAutrackBlackAIComponent::met_hit(Hit&) {
    if (entity->sleeps) entity->sleeps = m_may_sleep = false;
    return HitResult::kNothing;
}

}  // namespace msr::game
