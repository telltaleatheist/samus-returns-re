#include "game/tunables/metroid_tunables.h"
#include "game/world/boss_ai.h"

#include <algorithm>
#include <cstring>
#include <string>

#include "crt/arm_float.h"
#include "crt/random.h"
#include "game/camera/animated_camera.h"
#include "game/camera/boss_camera.h"
#include "game/camera/camera_component.h"
#include "game/collision/plane.h"
#include "game/combat/damage_source.h"
#include "game/engine/game_object.h"
#include "game/engine/game_steps.h"
#include "game/menus/metroid_radar.h"
#include "game/minimap/minimap.h"
#include "game/reflection/declare.h"
#include "game/script/script_host.h"
#include "game/sound/game_music.h"
#include "game/world/action_asked.h"
#include "game/world/action_tags.h"
#include "game/world/audio_component.h"
#include "game/world/ball_movement.h"
#include "game/world/boss_checkpoints.h"
#include "game/world/component.h"
#include "game/world/dna_taking.h"
#include "game/world/door_life.h"
#include "game/world/entity.h"
#include "game/world/entity_lists.h"
#include "game/world/gun_component.h"
#include "game/world/husks.h"
#include "game/world/input_component.h"
#include "game/world/level_loading.h"
#include "game/world/level_music.h"
#include "game/world/samus_movement.h"
#include "game/world/scenario.h"
#include "game/world/spawn_point.h"

namespace msr::game {

using crt::canonical;

constinit CClass CCharClassBossAIComponent::s_class = an_abstract_class<CCharClassBossAIComponent, CCharClassBehaviorTreeAIComponent>("CCharClassBossAIComponent");
constinit CClass CBossAIComponent::s_class = a_class<CBossAIComponent, CBehaviorTreeAIComponent>("CBossAIComponent");
constinit CClass CBossLifeComponent::s_class = a_class<CBossLifeComponent, CEnemyLifeComponent>("CBossLifeComponent");

void CCharClassBossAIComponent::declare(Declare<CCharClassBossAIComponent>& d) {
    using C = CCharClassBossAIComponent;
    d.property<&C::m_camera_in_view>("m_bUseIsInFrustumForBossCamera", true);
    d.property<&C::m_missiles>("m_fMissilesInDeath", 15.0f);
    d.property<&C::m_super_missiles>("m_fSuperMissilesInDeath", 0.0f);
    d.property<&C::m_power_bombs>("m_fPowerBombsInDeath", 0.0f);
    d.property<&C::m_special_energy>("m_fSpecialEnergyInDeath", 50.0f);
    d.property<&C::m_energy>("m_fLifeInDeath", 0.0f);
    d.property<&C::m_camera_from>("m_iDeathCameraInitFrame", 0);
    d.property<&C::m_camera_comes_for>("m_fDeathCameraInterpolationEnterTime", 1.0f);
    d.property<&C::m_camera_goes_for>("m_fDeathCameraInterpolationExitTime", 1.0f);
    d.property<&C::m_gets_angry>("m_bUseAngry", false);
    d.field<&C::m_leaves_turns_itself>("m_bManuallyRemoveFromTeamManager", false);
    d.property<&C::m_shows_life>("m_bWantsLifeFeedback", false);
    d.property<&C::m_recovers>("m_fRecoverLifeSpeed", -1.0f);
    d.property<&C::m_death_stops_input>("m_bRemovePlayerInputOnDeath", true);
    d.property<&C::m_death_guards_player>("m_bSetPlayerInvulnerableWithReactionOnDeath", true);
    d.field<&C::m_missile_sound_chance>("m_fMissileDamageSoundProbability", 0.0f);
    d.field<&C::m_missile_sound_pause>("m_fMissileDamageSoundMinTimeBetween", 1.0f);
    d.field<&C::m_missile_sound_1>("m_sMissileDamageSound01", "");
    d.field<&C::m_missile_sound_2>("m_sMissileDamageSound02", "");
}

void CCharClassBossAIComponent::set_defaults() {
    CCharClassBehaviorTreeAIComponent::set_defaults();
    m_dies_of_spider_boost = false;
}

void CCharClassBossAIComponent::after_reading() {
    CCharClassBehaviorTreeAIComponent::after_reading();
    name_death_cameras();
    m_sleeps_out_of_view = false;
}

Bounds3 CCharClassBossAIComponent::fight_box(const CEntity& own) const {
    constexpr float kAround = 100.0f;
    const auto& rows = own.place.m_matrix.rows;
    const Vector3 at{rows[0][3], canonical(own.mD8 + rows[1][3]), rows[2][3]};
    const auto least = [](float x, float size) { return std::min(x, canonical(canonical(x - size * 0.5f) - kAround)); };
    const auto most = [](float x, float size) { return std::max(x, canonical(canonical(x + size * 0.5f) + kAround)); };
    return {{least(at.x, own.mCC.x), least(at.y, own.mCC.y), least(at.z, own.mCC.z)}, {most(at.x, own.mCC.x), most(at.y, own.mCC.y), most(at.z, own.mCC.z)}};
}

float metroid_factor(const MetroidFactors& all, uint32_t kinds, MetroidPart part) {
    const auto of = [&](float MetroidFactors::* core, float MetroidFactors::* head, float MetroidFactors::* held) { return all.*(part == MetroidPart::kHeld ? held : part == MetroidPart::kMouth ? head : core); };
    using F = MetroidFactors;
    const bool usual = g_time_speed == 1.0f;
    if (kinds & kWeaponBoost) {
        if (kinds & kPlasmaBeam) return usual ? of(&F::core_plasma_beam_boost, &F::mouth_plasma_beam_boost, &F::grab_plasma_beam_boost) : of(&F::core_plasma_beam_boost_phase, &F::mouth_plasma_beam_boost_phase, &F::grab_plasma_beam_boost_phase);
        if (kinds & kSpazerBeam) return usual ? of(&F::core_spazer_beam_boost, &F::mouth_spazer_beam_boost, &F::grab_spazer_beam_boost) : of(&F::core_spazer_beam_boost_phase, &F::mouth_spazer_beam_boost_phase, &F::grab_spazer_beam_boost_phase);
        if (kinds & kWaveBeam) return usual ? of(&F::core_wave_beam_boost, &F::mouth_wave_beam_boost, &F::grab_wave_beam_boost) : of(&F::core_wave_beam_boost_phase, &F::mouth_wave_beam_boost_phase, &F::grab_wave_beam_boost_phase);
        return 1.0f;
    }
    if (kinds & kIceBeam) return kinds & kChargeBeam ? of(&F::core_charged_ice_beam, &F::mouth_charged_ice_beam, &F::grab_charged_ice_beam) : of(&F::core_ice_beam, &F::mouth_ice_beam, &F::grab_ice_beam);
    if (kinds & kSuperMissile) return of(&F::core_super_missile, &F::mouth_super_missile, &F::grab_super_missile);
    return kinds & kMissile ? of(&F::core_missile, &F::mouth_missile, &F::grab_missile) : 1.0f;
}

bool spins_for_long(const CEntity& her) {
    const auto* const samus = dynamic_cast<const CSamusMovement*>(her.way(Way::kSamusMovement));
    return samus && samus->in_air && samus->space_jumps > 0 && action_has(her, "Spin Jump") && plane::whole(samus->spin_seconds) > plane::whole(1.0f);
}

bool clings_above(const CEntity& her) {
    const auto* const ball = dynamic_cast<const CMorphBallMovement*>(her.way(Way::kMorphBallMovement));
    return ball && ball->moves_as == BallWay::kHolds && plane::whole(ball->spider_seconds) > plane::whole(2.0f) && ball->kept_touch.m_collider && 0 <= ball->kept_touch.m_contact.m_toward.y;
}

void CBossAIComponent::declare(Declare<CBossAIComponent>& d) {
    using C = CBossAIComponent;
    d.field<&C::m_left_landmark>("m_sArenaLeftLandmark", "");
    d.field<&C::m_right_landmark>("m_sArenaRightLandmark", "");
    d.field<&C::m_arena_margin>("m_fArenaLimitDist", 0.0f);
    d.function<&C::add_camera>("AddBossCamera");
    d.told<&C::set_camera>("SetBossCamera", "");
    d.function<&C::add_floor>("AddBossCameraFloorLandmark");
    d.function<&C::add_ceiling>("AddBossCameraCeilingLandmark");
    d.function<&C::add_door>("AddBossDoor");
    d.function<&C::add_door_until_death>("AddBossDoorUnlockedOnDeath");
}

namespace {

CDoorLifeComponent* door_of(const EntityHandle& door) { return door.get() ? dynamic_cast<CDoorLifeComponent*>(life_of(*door.get())) : nullptr; }

const StringId& life_section() {   // *0x007087D8
    static const StringId kName("LIFE");
    return kName;
}

bool has_fight_camera() {
    const CCameraComponent* const camera = game_camera(game_entities());
    return camera && dynamic_cast<const CBossCameraCtrl*>(camera->first());
}

void leave_fight_camera() {
    if (has_fight_camera()) script::call("Scenario.ActivateDefaultCamera", {false});
}

}  // namespace

void CBossAIComponent::add_camera(const char* name) { m_camera = String(name); }
void CBossAIComponent::add_floor(const char* name) { m_floor = point_of_level(name); }
void CBossAIComponent::add_ceiling(const char* name) { m_ceiling = point_of_level(name); }
void CBossAIComponent::add_door(const char* name) { keep_door(name, false); }
void CBossAIComponent::add_door_until_death(const char* name) { keep_door(name, true); }

void CBossAIComponent::renew() {
    CBehaviorTreeAIComponent::renew();
    m_is_inside = m_fights = false;
    m_inside_for = m_outside_for = m_fights_for = m_since_attack = 0;
    m_target_inside = m_waits_for_door = false;
    m_angry_at = -1;
    m_target_inside_for = m_target_inside_ever = m_target_outside_for = 0;
    m_doors.clear();
    colors_begin_again();
}

void CBossAIComponent::begin_play() {
    CBehaviorTreeAIComponent::begin_play();
    if (const LevelPoint* const left = *m_left_landmark.c_str() ? landmark(m_left_landmark) : nullptr) m_arena_left = left->at;
    if (const LevelPoint* const right = *m_right_landmark.c_str() ? landmark(m_right_landmark) : nullptr) m_arena_right = right->at;
    find_names();
}

bool CBossAIComponent::target_in_arena() const {
    const CEntity* const target = target_of(*entity);
    if (!target) return false;
    const float there = target->place.place().x;
    return !(m_arena_right && there > m_arena_right->x) && !(m_arena_left && m_arena_left->x > there);
}

bool CBossAIComponent::is_at_end() const {
    const CEntity* const target = target_of(*entity);
    if (!target) return false;
    const float at = entity->place.place().x;
    const std::optional<Vector3>& end = target->place.place().x > at ? m_arena_right : m_arena_left;
    return end && m_arena_margin > std::fabs(canonical(at - end->x));
}

// By the group of the point that made it, or empty without one.
void CBossAIComponent::find_names() {
    const CSpawnPointComponent* const point = point_of(*entity);
    const bool any = point && point->spawn_group();
    const auto name = [&](const char* what) { return StringId(any ? (std::string(point->group()) + what).c_str() : ""); };
    m_found = name("_Found");
    m_life_name = name("_Life");
    m_time_name = name("_Time");
}

std::optional<float> CBossAIComponent::camera_floor() const { return m_floor ? std::optional(m_floor->at.y) : std::nullopt; }

void CBossAIComponent::attack_ended(const CAttack* attack) {
    CBehaviorTreeAIComponent::attack_ended(attack);
    m_since_attack = 0;
}

HitResult CBossAIComponent::met_hit(Hit& hit) {
    if (!m_fights) hit.m_damage = 0;
    return CBehaviorTreeAIComponent::met_hit(hit);
}

void CBossAIComponent::step(float delta) {
    m_since_attack = canonical(m_since_attack + delta);
    m_fights_for = m_fights ? canonical(m_fights_for + delta) : 0.0f;
    step_colors(delta, true);
    still_get_angry();
    m_is_inside = is_inside_spawn_shape(*entity, false);
    float &now = m_is_inside ? m_inside_for : m_outside_for, &other = m_is_inside ? m_outside_for : m_inside_for;
    now = canonical(now + delta);
    other = 0;
    look_for_player(delta);
    ask_for_fight(m_target_inside, false);
    m_at_end_for = is_at_end() ? canonical(m_at_end_for + delta) : 0.0f;
    if (m_cry_pause > 0) m_cry_pause = std::max(canonical(m_cry_pause - delta), 0.0f);
    if (m_cries_in > 0) {
        m_cries_in = canonical(m_cries_in - delta);
        if (!(m_cries_in > 0)) cry();
    }
    CBehaviorTreeAIComponent::step(delta);
    step_flash(delta);
}

void CBossAIComponent::cry() {
    constexpr float kShare = 0x1.0002p-15f;          // 1 / 32767
    const auto drawn = [] { return canonical(static_cast<float>(crt::random() & 0x7FFF) * kShare); };
    m_cries_in = 0;
    if (drawn() > settings().m_missile_sound_chance) return;
    m_cry_pause = settings().m_missile_sound_pause;
    sound_of(*entity, drawn() < 0.5f ? settings().m_missile_sound_1 : settings().m_missile_sound_2, {.volume = 1, .near = 400, .far = 3000, .pitch = 1.1f});
}

void CBossAIComponent::was_hurt(const Hit& hit) {
    CBehaviorTreeAIComponent::was_hurt(hit);
    still_get_angry();
    if (m_cry_pause < 0 || !(hit.m_kinds & (kMissile | kSuperMissile)) || !entity->way(Way::kAnimation) || plays_action(*entity, "stagger")) return;
    if (settings().m_missile_sound_chance > 0 && !settings().m_missile_sound_1.empty() && !settings().m_missile_sound_2.empty()) m_cries_in = 0.1f;
}

void CBossAIComponent::preset_changed() {
    if (m_preset > 0 && settings().m_gets_angry) m_angry_at = get_angry(-1.0f, m_preset) ? -1 : m_preset;
}

void CBossAIComponent::still_get_angry() {
    if (settings().m_gets_angry && m_angry_at > 0 && get_angry(0.15f, m_angry_at)) m_angry_at = -1;
}

bool CBossAIComponent::get_angry(float seconds, int32_t stage) {
    if (!settings().m_gets_angry || !may_get_angry() || !entity->way(Way::kAnimation)) return false;
    StringId action;
    const ActionCall::Span* const says = action_tag(*entity, "Tweak Angry Action");
    if (!says) action = angry_action();
    else if (says->arguments) names_action(*says->arguments, &action);
    if (!start_action(*entity, ActionAsked{.name = action, .seconds = seconds})) {
        m_angry_at = stage;
        return false;
    }
    got_angry();
    return true;
}

float CBossAIComponent::life_gone() const {
    const CLifeComponent* const life = life_of(*entity);
    return life ? canonical(1.0f - canonical(life->life() / life->most())) : 1.0f;
}

void CBossAIComponent::set_camera(MemoryStream& given) {
    uint8_t at_once = 0;
    given.read(&at_once, 1);
    ask_for_fight(true, at_once != 0);
}

void CBossAIComponent::keep_door(const char* name, bool until_death) {
    CEntity* const door = game_entities().find(StringId(name), EntityLists::kAsScripts);
    if (!door || !dynamic_cast<const CDoorLifeComponent*>(life_of(*door))) return;
    for (const Door& each : m_doors)
        if (each.m_door.get() == door) return;
    m_doors.append({EntityHandle(door), until_death});
}

void CBossAIComponent::lock_doors(bool at_once) {
    for (const Door& each : m_doors)
        if (CDoorLifeComponent* const door = door_of(each.m_door)) door->lock(at_once);
}

void CBossAIComponent::unlock_doors() {
    const bool dead = is_dead(entity);
    for (const Door& each : m_doors)
        if (CDoorLifeComponent* const door = door_of(each.m_door); door && (dead || !each.m_until_death)) door->unlock();
}

// She takes DNA from another one: then this one's music and what it recovers wait. In 0x002E8EAC
static bool she_takes_dna() {
    const CEntity* const she = game_entities().m_player.get();
    const CADNScannerUserComponent* const takes = she ? dna_taking_of(*she) : nullptr;
    return takes && takes->m_state != CADNScannerUserComponent::State::kIdle;
}

void CBossAIComponent::look_for_player(float delta) {
    const CEntity* const target = target_of(*entity);
    m_target_inside = target && is_inside_spawn_shape(*target, false) && is_inside_spawn_shape(*entity, false);
    const float before = m_target_inside_for;
    if (m_target_inside) {
        m_target_outside_for = 0;
        m_target_inside_ever = canonical(m_target_inside_ever + delta);
        m_target_inside_for = canonical(before + delta);
        if (before == 0 && !she_takes_dna()) recover();
        return;
    }
    m_target_outside_for = canonical(m_target_outside_for + delta);
    m_target_inside_for = 0;
    if (!(before > 0)) return;
    leave_fight_camera();
    keep_life();
}

float CBossAIComponent::most_life() const {
    const CLifeComponent* const life = life_of(*entity);
    return life ? life->most() : 0x1.fffffep127f;
}

void CBossAIComponent::forget_life() {
    if (!g_game || !(settings().m_recovers > 0)) return;
    g_game->m_volatile_board.set(life_section().hash(), m_life_name, -1.0f);
    g_game->m_volatile_board.set(life_section().hash(), m_time_name, -1.0f);
}

void CBossAIComponent::keep_life() {
    const CLifeComponent* const life = life_of(*entity);
    if (!g_game || !life || !(settings().m_recovers > 0)) return;
    const float most = most_life(), least = canonical(most * 0.15f);
    const uint32_t section = life_section().hash();
    g_game->m_volatile_board.set(section, m_life_name, life->life() > least ? std::min(life->life(), most) : least);
    g_game->m_volatile_board.set(section, m_time_name, g_game->m_time_played);
}

void CBossAIComponent::recover() {
    fights_boss(*entity);
    CLifeComponent* const life = life_of(*entity);
    if (!g_game || !life || !(settings().m_recovers > 0)) return;
    Blackboard& kept = g_game->m_volatile_board;
    const uint32_t section = life_section().hash();
    float had = -1.0f, then = -1.0f;
    kept.get(section, m_life_name, &had);
    kept.get(section, m_time_name, &then);
    if (!(had > 0) || !(then > 0)) return;
    if (const float away = canonical(g_game->m_time_played - then); away > 0) {
        m_preset = 0;
        life->set_life(std::min(most_life(), canonical(had + away * settings().m_recovers)), true);
        while (next_preset()) {}
    }
    kept.set(section, m_life_name, -1.0f);
    kept.set(section, m_time_name, -1.0f);
}

bool CBossAIComponent::was_found() const {
    bool found = false;
    if (g_game && !m_found.empty()) g_game->m_board.get(section_of_level(), m_found, &found);
    return found;
}

// Left out: that the game hears which boss it is.
void CBossAIComponent::ask_for_fight(bool wanted, bool at_once) {
    static const StringId kBoss("BOSS");
    CCameraComponent* const camera = game_camera(game_entities());
    auto* const shows = camera ? dynamic_cast<CBossCameraCtrl*>(camera->controller(kBoss)) : nullptr;
    if (!shows) return;
    if (!wanted || action_has(*entity, "Ignore Boss Camera") || changes_layer()) {
        set_fights(false);
        shows->watch(nullptr);
        if (!has_fight_camera()) return;
        leave_fight_camera();
        look_for_metroids(true);
        return;
    }
    const auto may = [&] {
        if (!*m_camera.c_str() || has_fight_camera() || !life_of(*entity) || is_dead(entity)) return false;
        return !settings().m_camera_in_view || !entity->is_out_of_view() || action_has(*entity, "Force Boss Camera") || was_found();
    };
    if (CLogicCamera* const its = at_once || may() ? find_level_camera(game_entities(), StringId(m_camera.c_str())) : nullptr) {
        lock_doors(at_once);
        const auto is_open = [](const Door& each) {
            const CDoorLifeComponent* const door = door_of(each.m_door);
            return door && door->state() != CDoorLifeComponent::State::kLocked;
        };
        if (std::any_of(m_doors.begin(), m_doors.end(), is_open)) {
            m_waits_for_door = true;
        } else {
            set_fights(true);
            shows->watch(entity);
            camera->show(*its, false, true, true);
            fights_boss(*entity);
            camera->play(its->controller, false);
        }
    }
    shows->watch(entity);
}

void CBossAIComponent::set_fights(bool on) {
    if (!on && m_waits_for_door) {
        m_waits_for_door = false;
        unlock_doors();
    }
    if (m_fights == on) return;
    m_fights = on;
    fight_changed();
}

// FIX (A): the original reads the other through null when there is none.
void CBossAIComponent::share_fight(CEntity* other) const {
    auto* const its = other ? dynamic_cast<CBossAIComponent*>(other->way(Way::kAI)) : nullptr;
    if (its && its->m_fights != m_fights) its->set_fights(m_fights);
}

// Left out: the map's picture of it.
void CBossAIComponent::is_found() {
    if (m_found.empty()) find_names();
    if (!g_game || m_found.empty()) return;
    const CSpawnPointComponent* const point = point_of(*entity);
    g_game->m_board.set(section_of_level(), m_found, true);
    if (meet_metroid_of_husk(g_game->m_board, g_game->m_scenario.c_str(), point && point->spawn_group() ? point->group() : "") && g_minimap) g_minimap->end_flash(false);
}

void CBossAIComponent::fight_changed() {
    m_fights_for = 0;
    if (!m_fights) return unlock_doors(), look_for_metroids(true);
    m_waits_for_door = false;
    is_found();
    lock_doors(false);
    const CSpawnPointComponent* const point = point_of(*entity);
    const CLifeComponent* const life = life_of(*entity);
    if (life && life->life() == life->most()) boss_checkpoints().fight_began(StringId(point && point->spawn_group() ? point->group() : ""));
    look_for_metroids(true);
}

// Left out: who else waits for its turn to attack (the turns' +0x90, which nothing ported sets).
void CBossAIComponent::died(const Hit& hit) {
    CBehaviorTreeAIComponent::died(hit);
    ask_for_music(sound::MusicState::kDeath);
    keep_music(true);
    boss_checkpoints().boss_died();
    CEntity* const player = game_entities().m_player.get();
    if (!player) return;
    if (auto* const input = dynamic_cast<CInputComponent*>(player->way(Way::kInput)); input && settings().m_death_stops_input) {
        input->ignore_all(true, false);
        if (auto* const gun = dynamic_cast<CGunComponent*>(player->way(Way::kGun))) gun->end_charge(false);
    }
    if (CLifeComponent* const life = life_of(*player); life && settings().m_death_guards_player) life->m_only_reacts = true;
}

// Not while a camera of its death goes on, by the name of its file.
void CBossAIComponent::give_her_back() {
    const CCameraComponent* const camera = game_camera(game_entities());
    if (const auto* const plays = camera ? dynamic_cast<const CAnimatedCameraCtrl*>(camera->first()) : nullptr; plays && std::strstr(plays->m_file.c_str(), "death")) return;
    CEntity* const player = game_entities().m_player.get();
    if (!player) return;
    if (CLifeComponent* const life = life_of(*player)) life->m_cannot_be_hurt = life->m_only_reacts = false;
    auto* const input = dynamic_cast<CInputComponent*>(player->way(Way::kInput));
    if (!input || !input->is_input_ignored()) return;
    input->ignore_all(false, false);
    input->ignore_all_for(0.1f, false);
}

// Left out: its colors.
void CBossAIComponent::put_away() {
    CBehaviorTreeAIComponent::put_away();
    set_fights(false);
    leave_fight_camera();
    give_her_back();
    const CLifeComponent* const life = life_of(*entity);
    if (life && life->is_dead()) unlock_doors();
    // vtable +0x1A8. @ 0x002E9174, a Gamma's 0x002E915C
    if (begins_whole() || (life && life->is_dead() && life->mB0)) forget_life();
    else if (m_target_inside_for > 0) keep_life();
}

}  // namespace msr::game
