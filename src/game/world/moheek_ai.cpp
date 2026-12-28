#include "game/world/moheek_ai.h"

#include <cmath>
#include <limits>
#include <memory>
#include <vector>

#include "crt/arm_float.h"
#include "game/collision/plane.h"
#include "game/graphics/shared_effects.h"
#include "game/math/unit.h"
#include "game/math/angles.h"
#include "game/reflection/declare.h"
#include "game/world/ai_navigation.h"
#include "game/world/animation_component.h"
#include "game/world/collision_component.h"
#include "game/world/enemy_movement.h"
#include "game/world/entity.h"

namespace msr::game {

using crt::canonical;

constinit CClass CCharClassRamAttack::s_class = a_class<CCharClassRamAttack, CCharClassAttack>("CCharClassRamAttack");
constinit CClass CRamAttack::s_class = a_class<CRamAttack, CAttack>("CRamAttack");
constinit CClass CCharClassElectrifyFloorAttack::s_class = a_class<CCharClassElectrifyFloorAttack, CCharClassAttack>("CCharClassElectrifyFloorAttack");
constinit CClass CElectrifyFloorAttack::s_class = a_class<CElectrifyFloorAttack, CAttack>("CElectrifyFloorAttack");
constinit CClass CMoheekElectricAttack::s_class = a_class<CMoheekElectricAttack, CElectrifyFloorAttack>("CMoheekElectricAttack");
constinit CClass CMoheekAttackComponent::s_class = a_class<CMoheekAttackComponent, CAIAttackComponent>("CMoheekAttackComponent");
constinit CClass CCharClassMoheekAIComponent::s_class = a_class<CCharClassMoheekAIComponent, CCharClassBehaviorTreeAIComponent>("CCharClassMoheekAIComponent");
constinit CClass CMoheekAIComponent::s_class = a_class<CMoheekAIComponent, CBehaviorTreeAIComponent>("CMoheekAIComponent");

namespace {

const StringId& electric() {
    static const StringId kElectric("electrify");
    return kElectric;
}

void let_electric_hurt(const CEntity& own, bool on) {
    auto* const colliders = dynamic_cast<CCollisionComponent*>(own.way(Way::kCollision));
    if (Collider* const its = colliders ? colliders->find(electric()) : nullptr) its->m8A = on;
}

}  // namespace

void CCharClassElectrifyFloorAttack::declare(Declare<CCharClassElectrifyFloorAttack>& d) {
    d.field<&CCharClassElectrifyFloorAttack::m_scale>("m_fScale", 0.5f);
    d.field<&CCharClassElectrifyFloorAttack::m_color>("m_vColor", {0.4f, 0.7f, 1.0f});
}

void CElectrifyFloorAttack::take_settings(const CCharClassAttack* its) {
    CAttack::take_settings(its);
    if (its) m_its_electric = dynamic_cast<const CCharClassElectrifyFloorAttack*>(its);
}

void CElectrifyFloorAttack::begins() { shared_effects().m_electric_ground.m_taken = true; }

void CElectrifyFloorAttack::ends() {
    shared_effects().m_electric_ground.hide();
    shared_effects().m_electric_ground.m_taken = false;
    if (m_entity) let_electric_hurt(*m_entity, false);
}

bool CElectrifyFloorAttack::may_be_chosen(const AttackAsked& asked, int32_t number) const {
    return !shared_effects().m_electric_ground.m_taken && CAttack::may_be_chosen(asked, number);
}

void CElectrifyFloorAttack::event_148() {
    const auto* const ai = m_entity ? dynamic_cast<const CAIComponent*>(m_entity->way(Way::kAI)) : nullptr;
    if (!ai || !ai->own() || !m_entity->way(Way::kMovement) || !m_entity->way(Way::kCollision) || !m_its_electric) return;   // FIX (A): without settings of its kind the original reads through null
    std::vector<Vector2> line;
    for (uint32_t i = 0; i < ai->m_electric.m_surface; ++i) line.push_back(ai->m_electric.m_outline.m_corners.begin()[i].at);
    std::vector<Vector3> places;
    add_places(m_entity->place.place().z, 1.0f, line.data(), uint32_t(line.size()), places);
    const Vector3& color = m_its_electric->m_color;
    shared_effects().m_electric_ground.show(m_its_electric->m_scale, places, {unit(color.x), unit(color.y), unit(color.z), 1.0f});
    let_electric_hurt(*m_entity, true);
}

HitResult CMoheekAttackComponent::hurt(CEntity& who, Hit& hit, Collider* theirs) {
    if (hit.m_by_collider && hit.m_by_collider->m_name == electric()) hit.m_kinds |= kAntiScrewAttack;
    return CAIAttackComponent::hurt(who, hit, theirs);
}

void CRamAttack::take_settings(const CCharClassAttack* its) {
    CAttack::take_settings(its);
    if (its) m_its_ram = dynamic_cast<const CCharClassRamAttack*>(its);
}

void CRamAttack::step(float) {
    constexpr float kAhead = 500.0f;                 // from 0x0024AE6C
    const auto* const ai = m_entity ? dynamic_cast<const CAIComponent*>(m_entity->way(Way::kAI)) : nullptr;
    CAINavigationComponent* const navigation = ai ? navigation_of(*m_entity) : nullptr;
    if (!navigation) return;
    const CComponent* const moves = m_entity->way(Way::kMovement);
    Vector3 way;
    if (const auto* const side = dynamic_cast<const CSideEnemyMovement*>(moves)) way = {side->walk.m_onward ? 1.0f : -1.0f, 0, 0};
    else if (const auto* const other = dynamic_cast<const CMovementComponent*>(moves)) way = ai->looks_along(*other);
    else way = msr::turned(turn_by(m_entity->place.angles()), {0, 0, 1});
    const Vector3 here = m_entity->place.place();
    NavigationOrder order;
    order.kind = NavigationOrder::Kind::kStand;
    order.how_much = 1.0f;
    order.place = Vector3{canonical(here.x + way.x * kAhead), canonical(here.y + way.y * kAhead), canonical(here.z + way.z * kAhead)};
    navigation->order(order, false);
}

// Its place on the path is near an end of its line where the next one turns away by more than about 53 degrees.
bool CRamAttack::is_at_corner(const GroundPath& path) const {
    constexpr int32_t kAlike = 0x3F19999A, kNear = 0x42140000;   // 0.6 and 37, compared as whole numbers; from 0x0059F9C4
    float share;
    Vector2 at{0, 0};
    const int32_t here = path.lines() < 2 ? -1 : path.nearest(plane::xy(m_entity->place.place()), &share, &at);
    if (here < 0) return false;                      // FIX (A): for a place that is a NaN the original reads before the path
    const auto normal = [](const GroundPath::Line& line) { return plane::left_of(plane::minus(line.to, line.from)); };
    const Vector2 its = normal(path.line(uint32_t(here)));
    const auto turns = [&](const GroundPath::Line& other, const Vector2& corner) {
        const Vector2 way = plane::minus(corner, at);
        return plane::whole(plane::dot(normal(other), its)) < kAlike && plane::whole(std::sqrt(plane::dot(way, way))) < kNear;
    };
    if (here > 0) {
        const GroundPath::Line before = path.line(uint32_t(here) - 1);
        if (turns(before, before.to)) return true;
    }
    if (uint32_t(here) + 1 == path.lines()) return false;
    const GroundPath::Line after = path.line(uint32_t(here) + 1);
    return turns(after, after.from);
}

// FIX (A): without settings of its own kind it may not; the original reads through null.
bool CRamAttack::may_be_chosen(const AttackAsked& asked, int32_t number) const {
    if (!CAttack::may_be_chosen(asked, number)) return false;
    const auto* const ai = dynamic_cast<const CAIComponent*>(asked.m_own->way(Way::kAI));
    if (!ai || !ai->m_reached || !m_its_ram || (m_its_ram->m_not_at_corners && is_at_corner(ai->m_path))) return false;
    float away = ai->path_distance(m_its_ram->m_only_ahead, false);
    if (away < 0 && asked.m_minds_look) return false;
    away = std::fabs(away);
    if (m_its_ram->m_only_as_far && std::fabs(carries()) < away) return false;
    if (0 < m_its_ram->m_least && crt::gt_or_nan(m_its_ram->m_least, away)) return false;
    if (0 < m_its_ram->m_most && crt::gt_or_nan(away, m_its_ram->m_most)) return false;
    return crt::gt_or_nan(0, m_its_ram->m_reached_for) || ai->m_reached_for >= m_its_ram->m_reached_for;
}

// FIX (A): 0 for an action that its model doesn't have, where the original reads through null.
float CRamAttack::carries() const {
    static const StringId kFullBody("FullBody");
    const CAnimationComponent* const plays = animation_of(*m_entity);
    if (!plays) return -1.0f;
    const Action* const its = plays->find_action(kFullBody, action(*m_entity), false);
    if (!its) return 0;
    const Matrix moves = plays->motion(0, its->seconds, its, false, true, kMotionPlace);
    const Vector3 way = msr::turned(turn_by(m_entity->place.angles()), {moves.rows[0][3], moves.rows[1][3], moves.rows[2][3]});
    return canonical(std::sqrt(way.x * way.x + way.y * way.y + way.z * way.z));
}

ElectrifiedReaction CCharClassMoheekAIComponent::reaction_to_armor(const Hit& hit) const {
    static const StringId kElectricity("electrify");
    return hit.m_by_collider && hit.m_by_collider->m_name == kElectricity ? ElectrifiedReaction::kNoneFromHer : m_electrified_reaction;
}

void CCharClassMoheekAIComponent::add_attacks() {
    m_electricity.m_name = StringId("ELECTRIFYING");
    m_electricity.m_action = StringId("attackspecialinit");
    m_electricity.m_flying = CCharClassAttack::Flying::kNot;
    m_electricity.m_after_begin = 1.0f;
    m_electricity.m_sight = Sight::kFrontAndBack;
    m_electricity.m_most_distance = 600.0f;
    auto rests = std::make_unique<CAttackPreset_Default>();
    rests->set_defaults();
    rests->m_least_pause = 3.0f, rests->m_most_pause = 4.0f;
    m_electricity.add_preset(std::move(rests));
    m_ram.m_name = StringId("RAM");
    m_ram.m_action = StringId("attackram");
    m_ram.m_flying = CCharClassAttack::Flying::kNot;
    m_ram.m_after_begin = 0.33f;
    m_ram.m_sight = Sight::kPosition;
    m_ram.m_not_at_corners = true;
    auto preset = std::make_unique<CAttackPreset_Default>();
    preset->set_defaults();
    preset->m_least_pause = preset->m_most_pause = 0.3f;
    preset->m_looks_to_target = false;
    m_ram.add_preset(std::move(preset));
}

void CMoheekAIComponent::take_settings(CCharClassComponent* its, bool its_own) {
    CBehaviorTreeAIComponent::take_settings(its, its_own);
    m_attacks.append(&m_ram);
    const auto* const own = dynamic_cast<const CCharClassMoheekAIComponent*>(its);
    m_ram.take_settings(own ? &own->m_ram : nullptr);
    m_attacks.append(&m_electricity);
    m_electricity.take_settings(own ? &own->m_electricity : nullptr);
}

void keep_side(CAIComponent& ai) {
    static const StringId kSide("fDirX");
    float before;
    if (!ai.m_values.get(ai.section(), kSide, &before)) return;
    const auto* const moves = dynamic_cast<const CEnemyMovement*>(ai.entity->way(Way::kMovement));
    const bool onward = moves && moves->its && moves->its->along_ground ? moves->walk.m_onward : !(ai.entity->place.angles().y < 0);
    ai.m_values.set(ai.section(), kSide, onward ? 1.0f : -1.0f);
}

void CMoheekAIComponent::pushed(CEntity& by) {
    CBehaviorTreeAIComponent::pushed(by);
    keep_side(*this);
}

void CMoheekAIComponent::armor_pushes(CEntity& by, float seconds, float damage, const Touch& touch) {
    CBehaviorTreeAIComponent::armor_pushes(by, seconds, damage, touch);
    keep_side(*this);
}

void CMoheekAIComponent::thawed() {
    if (auto* const moves = dynamic_cast<CEnemyMovement*>(entity->way(Way::kMovement))) moves->take_path(m_path);
}

}  // namespace msr::game
