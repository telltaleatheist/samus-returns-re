#include "game/world/ridley_ai.h"

#include <algorithm>
#include <cmath>
#include <memory>
#include <numbers>
#include <utility>

#include "crt/arm_float.h"
#include "crt/arm_int.h"
#include "crt/random.h"
#include "game/collision/collider.h"
#include "game/collision/plane.h"
#include "game/combat/damage_source.h"
#include "game/engine/game_object.h"
#include "game/engine/game_steps.h"
#include "game/graphics/animation_nodes.h"
#include "game/graphics/held_model.h"
#include "game/reflection/declare.h"
#include "game/lua/lua_api.h"
#include "game/lua/script_garbage.h"
#include "game/script/arguments.h"
#include "game/script/script_host.h"
#include "game/tunables/enemy_tunables.h"
#include "game/tunables/metroid_tunables.h"
#include "game/world/action_tags.h"
#include "game/world/ai_navigation.h"
#include "game/world/animation_component.h"
#include "game/world/attack_turns.h"
#include "game/world/audio_component.h"
#include "game/world/baby_ai.h"
#include "game/world/baby_creation.h"
#include "game/world/collision_component.h"
#include "game/world/enemy_life.h"
#include "game/world/enemy_movement.h"
#include "game/world/entity.h"
#include "game/world/entity_lists.h"
#include "game/world/fx_component.h"
#include "game/world/grab_component.h"
#include "game/world/gun_component.h"
#include "game/world/input_component.h"
#include "game/world/model_component.h"
#include "game/world/samus_movement.h"
#include "game/world/spawn_point.h"

namespace msr::game {

using crt::canonical;

constinit CClass CCharClassRidleyAIComponent::s_class = a_class<CCharClassRidleyAIComponent, CCharClassBossAIComponent>("CCharClassRidleyAIComponent");
constinit CClass CRidleyAIComponent::s_class = a_class<CRidleyAIComponent, CBossAIComponent>("CRidleyAIComponent");
constinit CClass CRidleyAttackComponent::s_class = a_class<CRidleyAttackComponent, CAIAttackComponent>("CRidleyAttackComponent");

namespace {

const StringId kShowsLoss[] = {StringId("MP_CharacterMtl00_01"), StringId("MP_CharacterMtl00_03")};

using State = CEnemyMovement::State;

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

CEnemyMovement* enemy_movement_of(const CEntity& entity) { return dynamic_cast<CEnemyMovement*>(entity.way(Way::kEnemyMovement)); }

// One that is as likely at any distance.
CAttackPreset_Default preset_of(float abuse, float chance, uint32_t player_is) {
    CAttackPreset_Default its;
    its.set_defaults();
    its.m_least_pause = its.m_most_pause = 0, its.m_abuse_time = abuse, its.m_player_is = player_is;
    its.m_near = its.m_medium = its.m_far = its.m_abused_near = its.m_abused_medium = its.m_abused_far = chance;
    return its;
}
CAttackPreset_Default no_preset() {
    CAttackPreset_Default its;
    its.set_defaults();
    its.m_enabled = false;
    return its;
}

void take_in(Bounds3& box, const Vector3& at) {
    box.least = {std::min(box.least.x, at.x), std::min(box.least.y, at.y), std::min(box.least.z, at.z)};
    box.most = {std::max(box.most.x, at.x), std::max(box.most.y, at.y), std::max(box.most.z, at.z)};
}

void fill(CCharClassAttack& attack, const char* name, const char* action, CCharClassAttack::Flying flying, std::initializer_list<CAttackPreset_Default> stages) {
    attack.m_name = StringId(name), attack.m_action = StringId(action);
    attack.m_flying = flying;
    attack.m_on_screen_for = 0.03f;
    for (const CAttackPreset_Default& each : stages) attack.add_preset(std::make_unique<CAttackPreset_Default>(each));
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

void CCharClassRidleyAIComponent::add_attacks() {
    using enum CCharClassAttack::Flying;
    constexpr uint32_t kAnywhere = 0, kOnFloor = CAttackPreset_Default::kOnFloor;
    fill(m_tail_pricks, "TAILPRICKS", "attacktailpricks", kOnly, {preset_of(1, 1, kAnywhere), no_preset(), no_preset()});
    m_tail_pricks.m_least_distance = 550, m_tail_pricks.m_most_distance = 900;
    fill(m_tail_pricks_advanced, "TAILPRICKSADVANCED", "attacktailpricksadvanced", kOnly, {no_preset(), preset_of(1, 1, kAnywhere), preset_of(1, 0.5f, kAnywhere)});
    m_tail_pricks_advanced.m_least_distance = 550, m_tail_pricks_advanced.m_most_distance = 750;
    m_tail_pricks_advanced.m_shock_wave_radius = m_shock_wave_radius;
    fill(m_circular_tail, "CIRCULARTAIL", "attackcirculartail", kOnly, {preset_of(2, 1, kAnywhere), preset_of(2, 0.5f, kAnywhere), preset_of(2, 0.25f, kAnywhere)});
    m_circular_tail.m_after_begin = 2, m_circular_tail.m_most_distance = 1400;
    fill(m_tail_sweep, "TAILSWEEP", "attacktailsweepinit", kOnly, {no_preset(), preset_of(2, 0.5f, kAnywhere), preset_of(2, 0.25f, kAnywhere)});
    m_tail_sweep.m_least_distance = 600, m_tail_sweep.m_most_distance = 1800;
    m_tail_sweep.m_stops_from_wall = m_sweep_stops_from_wall, m_tail_sweep.m_goes_past = m_sweep_goes_past;
    fill(m_fire_balls_air, "FIREBALLSAIR", "attackfireballsair", kOnly, {preset_of(2, 1, kAnywhere), preset_of(2, 0.5f, kAnywhere), preset_of(2, 0.25f, kAnywhere)});
    m_fire_balls_air.m_balls = CCharClassRidleyFireBallsAttack::Balls::kFive, m_fire_balls_air.m_speed = m_fire_balls_air_speed;
    fill(m_landing, "LANDING", "attacklandinginit", kOnly, {no_preset(), preset_of(2, 1, kOnFloor), preset_of(2, 1, kOnFloor)});
    m_landing.m_on_screen = false;
    fill(m_take_off, "TAKEOFF", "attacktakeoff", kNot, {no_preset(), preset_of(2, 1, kAnywhere), preset_of(2, 1, kAnywhere)});
    m_take_off.m_on_screen = false;
    fill(m_grab, "GRAB", "attackgrabinit", kOnly, {no_preset(), no_preset(), preset_of(2, 0.5f, kAnywhere)});
    m_grab.m_least_distance = 600;
    m_grab.m_stops_from_wall = m_grab_stops_from_wall, m_grab.m_goes_past = m_grab_goes_past;
    fill(m_fire_ball_ground, "FIREBALLSGROUND", "attackfireballsground", kNot, {no_preset(), preset_of(2, 1, kAnywhere), preset_of(2, 1, kAnywhere)});
    m_fire_ball_ground.m_least_distance = 700;
    m_fire_ball_ground.m_most_up = -1.3f, m_fire_ball_ground.m_most_down = 0.3f, m_fire_ball_ground.m_head_turned = -0.8f;
    m_fire_ball_ground.m_balls = CCharClassRidleyFireBallsAttack::Balls::kOneBig, m_fire_ball_ground.m_speed = m_fire_balls_ground_speed;
    fill(m_swipe, "SWIPE", "attackswipe1", kNot, {no_preset(), preset_of(2, 1, kAnywhere), preset_of(2, 1, kAnywhere)});
    m_swipe.m_least_distance = -1, m_swipe.m_most_distance = 800;
    fill(m_fire_sweep, "FIRESWEEP", "attackfiresweepside", kOnly, {no_preset(), no_preset(), preset_of(2, 1, kAnywhere)});
    fill(m_mega_swipe, "MEGASWIPE", "attackmegaswipe", kNot, {no_preset(), no_preset(), preset_of(2, 1, kAnywhere)});
    m_mega_swipe.m_least_distance = -1, m_mega_swipe.m_most_distance = 900;
    fill(m_stomp, "STOMP", "attackstompinit", kOnly, {preset_of(1, 1, kOnFloor), preset_of(1, 0.5f, kOnFloor), preset_of(1, 0.25f, kOnFloor)});
    m_stomp.m_on_screen = false, m_stomp.m_after_begin = 2;
}

float CCharClassRidleyAIComponent::preset_from(int32_t preset) const { return preset == 1 ? m_stage_2_from : preset == 2 ? m_stage_3_from : 0.0f; }

Bounds3 CCharClassRidleyAIComponent::fight_box(const CEntity& own) const {
    Bounds3 box = CCharClassBossAIComponent::fight_box(own);
    const Vector3 at = own.place.place();
    if (flies(own)) take_in(box, {at.x, canonical(at.y - canonical(m_flies_at + 50.0f)), at.z});
    const auto* const attacks = dynamic_cast<const CAIAttackComponent*>(own.way(Way::kAIAttack));
    if (attacks && attacks->m_attack && attacks->m_attack->m_its == &m_fire_sweep) take_in(box, {at.x, canonical(at.y + 600.0f), at.z});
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

void CRidleyAIComponent::take_settings(CCharClassComponent* its, bool its_own) {
    CBossAIComponent::take_settings(its, its_own);
    const auto* const own = dynamic_cast<const CCharClassRidleyAIComponent*>(its);
    const auto add = [this](CAttack& attack, const CCharClassAttack* of) { m_attacks.append(&attack), attack.take_settings(of); };
    add(m_grab, own ? &own->m_grab : nullptr);
    add(m_fire_balls_air, own ? &own->m_fire_balls_air : nullptr);
    add(m_tail_pricks, own ? &own->m_tail_pricks : nullptr);
    add(m_tail_pricks_advanced, own ? &own->m_tail_pricks_advanced : nullptr);
    add(m_circular_tail, own ? &own->m_circular_tail : nullptr);
    add(m_tail_sweep, own ? &own->m_tail_sweep : nullptr);
    add(m_fire_ball_ground, own ? &own->m_fire_ball_ground : nullptr);
    add(m_swipe, own ? &own->m_swipe : nullptr);
    add(m_fire_sweep, own ? &own->m_fire_sweep : nullptr);
    add(m_mega_swipe, own ? &own->m_mega_swipe : nullptr);
    add(m_stomp, own ? &own->m_stomp : nullptr);
    add(m_landing, own ? &own->m_landing : nullptr);
    add(m_take_off, own ? &own->m_take_off : nullptr);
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
    m_moves_so_for = 0, m_is_to_for = -1.0f, m_forced_up = false;
    m_target_low_for = m_target_high_for = m_target_stands_for = m_not_down_for = 0;
    m_was_drained[0] = m_was_drained[1] = false;
    m_has_grabbed = m_has_swept_fire = m_has_swept = m_stage_was_seen = false, m_shown_for = -1.0f;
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
    constexpr float kSlowFor = 0.85f, kShown = kSlowFor + 1.0f;   // seconds, in 0x00421240 and 0x00421C44
    CBossAIComponent::step(delta);
    step_target(delta);
    step_ways(delta);
    if (m_shown_for >= 0) {
        const float before = m_shown_for;
        m_shown_for = canonical(before + canonical(canonical(delta / g_time_speed) / game_speed()));
        if (before <= kSlowFor && m_shown_for > kSlowFor) g_game->ease_speed(1.0f, 0);
        if (m_shown_for >= kShown) m_shown_for = -1.0f, m_stage_was_seen = true;
    }
    if (std::exchange(m_stage_was_seen, false)) begin_stage();
    step_looks(delta);
    step_abuse();
}

void CRidleyAIComponent::step_target(float delta) {
    constexpr float kStands = 0.1f;
    const CEntity* const target = target_of(*entity);
    if (target && entity->way(Way::kAnimation) && canonical(target->place.place().y - m_room.least.y) < settings().m_high_from) m_target_high_for = 0, m_target_low_for = canonical(m_target_low_for + delta);
    else m_target_low_for = 0, m_target_high_for = canonical(m_target_high_for + delta);
    const CMovementComponent* const its = target ? movement_of(*target) : nullptr;
    const bool stands = !its || (canonical(its->real_speed_length - kStands) <= 0 && 0 <= canonical(its->real_speed_length + kStands));
    m_target_stands_for = stands ? canonical(m_target_stands_for + delta) : 0.0f;
    m_not_down_for = can_come_down(0) ? 0.0f : canonical(m_not_down_for + delta);
}

bool CRidleyAIComponent::can_come_down(float seconds) const {
    constexpr float kHigher = 25.0f;
    return flies(*entity) && target_of(*entity) && entity->way(Way::kAnimation) && (seconds < m_target_low_for || action_has(*entity, "Ridley Lock To Ground")) &&
           canonical(entity->place.place().y - m_room.least.y) <= canonical(settings().m_flies_at + kHigher);
}

float CRidleyAIComponent::seconds_for(State way) const {
    const CCharClassRidleyAIComponent& its = settings();
    const auto between = [](float least, float most) { return canonical(least + canonical(drawn() * canonical(most - least))); };
    if (m_preset != 1 && m_preset != 2) return -1.0f;
    if (way == State::kFlying) return m_preset == 1 ? between(its.m_least_flies_2, its.m_most_flies_2) : between(its.m_least_flies_3, its.m_most_flies_3);
    if (way == State::kWalking) return m_preset == 1 ? between(its.m_least_walks_2, its.m_most_walks_2) : between(its.m_least_walks_3, its.m_most_walks_3);
    return -1.0f;
}

// By the life that he has left, where the settings' name means a share of the most that he can have: so with theirs it is never due.
bool CRidleyAIComponent::sweep_is_due(int32_t preset) const {
    const CEntity* const target = target_of(*entity);
    const CLifeComponent* const life = life_of(*entity);
    if (m_has_swept || preset != 1 || !life || !target || !(target->place.place().x < entity->place.place().x) || settings().m_presets <= 2) return false;
    return canonical(settings().m_sweep_forced_from + canonical(life->life() * settings().preset_from(2))) >= life->life();
}

void CRidleyAIComponent::step_ways(float delta) {
    const CCharClassRidleyAIComponent& its = settings();
    const CEnemyMovement* const moves = enemy_movement_of(*entity);
    if (m_is_to_for < 0 || !moves) return;
    if (m_forced_up) {
        if (!(m_target_low_for > 0)) return;
        m_forced_up = false, m_wants = State::kWalking;
        if (its.m_walks_after_forced > canonical(m_is_to_for - m_moves_so_for)) m_moves_so_for = canonical(m_is_to_for - its.m_walks_after_forced);
    } else if (m_wants == State::kWalking && its.m_forced_after <= m_target_high_for) {
        m_forced_up = true, m_wants = State::kFlying;
        return;
    }
    if (m_wants != moves->state) return;
    m_moves_so_for = canonical(m_moves_so_for + delta);
    if (m_moves_so_for < m_is_to_for) {
        if (canonical(m_is_to_for * 0.5f) <= m_moves_so_for && moves->state == State::kWalking && sweep_is_due(m_preset)) m_wants = State::kFlying;
        return;
    }
    const auto* const attacks = dynamic_cast<const CAIAttackComponent*>(entity->way(Way::kAIAttack));
    if (attacks && attacks->m_attacks) return;
    if (moves->state == State::kFlying) m_wants = State::kWalking;
    else if (moves->state == State::kWalking) m_wants = State::kFlying;
    m_is_to_for = seconds_for(m_wants), m_moves_so_for = 0;
}

void CRidleyAIComponent::step_abuse() {
    constexpr int32_t kTurns = 3;
    constexpr float kBeside = 300.0f, kUnder = 200.0f;
    const CEntity* const target = target_of(*entity);
    auto* const attacks = dynamic_cast<CAIAttackComponent*>(entity->way(Way::kAIAttack));
    if (!target || !attacks || attacks->m_attacks || !entity->way(Way::kAnimation) || action_has(*entity, "Ignore Attack") || action_has(*entity, "Turn") || m810 < kTurns) return;
    const Vector3 at = entity->place.place(), there = target->place.place();
    const bool in_air = flies(*entity);
    if (plane::whole(std::fabs(canonical(at.x - there.x))) >= plane::whole(kBeside) || (in_air && plane::whole(canonical(at.y - there.y)) <= plane::whole(kUnder))) return;
    AttackTurns::give_up(*entity);
    CAttack* const forced = in_air ? static_cast<CAttack*>(&m_stomp) : &m_take_off;
    attacks->begin(-1.0f, forced, kOnlyAfter, StringId(""), 0);
    m810 = 0;
}

void CRidleyAIComponent::order_attacks(AttackAsked& asked, int32_t preset, bool) const {
    List<CAttack*>& may = asked.m_may;
    const auto goes_first = [&may](const auto& which) {
        CAttack** const first = may.size() > 1 ? std::find_if(may.begin(), may.end(), which) : may.end();
        if (first == may.end()) return;
        CAttack* const only = *first;
        may.clear();
        may.append(only);
    };
    if (preset == 1 || preset == 2) goes_first([this](const CAttack* each) { return each == &m_landing || each == &m_take_off; });
    if (preset == 1 && !m_has_grabbed) goes_first([this](const CAttack* each) { return each == &m_grab; });   // his settings give him none then
    if (preset == 2 && !m_has_swept_fire) goes_first([this](const CAttack* each) { return each == &m_fire_sweep; });
    const CAttack* const last = asked.m_done && !asked.m_done->empty() ? asked.m_done->end()[-1].m_attack : nullptr;
    if (last != &m_tail_sweep && sweep_is_due(preset)) goes_first([this](const CAttack* each) { return each == &m_tail_sweep; });
    order_varied(asked, preset, 1, 4);
}

void CRidleyAIComponent::attack_begun(const CAttack& attack) {
    constexpr float kNear = 1000.0f;                 // where the settings' m_sweep_forced_from is meant
    CBossAIComponent::attack_begun(attack);
    const CLifeComponent* const life = life_of(*entity);
    if (m_has_swept || m_preset != 1 || &attack != &m_tail_sweep || !life || !(entity->place.angles().y < 0) || settings().m_presets <= 2) return;
    if (canonical(canonical(life->life() * settings().preset_from(2)) + kNear) >= life->life()) m_has_swept = true;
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
    if (m_preset == 2 && entity->way(Way::kAnimation) && !action_has(*entity, "Ridley Ignore Drained") && next_drain() != Drain::kNone) {
        start_action(*entity, action_has(*entity, "Flying") ? "airdrainedinit" : "drainedinit", kOnlyAfter);
        const CEntity* const her = game_entities().m_player.get();
        if (CLifeComponent* const life = her ? life_of(*her) : nullptr) life->m_only_reacts = true;
    }
    if (m_cries_again_in != 0) return;
    const CCharClassRidleyAIComponent& its = settings();
    sound_of(*entity, drawn() < 0.5f ? its.m_hurt_sound_1 : its.m_hurt_sound_2, {.volume = 1, .near = 400, .far = 3000, .pitch = 1.1f});
    m_cries_again_in = canonical(its.m_least_between_sounds + canonical(drawn() * canonical(its.m_most_between_sounds - its.m_least_between_sounds)));
}

CRidleyAIComponent::Drain CRidleyAIComponent::next_drain() const {
    const CLifeComponent* const life = life_of(*entity);
    if (!life || !entity->way(Way::kAnimation) || m_preset < 0 || m_preset >= settings().m_presets) return Drain::kNone;
    const float all = canonical(life->most() * settings().preset_from(m_preset)), left = life->life();
    if (!m_was_drained[0] && left < canonical(settings().m_drained_first * all)) return Drain::kFirst;
    return !m_was_drained[1] && left < canonical(settings().m_drained_second * all) ? Drain::kSecond : Drain::kNone;
}

void CRidleyAIComponent::drain() {
    const Drain which = next_drain();
    if (which == Drain::kNone) return;
    m_was_drained[which == Drain::kSecond] = true;
    const CEntity* const target = target_of(*entity);
    if (!target) return;
    const bool is_right = target->place.place().x <= entity->place.place().x;
    if (which == Drain::kFirst) script::call(is_right ? "CurrentScenario.LaunchRidleyDrainedARight" : "CurrentScenario.LaunchRidleyDrainedALeft");
    else script::call(is_right ? "CurrentScenario.LaunchRidleyDrainedBRight" : "CurrentScenario.LaunchRidleyDrainedBLeft");
}

void CRidleyAIComponent::hold_begins() { script::call("CurrentScenario.SetLowModelsVisibility", {false}); }

void CRidleyAIComponent::hold_ends() {
    script::call("CurrentScenario.SetLowModelsVisibility", {true});
    stand_here();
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
    if (kind == 2) m_shown_for = 0, g_game->ease_speed(0.2f, 0);   // 0x004212AC
    if (kind == 6) {                                 // he beats her against the wall
        const CEntity* const target = target_of(*entity);
        CLifeComponent* const life = target ? life_of(*target) : nullptr;
        Hit hit;
        hit.m_damage = CTunableCharClassAttackComponent::s_tunable.ridley_grab, hit.m_damage_name = StringId("fDamageRidleyGrab");
        hit.m_by = entity, hit.m_whatever = true;
        if (life) life->hit(hit);
    }
    if (kind == 8) stomp_at_end();
    if (kind == 11 && arguments) follow_up(*arguments);
    if (kind == 83 && arguments) shoot_after(*arguments);
    if (kind == 94) go_over_to(State::kWalking), drain();
    if (kind == 174) {
        static const StringId kEffects[] = {StringId("tailtrail"), StringId("blocking"), StringId("meleetrail"), StringId("initfireballs"), StringId("firesweepinit"), StringId("tailprick"), StringId("rupture"), StringId("whip")};
        auto* const effects = dynamic_cast<CFXComponent*>(entity->way(Way::kFX));
        for (const StringId& each : kEffects)
            if (effects) effects->enable(each, false, false);
    }
    if (kind == 181) go_over_to(State::kFlying);
    if (kind != 157) return;                         // his turn is over: he looks straight to his side
    entity->place.take_angles({0, entity->place.angles().y > 0 ? kSide : -kSide, 0});
    entity->was_turned = true;
}

void CRidleyAIComponent::follow_up(NamedValues& arguments) {
    static const StringId kAction("Action"), kFast("Action Fast"), kFrame("Frame");
    constexpr float kAbove = 400.0f;
    String action, fast;
    int32_t frame = -1;
    arguments.get(kAction.hash(), &action);
    arguments.get(kFast.hash(), &fast);
    arguments.get(kFrame.hash(), &frame);
    if (!*action.c_str() || !may_follow(arguments)) return;
    const CEntity* const target = target_of(*entity);
    const auto* const samus = target ? dynamic_cast<const CSamusMovement*>(target->way(Way::kSamusMovement)) : nullptr;
    if (samus && samus->in_air && plane::whole(kAbove) < plane::whole(canonical(target->place.place().y - entity->place.place().y))) return;
    if (samus && in_space_jump(*target)) return;
    const CLifeComponent* const life = target ? life_of(*target) : nullptr;   // FIX (A): without a target the original reads through null
    const bool is_fast = *fast.c_str() && life && !life->cannot_be_hurt();
    if (auto* const attacks = dynamic_cast<CAIAttackComponent*>(entity->way(Way::kAIAttack))) attacks->start_attack(-1.0f, StringId((is_fast ? fast : action).c_str()), kOnlyAfter, true, frame);
}

void CRidleyAIComponent::shoot_after(NamedValues& arguments) {
    static const StringId kAction("Action"), kChance("Probability"), kLeast("Check Player Min Distance"), kLeastToEnd("Check NavPath Min Distance"), kBlend("Blend Time");
    const CEntity* const target = target_of(*entity);
    auto* const attacks = dynamic_cast<CAIAttackComponent*>(entity->way(Way::kAIAttack));
    if (!target || !attacks) return;
    String action;
    float chance = 0, least = 0, least_to_end = 0, blend = -1.0f;
    arguments.get(kAction.hash(), &action);
    arguments.get(kChance.hash(), &chance);
    arguments.get(kLeast.hash(), &least);
    arguments.get(kLeastToEnd.hash(), &least_to_end);
    arguments.get(kBlend.hash(), &blend);
    if (!(chance > drawn())) return;
    const CMovementComponent* const moves = movement_of(*entity);
    if (!moves) return;                              // FIX (A): the original reads through null
    const float here = entity->place.place().x, there = target->place.place().x, looks = moves->look.x, turned = entity->place.angles().y;
    if (!(looks > 0 && turned > 0 && there > here) && !(looks < 0 && turned < 0 && there < here)) return;
    if (least > 0 && !(std::fabs(canonical(there - here)) > least)) return;
    if (least_to_end > 0 && !(std::fabs(canonical((turned > 0 ? m_room.most.x : m_room.least.x) - here)) > least_to_end)) return;
    attacks->end_attack();
    const CEnemyMovement* const walks = enemy_movement_of(*entity);
    attacks->begin(blend, walks && walks->state == State::kWalking ? &m_fire_ball_ground : &m_fire_balls_air, kOnlyAfter, StringId(action.c_str()), -1);
}

void CRidleyAIComponent::stomp_at_end() {
    constexpr float kRoom = 25.0f;
    const auto* const moves = dynamic_cast<const CCharacterMovement*>(entity->way(Way::kEnemyMovement));
    auto* const attacks = dynamic_cast<CAIAttackComponent*>(entity->way(Way::kAIAttack));
    if (!target_of(*entity) || !moves || !attacks) return;
    const float behind = entity->place.angles().y > 0 ? m_room.least.x : m_room.most.x;
    if (canonical(moves->half_side() + kRoom) < std::fabs(canonical(behind - entity->place.place().x))) return;
    attacks->end_attack();
    attacks->begin(-1.0f, &m_stomp, kOnlyAfter, StringId(""), 0);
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
    if (!entity->way(Way::kAnimation) || action_has(*entity, "Ridley Stage Cutscene Raw")) {
        begin_stage();
    } else {
        const bool in_air = action_has(*entity, "Ridley Tweak Preset Change Flying") || (!action_has(*entity, "Ridley Tweak Preset Change Ground") && action_has(*entity, "Flying"));
        start_action(*entity, in_air ? "airpresetchange" : "presetchange", kOnlyAfter);
        const CEntity* const target = target_of(*entity);
        if (auto* const input = target ? dynamic_cast<CInputComponent*>(target->way(Way::kInput)) : nullptr) input->ignore_all(true, false);
        if (auto* const gun = target ? dynamic_cast<CGunComponent*>(target->way(Way::kGun)) : nullptr) gun->end_charge(false);
    }
    const CEntity* const her = game_entities().m_player.get();
    if (CLifeComponent* const life = her ? life_of(*her) : nullptr) life->m_only_reacts = true;
}

void CRidleyAIComponent::go_over_to(State way) {
    CEnemyMovement* const moves = enemy_movement_of(*entity);
    if (!moves) return;
    m_forced_up = false;
    m_is_to_for = seconds_for(way);
    m_wants = way;
    moves->go_over_to(way);
    moves->use_collider(way == State::kFlying ? m_flying : m_usual);
}

void CRidleyAIComponent::begin_stage() {
    const CLifeComponent* const life = life_of(*entity);
    if (!(life && life->is_dead()) && (m_preset == 1 || m_preset == 2)) {
        go_over_to(State::kWalking);
        constexpr const char* kTells = "CurrentScenario.OnRidleyPresetChange";
        if (lua_State* const L = lua::g_state; L && script::find_function(L, kTells)) {
            script::push_object(L, *entity);
            script::push_values(L, {m_preset});
            script::call_pushed(L, 2, kTells);
            if (CEntity* const wave = m_prick_wave.get()) game_entities().delete_later(*wave);   // 0x001D71EC
        }
    }
    const CEntity* const target = target_of(*entity);
    if (auto* const input = target ? dynamic_cast<CInputComponent*>(target->way(Way::kInput)) : nullptr) input->ignore_all(false, false);
}

void CRidleyAIComponent::ignored_changed() {
    if (!m_ignored) stand_here();
}

void CRidleyAIComponent::stand_here() {
    CAINavigationComponent* const navigation = navigation_of(*entity);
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

void CRidleyAIComponent::color_as_own(const CEntity& other) const {
    DrawnModel* const drawn = model_of(other);
    for (int i = 0; drawn && i < 2; ++i) drawn->set_mix_color(kShowsLoss[i], 0, m_colors[i]);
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
    if (auto* const grab = dynamic_cast<CRidleyGrabAttack*>(m_attack)) {
        static const StringId kClaws[] = {StringId("grab"), StringId("grabloop"), StringId("grabend")};
        auto* const colliders = dynamic_cast<CCollisionComponent*>(entity->way(Way::kCollision));
        for (const StringId& each : kClaws) {
            const Collider* const claws = colliders ? colliders->find_kind(each) : nullptr;
            if (!claws || claws->m_layers != kDamage) continue;
            grab->touched_her();
            return HitResult::kCannotBeHurt;
        }
    }
    if (action_has(*entity, "Ridley Tail Attack")) hit.m_turns_to = Vector3{0, entity->place.angles().y > 0 ? -kSide : kSide, 0};
    hit.m_kinds |= kAntiScrewAttack;
    return CAIAttackComponent::hurt(who, hit, theirs);
}

}  // namespace msr::game
