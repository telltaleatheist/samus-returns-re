#include "game/world/drivel_stronger.h"

#include <cmath>
#include <limits>
#include <memory>
#include <numbers>

#include "crt/arm_float.h"
#include "crt/float_math.h"
#include "crt/random.h"
#include "game/collision/edges.h"
#include "game/collision/find_contact.h"
#include "game/collision/plane.h"
#include "game/collision/shape.h"
#include "game/collision/space.h"
#include "game/engine/game_steps.h"
#include "game/graphics/held_effect.h"
#include "game/graphics/model_in_pass.h"
#include "game/math/directions.h"
#include "game/reflection/declare.h"
#include "game/world/action_tags.h"
#include "game/world/actor_classes.h"
#include "game/world/entity.h"
#include "game/world/entity_lists.h"
#include "game/world/entity_store.h"
#include "game/world/frozen_component.h"
#include "game/world/fx_component.h"
#include "game/world/level_shapes.h"
#include "game/world/life_component.h"
#include "game/world/model_joint.h"
#include "game/world/scenario.h"
#include "game/world/script_component.h"
#include "game/world/tsumuri_trail.h"

namespace msr::game {

using crt::canonical;

constinit CClass CCharClassDrivelStrongerAcidBombAttack::s_class = a_class<CCharClassDrivelStrongerAcidBombAttack, CCharClassAttack>("CCharClassDrivelStrongerAcidBombAttack");
constinit CClass CDrivelStrongerAcidBombAttack::s_class = a_class<CDrivelStrongerAcidBombAttack, CAttack>("CDrivelStrongerAcidBombAttack");
constinit CClass CCharClassDrivelStrongerAIComponent::s_class = a_class<CCharClassDrivelStrongerAIComponent, CCharClassBehaviorTreeAIComponent>("CCharClassDrivelStrongerAIComponent");
constinit CClass CDrivelStrongerAIComponent::s_class = a_class<CDrivelStrongerAIComponent, CBehaviorTreeAIComponent>("CDrivelStrongerAIComponent");
constinit CClass CCharClassDrivelStrongAcidBombMovement::s_class = a_class<CCharClassDrivelStrongAcidBombMovement, CCharClassProjectileMovement>("CCharClassDrivelStrongAcidBombMovement");
constinit CClass CDrivelStrongAcidBombMovement::s_class = a_class<CDrivelStrongAcidBombMovement, CProjectileMovement>("CDrivelStrongAcidBombMovement");

namespace {

constexpr uint32_t kWalls = 9;                       // the layer of what bears someone
constexpr float kFarDown = 1800.0f;

// The edge that was touched, or nothing for what isn't made of polygons.
bool edge_of(const Touch& touch, plane::Edge* edge) {
    const Collider* const its = touch.m_collider.get();
    const auto* const shape = its ? dynamic_cast<const PolygonsShape*>(its->m_shape.get()) : nullptr;
    const uint32_t number = touch.m_edge >> 16 & 0x7FFF, corner = touch.m_edge & 0xFFFF;
    if (!shape || number >= shape->m_polygons.size() || corner >= plane::edges_of(shape->m_polygons.begin()[number])) return false;
    *edge = plane::edge_of(shape->m_polygons.begin()[number], corner);
    return true;
}

float squared(const Vector2& a, const Vector2& b) {
    const float x = canonical(a.x - b.x), y = canonical(a.y - b.y);
    return canonical(canonical(x * x) + canonical(y * y));
}

}  // namespace

CDrivelStrongerAIComponent* drivel_stronger_of(const CEntity* entity) { return entity ? dynamic_cast<CDrivelStrongerAIComponent*>(entity->way(Way::kAI)) : nullptr; }

StringId CCharClassDrivelStrongerAcidBombAttack::action(const CEntity& own) const {
    const CEntity* const target = target_of(own);
    if (!target) return m_action;
    return m_flies_first < std::fabs(canonical(own.place.place().x - target->place.place().x)) ? m_swings : m_action;
}

void CDrivelStrongerAcidBombAttack::take_settings(const CCharClassAttack* its) {
    CAttack::take_settings(its);
    if (its) m_its_bomb = dynamic_cast<const CCharClassDrivelStrongerAcidBombAttack*>(its);
}

bool CDrivelStrongerAcidBombAttack::find_reach(Reach* reach) const {
    const auto* const ai = m_entity ? dynamic_cast<const CAIComponent*>(m_entity->way(Way::kAI)) : nullptr;
    const LevelPath* const path = ai ? ai->choose_path() : nullptr;
    if (!path || path->lines.empty()) return false;
    constexpr float kMost = std::numeric_limits<float>::max();
    *reach = {kMost, -kMost, -kMost};
    for (const auto& point : path->lines[0]) {
        reach->m_least = reach->m_least < point.x ? reach->m_least : point.x;
        reach->m_most = point.x < reach->m_most ? reach->m_most : point.x;
        reach->m_highest = point.y < reach->m_highest ? reach->m_highest : point.y;
    }
    return true;
}

bool CDrivelStrongerAcidBombAttack::is_under(const Reach& reach, float delta, float* above) const {
    const CEntity* const target = m_entity ? target_of(*m_entity) : nullptr;
    if (!target || !m_its_bomb) return false;        // FIX (A): the original reads through null
    const Vector3 there = target->place.place();
    const bool between = there.x >= reach.m_least && there.x <= reach.m_most;
    if (there.y <= reach.m_highest) {
        if (above) *above = 0;
        return between;
    }
    if (!above) return false;
    *above = canonical(*above + delta);
    return *above < m_its_bomb->m_above_for && between;
}

// FIX (A): without a path the original compares with what was on its stack; here it may not.
bool CDrivelStrongerAcidBombAttack::may_be_chosen(const AttackAsked& asked, int32_t number) const {
    if (!CAttack::may_be_chosen(asked, number)) return false;
    if (m_knows_path) return is_under(m_reach, 0, nullptr);
    Reach now;
    return find_reach(&now) && is_under(now, 0, nullptr);
}

// FIX (A): for one of another kind of AI the original reads through null, here as in what follows.
void CDrivelStrongerAcidBombAttack::draw_next() {
    const CDrivelStrongerAIComponent* const ai = drivel_stronger_of(m_entity);
    if (!ai || !ai->m_its_drivel) return;
    const float least = ai->m_its_drivel->m_least_between, most = ai->m_its_drivel->m_most_between;
    const float share = canonical(float(crt::random() & 0x7FFF) * 0x1.0002p-15f);
    m_left = canonical(least + canonical(share * canonical(most - least)));
}

void CDrivelStrongerAcidBombAttack::begins() {
    m_was_at = m_entity->place.place().x;
    find_reach(&m_reach);
    m_knows_path = true;
    const CDrivelStrongerAIComponent* const ai = drivel_stronger_of(m_entity);
    if (!ai || ai->m_drools == 0) m_left = 0;
    else draw_next();
    m_was_above = 0;
}

void CDrivelStrongerAcidBombAttack::step(float delta) {
    static const StringId kFlies("attackacidbombingflying");
    constexpr uint32_t kAtOnce = 2;
    if (!is_under(m_reach, delta, &m_was_above)) start_action(*m_entity, "relax", kAtOnce);
    if (!(m_left <= 0) || !action_goes_on(*m_entity, kFlies)) {
        const float now = m_entity->place.place().x, before = m_was_at;
        m_was_at = now;
        m_left = canonical(m_left - std::fabs(canonical(now - before)));
    } else {
        swing();
    }
    if (CDrivelStrongerAIComponent* const ai = drivel_stronger_of(m_entity); ai && ai->m_drops_at_once) ai->m_drops_at_once = false, m_left = 0;
}

void CDrivelStrongerAcidBombAttack::swing() {
    const auto* const moves = dynamic_cast<const CMovementComponent*>(m_entity->way(Way::kMovement));
    if (!m_its_bomb || !moves) return;               // FIX (A): the original reads through null
    const Vector3 here = m_entity->place.place();
    const Vector2 from{canonical(here.x + canonical(moves->look.x * m_its_bomb->m_ahead)), canonical(here.y + canonical(moves->look.y * m_its_bomb->m_ahead))};
    const Vector2 to{from.x, canonical(from.y - kFarDown)};
    NearestTouch first({from.x, from.y, 0});
    const Line line{from, to, {canonical(to.x - from.x), canonical(to.y - from.y)}};
    if (plane::Edge ground; g_level_shapes && g_level_shapes->m_space.test_line(kWalls, line, &first) && edge_of(first.m_touch, &ground)) {
        const Vector2 at = plane::xy(first.m_touch.m_contact.m_at);
        const float one = squared(at, ground.from), other = squared(at, ground.to), apart = m_its_bomb->m_from_edge;
        if ((one < other ? one : other) < canonical(apart * apart)) {
            m_was_at = here.x;
            m_left = canonical(1.0f + canonical(apart * 2.0f));
            return;
        }
    }
    start_action(*m_entity, m_its_bomb->m_swings.c_str());
}

void CDrivelStrongerAcidBombAttack::event_148() {
    static const StringId kJoint("DC_Shot");
    CDrivelStrongerAIComponent* const ai = drivel_stronger_of(m_entity);
    if (!ai || !m_its_bomb || !ai->may_drop()) return;
    m_was_at = m_entity->place.place().x;
    draw_next();
    if (!is_partly_on_screen(*m_entity)) return;
    Vector3 at = m_entity->place.place(), way{0, -1.0f, 0};
    place_of_joint(*m_entity, kJoint, &at);
    const Vector3& off = m_its_bomb->m_offset;
    at = {canonical(at.x + off.x), canonical(at.y + off.y), canonical(at.z + off.z)};
    if (action_has(*m_entity, "Use DC_Shot Orientation")) {
        CComponent* const model = m_entity->way(Way::kModelUpdater);
        DrawnModel* const drawn = model ? model->drawn_model() : nullptr;
        if (Matrix joint; drawn && drawn->joint_place(kJoint, joint)) way = {joint.rows[0][0], joint.rows[1][0], joint.rows[2][0]};   // 0x0019DFBC
    }
    const Vector3 angles = angles_to(way);
    CProjectileMovement* const bomb = make_shot(*m_entity, m_its_bomb->m_actor, at, way, {angles.x, std::numbers::pi_v<float> / 2, angles.z});
    if (!bomb) return;
    look_before_shot(*bomb, at);
    ++ai->m_drools;
}

void CCharClassDrivelStrongerAIComponent::declare(Declare<CCharClassDrivelStrongerAIComponent>& d) {
    using C = CCharClassDrivelStrongerAIComponent;
    d.field<&C::m_most_drools>("m_iMaxDrools", 5);
    d.field<&C::m_least_between>("m_fMinDistanceBetweenDrools", 250.0f);
    d.field<&C::m_most_between>("m_fMaxDistanceBetweenDrools", 300.0f);
    d.field<&C::m_turn_distance>("m_fTurnDistance", 300.0f);
}

void CCharClassDrivelStrongerAIComponent::set_defaults() {
    CCharClassBehaviorTreeAIComponent::set_defaults();
    m_leaves_path = true;
    m_same_from_both_sides = true;
}

void CCharClassDrivelStrongerAIComponent::add_attacks() {
    m_bomb.m_name = StringId("ACIDBOMB");
    m_bomb.m_action = StringId("attackacidbombingflying");
    m_bomb.m_flying = CCharClassAttack::Flying::kOnly;
    m_bomb.m_after_2C8 = 3.5f;
    m_bomb.m_on_screen_for = 0.3f;
    m_bomb.m_least_distance = -1.0f;
    m_bomb.m_most_distance = 2000.0f;
    auto preset = std::make_unique<CAttackPreset_Default>();
    preset->set_defaults();
    preset->m_near = preset->m_medium = preset->m_far = preset->m_abused_near = preset->m_abused_medium = preset->m_abused_far = 1.0f;
    preset->m_least_pause = 0.2f, preset->m_most_pause = 0.7f;
    m_bomb.add_preset(std::move(preset));
}

Struck CCharClassDrivelStrongerAIComponent::struck(const CEntity& own) const { return is_frozen(own) ? m_struck_frozen : Struck::kPushed; }

void CDrivelStrongerAIComponent::take_settings(CCharClassComponent* its, bool its_own) {
    CBehaviorTreeAIComponent::take_settings(its, its_own);
    m_its_drivel = dynamic_cast<const CCharClassDrivelStrongerAIComponent*>(its);
    m_attacks.append(&m_bomb);
    m_bomb.take_settings(m_its_drivel ? &m_its_drivel->m_bomb : nullptr);
}

void CDrivelStrongerAIComponent::renew() {
    CBehaviorTreeAIComponent::renew();
    m_drools = 0;
}

bool CDrivelStrongerAIComponent::goes_by_motion_speed() const {
    const auto* const moves = dynamic_cast<const CMovementComponent*>(entity->way(Way::kMovement));
    return moves && moves->is_flying();
}

void CDrivelStrongerAIComponent::came_from_point() {
    static const StringId kTurns("fTurnDistance");
    if (m_its_drivel) m_values.set(section(), kTurns, m_its_drivel->m_turn_distance);
}

bool CDrivelStrongerAIComponent::may_drop() const { return m_its_drivel && m_drools < m_its_drivel->m_most_drools; }

void CDrivelStrongerAIComponent::drool_is_gone(bool drops_at_once) {
    if (--m_drools < 1) m_drops_at_once = drops_at_once;
}

void CCharClassDrivelStrongAcidBombMovement::declare(Declare<CCharClassDrivelStrongAcidBombMovement>& d) {
    d.field<&CCharClassDrivelStrongAcidBombMovement::m_cloud>("m_sFXName", "acidtrail");
}

void CDrivelStrongAcidBombMovement::declare(Declare<CDrivelStrongAcidBombMovement>& d) { declare_burst(d); }

void CDrivelStrongAcidBombMovement::take_settings(CCharClassComponent* its, bool its_own) {
    CBurstingMovement::take_settings(its, its_own);
    m_its_own = dynamic_cast<const CCharClassDrivelStrongAcidBombMovement*>(its);
}

bool CDrivelStrongAcidBombMovement::hit_blocks(const Touch& touch) {
    leave_cloud(touch);
    return true;
}

bool CDrivelStrongAcidBombMovement::hit_wall(const Touch& touch) {
    leave_cloud(touch);
    return true;
}

bool CDrivelStrongAcidBombMovement::hit_entity(const Touch& touch, CEntity& whom) {
    const CEntity* const shooter = m_shooter.get();
    const CLifeComponent* const life = shooter == &whom ? nullptr : life_of(whom);
    if (life && !life->cannot_be_hurt()) {
        burst(whom, touch);
        return true;
    }
    if (shooter && target_of(*shooter) == &whom) return false;   // FIX (A): without one the original reads through null
    leave_cloud(touch);
    return true;
}

Vector3 angles_of_cloud(const Contact& met) {
    constexpr int32_t kHalf = 0x3F000000;            // compared as whole numbers
    Vector2 up{0, 1.0f};                             // 0x00752838
    if ((met.m_says & Contact::kNormal) && plane::whole(met.m_normal.y) > kHalf) up = plane::xy(met.m_normal);
    return {0, 0, canonical(crt::f32_atan2(up.y, up.x) - std::numbers::pi_v<float> / 2)};
}

void CDrivelStrongAcidBombMovement::leave_cloud(const Touch& touch) {
    constexpr uint8_t kMade = kListed | kBeginsPlay | kFromStore | kWaitsForGroup | kInScenario;   // 0x00706AF0, as what is fired
    CEntity* const shooter = m_shooter.get();
    const CDrivelStrongerAIComponent* const ai = drivel_stronger_of(shooter);
    if (!ai || !ai->may_drop() || !m_its_own) return;
    CEntity* const cloud = make_entity(game_entities(), m_its_own->m_drool.c_str(), g_actor_classes ? g_actor_classes->find(m_its_own->m_drool) : nullptr, kMade);   // 0x001C8540
    if (!cloud) return;
    const Contact& met = touch.m_contact;
    cloud->put_at(met.m_at);
    if (auto* const harms = dynamic_cast<CTsumuriAttackComponent*>(cloud->way(Way::kAIAttack))) harms->m_dropped_by = shooter;
    if (auto* const effects = dynamic_cast<CFXComponent*>(cloud->way(Way::kFX))) {
        if (HeldEffect* const its = effects->effect(m_its_own->m_cloud)) {
            its->set_place(met.m_at);
            its->set_angles(angles_of_cloud(met));
            effects->enable(m_its_own->m_cloud, true, false);
            effects->activate(m_its_own->m_cloud, true, false);
            its->m_object.set_can_be_unseen(false);
        }
    }
    if (CScriptComponent* const script = script_of(*entity)) script->call_own("OnFloorDestroy");
}

void CDrivelStrongAcidBombMovement::burst(CEntity& whom, const Touch& touch) {
    const HitResult result = hurt(whom);
    if (result != HitResult::kBlocked) hurt_around(&whom);
    show_burst(result, &whom, touch.m_contact, touch.m_collider.get(), true);
    if (CDrivelStrongerAIComponent* const ai = drivel_stronger_of(m_shooter.get())) ai->drool_is_gone(false);   // FIX (A): without one the original writes through null
}

}  // namespace msr::game
