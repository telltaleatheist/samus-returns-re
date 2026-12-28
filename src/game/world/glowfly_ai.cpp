#include "game/world/glowfly_ai.h"

#include <memory>

#include "crt/arm_float.h"
#include "game/collision/collider.h"
#include "game/collision/find_contact.h"
#include "game/collision/plane.h"
#include "game/combat/damage_source.h"
#include "game/engine/game_steps.h"
#include "game/graphics/animation_nodes.h"
#include "game/graphics/animation_tree.h"
#include "game/graphics/held_effect.h"
#include "game/graphics/shared_effects.h"
#include "game/reflection/declare.h"
#include "game/world/action_tags.h"
#include "game/world/animation_component.h"
#include "game/world/attack_component.h"
#include "game/world/collision_component.h"
#include "game/world/drop_component.h"
#include "game/world/enemy_life.h"
#include "game/world/entity.h"
#include "game/world/entity_lists.h"
#include "game/world/frozen_component.h"
#include "game/world/faction_component.h"
#include "game/world/fx_component.h"
#include "game/world/model_component.h"
#include "game/world/model_joint.h"
#include "game/world/player_movement.h"
#include "game/world/projectile_movement.h"
#include "game/world/script_component.h"
#include "game/world/shock_wave.h"

namespace msr::game {

using crt::canonical;

constinit CClass CCharClassGlowflyExplodeAttack::s_class = a_class<CCharClassGlowflyExplodeAttack, CCharClassAttack>("CCharClassGlowflyExplodeAttack");
constinit CClass CGlowflyExplodeAttack::s_class = a_class<CGlowflyExplodeAttack, CAttack>("CGlowflyExplodeAttack");
constinit CClass CCharClassGlowflyAIComponent::s_class = a_class<CCharClassGlowflyAIComponent, CCharClassBehaviorTreeAIComponent>("CCharClassGlowflyAIComponent");
constinit CClass CGlowflyAIComponent::s_class = a_class<CGlowflyAIComponent, CBehaviorTreeAIComponent>("CGlowflyAIComponent");
constinit CClass CGlowflyPuzzleAIComponent::s_class = a_class<CGlowflyPuzzleAIComponent, CGlowflyAIComponent>("CGlowflyPuzzleAIComponent");

namespace {

constexpr const char* kBurst = "explode";
constexpr const char* kBombJoint = "C01_Bomb_Ch";         // a joint of its model

CGlowflyAIComponent* glowfly_of(const CEntity& own) { return dynamic_cast<CGlowflyAIComponent*>(own.way(Way::kAI)); }

// Where one touches the ground, or else where its feet are.
Vector3 stands_at(const CEntity& who) {
    const auto* const moves = dynamic_cast<const CMovementComponent*>(who.way(Way::kMovement));
    return moves && moves->kept_touch.m_collider ? moves->kept_touch.m_contact.m_at : foot_of(who);
}

// As its AI has counted; it looks anew only before that has begun.
bool is_seen(const CGlowflyAIComponent& ai) { return ai.m_on_screen_for < 0 ? stands_on_screen(*ai.entity) : ai.m_on_screen_for > 0; }

// It doesn't fall.
bool keeps_to_path(const CEnemyMovement& moves) { return canonical(moves.speed.y + 0.001f) >= 0; }

}  // namespace

CGlowflyExplodeAttack::~CGlowflyExplodeAttack() { CGlowflyExplodeAttack::ends(); }

void CGlowflyExplodeAttack::take_settings(const CCharClassAttack* its) {
    CAttack::take_settings(its);
    m_its_own = dynamic_cast<const CCharClassGlowflyExplodeAttack*>(its);
}

void CGlowflyExplodeAttack::begins() {
    m_turns = false;
    m_unseen_for = m_unreached_for = 0;
    if (auto* const moves = dynamic_cast<CEnemyMovement*>(m_entity->way(Way::kEnemyMovement))) {
        CGlowflyExplodeAttack::ends();
        m_moves = ObjectRef(moves);
        moves->tells(*this);
    }
    const CEntity* const target = target_of(*m_entity);
    const CGlowflyAIComponent* const ai = glowfly_of(*m_entity);
    if (!target || !ai || !(ai->path_distance_to(plane::xy(stands_at(*target)), false, true) < 0)) return;   // FIX (A): without a target the original reads through null, as in the next one
    start_action(*m_entity, "attackturn180");
    m_turns = true;
}

void CGlowflyExplodeAttack::burst() const {
    if (CGlowflyAIComponent* const ai = glowfly_of(*m_entity)) ai->leave_nothing(), ai->m_bursts = true;
    start_action(*m_entity, kBurst, kAgain);
}

void CGlowflyExplodeAttack::step(float delta) {
    CGlowflyAIComponent* const ai = glowfly_of(*m_entity);
    const CEntity* const target = target_of(*m_entity);
    if (!ai || !target || !m_its_own) return;
    auto* const moves = dynamic_cast<CEnemyMovement*>(m_entity->way(Way::kEnemyMovement));
    Vector3 here = stands_at(*m_entity);
    if (moves && moves->its && moves->its->along_ground && keeps_to_path(*moves)) here = {moves->walk.m_at.x, moves->walk.m_at.y, 0};
    const Vector3 there = stands_at(*target);
    const float x = canonical(there.x - here.x), y = canonical(there.y - here.y), z = canonical(there.z - here.z);
    const float far = canonical(canonical(canonical(x * x) + canonical(y * y)) + canonical(z * z)), within = m_its_own->m_bursts_within;
    if (far < canonical(within * within) && ai->sees(Sight::kFrontAndBack) && ai->m_reached) return burst();
    if (m_turns && !action_has(*m_entity, "Turn")) {
        if (moves) moves->turn_round(false);
        m_turns = false;
    }
    if (is_seen(*ai) && ai->sees(Sight::kFrontAndBack)) {
        m_unseen_for = 0;
    } else {
        m_unseen_for = canonical(m_unseen_for + delta);
        if (m_its_own->m_unseen_most < m_unseen_for) start_action(*m_entity, "walk", kAgain);
    }
    if (ai->m_reached || !has_action(*m_entity, "attackrun")) {
        m_unreached_for = 0;
        return;
    }
    m_unreached_for = canonical(m_unreached_for + delta);
    if (m_unreached_for > m_its_own->m_unreached_most && is_seen(*ai)) burst();
}

void CGlowflyExplodeAttack::ends() {
    if (auto* const moves = static_cast<CEnemyMovement*>(m_moves.get())) moves->no_longer_tells(*this);
    m_moves.clear();
}

bool CGlowflyExplodeAttack::may_be_chosen(const AttackAsked& asked, int32_t preset) const {
    const CGlowflyAIComponent* const ai = glowfly_of(*m_entity);
    if (ai && m_its_own && ai->m_on_screen_for <= m_its_own->m_seen_first) return false;
    return !plays_action(*m_entity, kBurst) && CAttack::may_be_chosen(asked, preset);
}

void CGlowflyExplodeAttack::stepped(How how) {
    if (how == How::kStopped) burst();
}

void CCharClassGlowflyAIComponent::declare(Declare<CCharClassGlowflyAIComponent>& d) {
    using C = CCharClassGlowflyAIComponent;
    d.field<&C::m_burst_radius>("m_fExplosionRadius", 500.0f);
    d.field<&C::m_sight_x>("m_fLOSTargetOffsetX", 0.0f);
    d.field<&C::m_sight_y>("m_fLOSTargetOffsetY", 0.0f);
    d.field<&C::m_bursts_within>("m_fExplodeDistance", 200.0f);
    d.field<&C::m_unseen_most>("m_fMaxTimeNoSee", 2.0f);
    d.field<&C::m_unreached_most>("m_fMaxTimeNotReachable", 4.0f);
    d.field<&C::m_seen_first>("m_fTimeInLOS", 1.0f);
    d.field<&C::m_damage>("m_sAttackDamageName", "");
}

void CCharClassGlowflyAIComponent::add_attacks() {
    m_explode.m_name = StringId("EXPLODE");
    m_explode.m_action = StringId("attacktaunt");
    m_explode.m_flying = CCharClassAttack::Flying::kNot;
    m_explode.m_on_screen = true;
    m_explode.m_on_screen_for = 0;
    m_explode.m_sight = Sight::kFrontAndBack;
    m_explode.m_after_begin = 0.1f;
    m_explode.m_after_pause = false;
    m_explode.m_reaches_target = false;
    m_explode.m_least_distance = m_explode.m_most_distance = -1.0f;
    m_explode.m_bursts_within = m_bursts_within;
    m_explode.m_unseen_most = m_unseen_most;
    m_explode.m_unreached_most = m_unreached_most;
    m_explode.m_seen_first = m_seen_first;
    auto preset = std::make_unique<CAttackPreset_Default>();
    preset->set_defaults();
    preset->m_looks_to_target = preset->m_looks_away = false;
    preset->m_near = preset->m_medium = preset->m_far = 1.0f;
    m_explode.add_preset(std::move(preset));
}

Struck CCharClassGlowflyAIComponent::struck(const CEntity& own) const {
    if (auto* const life = dynamic_cast<CEnemyLifeComponent*>(own.way(Way::kEnemyLife))) life->m_died_specially = true;
    return is_frozen(own) ? Struck::kImpact : Struck::kPushed;
}

float CCharClassGlowflyAIComponent::burst_damage() const { return attack_damage(m_damage.c_str()); }

CGlowflyAIComponent::~CGlowflyAIComponent() {
    if (m_light) shared_effects().give_back(m_light);
}

void CGlowflyAIComponent::take_settings(CCharClassComponent* its, bool its_own) {
    constexpr float kGrows = 0x1.c71c72p-8f;         // 1/144
    CBehaviorTreeAIComponent::take_settings(its, its_own);
    m_its_own = dynamic_cast<const CCharClassGlowflyAIComponent*>(its);
    m_attacks.append(&m_explode);
    m_explode.take_settings(m_its_own ? &m_its_own->m_explode : nullptr);
    if (m_its_own) m_light_grows = canonical(m_its_own->m_burst_radius * kGrows);
}

void CGlowflyAIComponent::begin_play() {
    CBehaviorTreeAIComponent::begin_play();
    m_light_size = 0;
    m_light_left = -1.0f;
}

void CGlowflyAIComponent::renew() {
    CBehaviorTreeAIComponent::renew();
    m_bursts = false;
}

void CGlowflyAIComponent::put_away() {
    CBehaviorTreeAIComponent::put_away();
    if (m_light) shared_effects().give_back(m_light);
    m_light = nullptr;
}

void CGlowflyAIComponent::put_out_light() {
    m_light_left = -1.0f;
    m_light->set_shown(false);
    m_light->set_on(false);
    if (!entity->way(Way::kFX)) return;
    shared_effects().give_back(m_light);
    m_light = nullptr;
}

void CGlowflyAIComponent::step(float delta) {
    CBehaviorTreeAIComponent::step(delta);
    if (m_light_left >= 0) {
        if (!m_light) {
            m_light_left = -1.0f;
        } else {
            m_light_size = canonical(m_light_size + canonical(delta * m_light_grows));
            m_light->m_object.set_scale({m_light_size, m_light_size, 1.0f});
            m_light_left = canonical(m_light_left - delta);
            if (m_light_left < 0) put_out_light();
        }
    }
    if (!(m_light_left < 0)) return;
    const auto* const life = dynamic_cast<const CLifeComponent*>(entity->way(Way::kLife));
    if (life && !life->is_dead() && !is_frozen(*entity) && touches_target()) burst_at_once();
}

// FIX (A): without a target, or one that plays, the original reads through null.
bool CGlowflyAIComponent::touches_target() const {
    static const StringId kContact("ExplodeContact");
    if (action_has(*entity, "Melee Hit Reaction")) return false;
    const CEntity* const target = target_of(*entity);
    const auto* const hers = target ? dynamic_cast<const CPlayerMovement*>(target->way(Way::kPlayerMovement)) : nullptr;
    auto* const colliders = dynamic_cast<CCollisionComponent*>(entity->way(Way::kCollision));
    Collider* const bomb = colliders ? colliders->find(kContact) : nullptr;
    if (!hers || !hers->m_hittable || !bomb || action_has(*entity, "Buried")) return false;
    colliders->place(*bomb, true);
    return shapes_touch(*hers->m_hittable, *bomb, 0);
}

void CGlowflyAIComponent::leave_nothing() const {
    if (CDropComponent* const drops = drop_of(*entity)) drops->enable(false);
}

void CGlowflyAIComponent::burst_at_once() {
    static const StringId kEnd("actors/characters/glowfly/fx/glowflyexplode_end.bcptl"), kGlow("gfglow");
    leave_nothing();
    if (auto* const effects = dynamic_cast<CFXComponent*>(entity->way(Way::kFX))) {
        if (HeldEffect* const its = effects->begin_once(kEnd, false)) {
            effects->go_with_model(*its, {0, 10.0f, -40.0f});
            shared_effects().let_fly(its);
        }
        effects->activate(kGlow, false, true);
        effects->dissolve(0.5f);
    }
    if (CScriptComponent* const script = script_of(*entity)) script->call_own("OnExplodeInmediately");
    start_action(*entity, "relax", kAgain);
    if (auto* const life = dynamic_cast<CLifeComponent*>(entity->way(Way::kLife))) life->die(false, false);
    burst();
    if (entity->seconds_left < 0) entity->seconds_left = 1.5f;   // 0x00593180
    m_ignored = true;
    m_ignored_for_time = false;
}

void CGlowflyAIComponent::burst() {
    static const StringId kLight("actors/characters/glowfly/fx/powerarea.bcmdl"), kJoint(kBombJoint);
    m_bursts = true;
    ShockWave wave;
    wave.m_at = entity->place.place();
    wave.m_side = uint32_t(Side::kPlayers);
    wave.m_most = m_its_own ? m_its_own->m_burst_radius : 0;
    wave.m_seconds = 0.16f;
    wave.m_hit.m_damage = m_its_own ? m_its_own->burst_damage() : 0;
    send_shock_wave(wave, *entity);
    Vector3 bomb = entity->place.place();
    place_of_joint(*entity, kJoint, &bomb);
    m_light = shared_effects().take(kLight, true, EffectKind::kModel);
    if (!m_light) return;
    m_light_size = 0;
    m_light_left = 0.19f;
    m_light->set_place(bomb);
    m_light->m_object.m_with_scene = entity->drift_factor != 1.0f;
    m_light->m_object.m_least_speed = entity->drift_factor;
    m_light->set_on(true);
    m_light->set_shown(true);
    m_light->m_object.set_scale({0, 0, 1.0f});
}

void CGlowflyAIComponent::push_begins(CEntity&) {
    if (!entity->way(Way::kAnimation)) return;
    m_was_bursting = plays_action(*entity, kBurst);
    if (m_was_bursting) m_burst_frame = animation_of(*entity)->frame_in("FullBody");
}

void CGlowflyAIComponent::happened(int16_t kind, NamedValues* arguments) {
    CBehaviorTreeAIComponent::happened(kind, arguments);
    if (kind != 193 || !entity->way(Way::kAnimation)) return;
    if (!plays_action(*entity, "push")) return burst();
    if (!m_was_bursting) return;
    start_action(*entity, kBurst, kAgain, m_burst_frame);
    m_was_bursting = false;
}

void CGlowflyAIComponent::on_ground_again() {
    const auto* const moves = dynamic_cast<const CMovementComponent*>(entity->way(Way::kMovement));
    if (moves && moves->was_in_air) {
        m_keeps_path = true;
        const auto* const life = dynamic_cast<const CLifeComponent*>(entity->way(Way::kLife));
        const CAnimationComponent* const plays = animation_of(*entity);
        if (!(life && life->is_dead()) && plays && !(plays->m_tree && plays->m_tree->plays("death", false))) start_action(*entity, kBurst, kOnlyAfter);
    }
    m49 = m_path_is_old = true;
}

void CGlowflyPuzzleAIComponent::begin_play() {
    static const StringId kFirst("sBurrowName"), kSecond("sBurrowName_B");
    CGlowflyAIComponent::begin_play();
    const auto find = [this](const StringId& name, Vector3& at) {
        String text;
        const CEntity* const hole = m_values.get(section(), name, &text) ? game_entities().find(StringId(text.c_str()), EntityLists::kAsScripts) : nullptr;
        if (hole) at = hole->place.place();
        return hole != nullptr;
    };
    find(kFirst, m_hole);
    m_has_second = find(kSecond, m_second_hole);
}

void CGlowflyPuzzleAIComponent::find_path_along_ground() {
    constexpr float kBeside = 40.0f, kBefore = 55.0f;
    CGlowflyAIComponent::find_path_along_ground();
    m_knows_hole = false;
    const auto* const moves = dynamic_cast<const CEnemyMovement*>(entity->way(Way::kEnemyMovement));
    if (!moves || !keeps_to_path(*moves) || m_path.lines() == 0) return;
    // How far ahead it is, or -1.
    const auto ahead = [this](const Vector3& hole, GroundPath::OnLine& on) {
        const Vector2 there = plane::xy(hole);
        Vector2 at{0, 0};
        on.line = m_path.nearest(there, &on.share, &at);
        return on.line >= 0 && m_path.distance(uint32_t(on.line), there) < kBeside ? path_distance_to(at, true, true) : -1.0f;
    };
    GroundPath::OnLine hole, second;
    const float far = ahead(m_hole, hole);
    if (m_has_second) {
        const float second_far = ahead(m_second_hole, second);
        if (far < 0 || (0 <= second_far && second_far < far)) hole = second;
    }
    m_hole_line = hole.line;
    if (hole.line < 0) return;                       // FIX (A): for a place that is a NaN the original reads before the path
    const bool onward = moves->walk.m_onward;
    m_knows_hole = true;
    m_hole_along = canonical(canonical(m_path.length(uint32_t(m_hole_line)) * (onward ? hole.share : canonical(1.0f - hole.share))) - kBefore);
    while (m_hole_along < 0) {
        m_hole_line += onward ? -1 : 1;
        if (m_hole_line < 0 || uint32_t(m_hole_line) >= m_path.lines()) {
            m_knows_hole = false;
            return;
        }
        m_hole_along = canonical(m_path.length(uint32_t(m_hole_line)) + m_hole_along);
    }
}

bool CGlowflyPuzzleAIComponent::is_past_hole() const {
    const auto* const moves = dynamic_cast<const CEnemyMovement*>(entity->way(Way::kEnemyMovement));
    if (!m_knows_hole || !moves) return false;
    const GroundWalk& walk = moves->walk;
    const int32_t past = walk.m_onward ? walk.m_line - m_hole_line : m_hole_line - walk.m_line;
    return past > 0 || (past == 0 && m_hole_along < walk.m_gone);
}

}  // namespace msr::game
