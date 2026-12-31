#include "game/world/diggernaut_ai.h"

#include <algorithm>
#include <cstring>
#include <initializer_list>
#include <memory>
#include <numbers>
#include <span>
#include <vector>

#include "crt/arm_float.h"
#include "crt/arm_int.h"
#include "crt/random.h"
#include "game/base/named_values.h"
#include "game/collision/collider.h"
#include "game/combat/damage_source.h"
#include "game/engine/game_steps.h"
#include "game/graphics/animation.h"
#include "game/graphics/animation_tree.h"
#include "game/graphics/held_effect.h"
#include "game/graphics/model_in_pass.h"
#include "game/graphics/shared_effects.h"
#include "game/reflection/declare.h"
#include "game/sound/game_sounds.h"
#include "game/tunables/enemy_tunables.h"
#include "game/tunables/metroid_tunables.h"
#include "game/world/action_tags.h"
#include "game/world/animation_component.h"
#include "game/world/attack_settings.h"
#include "game/world/audio_component.h"
#include "game/world/bomb_movement.h"
#include "game/world/collision_component.h"
#include "game/world/entity.h"
#include "game/world/entity_lists.h"
#include "game/world/enemy_life.h"
#include "game/world/fx_component.h"
#include "game/world/life_component.h"
#include "game/world/model_component.h"
#include "game/world/model_joint.h"
#include "game/world/scenario_entities.h"

namespace msr::game {

using crt::canonical;

constinit CClass CCharClassManicMinerBotAIComponent::s_class = a_class<CCharClassManicMinerBotAIComponent, CCharClassBossAIComponent>("CCharClassManicMinerBotAIComponent");
constinit CClass CManicMinerBotAIComponent::s_class = a_class<CManicMinerBotAIComponent, CBossAIComponent>("CManicMinerBotAIComponent");
constinit CClass CManicMinerBotAttackComponent::s_class = a_class<CManicMinerBotAttackComponent, CAIAttackComponent>("CManicMinerBotAttackComponent");

namespace {

constexpr int32_t kLastStage = 2;
constexpr float kFades = 0.3f;                       // seconds

const StringId kLight("MP_ManicMtl00_15"), kRingLight("MP_ManicMtl00_21"), kDrillsOnFloor("drillstundownin"), kDrillOfLeft("drillleftstundownin"), kDrillOfRight("drillrightstundownin"), kDrills("drillstun"),
    kLightning("elecrays"), kLaser1("ROTATINGLASER1"), kLaser2("ROTATINGLASER2"), kVortex("ABSORPTIONVORTEX"), kRocks("ROCKTHROWING");

// Of its tree, each for a joint that stays as it is at rest, once the control has a share.
const StringId kRings[] = {StringId("headringsmall"), StringId("headringbig")}, kLeftDrills[] = {StringId("leftarm01"), StringId("leftarm02"), StringId("leftarm03")},
               kRightDrills[] = {StringId("rightarm01"), StringId("rightarm02"), StringId("rightarm03")};

bool has_in_name(const Collider& which, const char* text) { return std::strstr(which.m_name.c_str(), text); }   // @ 0x001BD52C

// What a hit's harm to the head is multiplied by. In 0x003DD86C
float head_factor(uint32_t kinds) {
    const auto& all = CTunableCharClassManicMinerBotAIComponent::s_tunable;
    if (kinds & kPlasmaBeam) return kinds & kWeaponBoost ? g_time_speed == 1.0f ? all.head_plasma_beam_boost : all.head_plasma_beam_boost_phase : kinds & kChargeBeam ? all.head_plasma_beam_charge : all.head_plasma_beam;
    return kinds & kSuperMissile ? all.head_super_missile : kinds & kMissile ? all.head_missile : kinds & kBomb ? all.head_bomb : 1.0f;
}

// Whether the middle of that entity is within the collider's box. Of another shape: no.
bool is_in_box(Collider& which, const CEntity& entity) {
    if (!which.m_shape || which.m_shape->kind() != ShapeKind::kBox) return false;
    if (which.m_bounds_are_old) which.find_bounds();
    const Vector3 at = entity.place.place();
    const Bounds2& box = which.m_bounds;
    return at.x >= box.least.x && at.x <= box.most.x && at.y >= box.least.y && at.y <= box.most.y;
}

// FIX (A): without colliders, a model, a joint's control or an action, that step is left out; the original reads most of them through null.
CCollisionComponent* colliders_of(const CEntity& entity) { return dynamic_cast<CCollisionComponent*>(entity.way(Way::kCollision)); }
CFXComponent* effects_of(const CEntity& entity) { return dynamic_cast<CFXComponent*>(entity.way(Way::kFX)); }
DrawnModel* model_of(const CEntity& entity) {
    CComponent* const its = entity.way(Way::kModelUpdater);
    return its ? its->drawn_model() : nullptr;
}

// Each bomb in play that is in one of those boxes, and which.
template <class Does>
void for_bombs_in(const std::vector<Collider*>& boxes, const Does& does) {
    const ScenarioEntities* const level = game_entities().m_scenario;
    if (!level) return;
    const std::vector<CBombMovement*> bombs(level->m_bombs.begin(), level->m_bombs.end());
    for (CBombMovement* const bomb : bombs)
        for (Collider* const box : boxes)
            if (bomb->enabled() && is_in_box(*box, *bomb->entity)) does(*bomb, *box);
}

}  // namespace

void CCharClassManicMinerBotAIComponent::declare(Declare<CCharClassManicMinerBotAIComponent>& d) {
    using C = CCharClassManicMinerBotAIComponent;
    d.field<&C::m_bumped_effect>("m_sBumpedFX", "");
    d.property<&C::m_drill_wave_after>("m_fAttackCrushingDrillSonicWaveTime", 0.6f);
    d.property<&C::m_head_life_1>("m_fHeadLifeStage1", 2000.0f);
    d.property<&C::m_head_life_1_again>("m_fHeadLifeStage1Recover", 1000.0f);
    d.property<&C::m_head_life_2>("m_fHeadLifeStage2", 3000.0f);
    d.property<&C::m_head_life_2_again>("m_fHeadLifeStage2Recover", 1500.0f);
    d.property<&C::m_head_life_3>("m_fHeadLifeStage3", 1000.0f);
    d.property<&C::m_head_life_3_again>("m_fHeadLifeStage3Recover", 500.0f);
    d.property<&C::m_spins>("m_fStunnedNumHeadSpinStage3", 1.5f);
    d.property<&C::m_spin_seconds>("m_fStunnedHeadSpinTimeStage3", 8.0f);
    d.property<&C::m_laser_rounds_1>("m_iAttackRotatingLaserNumLoopsStage1", 2);
    d.property<&C::m_laser_rounds_2>("m_iAttackRotatingLaserNumLoopsStage2", 2);
    d.property<&C::m_vortex_bomb_speed>("m_fAbsorptionVortexBombSpeed", 800.0f);
    d.property<&C::m_least_attacks_1>("m_iMinNumAttackToVulnerableAttackStage1", 2);
    d.property<&C::m_most_attacks_1>("m_iMaxNumAttackToVulnerableAttackStage1", 2);
    d.property<&C::m_least_attacks_2>("m_iMinNumAttackToVulnerableAttackStage2", 2);
    d.property<&C::m_most_attacks_2>("m_iMaxNumAttackToVulnerableAttackStage2", 3);
    d.property<&C::m_least_attacks_3>("m_iMinNumAttackToVulnerableAttackStage3", 2);
    d.property<&C::m_most_attacks_3>("m_iMaxNumAttackToVulnerableAttackStage3", 3);
    d.property<&C::m_rock_speed>("m_fRockThrowingRockSpeed", 500.0f);
    d.property<&C::m_rock_apart>("m_fRockThrowingRockVerticalSeparation", 125.0f);
    d.property<&C::m_rock_wave_every>("m_fRockThrowingTimeBetweenWaves", 2.7f);
    d.property<&C::m_rock_laser_speed>("m_fRockThrowingLaserSpeed", 550.0f);
    d.property<&C::m_rock_laser_prepares>("m_fRockThrowingLaserPreparationTime", 1.0f);
    d.property<&C::m_rock_laser_hurts>("m_fRockThrowingLaserDamageTime", 1.0f);
    d.field<&C::m_stunned_sound>("m_sStunnedDamageSound", "actors/gamma/gamma_electrify_loop.wav");
    d.field<&C::m_lightning_sound_1>("m_sLightningSound01", "actors/manicminer/event_spark_01.wav");
    d.field<&C::m_lightning_sound_2>("m_sLightningSound02", "actors/manicminer/event_spark_02.wav");
    d.field<&C::m_head_turns_sound>("m_sStunnedHeadSound", "actors/manicminer/mminer_headturn_loop.wav");
    d.field<&C::m_death_camera>("m_sDeathCamera", "actors/characters/manicminerbot/cameras/death.bccam");
    d.field<&C::m_death_close_camera>("m_sDeathCloseCamera", "actors/characters/manicminerbot/cameras/deathclose.bccam");
}

void fill_attack(CCharClassAttack& attack, const char* name, const char* action, std::initializer_list<bool> stages) {
    attack.m_name = StringId(name), attack.m_action = StringId(action);
    attack.m_flying = CCharClassAttack::Flying::kEither;
    attack.m_on_screen_for = 0.01f;
    for (const bool on : stages) {
        auto preset = std::make_unique<CAttackPreset_Default>();
        preset->set_defaults();
        if (on) preset->m_looks_to_target = false, preset->m_near = preset->m_medium = preset->m_far = 1;
        else preset->m_enabled = false;
        attack.add_preset(std::move(preset));
    }
}

void CCharClassManicMinerBotAIComponent::add_attacks() {
    fill_attack(m_whipping_drills, "WHIPPINGDRILLS", "", {true, false, false});   // 0x00440B40
    fill_attack(m_rotating_drills, "ROTATINGDRILLS", "attackrotatingdrillsinit", {true, false, false});
    fill_attack(m_crushing_drills, "CRUSHINGDRILLS", "attackcrushingdrills", {false, false, true});
    m_crushing_drills.m_wave_seconds = m_drill_wave_after;
    fill_attack(m_turning_laser_1, "ROTATINGLASER1", "attackrotatinglaserstage1init", {true, false, false});   // 0x00440FE4
    m_turning_laser_1.m_times = m_laser_rounds_1, m_turning_laser_1.m_way = 1;
    m_turning_laser_1.m_turns = StringId("attackrotatinglaserstage1"), m_turning_laser_1.m_ends = StringId("attackrotatinglaserstage1end");
    fill_attack(m_turning_laser_2, "ROTATINGLASER2", "attackrotatinglaserstage2init", {false, true, false});   // 0x00441158
    m_turning_laser_2.m_times = m_laser_rounds_2, m_turning_laser_2.m_way = 2;
    m_turning_laser_2.m_turns = StringId("attackrotatinglaserstage2"), m_turning_laser_2.m_ends = StringId("attackrotatinglaserstage2end");
    fill_attack(m_piercing_lasers, "MULTIPLEPIERCINGLASER", "attackpiercinglaserxinit", {false, false, true});   // 0x004412D4
    fill_attack(m_vortex, "ABSORPTIONVORTEX", "attackabsorptionvortex", {false, true, true});   // 0x00440DCC
    m_vortex.m_speed = m_vortex_bomb_speed;
    fill_attack(m_rocks, "ROCKTHROWING", "attackrockthrowinginit", {true, false, false});   // 0x00440894
    fill_attack(m_rocks_and_laser, "ROCK+LASER", "attackrockthrowinginit", {false, true, false});   // 0x00440ECC
    m_rocks.m_waves = 1, m_rocks.m_has_laser = false;
    m_rocks_and_laser.m_waves = 3, m_rocks_and_laser.m_has_laser = true;
    m_rocks_and_laser.m_laser_speed = m_rock_laser_speed, m_rocks_and_laser.m_laser_prepares = m_rock_laser_prepares, m_rocks_and_laser.m_laser_hurts = m_rock_laser_hurts;
    for (CCharClassManicMinerBotRockThrowingAttack* const each : {&m_rocks, &m_rocks_and_laser}) each->m_apart = m_rock_apart, each->m_speed = m_rock_speed, each->m_wave_every = m_rock_wave_every;
}

void CCharClassManicMinerBotAIComponent::after_reading() {
    CCharClassBossAIComponent::after_reading();
    m_chooses_ahead = true;
}

void CCharClassManicMinerBotAIComponent::name_death_cameras() {
    m_death_cameras = {.m_is_named = true,
                       .m_other_way = true,
                       .m_other_side = true,
                       .m_goes_for = m_camera_goes_for,
                       .m_from_afar = {.m_frame = m_camera_from, .m_comes = true, .m_factor = 5, .m_comes_for = m_camera_comes_for, .m_file = m_death_camera},
                       .m_close = {.m_frame = m_camera_from, .m_comes = false, .m_factor = 0, .m_comes_for = 0, .m_file = m_death_close_camera}};
}

Bounds3 CCharClassManicMinerBotAIComponent::fight_box(const CEntity& own) const {
    constexpr float kAround = 500, kAbove = 700, kStunnedAround = 2000;
    const Vector3 at = own.place.place();
    Bounds3 box = CCharClassBossAIComponent::fight_box(own);
    const auto widen = [](float& least, float& most, float to) { least = std::min(least, to), most = std::max(most, to); };
    const auto take_in = [&](float x, float y) { widen(box.least.x, box.most.x, canonical(at.x + x)), widen(box.least.y, box.most.y, canonical(at.y + y)), widen(box.least.z, box.most.z, at.z); };
    take_in(kAround, kAbove);
    take_in(-kAround, -kAround);
    const auto* const ai = dynamic_cast<const CManicMinerBotAIComponent*>(own.way(Way::kAI));
    if (!ai || !ai->is_stunned()) return box;
    take_in(kStunnedAround, 0);
    take_in(-kStunnedAround, 0);
    return box;
}

ElectrifiedReaction CCharClassManicMinerBotAIComponent::reaction_to_armor(const Hit& hit) const {
    static const StringId kLaser("fDamageManicMinerBotRotatingLaser");
    return hit.m_damage_name == kLaser ? ElectrifiedReaction::kNoneFromHer : m_electrified_reaction;
}

float CCharClassManicMinerBotAIComponent::head_life(int32_t stage) const { return stage < 0 || stage > kLastStage ? 0.0f : float(crt::to_s32(stage == 0 ? m_head_life_1 : stage == 1 ? m_head_life_2 : m_head_life_3)); }
float CCharClassManicMinerBotAIComponent::head_life_again(int32_t stage) const {
    return stage < 0 || stage > kLastStage ? 0.0f : float(crt::to_s32(stage == 0 ? m_head_life_1_again : stage == 1 ? m_head_life_2_again : m_head_life_3_again));
}

// In the order of the original's list, by which they are drawn.
void CManicMinerBotAIComponent::take_settings(CCharClassComponent* its, bool its_own) {
    CBossAIComponent::take_settings(its, its_own);
    const auto* const own = dynamic_cast<const CCharClassManicMinerBotAIComponent*>(its);
    const auto add = [this](CAttack& attack, const CCharClassAttack* of) { m_attacks.append(&attack), attack.take_settings(of); };
    add(m_whipping_drills, own ? &own->m_whipping_drills : nullptr);
    add(m_rotating_drills, own ? &own->m_rotating_drills : nullptr);
    add(m_crushing_drills, own ? &own->m_crushing_drills : nullptr);
    add(m_turning_laser_1, own ? &own->m_turning_laser_1 : nullptr);
    add(m_turning_laser_2, own ? &own->m_turning_laser_2 : nullptr);
    add(m_piercing_lasers, own ? &own->m_piercing_lasers : nullptr);
    add(m_vortex, own ? &own->m_vortex : nullptr);
    add(m_rocks, own ? &own->m_rocks : nullptr);
    add(m_rocks_and_laser, own ? &own->m_rocks_and_laser : nullptr);
}

void CManicMinerBotAIComponent::pre_begin_play() {
    CBossAIComponent::pre_begin_play();
    static const StringId kImpact("actors/weapons/manicminerbotlaser/fx/laserimpact.bcptl");
    shared_effects().make_ahead(kImpact, 1, false);
    const DrawnModel* const model = model_of(*entity);
    if (!model) return;
    model->mix_color(kLight, 0, m_own_light);
    model->mix_color(kRingLight, 0, m_own_ring_light);
}

void CManicMinerBotAIComponent::renew() {
    CBossAIComponent::renew();
    m_lost_left = m_lost_right = false;
    m_last_stuns = 0;
    m_has_whipped = m_has_turned_drills = false;
    m_ring.renew();
    change_to(State::kActs);
}

void CManicMinerBotAIComponent::draw_attacks(int32_t least, int32_t most) { m_attacks_before_open = least == most + 1 ? least : least + crt::divide(int32_t(crt::random() & 0x7FFF), most + 1 - least).remainder; }

void CManicMinerBotAIComponent::begin_play() {
    CBossAIComponent::begin_play();
    static const StringId kPowerBomb("LE_PowerUp_Powerbomb");
    if (CEntity* const item = game_entities().find(kPowerBomb, EntityLists::kAsScripts)) {
        item->turn(false);
        m_power_bomb = EntityHandle(item);
    }
    draw_attacks(settings().m_least_attacks_1, settings().m_most_attacks_1);
    const DrawnModel* const model = model_of(*entity);
    for (const std::span<const StringId> controls : {std::span<const StringId>(kRings), std::span<const StringId>(kLeftDrills), std::span<const StringId>(kRightDrills)})
        for (const StringId& each : controls)
            if (JointControl* const its = joint_control(each)) {
                if (model) model->joint_at_rest_in_parent(animation_of(*entity)->m_tree->control(each)->m_joint, its->m0C);
                its->m04 = 0;
            }
}

JointControl* CManicMinerBotAIComponent::joint_control(const StringId& name) const {
    const CAnimationComponent* const animation = animation_of(*entity);
    CBoneControl* const its = animation && animation->m_tree ? animation->m_tree->control(name) : nullptr;
    return its ? its->m_control.get() : nullptr;
}

void CManicMinerBotAIComponent::put_away() {
    CBossAIComponent::put_away();
    end_sound(*entity, m_stunned_sound, 0);
    end_sound(*entity, m_ring.m_sound, 0);
}

void CManicMinerBotAIComponent::preset_changed() {
    CBossAIComponent::preset_changed();
    m_attacks_begun = 0;
}

// The original knows each by its place in the machine.
void CManicMinerBotAIComponent::order_attacks(AttackAsked& asked, int32_t preset, bool) const {
    constexpr uint32_t kInARow = 1, kLeftOut = 4;
    List<CAttack*>& may = asked.m_may;
    if (may.size() < 2) return;
    const auto first_of = [&](std::initializer_list<const StringId*> names) {
        return std::find_if(may.begin(), may.end(), [&](const CAttack* each) { return std::ranges::any_of(names, [&](const StringId* name) { return each->name() == *name; }); });
    };
    if (preset == 0 && !(m_has_whipped && m_has_turned_drills))
        if (CAttack** const at = first_of({&kRocks}); at != may.end()) may.remove_at(uint32_t(at - may.begin()));
    if (m_attacks_before_open >= 0 && m_attacks_before_open <= m_attacks_begun)
        if (CAttack** const at = first_of({&kLaser1, &kLaser2, &kVortex}); at != may.end()) {
            CAttack* const open = *at;
            may.clear();
            may.append(open);
            return;
        }
    const auto waits = [&](const CAttack* each) { return each->name() == kLaser1 || each->name() == kLaser2 || (preset == kLastStage && each->name() == kVortex); };
    for (uint32_t i = 0; i < may.size();)
        if (waits(may.begin()[i])) may.remove_at(i);
        else ++i;
    order_varied(asked, preset, kInARow, kLeftOut);
}

CAttack* CManicMinerBotAIComponent::next_after(const CAttack& attack) const {
    List<AttackDone> done = m_done;
    done.append({&attack, game_entities().game_time()});
    AttackAsked asked;
    asked.m_own = entity;
    asked.m_done = &done;
    asked.m_minds_look = false;
    return choose_attack(asked, false);
}

bool CManicMinerBotAIComponent::goes_over_from(const CAttack& attack) {
    constexpr float kAsActionSays = -1.0f;
    constexpr uint32_t kStarts = 1;
    auto* const part = dynamic_cast<CAIAttackComponent*>(entity->way(Way::kAIAttack));
    CAttack* const next = part ? next_after(attack) : nullptr;
    if (!next || next == &attack) return false;
    part->end_attack();
    part->begin(kAsActionSays, next, kStarts, StringId(""), 0);
    return true;
}

void CManicMinerBotAIComponent::attack_begun(const CAttack& attack) {
    CBossAIComponent::attack_begun(attack);
    const StringId name = attack.m_its ? attack.m_its->m_name : StringId();
    if (name != kLaser1 && name != kLaser2 && (stage() != kLastStage || name != kVortex)) {
        ++m_attacks_begun;
        return;
    }
    m_attacks_begun = 0;
    const CCharClassManicMinerBotAIComponent& its = settings();
    if (stage() == 0) draw_attacks(its.m_least_attacks_1, its.m_most_attacks_1);
    else if (stage() == 1) draw_attacks(its.m_least_attacks_2, its.m_most_attacks_2);
    else draw_attacks(its.m_least_attacks_3, its.m_most_attacks_3);
}

void CManicMinerBotAIComponent::change_to(State state) {
    m_wanted = state;
    if (!m_state_steps) take_wanted();
}

void CManicMinerBotAIComponent::take_wanted() {
    if (m_wanted == State::kNone) return;
    if (m_wanted != m_state) {
        if (m_state == State::kStunned) stun_ends();
        m_state = m_wanted;
        if (m_state == State::kStunned) stun_begins();
    }
    m_wanted = State::kNone;
}

void CManicMinerBotAIComponent::step_state(float delta) {
    constexpr int kMostChanges = 10;
    m_state_steps = true;
    for (int i = 0; i < kMostChanges && m_state != State::kNone; ++i) {
        if (m_state == State::kStunned) step_stunned(delta);
        if (m_wanted == State::kNone) break;
        take_wanted();
    }
    m_state_steps = false;
}

void CManicMinerBotAIComponent::step(float delta) {
    CBossAIComponent::step(delta);
    step_state(delta);
    darken_contacts(delta);
    turn_ring(delta);
    step_drills(delta);
    find_ring();
    step_ring(delta);
}

void CManicMinerBotAIComponent::step_drills(float delta) {
    if (!(m_drills_pass_for > 0)) return;
    m_drills_pass_for = canonical(m_drills_pass_for - delta);
    if (!(m_drills_pass_for < 0)) return;
    m_drills_pass_for = 0;
    if (CCollisionComponent* const colliders = colliders_of(*entity); colliders && is_stunned() && action_has(*entity, "Modify Collider State")) colliders->add_layers_of_kind(kDrills, kGeneric);
}

void CManicMinerBotAIComponent::has_hurt(CEntity& who, const Hit& hit) {
    static const StringId kHead("head"), kFirst("actors/autrack/autrack_bumped_01.wav"), kSecond("actors/autrack/autrack_bumped_02.wav"), kRing("C02_HeadRing_SKN");
    constexpr float kPassFor = 0.3f;
    CBossAIComponent::has_hurt(who, hit);
    const Collider* const by = hit.m_by_collider;
    if (!by) return;
    if (by->m_name == kHead) {
        sound_of(*entity, any_of({&kFirst, &kSecond}), {.volume = 1, .near = 500, .far = 16000, .pitch = 1});
        if (!settings().m_bumped_effect.empty() && entity->way(Way::kModelUpdater)) {
            Vector3 at = entity->place.place();
            place_of_joint(*entity, kRing, &at);
            shared_effects().fire(settings().m_bumped_effect, at, {0, 0, 0}, entity->drift_factor, {1, 1, 1});
        }
    }
    CCollisionComponent* const colliders = colliders_of(*entity);
    if (!is_stunned() || stage() == kLastStage || !has_in_name(*by, "stun") || !has_in_name(*by, "in") || !colliders) return;
    colliders->take_layers_of_kind(kDrills, kGeneric);
    m_drills_pass_for = kPassFor;
}

void CManicMinerBotAIComponent::happened(int16_t kind, NamedValues* arguments) {
    static const StringId kBombLeft("drillbombleft"), kBombRight("drillbombright"), kHead("C01_Head_Ch"), kBroken("C01_HeadBroken_Ch"), kCore("C02_HeadCore_Ch");
    CBossAIComponent::happened(kind, arguments);
    ring_happened(kind);
    death_happened(kind);
    CFXComponent* const effects = effects_of(*entity);
    if (kind == 158) {                               // she was drawn in by its vortex, and it has hold of her
        const CEntity* const her = target_of(*entity);
        CLifeComponent* const life = her ? life_of(*her) : nullptr;
        if (!life) return;
        Hit hit;
        hit.m_damage_name = StringId("fDamageManicMinerBotGrab");
        hit.m_damage = CTunableCharClassAttackComponent::s_tunable.manic_miner_bot_grab;
        hit.m_by = entity;
        life->hit(hit);
    } else if (kind == 122 && effects) {                    // where a bomb belongs is shown
        if (!m_lost_left) effects->enable(kBombLeft, true, true);
        if (!m_lost_right) effects->enable(kBombRight, true, true);
    } else if (kind == 123 && effects) {
        effects->enable(kBombLeft, false, false);
        effects->enable(kBombRight, false, false);
    } else if (kind == 70) {
        auto* const model = dynamic_cast<CModelUpdaterComponent*>(entity->way(Way::kModelUpdater));
        const bool both = m_lost_left && m_lost_right;
        if (model && (m_lost_left || m_lost_right)) model->show_part(kHead, false), model->show_part(kBroken, !both);
        if (model && both) model->show_part(kCore, true);
        const auto* const life = dynamic_cast<const CLifeComponent*>(entity->way(Way::kEnemyLife));
        const auto* const its = life ? dynamic_cast<const CCharClassEnemyLifeComponent*>(life->settings) : nullptr;
        if (effects && its) effects->show_struck(its->m_flash_for, 0, false);
    }
}

// Left out: what the head flashes with (its effect "headdamage") when its actor file's call for it isn't ported.
void CManicMinerBotAIComponent::harm_head(float by) {
    static const StringId kFlash("headdamage");
    constexpr float kFlashFades = 0.15f;
    if (m_head_life < 0) m_head_life = settings().head_life(stage());
    m_head_life = canonical(m_head_life - by);
    if (m_head_life <= 0) {
        m_head_life = settings().head_life_again(stage());
        change_to(State::kStunned);
    }
    CFXComponent* const effects = effects_of(*entity);
    HeldEffect* const flash = effects ? effects->effect(kFlash) : nullptr;
    if (!flash || flash->m_object.m_on) return;
    effects->enable(kFlash, true, true);
    flash->m_object.fade_to(1.0f, kFlashFades, 1.0f, true, true);
}

HitResult CManicMinerBotAIComponent::met_hit(Hit& hit) {
    static const StringId kOfDrills[] = {StringId("drillleft"), StringId("drillright"), StringId("drillleftcircle"), StringId("drillrightcircle")};
    if (entity->sleeps) entity->sleeps = m_may_sleep = false;
    if (m_state == State::kActs) hit.m_damage = canonical(hit.m_damage * head_factor(hit.m_kinds));
    if (action_has(*entity, "Stunned")) return hit_stunned(hit);
    if (!hit.m_touched) {
        if (!(hit.m_kinds & kBomb)) return HitResult::kCannotBeHurt;
    } else {
        const CCollisionComponent* const colliders = colliders_of(*entity);
        if (!colliders) return HitResult::kCannotBeHurt;
        const StringId& kind = colliders->kind_of(*hit.m_touched);
        for (const StringId& each : kOfDrills)
            if (kind == each) return HitResult::kCannotBeHurt;
        if (!(hit.m_kinds & (kPlasmaBeam | kWeaponBoost | kSuperMissile | kMissile))) return HitResult::kCannotBeHurt;
    }
    harm_head(hit.m_damage);
    return HitResult::kHurt;
}

HitResult CManicMinerBotAIComponent::hit_stunned(const Hit& hit) {
    CCollisionComponent* const colliders = colliders_of(*entity);
    if (!hit.m_touched || !(hit.m_kinds & kBomb)) return HitResult::kCannotBeHurt;
    if (stage() >= kLastStage) return hit_ring(hit);
    if (!action_has(*entity, "Manic Miner Bot Allow Bomb Damage") || !colliders || !hit.m_by) return HitResult::kCannotBeHurt;
    for (Collider* const each : colliders->all_of_kind(kDrillsOnFloor)) {
        const bool left = each->m_name == kDrillOfLeft, right = each->m_name == kDrillOfRight;
        if (!(left || right) || !is_in_box(*each, *hit.m_by)) continue;
        if (left ? !m_lost_left : !m_lost_right) lose_arm(left);
        break;
    }
    return HitResult::kCannotBeHurt;
}

void CManicMinerBotAIComponent::lose_arm(bool left) {
    change_to(State::kActs);
    begin_preset(stage() + 1);
    m_head_life = settings().head_life(stage());
    start_action(*entity, left ? "stun2leftarm" : "stun2rightarm");
    (left ? m_lost_left : m_lost_right) = true;
    for (const StringId& each : left ? kLeftDrills : kRightDrills)
        if (JointControl* const its = joint_control(each)) its->m04 = 1;
}

void CManicMinerBotAIComponent::begin_stunned_sound(float volume) {
    if (!sound_is_heard(m_stunned_sound)) m_stunned_sound = sound_of(*entity, settings().m_stunned_sound, {.volume = volume, .near = 5000, .far = 20000, .pitch = 1.6f, .loops = true});
}

void CManicMinerBotAIComponent::stun_begins() {
    m_stunned_for = 0;
    m_ring.m_camera_began = false;
    m_ring.m_bombs.clear();
    if (entity->way(Way::kAnimation) && !action_has(*entity, "Stunned")) {
        if (stage() >= kLastStage) {
            start_action(*entity, "finalstuninit");
            ++m_last_stuns;
        } else if (action_has(*entity, "Manic Miner Bot Absorption Vortex")) {
            start_action(*entity, stage() == 0 ? "stunstage1initfromvortex" : m_lost_left ? "stunstage2initfromvortexright" : "stunstage2initfromvortexleft");
        } else {
            start_action(*entity, stage() == 0 ? "stunstage1init" : m_lost_left ? "stunstage2initright" : "stunstage2initleft");
        }
    }
    if (stage() != kLastStage) return;
    if (CFXComponent* const effects = effects_of(*entity)) {
        effects->activate(kLightning, true, false);
        effects->enable(kLightning, true, true);
        begin_stunned_sound(0.3f);
    }
    if (DrawnModel* const model = model_of(*entity)) {
        model->set_mix_color(kLight, 0, m_own_light);
        model->change_mix_color(kLight, 0, kDiggernautLit, kFades);
    }
}

void CManicMinerBotAIComponent::stun_ends() {
    static const StringId kHeld("headringdc");
    if (JointControl* const its = m_ring.m_camera_began && stage() == kLastStage ? joint_control(kHeld) : nullptr) its->m04 = 0;
    m_ring.m_camera_began = false;
    m_ring.m_lightning_clock = 0;
    if (action_has(*entity, "Stunned")) start_action(*entity, stage() == kLastStage ? "finalstunend" : "stunend");
    set_lightning(false, true);
    if (DrawnModel* const model = model_of(*entity)) {
        if (is_dead(entity)) model->set_mix_color(kLight, 0, m_own_light);
        else model->change_mix_color(kLight, 0, m_own_light, kFades);
    }
    end_sound(*entity, m_stunned_sound, 0.1f);
}

void CManicMinerBotAIComponent::set_lightning(bool on, bool shown) {
    static const StringId kHurts("stundamage");
    if (CCollisionComponent* const colliders = colliders_of(*entity))
        for (Collider* const each : colliders->all_of_kind(kHurts)) each->set_layers(on ? kDamage : 0);
    if (!shown) return;
    if (CFXComponent* const effects = effects_of(*entity)) {
        effects->activate(kLightning, on, false);
        effects->enable(kLightning, on, true);
    }
    if (DrawnModel* const model = model_of(*entity)) model->set_mix_color(kRingLight, 0, on ? kDiggernautLit : m_own_ring_light);
    if (on) begin_stunned_sound(0.6f);
    else end_sound(*entity, m_stunned_sound, 0.1f);
}

float CManicMinerBotAIComponent::stun_seconds() const {
    static const StringId kWhole("FullBody"), kDown[] = {StringId("stunstage1init"), StringId("stunstage2initleft"), StringId("finalstuninit")}, kLies[] = {StringId("stunstage1"), StringId("stunstage2left")};
    constexpr float kRounds = 2, kMoreOfSpin = 0.16f;
    const CAnimationComponent* const animation = animation_of(*entity);
    const auto seconds_of = [&](const StringId& name) {
        const Action* const its = animation ? animation->find_action(kWhole, name, false) : nullptr;
        return its ? its->seconds : -1.0f;
    };
    const int32_t which = stage() == 0 || stage() == 1 ? stage() : kLastStage;
    const float down = seconds_of(kDown[which]);
    if (which == kLastStage) {
        const float spin = settings().m_spin_seconds;
        return canonical(canonical((down < 0 ? 0.0f : down) + canonical(spin * settings().m_spins)) + canonical(spin * kMoreOfSpin));
    }
    if (down < 0) return 0;
    const float lies = seconds_of(kLies[which]);
    return lies < 0 ? down : canonical(down + canonical(lies * kRounds));
}

void CManicMinerBotAIComponent::burst_bombs_at_arms() const {
    static const StringId kArms("drillstuninit");
    CCollisionComponent* const colliders = colliders_of(*entity);
    if (!colliders || !action_has(*entity, "Manic Miner Bot Destroy Stun Bombs")) return;
    for_bombs_in(colliders->all_of_kind(kArms), [](CBombMovement& bomb, const Collider&) { bomb.go_off_now(); });
}

void CManicMinerBotAIComponent::wait_for_bombs() const {
    static const StringId kWaits("stunrelax");
    CCollisionComponent* const colliders = colliders_of(*entity);
    const CEntity* const her = game_entities().m_player.get();
    const CLifeComponent* const her_life = her ? life_of(*her) : nullptr;
    if (!colliders || !her_life || action_goes_on(*entity, kWaits) || !action_has(*entity, "Manic Miner Bot Allow Bomb Damage")) return;
    for_bombs_in(colliders->all_of_kind(kDrillsOnFloor), [&](CBombMovement& bomb, const Collider& drill) {
        if (!action_has(*entity, "Stunned")) return;
        if (her_life->cannot_be_hurt()) game_entities().delete_later(*bomb.entity);
        else if ((!m_lost_left && drill.m_name == kDrillOfLeft) || (!m_lost_right && drill.m_name == kDrillOfRight)) start_action(*entity, "stunrelax");
    });
}

void CManicMinerBotAIComponent::step_stunned(float delta) {
    const bool dies = m_ring.m_dies_in != 0;
    if (stage() == kLastStage && !dies) step_lightning(delta);
    if (!action_has(*entity, "Stunned")) {
        change_to(State::kActs);
    } else if (!dies) {
        const float seconds = stun_seconds();
        burst_bombs_at_arms();
        wait_for_bombs();
        m_stunned_for = canonical(m_stunned_for + delta);
        if (seconds <= m_stunned_for) change_to(State::kActs);
    }
    hold_ring();
}

void CManicMinerBotAIComponent::died(const Hit& hit) {
    static const StringId kHeld("headringdc");
    constexpr float kSoundFades = 0.2f;
    CBossAIComponent::died(hit);
    end_sound(*entity, m_ring.m_sound, kSoundFades);
    const auto let_go = [this](std::span<const StringId> controls) {
        for (const StringId& each : controls)
            if (JointControl* const its = joint_control(each)) its->m04 = 0;
    };
    if (stage() == kLastStage) let_go({&kHeld, 1}), let_go(kRings);
    if (const ScenarioEntities* const level = game_entities().m_scenario) {
        const std::vector<CBombMovement*> bombs(level->m_bombs.begin(), level->m_bombs.end());
        for (CBombMovement* const each : bombs) each->go_off_now();
    }
    let_go(kLeftDrills), let_go(kRightDrills);
}

void CManicMinerBotAIComponent::declare(Declare<CManicMinerBotAIComponent>& d) { d.function<&CManicMinerBotAIComponent::dead_scene_ends>("OnDeadCutsceneEnd"); }

Vector3 CManicMinerBotAttackComponent::turns_to(const CEntity& who, const Hit& hit) const {
    static const StringId kHurts("stundamage");
    constexpr float kSide = std::numbers::pi_v<float> / 2;
    float y = entity->place.place().x < who.place.place().x ? kSide : -kSide;
    if (const Collider* const by = hit.m_by_collider) {
        const auto* const colliders = dynamic_cast<const CCollisionComponent*>(by->m_part);
        if (has_in_name(*by, "head") || (colliders && colliders->kind_of(*by) == kHurts)) y = -y;
    }
    return {0, y, 0};
}

HitResult CManicMinerBotAttackComponent::hurt(CEntity& who, Hit& hit, Collider* theirs) {
    static const StringId kStunnedHead("manicminerbotstunnedhead");
    if (theirs && theirs->m_name == kStunnedHead) return HitResult::kCannotBeHurt;
    hit.m_turns_to = turns_to(who, hit);
    hit.m_kinds |= kAntiScrewAttack;
    return CAIAttackComponent::hurt(who, hit, theirs);
}

}  // namespace msr::game
