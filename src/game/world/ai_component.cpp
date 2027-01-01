#include "game/world/ai_component.h"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <memory>
#include <string>

#include "crt/arm_float.h"
#include "crt/arm_int.h"
#include "crt/random.h"
#include "game/behavior/behavior_tree.h"
#include "game/collision/collider.h"
#include "game/collision/find_contact.h"
#include "game/collision/plane.h"
#include "game/collision/polygon_tests.h"
#include "game/collision/shape.h"
#include "game/collision/shape_tests.h"
#include "game/engine/game_steps.h"
#include "game/graphics/animation_nodes.h"
#include "game/graphics/shared_effects.h"
#include "game/reflection/class_table.h"
#include "game/reflection/declare.h"
#include "game/world/action_tags.h"
#include "game/world/ai_attack_component.h"
#include "game/world/ai_navigation.h"
#include "game/world/ai_path_following.h"
#include "game/world/animation_component.h"
#include "game/world/attack_settings.h"
#include "game/world/attack_turns.h"
#include "game/world/audio_component.h"
#include "game/world/boss_ai.h"
#include "game/world/collision_component.h"
#include "game/world/enemy_life.h"
#include "game/world/enemy_movement.h"
#include "game/world/entity.h"
#include "game/world/entity_lists.h"
#include "game/world/frozen_component.h"
#include "game/world/fx_component.h"
#include "game/world/grab_component.h"
#include "game/world/level_shapes.h"
#include "game/world/life_component.h"
#include "game/world/model_component.h"
#include "game/world/nav_mesh.h"
#include "game/world/player_movement.h"
#include "game/world/polygon_path.h"
#include "game/world/projectile_movement.h"
#include "game/world/scenario.h"
#include "game/world/script_component.h"
#include "game/world/spawn_point.h"

namespace msr::game {

using crt::canonical;

constinit CClass CCharClassAIComponent::s_class = an_abstract_class<CCharClassAIComponent, CCharClassComponent>("CCharClassAIComponent");
constinit CClass CCharClassBehaviorTreeAIComponent::s_class = a_class<CCharClassBehaviorTreeAIComponent, CCharClassAIComponent>("CCharClassBehaviorTreeAIComponent");
constinit CClass CAIComponent::s_class = an_abstract_class<CAIComponent, CComponent>("CAIComponent");
constinit CClass CBehaviorTreeAIComponent::s_class = an_abstract_class<CBehaviorTreeAIComponent, CAIComponent>("CBehaviorTreeAIComponent");

namespace {
constexpr Choices<ElectrifiedReaction>::Choice kReactionNames[] = {
    {"ElectrifiedPush", ElectrifiedReaction::kPush}, {"ElectrifiedImpact", ElectrifiedReaction::kImpact}, {"ElectrifiedLoop", ElectrifiedReaction::kLoop},
    {"ElectrifiedNoAnim", ElectrifiedReaction::kNoAction}, {"InhibitInstigatorReaction", ElectrifiedReaction::kNoneFromHer},
};
constexpr Choices<ElectrifiedReaction> kReactions{kReactionNames, ElectrifiedReaction::kNone};

void add(float* seconds, float delta) { *seconds = canonical(*seconds + delta); }
void add_once_begun(float* seconds, float delta) { if (0 <= *seconds) add(seconds, delta); }
void count_down(float* seconds, float delta) {
    if (!(0 < *seconds)) return;
    const float left = canonical(*seconds - delta);
    *seconds = left > 0 ? left : 0.0f;
}
void add_to_one(bool holds, float* held, float* not_held, float delta) {
    add(holds ? held : not_held, delta);
    *(holds ? not_held : held) = 0;
}

// The shape that counts of what moves so, and how wide and high the box around it is.
const Shape* shape_of(const CEntity& entity, Way way) {
    const auto* const moves = dynamic_cast<const CCharacterMovement*>(entity.way(way));
    return moves ? moves->shape() : nullptr;
}
Vector2 size_of(const Shape& shape) {
    const Bounds3 box = const_cast<Shape&>(shape).box(shape.m_place);
    return {canonical(box.most.x - box.least.x), canonical(box.most.y - box.least.y)};
}

// Along a path, faster than it is told to. In 0x0025B630, with 0x003A1800
bool goes_too_fast(const CEntity& entity) {
    const auto* const movement = dynamic_cast<const CMovementComponent*>(entity.way(Way::kMovement));
    const CAINavigationComponent* const navigation = navigation_of(entity);
    const auto* const follows = navigation ? dynamic_cast<const FollowingMode*>(navigation->mode()) : nullptr;
    if (!movement || !follows || !follows->wanted()) return false;
    return !(canonical(movement->real_speed_length * 0.97f) <= canonical(movement->CMovementComponent::motion_speed() * *follows->wanted()));
}

}  // namespace

const LevelPath* level_path(const char* name) {
    const auto* const scenario = static_cast<const Scenario*>(game_entities().m_scenario);
    return scenario && *name ? find(scenario->m_paths, StringId(name)) : nullptr;
}

const LevelShape* level_shape(const char* name) {
    const auto* const scenario = static_cast<const Scenario*>(game_entities().m_scenario);
    return scenario && *name ? find(scenario->m_shapes, StringId(name)) : nullptr;
}

void CCharClassAIComponent::declare(Declare<CCharClassAIComponent>& d) {
    using C = CCharClassAIComponent;
    d.field<&C::m_life>("m_sLife", "");
    d.field<&C::m_defeated_class>("m_sDefeatedEnemyClass", "");
    d.property<&C::m_least_chase>("m_fChaseMinDistance", 150.0f);
    d.property<&C::m_most_chase>("m_fChaseMaxDistance", 442.0f);
    d.property<&C::m_electric_area>("m_bUseElectricAreaAttackFX", false);
    d.property<&C::m_electric_area_most>("m_fElectricAreaAttackMaxDist", -1.0f);
    d.property<&C::m_short_distance>("m_fShortDistance", -1.0f);
    d.property<&C::m_long_distance>("m_fLongDistance", -1.0f);
    d.field<&C::m_uses_target_place>("m_bUseTargetPos", false);
    d.property<&C::m_sleeps_out_of_view>("m_bSuspendIfNotInFrustum", true);
    d.property<&C::m_melee_height>("m_bWantsAdjustHeightOnMelee", false);
    d.property<&C::m_melee_camera>("m_bWantsMeleeCamera", true);
    d.property<&C::m_melee_camera_z>("m_fMeleeCameraMinExtraZDist", 1400.0f);
    d.property<&C::m_melee_camera_for>("m_fMeleeCameraTime", -1.0f);
    d.property<&C::m_counter_camera_z>("m_fMeleeCounterCameraMinExtraZDist", 1200.0f);
    d.field<&C::m_lock_node>("m_sAutoLockOnNode", "");
    d.field<&C::m_crazy_end_action>("m_sCrazyEndAnim", "crazyend");
    d.field<&C::m_electrified_end_action>("m_sElectrifiedPushEndAnim", "relax");
    d.choice<&C::m_electrified_reaction, kReactions>("m_eLightningArmorReaction", "None");
    d.field<&C::m_crazy_node>("m_sCrazyFXNode", "");
    d.field<&C::m_crazy_place>("m_vCrazyFXPositionOffset", {0.0f, 0.0f, 0.0f});
    d.field<&C::m_crazy_angles>("m_vCrazyFXRotationOffset", {0.0f, 0.0f, 0.0f});
    d.field<&C::m_electrified_node>("m_sElectrifiedFXNode", "");
    d.field<&C::m_electrified_place>("m_vElectrifiedFXPositionOffset", {0.0f, 0.0f, 0.0f});
    d.field<&C::m_electrified_angles>("m_vElectrifiedFXRotationOffset", {0.0f, 0.0f, 0.0f});
}

void CCharClassBehaviorTreeAIComponent::declare(Declare<CCharClassBehaviorTreeAIComponent>& d) {
    d.field<&CCharClassBehaviorTreeAIComponent::m_tree>("m_sBehaviorTreePath", "");
}
CCharClassBehaviorTreeAIComponent::~CCharClassBehaviorTreeAIComponent() {
    if (g_behavior_tree_files && !m_tree.empty()) g_behavior_tree_files->let_go(m_tree);
}
void CCharClassBehaviorTreeAIComponent::after_reading() {
    if (g_behavior_tree_files && !m_tree.empty()) g_behavior_tree_files->use(m_tree);
    add_presets();
    add_attacks();
}

namespace {
// The state that is begun with, and `then` after it.
template <class Then> void add_two(AIStateMachine& to, CEntity& creature) {
    auto first = std::make_unique<CAIInitialState>();
    auto then = std::make_unique<Then>();
    first->belong_to(creature), then->belong_to(creature);
    first->m_first = Handle<CAIBaseState>(then.get());
    to.m_first = to.m_again = Handle<CAIBaseState>(to.add(std::move(first)));
    to.add(std::move(then));
}
}  // namespace

void CCharClassAIComponent::add_states(AIStateMachine& to, CEntity& creature) const { add_two<CAIIdleState>(to, creature); }
void CCharClassBehaviorTreeAIComponent::add_states(AIStateMachine& to, CEntity& creature) const { add_two<CAIBehaviorTreeState>(to, creature); }

const StringId& any_flesh_sound() {
    static const StringId kOne("weapons/singleshot_fleshimpact_01.wav"), kTwo("weapons/singleshot_fleshimpact_02.wav"), kThree("weapons/singleshot_fleshimpact_03.wav");
    return any_of({&kOne, &kTwo, &kThree});
}

const StringId& any_shield_sound() {
    static const StringId kOne("weapons/singleshot_shieldimpact_01.wav"), kTwo("weapons/singleshot_shieldimpact_02.wav"), kThree("weapons/singleshot_shieldimpact_03.wav");
    return any_of({&kOne, &kTwo, &kThree});
}

Struck CCharClassAIComponent::struck_by_action(const CEntity& own) const {
    if (is_frozen(own)) return m_struck_frozen;
    return action_has(own, "Allow Crazy") ? Struck::kCrazy : Struck::kPushed;
}

const char* CAIComponent::side_away_from(const Vector2& toward) const {
    if (!own() || own()->m_follows != CCharClassAIComponent::Follows::kWalls) return crt::gt_or_nan(toward.x, 0) ? "left" : "right";
    const Matrix& stands = entity->place.matrix();
    return crt::lt_or_nan(canonical(canonical(-stands.rows[1][1] * toward.x) + canonical(stands.rows[0][1] * toward.y)), 0) ? "left" : "right";
}

// By how far its action alone wouldn't bring it there, over the time that the action takes. No file of the cartridge asks for it. With 0x00345DB4, 0x00345D44
void CAIComponent::go_to_height_of(const CEntity& her) {
    constexpr int32_t kHardly = 0x34000000;
    if (!own() || !own()->m_melee_height || !entity->way(Way::kAnimation) || !action_has(*entity, "Flying")) return;
    auto* const movement = dynamic_cast<CMovementComponent*>(entity->way(Way::kMovement));
    const CAnimationComponent* const animation = animation_of(*entity);
    const Action* const action = movement && animation ? animation->action_in("FullBody") : nullptr;
    if (!action || std::bit_cast<int32_t>(action->seconds) <= kHardly) return;   // FIX (A): without an action the original reads through null
    const float ends = canonical(entity->place.place().y + animation->way_of(*action, entity->place.angles()).y);
    movement->push = {0, canonical(canonical(her.place.place().y - ends) / action->seconds), 0};
    movement->push_leaves = {1, 1, 1};
    movement->push_seconds = action->seconds;
}

void CAIComponent::thrown_back(CEntity& by, uint32_t blow) {
    m2C4 = 0;
    m_thrown_by = blow;
    go_to_height_of(by);
    if (auto* const movement = dynamic_cast<CEnemyMovement*>(entity->way(Way::kEnemyMovement))) movement->turn_to_player();
}

bool CAIComponent::push(CEntity& by) {
    constexpr float kSoon = 0x1.19999ap+1f;              // seconds, 2.2
    if (!entity->way(Way::kAnimation) || action_has(*entity, "Ignore Push")) return false;
    push_begins(by);
    const Vector3 from = foot_of(by), at = entity->place.place();
    const std::string side = side_away_from({canonical(from.x - at.x), canonical(from.y - at.y)});
    bool of_no_side = false;
    const auto plays = [&](const char* name) {
        if (start_action(*entity, (side + name).c_str(), kAgain)) return true;
        return of_no_side = start_action(*entity, name, kAgain);
    };
    bool is_pushed = false;
    if (action_has(*entity, "Crazy")) {
        is_pushed = plays("crazypush");
    } else {
        if (m2C8 != -1.0f && plane::whole(m2C8) < plane::whole(kSoon)) is_pushed = plays("pushshort");
        is_pushed = is_pushed || plays("push");
    }
    auto* const movement = is_pushed ? dynamic_cast<CMovementComponent*>(entity->way(Way::kMovement)) : nullptr;
    if (!movement) return is_pushed;
    movement->set_speed({0, 0, 0});
    if (auto* const creatures = dynamic_cast<CEnemyMovement*>(movement)) {
        creatures->turn_to_player();
        if (of_no_side) entity->place.take_angles(creatures->angles_on_path()), entity->was_turned = true;
    }
    return true;
}

void CAIComponent::declare(Declare<CAIComponent>& d) {
    using C = CAIComponent;
    d.function<&C::add_preset_path>("AddPresetLogicPath");
    d.function<&C::add_idle_path>("AddIdleLogicPath");
    d.function<&C::add_landmark>("AddLandmark");
    d.property<&C::shown_placeholder, &C::set_placeholder>("bPlaceholder", true);
    d.told<&C::add_value>("AddBlackboardParam", "s");
    d.field<&C::m_forced_attack>("m_sForcedAttack", "");
    d.field<&C::m_forced_preset>("m_iForcedAttackPreset", 0);
    d.function<&C::use_polygons>("SetNavPathPolyGenerationType");
    d.property<&C::m_no_attacks>("m_bIgnoreAttack", false);
}
void CBehaviorTreeAIComponent::declare(Declare<CBehaviorTreeAIComponent>&) {}

uint32_t CAIComponent::section() {
    static const StringId kParams("Params");
    return kParams.hash();
}

CEntity* target_of(const CEntity& entity) {
    CEntity* const player = game_entities().m_player.get();
    return player == &entity ? nullptr : player;
}

CAIComponent::~CAIComponent() {
    delete m_states;
    if (g_nav_mesh) g_nav_mesh->stop_listening(*this);
    if (m_uses_electric_ground) shared_effects().m_electric_ground.drop();
}

void CAIComponent::take_settings(CCharClassComponent* its, bool its_own) {
    CComponent::take_settings(its, its_own);
    m_own = dynamic_cast<const CCharClassAIComponent*>(its);
    if (m_own && m_own->m_electric_area && !m_uses_electric_ground) m_uses_electric_ground = true, shared_effects().m_electric_ground.use();
}

void CAIComponent::start() {
    m1A4 = 0;
    for (CAttack* const each : m_attacks) each->m_entity = entity;
    delete m_states;
    m_states = nullptr;
    if (!m_own) return;
    m_may_sleep = m_own->m_sleeps_out_of_view;
    m_states = new AIStateMachine;
    m_own->add_states(*m_states, *entity);
}

void CAIComponent::came_from_point() {
    if (CScriptComponent* const script = script_of(*entity)) script->call_own("OnSpawned");
}

// Left out: "PreBeginPlay" and "ConfigureEnemyDef" of its script (0x00203D84).
void CAIComponent::turned_on() {
    if (g_nav_mesh) g_nav_mesh->listen(*this);
    if (m_own && !m_own->m_waits_for_turn) return;
    attack_turns().join(*entity);
    attack_turns().choose();
}

// Left out: the function "BeginPlay" of its script.
void CAIComponent::begin_play() {
    if (!m_own || m_own->m_waits_for_turn) attack_turns().choose();
    m_path.clear();
    m_path.close();
}

void CAIComponent::let_attack_go(bool /*given_up*/) {
    if (m_chosen && dynamic_cast<const CAttackPreset_Default*>(m_chosen->preset(m_preset))) m_chosen = nullptr, m_is_other = false;
}

bool CAIComponent::keeps_attack() const {
    const auto* const state = m_states ? dynamic_cast<const CAIState*>(m_states->m_now.get()) : nullptr;
    return state && state->keeps_attack();
}

bool CAIComponent::choose_ahead() {
    const auto* const part = dynamic_cast<const CAIAttackComponent*>(entity->way(Way::kAIAttack));
    if (m_chosen || (part && part->m_attacks) || !m_states) return false;
    const auto* const state = dynamic_cast<const CAIState*>(m_states->m_now.get());
    m_chosen = state ? state->choose_attack() : nullptr;
    if (m_chosen) m_is_other = false;
    return m_chosen;
}

// The same one may come again. The one it takes may wait for as long as it does. The target's distance counts only to the side. docs/attacks.md, "When it waits too long for its attack"
void CAIComponent::wait_for_attack(float delta) {
    if (!m_chosen) {
        m_waited = 0;
        return;
    }
    m_waited = canonical(m_waited + delta);
    const auto* const part = dynamic_cast<const CAIAttackComponent*>(entity->way(Way::kAIAttack));
    if (!m_own || !m_chosen->m_its || m_is_other || !part || part->m_attacks) return;
    const auto* const preset = dynamic_cast<const CAttackPreset_Default*>(m_chosen->preset(m_preset));
    if (!preset || !(preset->m_abuse_time >= 0) || !(m_waited >= preset->m_abuse_time)) return;
    const CEntity* const target = target_of(*entity);
    AttackAsked asked{.m_own = entity, .m_abused = true, .m_done = &m_done};
    asked.m_far = asked.m_near = target ? std::fabs(canonical(target->place.place().x - entity->place.place().x)) : 0;
    CAttack* const other = choose_attack(asked, true);
    AttackAsked anywhere{.m_own = entity, .m_done = &m_done};
    if (other && find_attacks(anywhere, m_preset) && std::find(anywhere.m_may.begin(), anywhere.m_may.end(), other) != anywhere.m_may.end()) m_chosen = other, m_is_other = true;
    else AttackTurns::give_up(*entity);
}

float CAIComponent::distance_for_attacks(const CEntity& target) const {
    const Vector3 here = entity->place.place(), there = target.place.place();
    const float x = canonical(here.x - there.x), y = canonical(here.y - there.y);
    if (m_own && m_own->m_follows == CCharClassAIComponent::Follows::kGround) return std::fabs(x);
    return canonical(std::sqrt(canonical(canonical(x * x) + canonical(y * y))));
}

float CAIComponent::rank(float distance) const {
    const float its = canonical(distance * 0.01f);
    return 0 < m1D4 ? canonical(m1D8 * its) : its;
}

void CAIComponent::pre_begin_play() {
    entity->m38 |= 2;
    if (!m_states) return;
    for (const auto& each : m_states->m_states) each->prepare();
}

void CAIComponent::has_hurt(CEntity&, const Hit&) {
    static const StringId kHurt("bEntityImpacted");
    m_values.set(section(), kHurt, true);
}

void CAIComponent::met(const Touch& touch) const {
    if (auto* const attack = dynamic_cast<CAIAttackComponent*>(entity->way(Way::kAIAttack))) attack->met(touch);
}

void CAIComponent::met_wall(const Touch& touch) const {
    if (auto* const attack = dynamic_cast<CAIAttackComponent*>(entity->way(Way::kAIAttack))) attack->met_wall(touch);
}

CAttack* CAIComponent::attack_named(const String& name) const {
    const StringId wanted(name.c_str());
    for (CAttack* const each : m_attacks)
        if (each->name() == wanted) return each;
    return nullptr;
}

bool CAIComponent::find_attacks(AttackAsked& asked, int32_t preset) const {
    asked.m_may.clear();
    for (CAttack* const each : m_attacks)
        if (each->may_be_chosen(asked, preset)) asked.m_may.append(each);
    return !asked.m_may.empty();
}

namespace {

float share() { return canonical(float(crt::random() & 0x7FFF) * 0x1.0002p-15f); }

// Of those that may begin only the ones with such a preset stay, and one is drawn by their chances, which goes to the front. Those without a chance that come before it go too.
void draw_first(AttackAsked& asked, int32_t preset) {
    List<CAttack*>& may = asked.m_may;
    may.resize(uint32_t(std::remove_if(may.begin(), may.end(), [&](const CAttack* each) { return !each->preset(preset); }) - may.begin()));
    const auto chance = [&](const CAttack* each) { return each->preset(preset)->chance(asked); };
    float all = 0, so_far = 0;
    for (const CAttack* const each : may) all = canonical(all + chance(each));
    const float drawn = canonical(share() * all);
    for (uint32_t i = 0; i < may.size();) {
        const float its = chance(may.begin()[i]);
        if (!(its > 0)) {
            may.remove_at(i);
            continue;
        }
        so_far = canonical(so_far + its);
        if (so_far > drawn) {
            std::rotate(may.begin(), may.begin() + i, may.begin() + i + 1);
            break;
        }
        ++i;
    }
}

}  // namespace

// The attack that it made last isn't drawn, but goes to the end if its preset has a chance. The one that is drawn goes to the front; but then each of its last attacks, from the oldest on, goes to the end every
// second time, so that one may, too.
void CAIComponent::order_attacks(AttackAsked& asked, int32_t preset, bool by_distance) const {
    if (!asked.m_own) return;
    List<CAttack*>& may = asked.m_may;
    const auto chance = [&](const CAttack* each) { return each->preset(preset)->chance(asked); };
    const auto last_done = [&](uint32_t i) { return const_cast<CAttack*>(asked.m_done->begin()[i].m_attack); };
    const uint32_t done = asked.m_done ? asked.m_done->size() : 0;

    CAttack* last = done ? last_done(done - 1) : nullptr;
    if (CAttack** const at = std::find(may.begin(), may.end(), last); at != may.end()) may.remove_at(uint32_t(at - may.begin()));
    else last = nullptr;

    draw_first(asked, preset);
    for (uint32_t i = 0; i < done; ++i) {
        CAttack** const at = std::find(may.begin(), may.end(), last_done(i));
        if (at != may.end() && share() > 0.5f) std::rotate(at, at + 1, may.end());
    }

    const CEntity* const target = by_distance ? target_of(*asked.m_own) : nullptr;
    if (target) {
        const Vector3 there = target->place.place(), here = asked.m_own->place.place();
        const float x = canonical(there.x - here.x), y = canonical(there.y - here.y), z = canonical(there.z - here.z);
        const float away = canonical(std::sqrt(canonical(canonical(canonical(x * x) + canonical(y * y)) + canonical(z * z))));
        const float outside = canonical(target->mC0 + asked.m_own->mC0);
        std::stable_partition(may.begin(), may.end(), [&](const CAttack* each) {
            const float least = each->m_its->least_distance(*entity), most = each->m_its->most_distance(*entity);
            return (least > 0 ? canonical(outside + least) : away) <= away && (most > 0 ? canonical(outside + most) : away) >= away;
        });
    }
    if (last && last->preset(preset) && chance(last) > 0) may.append(last);
}

// FIX (A): an attack without settings counts as one with nothing in them; the original reads through null.
void CAIComponent::order_varied(AttackAsked& asked, int32_t preset, uint32_t in_a_row, uint32_t left_out) const {
    List<CAttack*>& may = asked.m_may;
    if (!asked.m_own || may.size() < 2) return;
    draw_first(asked, preset);
    const uint32_t done = asked.m_done ? asked.m_done->size() : 0;
    const auto made = [&](uint32_t ago) { return asked.m_done->begin()[done - 1 - ago].m_attack; };
    uint32_t same = 0;
    while (same < done && same < in_a_row && made(same) == made(0)) ++same;
    if (same && same == in_a_row)
        if (CAttack** const at = std::find(may.begin(), may.end(), made(0)); at != may.end()) may.remove_at(uint32_t(at - may.begin()));
    for (CAttack** each = may.begin(); each != may.end(); ++each) {
        const CCharClassAttack* const its = (*each)->m_its;
        uint32_t ago = 0;
        for (; ago < done; ++ago) {
            const CAttack* const other = made(ago);
            if (other == *each || (its && other->m_its && !other->m_its->m_alike.empty() && other->m_its->m_alike == its->m_alike)) break;
        }
        if (ago < (its && its->m_left_out > 0 ? uint32_t(its->m_left_out) : left_out)) continue;
        std::rotate(may.begin(), each, each + 1);
        return;
    }
}

CAttack* CAIComponent::choose_attack(AttackAsked& asked, bool by_distance) const {
    if (!find_attacks(asked, m_preset)) return nullptr;
    order_attacks(asked, m_preset, by_distance);
    return asked.m_may.empty() ? nullptr : asked.m_may.begin()[0];
}

void CAIComponent::remember(const CAttack& attack) {
    if (m_done.size() > 9) m_done.remove_at(0);
    m_done.append({&attack, game_entities().game_time()});
}

const Touch* CAIComponent::ground_touch() const {
    const auto* const movement = dynamic_cast<const CEnemyMovement*>(entity->way(Way::kEnemyMovement));
    return movement ? &movement->kept_touch : nullptr;
}

Collider* CAIComponent::spawn_shape() const {
    const CSpawnPointComponent* const point = entity->way(Way::kLife) ? point_of(*entity) : nullptr;
    return point ? point->m_area.get() : nullptr;
}

StringId CAIComponent::spawn_route() const {
    const CSpawnPointComponent* const point = entity->way(Way::kLife) ? point_of(*entity) : nullptr;
    return point ? point->m_route : StringId("");
}

// Among polygons each closed one counts by itself.
bool CAIComponent::is_inside_spawn_shape(const CEntity& who, bool whole) const {
    Collider* const area = spawn_shape();
    if (!area) return true;
    auto* const moves = dynamic_cast<CCharacterMovement*>(who.way(Way::kMovement));
    Collider* const its = moves ? moves->collider() : nullptr;
    if (area->m_shape->kind() != ShapeKind::kPolygons) return its && shapes_touch(*area, *its, 0);
    const Vector3 place = who.place.place();
    const List<Polygon>& polygons = static_cast<const PolygonsShape&>(*area->m_shape).m_polygons;
    if (std::ranges::none_of(polygons, [&place](const Polygon& each) { return each.m_closed && polygon_holds(each, {place.x, place.y}); })) return false;
    return !whole || (its && !shapes_touch(*area, *its, kOutlinesOnly));
}

// FIX (A): without settings or a movement the original reads through null.
void CAIComponent::polygon_changed(uint16_t number) {
    if (!m_own || (!m_own->m_hears_all_blocks && std::ranges::find(m_path.m_polygons, number) == m_path.m_polygons.end())) return;
    m_path_is_old = true;
    if (auto* const movement = dynamic_cast<CEnemyMovement*>(entity->way(Way::kEnemyMovement))) movement->find_ground_again();
}

// FIX (A): without settings, or a file of the level's polygons, the original reads through null.
void CAIComponent::find_path_along_ground() {
    using Follows = CCharClassAIComponent::Follows;
    constexpr float kLeastUp = 0x1.666666p-1f;       // from 0x002592DC
    static const StringId kElectric("electrify");
    m_path_is_old = true;
    if (m_keeps_path || action_has(*entity, "Ignore Generate Navigable Path")) return;
    m_path.clear();
    auto* const movement = dynamic_cast<CEnemyMovement*>(entity->way(Way::kEnemyMovement));
    if (!m_own || m_own->m_follows == Follows::kNothing || (m_uses_polygons && m_own->m_follows != Follows::kWalls) || !g_nav_mesh) return;
    const Touch* const under = ground_touch();
    if (!movement || !movement->its || !under || !under->m_collider) return;
    const Contact& ground = under->m_contact;
    GroundAsked asked;
    asked.stands_at = movement->its->along_ground ? movement->walk.m_at : Vector2{ground.m_at.x, ground.m_at.y};
    const Vector3 middle = entity->place.place();
    asked.middle = {middle.x, middle.y};
    asked.up = {ground.m_normal.x, ground.m_normal.y};
    asked.least_up = m_own->m_follows == Follows::kGround ? kLeastUp : -1.0f;
    asked.most_after = m_most_after, asked.most_before = m_most_before;
    asked.route = g_nav_mesh->route(spawn_route());
    if (!movement->collider()) movement->find_collider();
    asked.radius = movement->half_side();
    PathEnd after, before;
    if (m_uses_polygons) {
        const auto* const shape = dynamic_cast<const PolygonsShape*>(under->m_collider->m_shape.get());
        PolygonAsked along;
        along.outline = shape ? polygon_of(*shape, under->m_edge) : nullptr, along.edge = under->m_edge & 0xFFFF;
        along.stands_at = {ground.m_at.x, ground.m_at.y};
        along.half_side = asked.radius;
        along.most_after = m_most_after, along.most_before = m_most_before;
        const CSpawnPointComponent* const point = entity->way(Way::kLife) ? point_of(*entity) : nullptr;
        along.within = point ? point->m_within.get() : nullptr;
        if (!follow_polygon(along, m_path)) return;
    } else if (!find_ground_path(*g_nav_mesh, asked, m_path, after, before)) {
        return;
    }
    m_path_is_old = false;
    m1B8 = 0;
    if (auto* const colliders = m_own->m_electric_area ? dynamic_cast<CCollisionComponent*>(entity->way(Way::kCollision)) : nullptr) {
        colliders->remove(kElectric);
        GroundPath near;                             // no farther than its settings say, which counts only where that is all round
        asked.least_up = -1.0f, asked.most_after = asked.most_before = m_own->m_electric_area_most;
        const bool all_round = 0 < m_own->m_electric_area_most && find_ground_path(*g_nav_mesh, asked, near, after, before) && after == PathEnd::kAllRound;
        find_electric_area(all_round ? near : m_path, movement->half_side(), m_electric);
        Collider& its = colliders->add(kElectric, kElectric, kDamage, "POLYCOLLECTION2D");
        static_cast<PolygonsShape&>(*its.m_shape).m_polygons.append(m_electric.m_outline);
        its.m_bounds_are_old = true;
        its.m8A = false;                             // it does nothing yet
    }
    movement->take_path(m_path);
}

void CBehaviorTreeAIComponent::take_values_of_tree() {
    const auto* const its = dynamic_cast<const CCharClassBehaviorTreeAIComponent*>(own());
    const BehaviorTreeFile* const file = its && g_behavior_tree_files ? g_behavior_tree_files->find(its->m_tree) : nullptr;
    if (file) m_values.take_from(&file->values, Blackboard::Take::kAll);
}

void CAIComponent::happened(int16_t kind, NamedValues* arguments) {
    auto* const state = m_states ? dynamic_cast<CAIState*>(m_states->m_now.get()) : nullptr;
    if (kind == 7) {
        static const StringId kAction("Action"), kFrame("Frame");
        String action;
        int32_t frame = -1;
        if (!arguments) return;                      // FIX (A): the original reads through null, here and at 25
        arguments->get(kAction.hash(), &action);
        arguments->get(kFrame.hash(), &frame);
        if (!*action.c_str() || !may_follow(*arguments)) return;
        if (auto* const attacks = dynamic_cast<CAIAttackComponent*>(entity->way(Way::kAIAttack))) attacks->start_attack(-1.0f, StringId(action.c_str()), kOnlyAfter, true, frame);
    } else if (kind == 25) {
        static const StringId kFunction("CallbackName"), kState("AIState");
        CScriptComponent* const script = script_of(*entity);
        String function, wanted;
        if (!script || !arguments) return;
        arguments->get(kFunction.hash(), &function);
        arguments->get(kState.hash(), &wanted);
        const CClass* const type = *function.c_str() && *wanted.c_str() ? class_table().find(wanted) : nullptr;
        if (type && state && is_a(*state, type)) script->call_any(function.c_str(), {entity->name.c_str()});
    } else if (state) {
        state->happened(kind, arguments);
    }
}

void CAIComponent::enable(bool on) {
    if (!on && entity && entity->actor_class && entity->actor_class->m_ai_goes_on) {
        const CEntity* const her = game_entities().m_player.get();
        const CGrabComponent* const holds = her ? grab_of(*her) : nullptr;
        if (holds && holds->is_in_grab()) return;
    }
    CComponent::enable(on);
}

void CAIComponent::renew() {
    CComponent::renew();
    m_no_attacks = m8C8 = false;
    m8CC = -1.0f, m8C4 = 0;
    m_reached = m_target_there = false;
    m_target_side = -1;
    m_reached_for = m_unreached_for = m_there_for = m_not_there_for = 0;
    m198 = m228 = 0;
    if (m_states) m_states->begin_again();
    m_done.clear();
    m_values.clear();
    m1A4 = 0, m1A0 = true;
    if (m_own) m_may_sleep = m_own->m_sleeps_out_of_view;
    m_began_at = entity->place.place();
    m2C4 = m2C8 = m2CC = m_since_electrified = m_most_after = m_most_before = -1.0f;
    m_path_is_old = m_keeps_path = false;
    m_path_is_limited = false;
    m_since_hurt = m_since_impact = m_before_impact = m1B4 = m1B8 = -1.0f;
    m_preset = 0;
    m_preset_paths.clear();
    m_idle_paths.clear();
    m_landmarks.clear();
    set_placeholder(true);
    m_forced_attack = StringId("");
    m_forced_preset = m810 = 0;
    m_shows_crazy = false;
}

void CAIComponent::set_placeholder(bool on) {
    static const StringId kPart("placeholder");      // @ 0x0075CA28
    if (m_placeholder == on) return;
    m_placeholder = on;
    if (auto* const model = static_cast<CModelUpdaterComponent*>(entity->way(Way::kModelUpdater))) model->show_part(kPart, on);
}

void CAIComponent::put_away() { electrify(0); }

void CAIComponent::turned_off() {
    attack_turns().leave(*entity);
    if (g_nav_mesh) g_nav_mesh->stop_listening(*this);
    if (CAINavigationComponent* const navigation = navigation_of(*entity)) {
        NavigationOrder stand;
        stand.kind = NavigationOrder::Kind::kStand;
        stand.how_much = 0.0f;
        stand.place = entity->place.place();
        navigation->order(stand, true);
    }
    const CAnimationComponent* const plays = animation_of(*entity);
    if (plays && action_has(*entity, "Can Blend to Relax")) start_action(*entity, plays->m_default.c_str(), kOnlyAfter);
}

void CAIComponent::electrify(float seconds) {
    static const StringId kLightning("lightning"), kFile("system/fx/hits/lightningarmorhit.bcptl");
    const float before = m_electrified_for;
    m_electrified_for = seconds < 0 ? 0.0f : seconds;
    auto* const effects = dynamic_cast<CFXComponent*>(entity->way(Way::kFX));
    if (m_electrified_for > 0) {
        if (!(before > 0) && effects && m_own) effects->show_with_joint(kLightning, kFile, m_own->m_electrified_node.c_str(), m_own->m_electrified_place, m_own->m_electrified_angles);
    } else if (before > 0) {
        if (m_own && action_has(*entity, "Electrified")) start_action(*entity, m_own->m_electrified_end_action.c_str(), kOnlyAfter);
        if (effects) effects->end_and_let_go(kLightning);
    }
}

void CAIComponent::struck_away(CEntity& by) {
    constexpr float kQuarterTurn = 0x1.921fb6p+0f, kNearFloor = 50, kDown = 100000, kLeast = 0x1p-23f, kUpward = 0x1.0624dep-10f;
    constexpr uint32_t kGround = 1;
    if (!entity->way(Way::kAnimation)) return;
    const std::string side = canonical(entity->place.place().x - by.place.place().x) < 0 ? "left" : "right";
    if (start_action(*entity, (side + "impact").c_str(), kOnlyAfter) || !start_action(*entity, "impact", kOnlyAfter)) return;
    auto* const moves = dynamic_cast<CMovementComponent*>(entity->way(Way::kMovement));
    if (!moves) return;
    const Vector3 at = entity->place.place();
    SegmentShape down;
    down.m_from = {at.x, at.y}, down.m_to = {at.x, canonical(at.y - kDown)};
    NearestTouch floor(at);
    bool is_near_floor = false;
    if (g_level_shapes->m_space.test_shape(kGround, down, place_and_scale({0, 0, 0}, {1, 1, 1}), &floor)) {
        const float foot = canonical(at.y - canonical(entity->mCC.y * 0.5f)), its = floor.m_touch.m_contact.m_at.y;
        is_near_floor = canonical(its + kNearFloor) > foot && canonical(its - kNearFloor) < foot;
    }
    const float x = canonical(at.x - by.place.place().x), y = canonical(at.y - by.place.place().y);
    if (plane::whole(canonical(canonical(x * x) + canonical(y * y))) <= plane::whole(kLeast)) return;
    Vector3 speed{0, 0, 0};
    if (const auto* const theirs = dynamic_cast<const CMovementComponent*>(by.way(Way::kMovement)); theirs && 0 <= canonical(x * theirs->real_speed.x)) {
        speed.x = canonical(theirs->real_speed.x * 0.75f);
        speed.y = canonical(theirs->real_speed.y * (is_near_floor ? 0.5f : 0.25f));
        if (!(speed.y > 0)) speed.y = 0;
    }
    moves->has_gravity = false;
    entity->face({0, x > 0 ? -kQuarterTurn : kQuarterTurn, 0});
    moves->set_speed(speed);
    if (plane::whole(speed.y) > plane::whole(kUpward) && !moves->in_air) moves->in_air = true, moves->air_changed();
    moves->m80 = false;
}

void CAIComponent::armor_throws(CEntity& by) {
    if (auto* const life = dynamic_cast<CEnemyLifeComponent*>(entity->way(Way::kEnemyLife))) life->m_died_of = kEnergyShield;
    struck_away(by);
}

void CAIComponent::shocked(CEntity& by, float seconds, float damage, const Touch& touch) {
    m_since_electrified = 0;
    if (seconds > 0) electrify(seconds > m_electrified_for ? seconds : m_electrified_for);
    CLifeComponent* const life = life_of(*entity);
    if (!(damage > 0) || !life) return;
    Hit hit;
    hit.m_damage = damage, hit.m_by = &by, hit.m_kinds = kEnergyShield;
    hit.m_touched = touch.m_collider.get(), hit.m_edge = touch.m_edge, hit.m_contact = touch.m_contact;
    hit.m_without_reaction = hit.m_without_turn = true;
    life->hit(hit);
}

// FIX (A): a preset below 0 is passed over.
void CAIComponent::add_preset_path(float preset, const char* path) {
    const int32_t number = crt::to_s32(preset);
    if (!m_own || number < 0 || number >= m_own->m_presets || !level_path(path)) return;
    m_preset_paths[uint32_t(number)].append(String(path));
}
void CAIComponent::add_idle_path(const char* path) {
    if (level_path(path)) m_idle_paths.append(String(path));
}

const List<String>& CAIComponent::paths_of_preset() const {
    static const List<String> kNone;
    return m_preset >= 0 && uint32_t(m_preset) < m_preset_paths.size() ? m_preset_paths.begin()[m_preset] : kNone;
}

int32_t CAIComponent::nearest_path(const List<String>& names) const {
    constexpr float kFar = 0x1.fffffep127f;
    const int32_t count = int32_t(names.size());
    const int32_t start = count ? crt::divide(crt::random() & 0x7FFF, count).remainder : 0;
    const CEntity* const target = target_of(*entity);
    int32_t with_target = -1, other = -1;
    float least_with = kFar, least_other = kFar;
    for (int32_t i = 0; i < count; ++i) {
        const int32_t at = (start + i) % count;
        const LevelPath* const path = level_path(names.begin()[at].c_str());
        float away = kFar;
        if (path && target && path->lines.size() == 1) {
            const Bounds3 its = path->bounds(0);
            const float x = target->place.place().x;
            const float half = canonical(canonical(its.most.x - its.least.x) * 0.5f);
            away = std::fabs(canonical(canonical(its.least.x + half) - x));
            if (its.least.x <= x && its.most.x >= x) {
                if (away < least_with) least_with = away, with_target = at;
                continue;
            }
        }
        if (away < least_other) least_other = away, other = at;
    }
    return with_target != -1 ? with_target : other;
}

const LevelPath* CAIComponent::choose_path() const { return choose_of(paths_of_preset()); }

const LevelPath* CAIComponent::choose_of(const List<String>& names) const {
    if (names.empty()) return nullptr;
    int32_t which = nearest_path(names);
    if (which < 0) which = crt::divide(crt::random() & 0x7FFF, int32_t(names.size())).remainder;
    return level_path(names.begin()[which].c_str());
}

const LevelPath* CAIComponent::choose_idle_path() const {
    const List<String>& names = idle_paths();
    if (names.empty()) return nullptr;
    return level_path(names.begin()[crt::divide(crt::random() & 0x7FFF, int32_t(names.size())).remainder].c_str());
}

bool CAIComponent::is_level_path(const char* name) { return level_path(name); }

const LevelPath* CAIComponent::path_in_front() const {
    const float x = entity->place.place().x, angle = entity->place.angles().y;
    const LevelPath* nearest = nullptr;
    float least = 0x1.fffffep127f;
    for (const String& name : paths_of_preset()) {
        const LevelPath* const path = level_path(name.c_str());
        if (!path || path->lines.size() != 1) continue;
        const Bounds3 its = path->bounds(0);
        const float middle = canonical(canonical(its.least.x + its.most.x) * 0.5f);
        if (!((angle > 0 && middle > x) || (angle < 0 && middle < x))) continue;
        const float away = std::fabs(canonical(middle - x));
        if (away < least) least = away, nearest = path;
    }
    return nearest;
}

bool CAIComponent::target_is_over(const LevelPath& path) const {
    const CEntity* const target = target_of(*entity);
    if (!target || path.lines.size() != 1) return false;
    const Bounds3 its = path.bounds(0);
    const float x = target->place.place().x;
    return its.least.x <= x && its.most.x >= x;
}

void CAIComponent::add_landmark(const char* name, const char* place) { m_landmarks.append({String(name), String(place)}); }

void CAIComponent::add_value(MemoryStream& given) {
    char name[MemoryStream::kText + 1], text[MemoryStream::kText + 1];
    given.read_text(name);
    float number = 0;
    bool yes = false;
    Vector3 where{0, 0, 0};
    switch (name[0]) {
        case 'i': given.read(&number, sizeof number), m_values.set(section(), StringId(name), crt::to_s32(number)); break;
        case 'f': given.read(&number, sizeof number), m_values.set(section(), StringId(name), number); break;
        case 'b': given.read(&yes, sizeof yes), m_values.set(section(), StringId(name), yes); break;
        case 's': given.read_text(text), m_values.set(section(), StringId(name), String(text)); break;
        case 'v': given.read(&where, sizeof where), m_values.set(section(), StringId(name), where); break;
    }
}

HitResult CAIComponent::met_hit(Hit&) {
    if (entity->sleeps) entity->sleeps = m_may_sleep = false;
    m_was_impacted = true;
    return HitResult::kNothing;
}

void CAIComponent::look_for_target(bool* reached, bool* there, int32_t* on_side) {
    using Follows = CCharClassAIComponent::Follows;
    const CEntity* const target = target_of(*entity);
    *reached = *there = target != nullptr;
    *on_side = -1;
    if (!target || !m_own || m_own->m_follows == Follows::kNothing || m_path.lines() == 0) return;
    const Vector2 at = plane::xy(target->place.place());
    float aside = 0, high = 0;                       // the target is over a line also with a part of its width or the creature's
    const Shape *const own = shape_of(*entity, Way::kMovement), *const hers = shape_of(*target, Way::kPlayerMovement);
    if (own && hers) {
        const Vector2 mine = size_of(*own), its = size_of(*hers);
        aside = canonical(canonical(mine.x * 0.5f) + canonical(its.x * 0.5f));
        high = canonical(mine.y + canonical(its.y * 0.5f));
    }
    if (target->way(Way::kSamusMovement) && action_has(*target, "Hang")) high = canonical(m_own->m_reaches_hanging + high);
    float nearest = 0x1.fffffep127f;
    if (m_own->m_follows == Follows::kWalls) {
        const auto same = [](const Vector2& a, const Vector2& b) { return plane::near(a.x, b.x, 0.001f) && plane::near(a.y, b.y, 0.001f); };   // @ 0x00522ED0
        float share;
        Vector2 on_path{0, 0};
        *on_side = m_path.nearest(at, &share, &on_path);
        *there = *on_side >= 0;                      // FIX (A): the original reads before the path for a place that is a NaN
        if (*there && !m_path.m_closed) {
            const GroundPath::Line line = m_path.line(uint32_t(*on_side));
            *there = !same(m_path.line(m_path.lines() - 1).to, on_path) && !same(m_path.line(0).from, on_path)
                     && 0 < plane::dot(plane::minus(at, on_path), plane::left_of(plane::minus(line.to, line.from)));
        }
        if (*there) nearest = m_path.distance(uint32_t(*on_side), at);
    } else {
        for (uint32_t i = 0; i < m_path.lines(); ++i) {
            const GroundPath::Line line = m_path.line(i);
            const Vector2 up = plane::left_of(plane::minus(line.to, line.from)), from = plane::minus(at, line.from);
            const float far_off = canonical(std::sqrt(plane::dot(from, from)));
            const Vector2 way = far_off == 0 ? from : plane::times(from, canonical(1.0f / far_off));
            if (!(plane::dot(up, way) > 0) || !(line.from.x <= canonical(at.x + aside)) || !(canonical(at.x - aside) <= line.to.x)) continue;
            *on_side = int32_t(i);
            if (const float far = m_path.distance(i, at); !crt::le_or_nan(nearest, far)) nearest = far;
        }
        *there = *on_side >= 0;
    }
    *reached = *there && crt::le_or_nan(nearest, high);
}

float CAIComponent::path_distance(bool only_ahead, bool unreached_too) const {
    const CEntity* const target = target_of(*entity);
    if (!target) return 0x1.fffffep127f;
    Vector2 there = plane::xy(target->place.place());
    if (const auto* const hers = dynamic_cast<const CMovementComponent*>(target->way(Way::kMovement)); hers && hers->kept_touch.m_collider) there = plane::xy(hers->kept_touch.m_contact.m_at);
    return path_distance_to(there, only_ahead, unreached_too);
}

float CAIComponent::path_distance_to(const Vector2& there, bool only_ahead, bool unreached_too) const {
    constexpr float kFarthest = 0x1.fffffep127f, kHardly = 0.001f;
    const auto* const movement = dynamic_cast<const CEnemyMovement*>(entity->way(Way::kEnemyMovement));   // FIX (A): of another one the original takes what lies there
    if ((!m_reached && !unreached_too) || !movement || m_path.lines() == 0) return kFarthest;
    const Vector2 middle = plane::xy(entity->place.place());
    GroundPath::OnLine to, from, other;
    Vector2 to_at{0, 0}, from_at = middle;
    to.line = m_path.nearest(there, &to.share, &to_at);
    from.line = m_path.nearest(middle, &from.share, &from_at, &other);
    if (from.line >= 0 && other.line >= 0) {         // at a corner: the line that it looks along
        Vector3 looks = looks_along(*movement);
        if (std::fabs(looks.x) < kHardly && std::fabs(looks.y) < kHardly && std::fabs(looks.z) < kHardly) looks = msr::turned(turn_by(entity->place.angles()), {0, 0, 1});
        const Vector2 way = plane::over_length(plane::xy(looks));
        const auto across = [&](int32_t number) {
            const GroundPath::Line line = m_path.line(uint32_t(number));
            return std::fabs(plane::dot(way, plane::left_of(plane::minus(line.to, line.from))));
        };
        if (across(other.line) < across(from.line)) from = other;
    }
    const float ahead = m_path.along(from, from_at, to, to_at, movement->walk.m_onward);
    if (only_ahead) return ahead;
    const float behind = m_path.along(from, from_at, to, to_at, !movement->walk.m_onward);
    return behind < ahead ? -behind : ahead;
}

float CAIComponent::path_distance_to_feet_or_top(bool only_ahead, bool unreached_too) const {
    constexpr float kFarthest = 0x1.fffffep127f;
    CEntity* const target = target_of(*entity);
    if (!target || (!m_reached && !unreached_too) || !entity->way(Way::kMovement) || m_path.lines() == 0) return kFarthest;
    float high = target->mCC.y;
    if (const auto* const hers = dynamic_cast<const CPlayerMovement*>(target->way(Way::kPlayerMovement)); hers && hers->m_hittable) {
        if (hers->m_hittable->m_bounds_are_old) hers->m_hittable->find_bounds();
        high = canonical(hers->m_hittable->m_bounds.most.y - hers->m_hittable->m_bounds.least.y);
    }
    Vector2 there = plane::xy(target->place.place()), other = there;
    if (const auto* const hers = dynamic_cast<const CMovementComponent*>(target->way(Way::kMovement)); hers && hers->kept_touch.m_collider) {
        there = plane::xy(hers->kept_touch.m_contact.m_at);
        other = {there.x, canonical(there.y + high)};
    } else {
        other.y = canonical(canonical(canonical(high * 0.5f) - entity->mD8) + there.y);
    }
    const Vector2 middle = plane::xy(entity->place.place());
    GroundPath::OnLine to, to_other, from;
    Vector2 to_at{0, 0}, other_at{0, 0}, from_at = middle;
    to.line = m_path.nearest(there, &to.share, &to_at);
    from.line = m_path.nearest(middle, &from.share, &from_at);
    to_other.line = m_path.nearest(other, &to_other.share, &other_at);
    if (from.line < 0) return kFarthest;             // FIX (A): for a place that is a NaN the original reads before the path
    const GroundPath::Line line = m_path.line(uint32_t(from.line));
    const Vector3 looks = msr::turned(Vector3{0, 0, 1}, entity->place.angles());
    const bool onward = 0 <= plane::dot(plane::minus(line.to, line.from), plane::xy(looks));
    const auto nearer = [&](bool way) {
        const float a = m_path.along(from, from_at, to, to_at, way), b = m_path.along(from, from_at, to_other, other_at, way);
        return a < b ? a : b;
    };
    const float ahead = nearer(onward);
    if (only_ahead) return ahead;
    const float behind = nearer(!onward);
    return ahead <= behind ? ahead : -behind;
}

Vector3 CAIComponent::looks_along(const CMovementComponent& movement) const {
    if (const auto* const side = dynamic_cast<const CSideEnemyMovement*>(&movement)) return side->line_it_looks_along();
    if (!m_own || m_own->m_follows != CCharClassAIComponent::Follows::kWalls) return movement.look;
    const Matrix& stands = entity->place.matrix();
    return {stands.rows[0][2], stands.rows[1][2], stands.rows[2][2]};
}

void CAIComponent::limit_path(float after, float before) {
    if (!m_own || m_own->m_follows == CCharClassAIComponent::Follows::kNothing) return;
    m_most_after = after, m_most_before = before;
    m_path_is_limited = true;
    find_path_along_ground();
}

bool CAIComponent::sees(Sight how, const SightLine& line) const {
    const CEntity* const target = target_of(*entity);
    auto* const movement = dynamic_cast<CEnemyMovement*>(entity->way(Way::kEnemyMovement));
    if (!target || !g_level_shapes || !movement) return false;   // FIX (A): without a movement of a creature's the original reads through null
    const Vector3 middle = entity->place.place(), ahead = msr::turned(turn_by(entity->place.angles()), {0, 0, 1});
    const Contact& ground = movement->kept_touch.m_contact;
    const Vector2 up = ground.m_says & Contact::kToward ? Vector2{-ground.m_toward.x, -ground.m_toward.y} : ahead.x < 0 ? Vector2{ahead.y, -ahead.x} : Vector2{-ahead.y, ahead.x};
    const Vector2 by{canonical(canonical(line.m_from.x * ahead.x) + canonical(line.m_from.y * ahead.y)), canonical(canonical(line.m_from.x * up.x) + canonical(line.m_from.y * up.y))};
    Vector2 to = plane::plus(plane::xy(target->place.place()), line.m_to);
    const auto is_free = [&](const Vector2& from, const Vector2& until) { return !g_level_shapes->m_space.test_line(movement->stopping, {from, until, plane::minus(until, from)}, nullptr); };
    const auto free_from = [&](const Vector3& place) { return is_free(plane::plus(plane::xy(place), by), to); };
    if (how == Sight::kPosition) return free_from(middle);
    if (how == Sight::kParabolic) {                  // each piece goes toward a place that comes down to the target's own
        const uint32_t pieces = uint32_t(line.m_pieces);
        const Vector2 down = plane::times(line.m_to, canonical(1.0f / float(pieces - 1)));
        Vector2 from = plane::plus(plane::xy(middle), by);
        for (uint32_t i = 0; i < pieces; ++i) {
            const Vector2 until = plane::plus(plane::times(plane::minus(to, from), canonical(1.0f / float(pieces - i))), from);
            if (!is_free(from, until)) return false;
            to = plane::minus(to, down), from = until;
        }
        return true;
    }
    const Shape* const own = how == Sight::kFrontAndBack ? shape_of(*entity, Way::kMovement) : nullptr;
    if (!own) return false;
    const float half = canonical(size_of(*own).x * 0.5f);
    to = plane::xy(target->place.place());            // without what the line says of the target's side, as in the original
    const auto aside = [&](float by) { return Vector3{canonical(middle.x + ahead.x * by), canonical(middle.y + ahead.y * by), canonical(middle.z + ahead.z * by)}; };
    return free_from(aside(half)) && free_from(aside(-half));
}

bool CAIComponent::next_preset() {
    const CLifeComponent* const life = entity ? life_of(*entity) : nullptr;
    if (!m_own || !life || m_preset + 1 >= m_own->m_presets) return false;
    const float from = m_own->preset_from(m_preset + 1);
    if (!(from > 0) || !(life->life() <= canonical(from * life->most()))) return false;
    AttackTurns::give_up(*entity);
    ++m_preset;
    if (!is_dead(entity)) preset_changed();          // in 0x005A4118
    return true;
}

const LevelPoint* CAIComponent::landmark(const String& name) const {
    const auto same = [&name](const Landmark& each) { return std::strcmp(each.name.c_str(), name.c_str()) == 0; };
    const auto its = std::find_if(m_landmarks.begin(), m_landmarks.end(), same);
    const LevelPoint* const given = its != m_landmarks.end() ? point_of_level(its->place.c_str()) : nullptr;
    return given ? given : point_of_level(name.c_str());
}

void CAIComponent::begin_preset(int32_t which) {
    if (!m_own || which < 0 || which >= m_own->m_presets) return;   // FIX (A): below 0 the original reads what is before them
    m_preset = which;
    if (!is_dead(entity)) preset_changed();
}

bool CAIComponent::may_follow(NamedValues& says) const {
    static const StringId kAction("Action"), kChance("Probability"), kAhead("Player On View Dir"), kNotSafe("Check Player Not Invulnerable"), kSafe("Check Player Invulnerable"),
        kMostFar("Check Player Max Distance"), kLeastFar("Check Player Min Distance"), kMostUp("Check Player Max Up Distance"), kLeastUp("Check Player Min Up Distance"),
        kMostToEnd("Check NavPath Max Distance"), kLeastToEnd("Check NavPath Min Distance"), kLeastPreset("Behavior Preset Min"), kMostPreset("Behavior Preset Max"), kInFight("Check In Combat");
    const auto number = [&says](const StringId& name) {
        float value = 0;
        says.get_number(name, &value);
        return value;
    };
    const auto is_on = [&says](const StringId& name) {
        bool value = false;
        says.get(name.hash(), &value);
        return value;
    };
    const auto is_between = [&number](float value, const StringId& least, const StringId& most) {   // 0 or less for any
        return !(number(most) > 0 && number(most) <= value) && !(number(least) > 0 && value <= number(least));
    };
    String action;
    int32_t least_preset = -1, most_preset = -1;
    says.get(kAction.hash(), &action);
    says.get(kLeastPreset.hash(), &least_preset);
    says.get(kMostPreset.hash(), &most_preset);
    const float chance = number(kChance);
    if (!*action.c_str() || !(chance > 0) || (least_preset >= 0 && m_preset < least_preset) || (most_preset >= 0 && most_preset < m_preset)) return false;
    if (chance <= canonical(float(crt::random() & 0x7FFF) * 0x1.0002p-15f)) return false;   // 1 / 32767
    const CEntity* const target = target_of(*entity);
    if (!target) return true;
    const Vector3 at = entity->place.place(), there = target->place.place();
    if (is_on(kAhead) && !is_ahead(*entity, at.x, there.x)) return false;
    if (const CLifeComponent* const life = life_of(*target); life && is_on(life->cannot_be_hurt() ? kNotSafe : kSafe)) return false;
    if (!is_between(std::fabs(canonical(there.x - at.x)), kLeastFar, kMostFar) || !is_between(canonical(there.y - at.y), kLeastUp, kMostUp)) return false;
    if (const auto* const boss = dynamic_cast<const CBossAIComponent*>(this); boss && is_on(kInFight) && !boss->m_fights) return false;
    if (!(number(kMostToEnd) > 0) && !(number(kLeastToEnd) > 0)) return true;
    const std::optional<float> end = path_end(!(entity->place.angles().y > 0));
    return !end || is_between(std::fabs(canonical(*end - at.x)), kLeastToEnd, kMostToEnd);
}

std::optional<float> CAIComponent::path_end(bool to_left) const {
    if (!m_own || m_own->m_follows != CCharClassAIComponent::Follows::kGround || m_path.lines() == 0) return std::nullopt;
    return to_left ? m_path.line(0).from.x : m_path.line(m_path.lines() - 1).to.x;
}

// What is seen of one that a blow in time threw back, by a tag of its action.
void CAIComponent::show_crazy() {
    static const StringId kName("crazy"), kFile("system/fx/generic/stun.bcptl");
    const bool shows = action_has(*entity, "FX Crazy");
    if (shows == m_shows_crazy) return;
    m_shows_crazy = shows;
    auto* const effects = dynamic_cast<CFXComponent*>(entity->way(Way::kFX));
    if (!effects) return;                                    // FIX (A): the original reads through null
    if (shows) effects->show_with_joint(kName, kFile, m_own->m_crazy_node.c_str(), m_own->m_crazy_place, m_own->m_crazy_angles);
    else effects->end_and_let_go(kName);
}

void CAIComponent::died(const Hit& /*hit*/) {
    static const StringId kName("crazy");
    if (!std::exchange(m_shows_crazy, false)) return;
    auto* const effects = dynamic_cast<CFXComponent*>(entity->way(Way::kFX));
    if (!effects) return;                                    // FIX (A): as above
    effects->enable(kName, false, false);                    // gone at once
    effects->end_and_let_go(kName);
}

void CAIComponent::step(float delta) {
    if (!is_enabled || !entity || !entity->on || !entity->in_play() || !m_own) return;
    count_down(&m8C4, delta);
    add_once_begun(&m8CC, delta);
    if (m8C8 && !goes_too_fast(*entity)) m8C8 = false, m8CC = 0;
    add(&m198, delta);
    if (0 < m1D4) m1D4 = canonical(m1D4 - delta);
    add_to_one(stands_on_screen(*entity), &m_on_screen_for, &m_off_screen_for, delta);
    for (float* const each : {&m2C4, &m2C8, &m2CC, &m_since_hurt, &m_since_impact, &m1B4, &m1B8}) add_once_begun(each, delta);
    if (m_electrified_for > 0)
        electrify(canonical(m_electrified_for - delta));
    else
        add_once_begun(&m_since_electrified, delta);
    count_down(&m1A4, delta);
    if (m_was_impacted) m_was_impacted = false, m_before_impact = m_since_impact, m_since_impact = 0;
    if (m49) m49 = false, m1B4 = 0;
    if (m_path_is_old) find_path_along_ground();

    const bool was_ignored = m_ignored;
    m_ignored = action_has(*entity, "Ignore AI");
    if (m_ignored_for_time) {
        m_ignored_for = canonical(m_ignored_for - delta);
        m_ignored = !(m_ignored_for <= 0);
        if (!m_ignored) m_ignored_for_time = false;
    }
    if (m_ignored != was_ignored) ignored_changed();
    next_preset();
    wait_for_attack(delta);

    m_target_side = -1;
    look_for_target(&m_reached, &m_target_there, &m_target_side);
    add_to_one(m_reached, &m_reached_for, &m_unreached_for, delta);
    add_to_one(m_target_there, &m_there_for, &m_not_there_for, delta);
    if (m_states) m_states->step(delta);
    static const StringId kTold[] = {StringId("bImpacted"), StringId("bDamaged"), StringId("bEntityImpacted")};
    for (const StringId& each : kTold) m_values.set(section(), each, false);

    if (m_may_sleep && entity->steps_taken > 1) {
        // Left out: whether one without a model is in view (0x001BE718). It is taken to be.
        const CComponent* const model = entity->way(Way::kModelUpdater);
        if (model && model->is_out_of_view()) entity->sleeps = true;   // @ 0x005927A4
        m_may_sleep = false;
    }
    m8C0 = false;
    show_crazy();
}

}  // namespace msr::game
