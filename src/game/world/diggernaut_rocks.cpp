#include "game/world/diggernaut_rocks.h"

#include <algorithm>
#include <cmath>
#include <numbers>

#include "crt/arm_float.h"
#include "crt/float_math.h"
#include "crt/random.h"
#include "game/camera/camera_presets.h"
#include "game/collision/collider.h"
#include "game/collision/space.h"
#include "game/combat/damage_source.h"
#include "game/combat/hit.h"
#include "game/engine/game_steps.h"
#include "game/graphics/animation_nodes.h"
#include "game/graphics/animation_tree.h"
#include "game/graphics/held_effect.h"
#include "game/graphics/model_effect_in_pass.h"
#include "game/graphics/model_object.h"
#include "game/graphics/shared_effects.h"
#include "game/reflection/declare.h"
#include "game/sound/game_sounds.h"
#include "game/tunables/samus_tunables.h"
#include "game/world/action_tags.h"
#include "game/world/ai_component.h"
#include "game/world/animation_component.h"
#include "game/world/attack_component.h"
#include "game/world/audio_component.h"
#include "game/world/diggernaut_ai.h"
#include "game/world/diggernaut_rock.h"
#include "game/world/entity_lists.h"
#include "game/world/fx_component.h"
#include "game/world/hornoad_spit.h"
#include "game/world/laser_show.h"
#include "game/world/life_component.h"
#include "game/world/movement.h"
#include "game/world/spawn_point.h"

namespace msr::game {

using crt::canonical;
using namespace laser_show;

constinit CClass CCharClassManicMinerBotRockThrowingAttack::s_class = a_class<CCharClassManicMinerBotRockThrowingAttack, CCharClassAttack>("CCharClassManicMinerBotRockThrowingAttack");
constinit CClass CManicMinerBotRockThrowingAttack::s_class = a_class<CManicMinerBotRockThrowingAttack, CAttack>("CManicMinerBotRockThrowingAttack");

namespace {

constexpr float kLetGo = 0.1f;                       // seconds in which the sound of its aim fades out
const StringId& laser() { static const StringId its("laser00"); return its; }
const StringId& target() { static const StringId its("lasertarget"); return its; }
const StringId& inner_target() { static const StringId its("innertarget"); return its; }
const StringId& blast() { static const StringId its("laserblast"); return its; }
const StringId& first_shake() { static const StringId its("MANIC_MINER_BOT_ROCK_THROWING_INIT"); return its; }
const StringId& long_shake() { static const StringId its("MANIC_MINER_BOT_ROCK_THROWING"); return its; }

CManicMinerBotAIComponent* machine_of(const CEntity& own) { return dynamic_cast<CManicMinerBotAIComponent*>(own.way(Way::kAI)); }

// The one shape that it fights in, or null when there isn't just one. vtable +0x130 of its AI. @ 0x00259D48
Collider* arena_of(const CEntity& own) {
    const CSpawnPointComponent* const point = own.way(Way::kLife) ? point_of(own) : nullptr;
    const Space* const within = point ? point->m_within.get() : nullptr;
    return within && within->m_colliders.size() == 1 ? within->m_colliders.front() : nullptr;
}

float up_to_one() { constexpr float kShare = 0x1.0002p-15f; return canonical(float(crt::random() & 0x7FFF) * kShare); }

// From one to the other, and no farther.
float between(float from, float to, float share) { return share >= 1 ? to : share >= 0 ? canonical(canonical(canonical(1.0f - share) * from) + canonical(to * share)) : from; }

void turn_by(HeldEffect& effect, float by) {
    const Vector3 now = effect.m_object.m_place.angles();
    effect.set_angles({now.x, now.y, canonical(now.z + by)});
}

const ItsSound kHeard{.volume = 1, .near = 5000, .far = 20000, .pitch = 1};

}  // namespace

StringId CCharClassManicMinerBotRockThrowingAttack::action(const CEntity& own) const {
    static const StringId kToRight("attackwhippingdrillsl2r"), kToLeft("attackwhippingdrillsr2l"), kDrills("attackrotatingdrills");
    const CManicMinerBotAIComponent* const ai = machine_of(own);
    if (!ai) return m_action;
    if (ai->m_lost_left) return m_begins_right;
    if (ai->m_lost_right) return m_begins_left;
    const StringId now = plays_now(own);
    return now == kToRight ? StringId("attackwhippingdrillsl2r2rock") : now == kToLeft ? StringId("attackwhippingdrillsr2l2rock") : now == kDrills ? StringId("attackrotatingdrills2rock") : m_action;
}

void CManicMinerBotRockThrowingAttack::take_settings(const CCharClassAttack* its) {
    COmegaStrikes::take_settings(its);
    if (its) m_its_own = dynamic_cast<const CCharClassManicMinerBotRockThrowingAttack*>(its);
}

void CManicMinerBotRockThrowingAttack::begins() {
    constexpr float kHigher = 100.0f;
    m_until_wave = -1.0f;
    m_waves = 0;
    m_from_left = m_ends_after_laser = m_laser_is_over = m_is_shaken_long = false;
    m_laser_for = m_shaken_for = m_burns = m_prepares = m_fades_in = 0;   // but not how long it blinks
    if (const CEntity* const her = target_of(*m_entity)) {
        const Vector3 own = m_entity->place.place();
        m_aim = {own.x, canonical(own.y + kHigher), her->place.place().z};
    }
    m_aim_speed = {0, 0, 0};
    COmegaStrikes::begins();
}

// FIX (A), here and in step_laser(): without that control the original reads through null.
CLookAtPosControl* CManicMinerBotRockThrowingAttack::head() const {
    static const StringId kHead("head");
    const CAnimationComponent* const animation = animation_of(*m_entity);
    return animation && animation->m_tree ? dynamic_cast<CLookAtPosControl*>(animation->m_tree->control(kHead)) : nullptr;
}

void CManicMinerBotRockThrowingAttack::ends() {
    COmegaStrikes::ends();
    if (CLookAtPosControl* const its = head()) its->turn_off();
    light(false);
    stop_shaking_camera(long_shake());
    end_sound(*m_entity, m_aims_sound, kLetGo);
}

void CManicMinerBotRockThrowingAttack::event_148() {
    if (!m_its_own) return;                          // FIX (A): the original reads its settings through null, here and below
    if (const CEntity* const her = target_of(*m_entity)) m_from_left = her->place.place().x < m_entity->place.place().x;
    throw_wave();
    m_until_wave = m_its_own->m_wave_every;
}

// Seven from one side to the other. None begins within 30 of the height of the one before it, unless there is no room for that.
void CManicMinerBotRockThrowingAttack::throw_wave() {
    static const StringId kActor("manicminerbotrock");
    constexpr int kRocks = 7;
    constexpr float kFromEdge = 0x1.416e14p+7f, kStep = 0x1.5a6e14p+8f, kLeast = 30.0f, kWhole = 0x1.921fb6p+2f;
    const Vector3 down{0, -1, 0};                    // @ 0x00787938
    const CEntity* const her = target_of(*m_entity);
    Collider* const arena = her && m_its_own ? arena_of(*m_entity) : nullptr;
    ++m_waves;
    const bool from_left = m_from_left;
    m_from_left = !m_from_left;
    if (!arena) return;
    if (arena->m_bounds_are_old) arena->find_bounds();
    const Bounds2& all = arena->m_bounds;
    const float apart = m_its_own->m_apart, first = from_left ? canonical(all.least.x + kFromEdge) : canonical(all.most.x - kFromEdge);
    const float height = canonical(apart + canonical(all.most.y + kFromEdge));
    crt::random();                                   // the original draws one for nothing
    float last = height;
    for (int i = 0; i < kRocks; ++i) {
        const float aside = canonical(float(i) * kStep);
        float y = canonical(canonical(canonical(up_to_one() * canonical(apart + apart)) - apart) + height);
        if (const float off = canonical(last - y); std::fabs(off) < kLeast) {
            const float higher = canonical(last + kLeast), lower = canonical(last - kLeast);
            y = off > 0 ? (lower < canonical(height - apart) ? higher : lower) : (higher > canonical(height + apart) ? lower : higher);
        }
        last = y;
        const Vector3 at{from_left ? canonical(first + aside) : canonical(first - aside), y, her->place.place().z};
        const Vector3 angles{0, 0, canonical(canonical(up_to_one() * kWhole) - std::numbers::pi_v<float>)};
        auto* const rock = dynamic_cast<CManicMinerBotRockMovement*>(make_shot(*m_entity, kActor, at, down, angles));
        if (!rock) continue;
        rock->entity->drift_factor = CTunableAbilityPhaseDisplacement::s_tunable.manic_miner_bot_factor;
        rock->m_falls_by = 0;
        rock->how_much = m_its_own->m_speed;
        rock->m_can_break = true;
        rock->m_floor = all.least.y;
        look_before_shot(*rock, at);
    }
}

void CManicMinerBotRockThrowingAttack::end_action() {
    CAnimationComponent* const animation = animation_of(*m_entity);
    CManicMinerBotAIComponent* const ai = machine_of(*m_entity);
    if (ai->m_lost_left) animation->play(m_its_own->m_ends_right);
    else if (ai->m_lost_right) animation->play(m_its_own->m_ends_left);
    else if (!ai->goes_over_from(*this)) animation->play(m_its_own->m_ends);
}

bool CManicMinerBotRockThrowingAttack::action_ended(const Action& ended) {
    CAnimationComponent* const animation = animation_of(*m_entity);
    const CManicMinerBotAIComponent* const ai = machine_of(*m_entity);
    if (!animation || !ai || !m_its_own) return true;
    const auto& its = *m_its_own;
    if (!(ended.name == its.m_throws) && !(ended.name == its.m_throws_left) && !(ended.name == its.m_throws_right)) return true;
    if (m_until_wave <= 0) {
        if (m_burns <= 0 && m_prepares <= 0) {
            end_action();
            return false;
        }
        m_ends_after_laser = true;
    }
    if (m_ends_after_laser || m_until_wave > 0) animation->play(ai->m_lost_left ? its.m_throws_right : ai->m_lost_right ? its.m_throws_left : its.m_throws, -1.0f, kAgain);
    return true;
}

void CManicMinerBotRockThrowingAttack::step(float delta) {
    if (!m_its_own) return;
    if (m_ends_after_laser && m_burns == 0 && m_prepares == 0 && animation_of(*m_entity) && machine_of(*m_entity)) return end_action();
    if (m_until_wave > 0) {
        m_until_wave = canonical(m_until_wave - delta);
        if (m_until_wave <= 0) {
            const bool one_more = m_waves < m_its_own->m_waves;
            if (one_more) throw_wave();
            m_until_wave = one_more ? m_its_own->m_wave_every : -1.0f;
        }
    }
    if (m_its_own->m_has_laser) {
        if (!m_laser_is_over && action_has(*m_entity, "Manic Miner Bot Laser")) step_laser(delta);
        else end_laser();
    }
    step_shake(delta);
}

void CManicMinerBotRockThrowingAttack::end_laser() {
    end_sound(*m_entity, m_aims_sound, kLetGo);
    if (m_laser_for > 0)
        if (CLookAtPosControl* const its = head()) its->turn_off();
    m_laser_for = 0;
}

// Its head looks where it aims, from the first step on.
void CManicMinerBotRockThrowingAttack::step_laser(float delta) {
    constexpr float kFirst = 0.5f, kNear = 75.0f, kNoMore = 0.5f;
    m_laser_for = canonical(m_laser_for + delta);
    Matrix joint;
    CEntity* const her = m_laser_for > kFirst && find_joint(*m_entity, ring(), joint) ? target_of(*m_entity) : nullptr;
    if (her && m_prepares > 0) {
        m_fades_in = canonical(m_fades_in - delta);
        if (m_fades_in <= 0) fade(0);
        m_blinks_for = canonical(m_blinks_for + delta);
        blink();
        draw_together(canonical(m_prepares / m_its_own->m_laser_prepares));
        m_prepares = canonical(m_prepares - delta);
        if (m_prepares <= 0) {
            m_prepares = m_blinks_for = 0;
            blink();
            draw_together(1);
            m_burns = m_its_own->m_laser_hurts;
            sound_of(*m_entity, m_its_own->m_shoots_sound, kHeard);
        }
    } else if (her && m_burns > 0) {
        light(false);
        m_blinks_for = 0;
        m_burns = canonical(m_burns - delta);
        const Vector3 off = minus(m_aim, her->place.place());
        if (canonical(canonical(canonical(off.x * off.x) + canonical(off.y * off.y)) + canonical(off.z * off.z)) < kNear * kNear) {
            constexpr const char* kDamage = "fDamageManicMinerBotRock";
            static const StringId kName(kDamage);
            Hit hit;
            hit.m_damage = attack_damage(kDamage);
            hit.m_damage_name = kName;
            hit.m_kinds = kLaser | kAntiScrewAttack;
            if (CLifeComponent* const life = life_of(*her)) life->hit(hit);   // FIX (A): the original asks her life through null
        }
        if (m_burns <= 0) {
            m_burns = 0;
            if (m_waves == m_its_own->m_waves && m_until_wave < kNoMore) m_laser_is_over = true;
        }
    } else if (her) {
        aim_at(*her, {joint.rows[0][3], joint.rows[1][3], joint.rows[2][3]}, delta);
    }
    CLookAtPosControl* const looks = head();
    if (!looks) return;
    const bool begins = looks->m_control->m04 <= 0;
    constexpr uint16_t kLooksAlong = 1, kUp = 5;
    if (begins) looks->m58 = kLooksAlong, looks->m5A = kUp;
    looks->look_at(m_aim, -1.0f);
    if (!begins) return;
    looks->m28 = 0.33f, looks->m2C = 0.25f;
    looks->turn_on();
}

void CManicMinerBotRockThrowingAttack::aim_at(const CEntity& her, const Vector3& from, float delta) {
    static const StringId kCharge("eyecharge"), kImpact("actors/weapons/manicminerbotlaser/fx/laserimpact.bcptl");
    constexpr float kSlowerWithin = 100.0f, kDrive = 200.0f, kThere = 25.0f, kStill = 0.1f, kFadesFor = 0.7f;
    if (!sound_is_heard(m_aims_sound)) {
        ItsSound how = kHeard;
        how.loops = true;
        m_aims_sound = sound_of(*m_entity, m_its_own->m_aims_sound, how);
    }
    light(true);
    const Vector3 way = minus(her.place.place(), m_aim);
    const float far = length(way);
    float most = m_its_own->m_laser_speed;
    if (far < kSlowerWithin) most = canonical(most * canonical(far * 0.01f));
    m_aim_speed = plus(m_aim_speed, hardly_one_long(way), kDrive);
    if (const float now = length(m_aim_speed); now > most) m_aim_speed = scaled(scaled(m_aim_speed, canonical(1.0f / canonical(now + 0.0001f))), most);
    m_aim = plus(m_aim, m_aim_speed, delta);
    const auto* const moves = dynamic_cast<const CMovementComponent*>(her.way(Way::kMovement));   // FIX (A): the original reads through null without one
    if (far < kThere && moves && canonical(moves->real_speed_length - kStill) <= 0 && canonical(moves->real_speed_length + kStill) >= 0) {
        m_prepares = m_its_own->m_laser_prepares;
        m_fades_in = kFadesFor < m_prepares ? kFadesFor : m_prepares;
        CFXComponent* const effects = effects_of(m_entity);
        for (const StringId* const each : {&kCharge, &blast()}) {
            HeldEffect* const its = effects ? of_particles(*effects, *each) : nullptr;
            if (effects) effects->enable(*each, true, true), effects->activate(*each, true, false);
            if (its) its->m_object.restart(), its->m_object.end_after_last();
        }
        shared_effects().fire(kImpact, m_aim, {0, 0, 0}, m_entity->drift_factor, {1, 1, 1});   // turned as 0x00787914 says
        end_sound(*m_entity, m_aims_sound, kLetGo);
        sound_of(*m_entity, m_its_own->m_prepares_sound, kHeard);
        m_blinks_for = canonical(m_blinks_for + delta);
    }
    lay_to_aim(from);
}

void CManicMinerBotRockThrowingAttack::light(bool on) const {
    CFXComponent* const effects = effects_of(m_entity);
    if (!effects) return;
    if (HeldEffect* const its = on ? model_effect(*effects, laser()) : nullptr; its && !its->m_object.m_on) its->m_object.set_alpha(kSeen);
    for (const StringId* const each : {&laser(), &target(), &inner_target()}) effects->enable(*each, on, false);
}

void CManicMinerBotRockThrowingAttack::fade(float to) const {
    constexpr float kShare = 0.4f, kHardly = 0.001f;
    CFXComponent* const effects = effects_of(m_entity);
    if (!effects) return;
    if (HeldEffect* const its = model_effect(*effects, laser())) {
        its->set_on(true);
        its->m_object.set_alpha(between(its->m_object.m_alpha, to, kShare));
    }
    const bool any = canonical(to - kHardly) > 0 || canonical(to + kHardly) < 0;
    for (const StringId* const each : {&target(), &inner_target()}) effects->enable(*each, any, false);
}

// The two rings where it aims go from orange to red and back, four times in a second.
void CManicMinerBotRockThrowingAttack::blink() const {
    constexpr float kHalf = 0.5f, kPi = std::numbers::pi_v<float>;
    constexpr float kOne[3] = {1.0f, 0.35f, 0.1f}, kOther[3] = {1.0f, 0.0f, 0.0f};   // @ 0x00787980, 0x00787990
    CFXComponent* const effects = effects_of(m_entity);
    const float share = canonical(kHalf + canonical(crt::f32_sin(canonical(canonical(m_blinks_for * (8 * kPi)) - kPi / 2)) * kHalf));
    for (const StringId* const each : {&target(), &inner_target()}) {
        HeldEffect* const its = effects ? model_effect(*effects, *each) : nullptr;
        DrawnModel* const model = its ? static_cast<ModelEffectInPass&>(its->m_object).m_item : nullptr;
        for (uint32_t i = 0; model && model->model() && i < model->model()->m_materials.size(); ++i) {
            float color[4], glow[4] = {0, 0, canonical(share * kHalf), 1};
            for (int k = 0; k < 3; ++k) color[k] = std::clamp(between(kOne[k], kOther[k], share), 0.0f, 1.0f);
            color[3] = std::clamp(model->model()->m_materials[i].m_mix[0][3], 0.0f, 1.0f);   // as it was
            model->set_mix_color(i, 0, color);
            model->set_mix_color(i, 1, glow);
        }
    }
}

void CManicMinerBotRockThrowingAttack::draw_together(float left) const {
    constexpr float kTurns = 0.1f, kLast = 0.75f, kFirst = 1.0f, kInnerFirst = 1.75f;
    CFXComponent* const effects = effects_of(m_entity);
    if (!effects) return;
    const float share = canonical(1.0f - canonical(left * left));
    const auto size = [&](float first) { return share >= 1 ? first : share >= 0 ? canonical(canonical(kLast * canonical(1.0f - share)) + canonical(first * share)) : kLast; };
    for (const bool inner : {false, true}) {
        HeldEffect* const its = model_effect(*effects, inner ? inner_target() : target());
        if (!its) continue;
        turn_by(*its, inner ? -kTurns : kTurns);
        const float now = size(inner ? kInnerFirst : kFirst);
        its->m_object.set_scale({now, now, now});
    }
}

void CManicMinerBotRockThrowingAttack::lay_to_aim(const Vector3& from) const {
    constexpr float kTurns = 0.03f, kAhead = 90.0f, kOfLength = 0.45f;
    CFXComponent* const effects = effects_of(m_entity);
    if (!effects) return;
    effects->enable(laser(), true, false);
    if (HeldEffect* const its = model_effect(*effects, laser())) lay(*its, from, m_aim);
    for (const bool inner : {false, true})
        if (HeldEffect* const its = model_effect(*effects, inner ? inner_target() : target())) its->set_place(m_aim), turn_by(*its, inner ? -kTurns : kTurns);
    HeldEffect* const its = of_particles(*effects, blast());
    if (!its) return;
    const Vector3 along = minus(m_aim, from), way = hardly_one_long(along);
    its->m_object.set_scale({1, 1, 1});              // at once changed again: so that it always takes what follows
    its->m_object.set_scale({canonical(canonical(length(along) * kOfLength) * 0.001f), 1, 1});
    its->set_place(plus(from, way, kAhead));
    its->set_angles(angles_along(way));
}

// First as the machine strikes, then for as long as the action says.
void CManicMinerBotRockThrowingAttack::step_shake(float delta) {
    constexpr float kHardly = 0.001f;
    const Vector3 nowhere{0, 0, 0};
    if (action_has(*m_entity, "Manic Miner Bot Shake")) {
        if (canonical(m_shaken_for - kHardly) <= 0 && canonical(m_shaken_for + kHardly) >= 0) shake_camera(first_shake(), nowhere);
        if (!m_is_shaken_long && !camera_is_shaken(first_shake())) {
            m_is_shaken_long = true;
            shake_camera(long_shake(), nowhere);
        }
        m_shaken_for = canonical(m_shaken_for + delta);
        return;
    }
    stop_shaking_camera(m_is_shaken_long ? long_shake() : first_shake());
    m_is_shaken_long = false;
    m_shaken_for = 0;
    light(false);
}

}  // namespace msr::game
