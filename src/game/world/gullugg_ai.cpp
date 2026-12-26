#include "game/world/gullugg_ai.h"

#include <bit>
#include <cmath>
#include <memory>
#include <numbers>
#include <string>

#include "crt/arm_float.h"
#include "game/collision/plane.h"
#include "game/collision/shape.h"
#include "game/graphics/animation_nodes.h"
#include "game/graphics/animation_tree.h"
#include "game/reflection/declare.h"
#include "game/world/action_tags.h"
#include "game/world/ai_navigation.h"
#include "game/world/ai_path_following.h"
#include "game/world/animation_component.h"
#include "game/world/entity.h"
#include "game/world/frozen_component.h"
#include "game/world/level_shapes.h"

namespace msr::game {

using crt::canonical;

constinit CClass CCharClassGulluggDiveAttack::s_class = a_class<CCharClassGulluggDiveAttack, CCharClassAttack>("CCharClassGulluggDiveAttack");
constinit CClass CGulluggDiveAttack::s_class = a_class<CGulluggDiveAttack, CAttack>("CGulluggDiveAttack");
constinit CClass CCharClassGulluggAIComponent::s_class = a_class<CCharClassGulluggAIComponent, CCharClassBehaviorTreeAIComponent>("CCharClassGulluggAIComponent");
constinit CClass CGulluggAIComponent::s_class = a_class<CGulluggAIComponent, CBehaviorTreeAIComponent>("CGulluggAIComponent");

namespace {

constexpr uint32_t kStopping = 3;                    // the layers of what stops it: the level's walls

// From the one to the other in the plane: the direction, about 1 long, and how far.
struct Apart {
    Vector2 way;
    float far;
};
Apart apart(const CEntity& own, const CEntity& target) {
    constexpr float kHardly = 0x1.a36e2ep-14f;       // 0.0001
    const Vector3 here = own.place.place(), there = target.place.place();
    const float x = canonical(there.x - here.x), y = canonical(there.y - here.y);
    const float far = canonical(std::sqrt(canonical(canonical(x * x) + canonical(y * y))));
    const float share = canonical(1.0f / canonical(far + kHardly));
    return {{canonical(x * share), canonical(y * share)}, far};
}

// The way that it dives: until half of its own size is left to the target's middle; back, if it is nearer than that.
Vector2 way_of_dive(const CEntity& own, const CEntity& target) {
    const Apart its = apart(own, target);
    const float far = canonical(its.far - canonical(own.mC0 * 0.5f));
    return {canonical(its.way.x * far), canonical(its.way.y * far)};
}

CGulluggMovement* gullugg_movement_of(const CEntity& entity) { return dynamic_cast<CGulluggMovement*>(entity.way(Way::kMovement)); }

}  // namespace

void CGulluggDiveAttack::take_settings(const CCharClassAttack* its) {
    CAttack::take_settings(its);
    m_its_own = dynamic_cast<const CCharClassGulluggDiveAttack*>(its);
}

void CGulluggDiveAttack::listen_to(CEnemyMovement* moves) {
    if (auto* const last = static_cast<CEnemyMovement*>(m_moves.get())) last->no_longer_tells(*this);
    m_moves.clear();
    if (!moves) return;
    m_moves = ObjectRef(moves);
    moves->tells(*this);
}

void CGulluggDiveAttack::look_ahead() const {
    m_entity->place.take_angles({0, std::numbers::pi_v<float> / 2, 0});
    m_entity->was_turned = true;
}

// FIX (A), here and in step(): without a navigation the original reads through null.
void CGulluggDiveAttack::stand_here() const {
    NavigationOrder order;
    order.how_much = 0.0f;
    order.kind = NavigationOrder::Kind::kStand;
    order.place = m_entity->place.place();
    if (CAINavigationComponent* const navigation = navigation_of(*m_entity)) navigation->order(order, true);
}

void CGulluggDiveAttack::begins() {
    m_phase = 0;
    const CEntity* const target = target_of(*m_entity);
    if (!target) return;
    look_ahead();
    const Vector3 here = m_entity->place.place();
    const Vector2 way = way_of_dive(*m_entity, *target);
    m_from = {here.x, here.y, 0};
    m_to = {canonical(here.x + way.x), canonical(here.y + way.y), 0};
    if (auto* const moves = dynamic_cast<CEnemyMovement*>(m_entity->way(Way::kMovement))) {
        moves->set_speed({0, 0, 0});
        listen_to(moves);
    }
    stand_here();
}

void CGulluggDiveAttack::step(float) {
    if (m_phase == 1) {
        constexpr int32_t kNear = 0x42C80000;        // 100, of 10 units, compared as bits
        const Vector3 here = m_entity->place.place();
        const float x = canonical(m_to.x - here.x), y = canonical(m_to.y - here.y), z = canonical(m_to.z - here.z);
        if (std::bit_cast<int32_t>(canonical(canonical(canonical(x * x) + canonical(y * y)) + canonical(z * z))) >= kNear) return;
        show_end();
        if (CGulluggMovement* const moves = gullugg_movement_of(*m_entity)) moves->looks_along = false;
        look_ahead();
        return;
    }
    if (m_phase != 0) return;
    const CAnimationComponent* const animation = animation_of(*m_entity);
    const AnimationTree* const tree = animation ? animation->m_tree : nullptr;
    if (!tree || tree->plays("init", false) || !tree->plays("attack", false)) return;
    NavigationOrder order;
    order.how_much = 1.0f;
    order.kind = NavigationOrder::Kind::kStand;
    order.place = m_to;
    const auto from_to = [](const Vector3& a, const Vector3& b) { return Vector3{canonical(b.x - a.x), canonical(b.y - a.y), canonical(b.z - a.z)}; };
    if (tree->plays("left", false)) order.look = from_to(m_to, m_from);   // its model is made to look right
    else if (tree->plays("right", false)) order.look = from_to(m_from, m_to);
    if (CAINavigationComponent* const navigation = navigation_of(*m_entity)) navigation->order(order, true);
    if (CGulluggMovement* const moves = gullugg_movement_of(*m_entity)) moves->looks_along = true;
    m_phase = 1;
}

void CGulluggDiveAttack::ends() {
    listen_to(nullptr);
    look_ahead();
    if (CGulluggMovement* const moves = gullugg_movement_of(*m_entity)) {
        moves->looks_along = false;
        if (is_frozen(*m_entity)) moves->real_speed = {0, 0, 0}, moves->real_speed_length = 0;
    }
    stand_here();
}

void CGulluggDiveAttack::show_end() const {
    const CAnimationComponent* const animation = animation_of(*m_entity);
    for (const char* const each : {"attackleft", "attackright", "attacktop", "attackdown"})
        if (animation && animation->m_tree && animation->m_tree->plays(each, false)) {
            start_action(*m_entity, (std::string(each) + "end").c_str());
            return;
        }
    start_action(*m_entity, "relax", kOnlyAfter);
}

void CGulluggDiveAttack::stepped(How how) {
    if (m_phase == 1 && how == How::kStopped) show_end();
}

// The action whose name is that of the one at play with "end" after it; for one that dives there is such a one. The name by 0x005B3498.
void CGulluggDiveAttack::met(CEntity&, const Touch&) {
    const CAnimationComponent* const animation = animation_of(*m_entity);
    const AnimationTree::Named* const whole = animation && animation->m_tree ? animation->m_tree->named(StringId("FullBody")) : nullptr;
    const Action* const now = whole && !whole->nodes.empty() ? whole->nodes[0]->m_playing.m28 : nullptr;
    start_action(*m_entity, (std::string(now ? now->name.c_str() : "") + "end").c_str());
}

bool CGulluggDiveAttack::may_be_chosen(const AttackAsked& asked, int32_t number) const {
    if (!CAttack::may_be_chosen(asked, number)) return false;
    const CEntity* const target = target_of(*m_entity);
    if (!target) return false;
    const auto* const ai = dynamic_cast<const CGulluggAIComponent*>(m_entity->way(Way::kAI));
    if ((ai && !ai->m_is_on_path) || !g_level_shapes) return false;
    CircleShape as_wide_as_she;
    as_wide_as_she.m_radius = target->mC0;
    const Vector3 here = m_entity->place.place();
    return !g_level_shapes->m_space.test_way(kStopping, as_wide_as_she, place_and_scale({here.x, here.y, 0}, {1, 1, 1}), way_of_dive(*m_entity, *target), nullptr);
}

StringId CGulluggDiveAttack::action(CEntity& own) const {
    const CEntity* const target = target_of(own);
    if (!m_its_own || !own.way(Way::kAnimation) || !target) return StringId("");
    const Vector2 way = apart(*m_entity, *target).way;
    const float down = canonical(canonical(way.x * 0.0f) + canonical(-way.y)), right = canonical(way.x + canonical(way.y * 0.0f));
    if (std::bit_cast<uint32_t>(down) > 0xBECCCCCD) return StringId("attacktopinit");      // below -0.4
    if (std::bit_cast<int32_t>(down) > 0x3F666666) return StringId("attackdowninit");      // 0.9
    return StringId(right > 0 ? "attackrightinit" : "attackleftinit");
}

// Left out: +0x5C, which is set too and which nothing ported asks.
void CCharClassGulluggAIComponent::set_defaults() {
    CCharClassBehaviorTreeAIComponent::set_defaults();
    m_same_from_both_sides = true;
}

void CCharClassGulluggAIComponent::add_attacks() {
    m_dive.m_name = StringId("GULLUGG_DIVE_ATTACK");
    m_dive.m_action = StringId("attack");
    m_dive.m_on_screen = m_dive.m_after_pause = true;
    m_dive.m_flying = CCharClassAttack::Flying::kOnly;
    m_dive.m_least_distance = 50.0f, m_dive.m_most_distance = 550.0f;
    auto preset = std::make_unique<CAttackPreset_Default>();
    preset->set_defaults();
    preset->m_least_pause = 1.5f, preset->m_most_pause = 2.0f;
    preset->m_minds_distance = true, preset->m_looks_to_target = false;
    preset->m_near = preset->m_medium = preset->m_far = preset->m_abused_near = preset->m_abused_medium = preset->m_abused_far = 1.0f;
    m_dive.add_preset(std::move(preset));
}

void CGulluggAIComponent::take_settings(CCharClassComponent* its, bool its_own) {
    CBehaviorTreeAIComponent::take_settings(its, its_own);
    m_attacks.append(&m_dive);
    const auto* const own = dynamic_cast<const CCharClassGulluggAIComponent*>(its);
    m_dive.take_settings(own ? &own->m_dive : nullptr);
}

void CGulluggAIComponent::step(float delta) {
    CBehaviorTreeAIComponent::step(delta);
    const CAINavigationComponent* const navigation = navigation_of(*entity);
    const auto* const follows = navigation ? dynamic_cast<const FollowingMode*>(navigation->mode()) : nullptr;
    m_is_on_path = follows && follows->m_at >= 0;
}

}  // namespace msr::game
