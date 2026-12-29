#include "game/world/aerial_ramming.h"

#include <bit>
#include <cmath>
#include <limits>
#include <numbers>

#include "crt/arm_float.h"
#include "game/camera/camera_presets.h"
#include "game/collision/collider.h"
#include "game/collision/find_contact.h"
#include "game/collision/plane.h"
#include "game/collision/shape.h"
#include "game/collision/space.h"
#include "game/engine/easing.h"
#include "game/engine/game_steps.h"
#include "game/graphics/animation_tree.h"
#include "game/math/directions.h"
#include "game/math/vector2.h"
#include "game/reflection/declare.h"
#include "game/world/action_tags.h"
#include "game/world/ai_attack_component.h"
#include "game/world/ai_navigation.h"
#include "game/world/alpha_ai.h"
#include "game/world/animation_component.h"
#include "game/world/ball_movement.h"
#include "game/world/collision_component.h"
#include "game/world/enemy_movement.h"
#include "game/world/enemy_movement_settings.h"
#include "game/world/entity.h"
#include "game/world/entity_lists.h"
#include "game/world/fx_component.h"
#include "game/world/interpolation_component.h"
#include "game/world/level_shapes.h"
#include "game/world/model_component.h"
#include "game/world/player_movement.h"
#include "game/world/samus_movement.h"
#include "game/world/scenario.h"

namespace msr::game {

using crt::canonical;
using plane::whole;
using plane::xy;

constinit CClass CCharClassAerialRammingAttack::s_class = a_class<CCharClassAerialRammingAttack, CCharClassAttack>("CCharClassAerialRammingAttack");
constinit CClass CAerialRammingAttack::s_class = a_class<CAerialRammingAttack, CAttack>("CAerialRammingAttack");
constinit CClass CAlphaAerialRammingAttack::s_class = a_class<CAlphaAerialRammingAttack, CAerialRammingAttack>("CAlphaAerialRammingAttack");
constinit CClass CCharClassAlphaTripleAerialRammingAttack::s_class = a_class<CCharClassAlphaTripleAerialRammingAttack, CCharClassAerialRammingAttack>("CCharClassAlphaTripleAerialRammingAttack");
constinit CClass CAlphaTripleAerialRammingAttack::s_class = a_class<CAlphaTripleAerialRammingAttack, CAlphaAerialRammingAttack>("CAlphaTripleAerialRammingAttack");

namespace {

Vector3 plus(const Vector3& a, const Vector3& b) { return {canonical(a.x + b.x), canonical(a.y + b.y), canonical(a.z + b.z)}; }
Vector3 minus(const Vector3& a, const Vector3& b) { return {canonical(a.x - b.x), canonical(a.y - b.y), canonical(a.z - b.z)}; }
Vector3 times(const Vector3& a, float by) { return {canonical(a.x * by), canonical(a.y * by), canonical(a.z * by)}; }
float dot(const Vector3& a, const Vector3& b) { return canonical(canonical(canonical(a.x * b.x) + canonical(a.y * b.y)) + canonical(a.z * b.z)); }
float dot(const Vector2& a, const Vector2& b) { return canonical(canonical(a.x * b.x) + canonical(a.y * b.y)); }
Vector3 direction(const Vector3& way) { return times(way, canonical(1.0f / canonical(canonical(std::sqrt(dot(way, way))) + 0x1.a36e2ep-14f))); }   // and 0.0001
Vector2 direction(const Vector2& way) {
    const float its = canonical(std::sqrt(dot(way, way)));
    return its == 0 ? way : Vector2{canonical(way.x / its), canonical(way.y / its)};
}

CMovementComponent* movement_of(const CEntity& entity) { return dynamic_cast<CMovementComponent*>(entity.way(Way::kMovement)); }

// How fast it moves, as a share of its speed; `otherwise` when it doesn't, or has none.
float share_of_speed(const CMovementComponent* moves, float otherwise) {
    if (!moves || !(moves->real_speed_length > 0)) return otherwise;
    const float speed = moves->CMovementComponent::motion_speed();
    return speed > 0 ? canonical(moves->real_speed_length / speed) : otherwise;
}

float ahead(CEntity& own) { return own.place.angles().y > 0 ? 1.0f : -1.0f; }

// FIX (A), here and wherever it goes on without a navigation, an animation or settings: the original reads some of them through null.
void order_to(const CEntity& own, const NavigationOrder& order, bool all) {
    if (CAINavigationComponent* const navigation = own.way(Way::kAI) ? navigation_of(own) : nullptr) navigation->order(order, all);
}

NavigationOrder to_stand() {
    NavigationOrder order;
    order.kind = NavigationOrder::Kind::kStand;
    return order;
}

void look_ahead(CEntity& own) {
    NavigationOrder looks = to_stand();
    looks.look = Vector3{ahead(own), 0, 0};
    order_to(own, looks, false);
}

}  // namespace

void CAerialRammingAttack::take_settings(const CCharClassAttack* its) {
    CAttack::take_settings(its);
    m_its_own = dynamic_cast<const CCharClassAerialRammingAttack*>(its);
}

// Its states.

void CAerialRammingAttack::go_to(State next) {
    m_next = next;
    if (!m_steps) change();
}

void CAerialRammingAttack::change() {
    const State now = m_next, before = m_state;
    if (now != State::kSame && now != before) {
        if (before == State::kRams) {                // @ 0x0037B6AC
            m_rams_for = 0;
            if (auto* const effects = dynamic_cast<CFXComponent*>(m_entity->way(Way::kFX))) effects->activate(StringId("blockingattackinit"), false, false);
        }
        if (before == State::kBrakes) m_braked_for = 0;   // @ 0x0037C6E8
        if (before == State::kGlides) m_glided_for = 0;   // @ 0x0037B1B0
        m_state = now;
        enter(now, before);
    }
    m_next = State::kSame;
}

void CAerialRammingAttack::enter(State now, State before) {
    if (now == State::kTurns) begins_to_turn();
    if (now == State::kWarns) begins_to_warn(before);
    if (now == State::kRams) m_rams_for = 0, m_away = std::numeric_limits<float>::max(), look_how_near();   // @ 0x0037B998
    if (now == State::kBrakes) m_braked_for = 0;     // @ 0x0037AC38
    if (now == State::kGlides) m_glided_for = before == State::kBrakes ? m_braked_for : 0;   // which is 0 by then. @ 0x0037B330
}

void CAerialRammingAttack::step_state(float delta, NavigationOrder& order) {
    if (m_state == State::kTurns) turn(delta);
    if (m_state == State::kWarns) warn(order);
    if (m_state == State::kRams) ram(delta, order);
    if (m_state == State::kBrakes) brake(delta, order);
    if (m_state == State::kGlides) glide(delta, order);
}

void CAerialRammingAttack::begins() { go_to(action_has(*m_entity, "Turn") ? State::kTurns : State::kWarns); }

// One state after the other in the same step, each with all of its time, but no more than ten: 0x006A7390.
void CAerialRammingAttack::step(float delta) {
    const auto* const moves = dynamic_cast<const CEnemyMovement*>(m_entity->way(Way::kEnemyMovement));
    if (!m_entity->way(Way::kAI) || !navigation_of(*m_entity) || !moves || !moves->its) return;
    NavigationOrder order;
    order.kind = NavigationOrder::Kind::kNone;
    m_steps = true;
    for (int count = 0; count < 10; ++count) {
        step_state(delta, order);
        if (m_next == State::kSame) break;
        change();
    }
    m_steps = false;
    order_to(*m_entity, order, false);
}

void CAerialRammingAttack::ends() {
    go_to(State::kOver);
    stand_here();
}

void CAerialRammingAttack::stand_here() {
    NavigationOrder order = to_stand();
    order.how_much = 0.0f;
    order.place = m_entity->place.place();
    order.look = Vector3{ahead(*m_entity), 0, 0};
    order_to(*m_entity, order, true);
}

// Where she is, and the way there.

CAerialRammingAttack::She CAerialRammingAttack::where_she_is() const {
    const auto* const ai = dynamic_cast<const CBaseAlphaAIComponent*>(m_entity->way(Way::kAI));
    return ai ? ai->m_she : She::kInTheOpen;
}

bool CAerialRammingAttack::is_behind(float x) const {
    const float angle = m_entity->place.angles().y, own = m_entity->place.place().x;
    return (angle > 0 && own > x) || (angle < 0 && own < x);
}

Vector3 CAerialRammingAttack::to_her() const {
    const CEntity* const her = target_of(*m_entity);
    const auto* const moves = her ? dynamic_cast<CPlayerMovement*>(her->way(Way::kMovement)) : nullptr;
    const auto* const model = her ? dynamic_cast<const CModelUpdaterComponent*>(her->way(Way::kModelUpdater)) : nullptr;
    if (!moves || !model) return {0, 0, 0};
    const float own_y = m_entity->place.place().y;
    Vector3 at = her->place.place();
    if (const auto* const samus = dynamic_cast<const CSamusMovement*>(her->way(Way::kSamusMovement))) {
        if (whole(samus->space_jump_seconds) > plane::kOne) {
            if (at.y > own_y) at.y = own_y;
            return at;
        }
        if (action_has(*her, "Hang") || action_has(*her, "Grapple")) return at;
    }
    const auto* const own_moves = dynamic_cast<const CEnemyMovement*>(m_entity->way(Way::kEnemyMovement));
    float above = canonical((own_moves ? own_moves->half_side() : 0.0f) + 20.0f);
    if (moves->kept_touch.m_collider) {
        if (where_she_is() == She::kByWall) above = canonical(above + 40.0f);
        return plus(moves->kept_touch.m_contact.m_at, times(moves->kept_touch.m_contact.m_normal, above));
    }
    at = const_cast<CPlayerMovement*>(moves)->drop_from(at, 1000.0f, nullptr, nullptr);
    if (above > model->m_floor) at.y = canonical(canonical(at.y - model->m_floor) + above);
    return at;
}

Vector3 CAerialRammingAttack::after_action(bool to_left) const {
    const Vector3 here = m_entity->place.place();
    const CAnimationComponent* const animation = animation_of(*m_entity);
    const Action* const its = animation && m_its_own ? animation->find_action(StringId("FullBody"), m_its_own->m_action, false) : nullptr;
    if (!its) return here;
    Vector3 angles = angles_to(m_its_own->m_warns_look);
    angles.y = to_left ? -std::fabs(angles.y) : std::fabs(angles.y);
    const Matrix moved = animation->motion(0, its->seconds, its, false, true, kMotionPlace);
    return plus(here, turned(turn_by(angles), {moved.rows[0][3], moved.rows[1][3], moved.rows[2][3]}));
}

Vector3 CAerialRammingAttack::from_there(bool slows) const {
    const CEntity* const her = target_of(*m_entity);
    const float her_x = her ? her->place.place().x : 0;
    Vector3 out = her && m_entity->way(Way::kAnimation) ? after_action(!(her_x > m_entity->place.place().x)) : m_entity->place.place();
    const CMovementComponent* const moves = movement_of(*m_entity);
    if (!slows || !moves || !her || !is_behind(her_x)) return out;   // FIX (A): the original asks for the place of nobody
    constexpr float kTurnsFor = 0x1.aaaaaap-1f;      // 0.83333
    const float share = share_of_speed(moves, 0), speed = moves->CMovementComponent::motion_speed();
    const float less = canonical(canonical(canonical(speed * -0.6f) * kTurnsFor) * kTurnsFor);
    const float far = canonical(less + canonical(canonical(speed * share) * kTurnsFor));
    return plus(out, times(direction(moves->real_speed), far));
}

void CAerialRammingAttack::find_way(const Vector3& from, const Vector3& to, She she, LevelPath& out) const {
    const float side = to.x > from.x ? 1.0f : -1.0f;
    const float aside = std::fabs(canonical(to.x - from.x)), down = std::fabs(canonical(to.y - from.y));
    const auto below = [&](float share) {
        return minus(plus(from, {canonical(canonical(side * aside) * 0.2f), 0, 0}), {0, canonical(down * share), 0});
    };
    std::vector<Vector3> line;
    if (she == She::kInTheOpen) line = {from, below(0.8f), minus(to, {canonical(side * 200.0f), 0, 0}), plus(to, {canonical(side * 200.0f), 0, 0})};
    if (she == She::kByWall) line = {from, below(0.6f), to, plus(to, {canonical(side * 100.0f), 0, 0})};
    if (she == She::kHangs) line = {from, plus(from, times(minus(to, from), 0.5f)), to, plus(to, {canonical(side * 200.0f), 0, 0})};
    out.lines.clear();
    out.lines.push_back(std::move(line));
}

bool CAerialRammingAttack::goes(const CEntity& own, const Vector3& from, const Vector3& to, Vector3* out, bool* hers) const {
    constexpr uint32_t kStopping = 0x23;
    const CEntity* const her = target_of(own);
    auto* const moves = dynamic_cast<CCharacterMovement*>(own.way(Way::kMovement));
    Collider* const its = her && moves && g_level_shapes ? moves->collider() : nullptr;
    if (!its || !its->m_shape) {
        *out = from;
        return false;
    }
    NearestTouch first(from);
    if (!g_level_shapes->m_space.test_way(kStopping, *its->m_shape, place_and_scale(from, {1, 1, 1}), xy(minus(to, from)), &first)) return true;
    const Collider* const touched = first.m_touch.m_collider.get();
    if (touched && touched->m_part && touched->m_part->entity == her) return *hers = true;
    const Bounds3 box = its->m_shape->box(its->m_shape->m_place);
    const float wide = canonical(box.most.x - box.least.x), high = canonical(box.most.y - box.least.y);
    const float back = canonical(canonical((wide > high ? wide : high) * 0.5f) + 1.0f);
    const Contact& contact = first.m_touch.m_contact;
    *out = plus(contact.m_at, times({-contact.m_toward.x, -contact.m_toward.y, -contact.m_toward.z}, back));
    return false;
}

bool CAerialRammingAttack::is_free(const CEntity* own, const Vector3* from) const {
    if (!own || !m_its_own) return true;
    Vector3 begin = from ? *from : from_there(), farthest = m_entity->place.place();
    bool hers = false;
    if (!goes(*own, m_entity->place.place(), begin, &farthest, &hers)) begin = farthest;
    const Vector3 to = to_her();
    const float up = canonical(to.y - begin.y);
    if (up <= 0) {
        const auto is_wrong = [](float is, float least, float most) { return (least > 0 && least > is) || (most > 0 && most < is); };
        if (is_wrong(std::fabs(up), m_its_own->m_least_above, m_its_own->m_most_above)) return false;
        if (is_wrong(std::fabs(canonical(to.x - begin.x)), m_its_own->m_least_aside, m_its_own->m_most_aside)) return false;
    }
    LevelPath way;
    find_way(begin, to, where_she_is(), way);
    const std::vector<Vector3>& line = way.lines[0];
    if (line.size() != 4) return true;
    for (size_t i = 0; i < 2; ++i) {
        hers = false;
        if (!goes(*own, line[i], line[i + 1], &farthest, &hers)) return false;
        if (hers) break;
    }
    return true;
}

bool CAerialRammingAttack::may_be_chosen(const AttackAsked& asked, int32_t number) const {
    return (!m_entity || shows_its_turn(*m_entity, 0.1f)) && CAttack::may_be_chosen(asked, number) && is_free(asked.m_own, nullptr);
}

StringId CAerialRammingAttack::action(CEntity& own) const {
    return m_its_own && !m_its_own->m_turn.empty() && is_behind(to_her().x) ? m_its_own->m_turn : CAttack::action(own);
}

// It turns, and shows that it will ram.

void CAerialRammingAttack::forget() {
    m_she = where_she_is();
    m_to = to_her();
    m_to_left = m_to.x < m_entity->place.place().x;
    m_stopped = false;
    m_how_much = 0;
    m_stopped_at = {0, 0, 0};
}

void CAerialRammingAttack::begins_to_turn() {
    forget();
    const CMovementComponent* const moves = movement_of(*m_entity);
    m_turns_with = share_of_speed(moves, 1.0f);
    m_from = from_there();
    if (auto* const part = dynamic_cast<CAIAttackComponent*>(m_entity->way(Way::kAIAttack))) find_way(m_from, m_to, m_she, part->m_way);
    m_entity->place.take_angles({0, m_entity->place.angles().y < 0 ? -std::numbers::pi_v<float> / 2 : std::numbers::pi_v<float> / 2, 0});
    m_entity->was_turned = true;
    if (!moves) return;
    const Vector3 here = m_entity->place.place();
    NavigationOrder order = to_stand();
    order.look = Vector3{m_to.x > here.x ? 1.0f : -1.0f, 0, 0};
    order.how_much = m_turns_with;
    order.place = plus(here, times(moves->real_speed, 5.0f));
    order_to(*m_entity, order, true);
}

void CAerialRammingAttack::begins_to_warn(State before) {
    const Vector3 here = m_entity->place.place();
    if (before != State::kTurns) {
        forget();
        m_from = after_action(!(m_to.x > here.x));
        if (auto* const part = dynamic_cast<CAIAttackComponent*>(m_entity->way(Way::kAIAttack))) find_way(m_from, m_to, m_she, part->m_way);
    }
    if (!m_its_own) return;
    NavigationOrder order = to_stand();
    order.look = m_its_own->m_warns_look;
    order.look->x = m_to.x > here.x ? std::fabs(order.look->x) : -std::fabs(order.look->x);
    order.how_much = 0.0f;
    order.place = here;
    order_to(*m_entity, order, true);
}

bool CAerialRammingAttack::aim() {
    const float here = m_entity->place.place().x;
    const Vector3 to = to_her();
    if (m_to_left ? !(here > to.x) : to.x < here) return false;
    if (!is_free(m_entity, &m_from)) return false;
    m_she = where_she_is();
    m_to = to;
    return true;
}

void CAerialRammingAttack::turn(float delta) {
    if (!m_entity->way(Way::kAnimation) || action_has(*m_entity, "Turn")) aim();
    else return go_to(State::kWarns);
    if (!m_entity->way(Way::kAI) || !navigation_of(*m_entity)) return;
    m_turns_with = canonical(m_turns_with - canonical(delta * 1.2f));
    if (m_turns_with <= 0) m_turns_with = 0;
    NavigationOrder order = to_stand();
    order.how_much = m_turns_with;
    order_to(*m_entity, order, false);
}

void CAerialRammingAttack::warn(NavigationOrder& order) {
    if (leaves_place() || !aim() || !m_its_own) return;
    const float angle = m_entity->place.angles().y;
    if ((angle > 0 && m_from.x < m_to.x) || (angle < 0 && m_from.x > m_to.x)) return;
    order.look = m_its_own->m_warns_look;
    order.look->x = m_to.x > m_entity->place.place().x ? std::fabs(order.look->x) : -std::fabs(order.look->x);
}

// It rams, and brakes.

void CAerialRammingAttack::event_148() {
    if (!m_entity->way(Way::kAI) || !navigation_of(*m_entity) || !target_of(*m_entity) || !m_its_own) return;
    auto* const part = dynamic_cast<CAIAttackComponent*>(m_entity->way(Way::kAIAttack));
    if (!part) return;
    const Vector3 here = m_entity->place.place();
    const CMovementComponent* const moves = movement_of(*m_entity);
    const float speed = moves ? moves->CMovementComponent::motion_speed() : 0.0f;
    m_how_much = speed > 0 ? canonical(m_its_own->m_speed / speed) : 0.0f;
    find_way(here, m_to, m_she, part->m_way);
    NavigationOrder order;
    order.kind = NavigationOrder::Kind::kFollowPath;
    order.look = direction(minus(m_to, here));
    order.how_much = m_how_much;
    order.when_there = [this](CEntity& own) { past_her(own); };
    order.follow.path = &part->m_way;
    order.follow.type = PathOrder::Type::kOnce;
    order.follow.reached_at = 50.0f;
    order.follow.looks_ahead = 300.0f;
    order.follow.change_a_second = canonical(m_its_own->m_speeds_up * m_how_much);
    order.follow.looks_up = CCharClassAINavigationComponent::LooksUp::kAsItGoes;
    order.follow.full_look_up_at = 150.0f;
    order.follow.most_look_up = 0.7f;
    order_to(*m_entity, order, true);
    if (m_state == State::kWarns) go_to(State::kRams);
}

void CAerialRammingAttack::ram(float delta, NavigationOrder& order) {
    m_rams_for = canonical(m_rams_for + delta);
    if (!leaves_place()) order.look = direction(minus(m_to, m_entity->place.place()));
    look_how_near();
}

void CAerialRammingAttack::look_how_near() {
    const CEntity* const her = target_of(*m_entity);
    if (!her || !m_its_own) return;
    const Vector3 way = minus(m_entity->place.place(), her->place.place());
    const float away = canonical(std::sqrt(dot(way, way)));
    auto* const effects = dynamic_cast<CFXComponent*>(m_entity->way(Way::kFX));
    if (m_away > m_its_own->m_near && away <= m_its_own->m_near && effects) {
        effects->activate(StringId("blockingattackinit"), false, false);
        effects->play_to_end(StringId("blockingattackend"));
    }
    m_away = away;
}

bool CAerialRammingAttack::leaves_place() {
    const auto* const ai = dynamic_cast<const CBossAIComponent*>(m_entity->way(Way::kAI));
    if (!ai || ai->m_target_inside) return false;
    if (m_state == State::kRams || m_state == State::kBrakes) return m_its_own && end_with(*m_entity, m_its_own->m_end);
    const auto* const moves = dynamic_cast<const CEnemyMovement*>(m_entity->way(Way::kEnemyMovement));
    if (!moves || !moves->its || !m_entity->way(Way::kAnimation)) return false;
    start_action(*m_entity, moves->its->flying_relax.c_str(), kOnlyAfter);
    return true;
}

bool CAerialRammingAttack::end_with(CEntity& own, const StringId& action) {
    if (m_state != State::kOver && m_state != State::kWarns && m_state != State::kRams) return false;
    if (!own.way(Way::kAnimation) || !action_has(own, "Attack") || !start_action(own, action.c_str())) return false;
    constexpr float kFar = 5000.0f;
    const Vector3 look{ahead(own), 0.4f, 0}, here = own.place.place();
    NavigationOrder order = to_stand();
    order.look = look;
    order.how_much = m_how_much;
    order.place = plus(here, times(look, kFar));
    order_to(own, order, true);
    go_to(State::kBrakes);
    m_she = where_she_is();
    m_to = own.place.place();
    return true;
}

// The floor that it glides along as it comes in doesn't stop it. Then: it hardly moves, she isn't where it flies to any more, it was stopped here before, or what is in its way is straight ahead.
void shake(const StringId& name, const Vector3& way) {
    shake_camera(name, way);
    const CEntity* const player = game_entities().m_player.get();
    auto* const ball = player ? dynamic_cast<CMorphBallMovement*>(player->way(Way::kMovement)) : nullptr;
    if (ball) ball->shaken_off();
}

void CAerialRammingAttack::met(CEntity& own, const Touch& touch) {
    const CMovementComponent* const own_moves = movement_of(*m_entity);
    if (!own_moves || !m_its_own) return;
    const Contact& contact = touch.m_contact;
    const int32_t fast = whole(own_moves->real_speed_length);
    if (whole(contact.m_normal.y) >= 0x3F4CCCCD && dot(contact.m_toward, own_moves->real_speed) > 0 && fast >= plane::kOne) return;   // 0.8
    const bool was_stopped = m_stopped;
    if (m_state == State::kRams) {
        const CEntity* const her = target_of(own);
        if (whole(m_rams_for) > 0x3E4CCCCD && her) { // 0.2
            const Vector3 here = own.place.place(), last = m_stopped_at;
            const Vector2 to_her = direction(xy(minus(her->place.place(), here))), goes = direction(xy(minus(m_to, here)));
            const auto near = [](float is, float was) { return plane::near(is, was, 0.1f); };
            const bool stops = fast <= plane::kOne || whole(dot(to_her, goes)) < 0x3F333333 || (near(here.x, last.x) && near(here.y, last.y) && near(here.z, last.z)) ||
                               std::bit_cast<uint32_t>(dot(xy(contact.m_normal), goes)) > 0xBF666666;   // below 0.7, and below -0.9
            if (stops && end_with(own, m_its_own->m_impact)) m_stopped = true;
            m_stopped_at = here;
        }
    } else if (m_state == State::kBrakes && !m_stopped) {
        if (!(canonical(m_its_own->m_brakes_for * 0.7f) > m_braked_for) || start_action(own, m_its_own->m_impact.c_str())) m_stopped = true;
    }
    if (!m_stopped) return;
    if (!was_stopped && !m_its_own->m_shake.empty() && own.way(Way::kAI)) shake(m_its_own->m_shake, {m_entity->place.angles().y > 0 ? 1.0f : -1.0f, 0, 0});
    look_ahead(*m_entity);
}

void CAerialRammingAttack::brake(float delta, NavigationOrder& order) {
    m_braked_for = canonical(m_braked_for + delta);
    if (m_stopped) {
        order.how_much = 0.0f;
        return go_to(State::kGlides);
    }
    if (!m_entity->way(Way::kMovement) || !m_its_own) return;
    const float all = m_its_own->m_brakes_for, glides = m_its_own->m_glides;
    float much = 0;
    if (all > m_braked_for) much = canonical(m_how_much * follow_curve(canonical(1.0f - canonical(canonical(all - m_braked_for) / all)), "i2"));
    much = canonical(glides + canonical(much * canonical(1.0f - glides)));
    if (plane::near(much, glides, 0.001f)) go_to(State::kGlides);
    order.how_much = much;
}

void CAerialRammingAttack::glide(float delta, NavigationOrder& order) {
    if (!m_its_own) return;
    const CCharClassAerialRammingAttack& its = *m_its_own;
    m_glided_for = canonical(m_glided_for + delta);
    float much = 0;
    if (!m_stopped && its.m_glides_for > 0) {
        const float over = canonical(m_glided_for - its.m_brakes_for), most = its.m_glides_for;
        much = canonical(its.m_glides * canonical(1.0f - canonical((over <= 0 ? 0.0f : over < most ? over : most) / most)));
    }
    const float wait = m_stopped ? its.m_ends_after_impact : its.m_ends_after;
    if (wait > 0) {
        look_ahead(*m_entity);
        CMovementComponent* const moves = movement_of(*m_entity);
        const CAnimationComponent* const animation = animation_of(*m_entity);
        if (m_glided_for > wait) {
            const bool is_crazy = animation && animation->m_tree && animation->m_tree->plays("crazy", false);
            start_action(*m_entity, (is_crazy ? its.m_crazy_end : its.m_loop_end).c_str(), kOnlyAfter);
        } else if (moves && g_level_shapes) {
            const Vector2 from = xy(m_entity->place.place()), to{from.x, canonical(from.y - its.m_ground_within)};
            if (g_level_shapes->m_space.test_line(3, {from, to, plane::minus(to, from)}, nullptr)) moves->set_speed(its.m_bounce);
        }
    }
    order.how_much = much;
}

// Three in a row.

void CAlphaAerialRammingAttack::step(float delta) {
    CAerialRammingAttack::step(delta);
    if (m_state == State::kWarns || m_state == State::kRams || m_state == State::kBrakes) return;
    const auto* const ai = dynamic_cast<const CAlphaAIComponent*>(m_entity->way(Way::kAI));
    const auto* const moves = dynamic_cast<const CEnemyMovement*>(m_entity->way(Way::kEnemyMovement));
    if (ai && moves && moves->its && m_entity->way(Way::kAnimation) && ai->m_layers.m_next == -1 && ai->m_layers.m_own != -1 && ai->m_layers.is_in_other())
        start_action(*m_entity, moves->its->flying_relax.c_str(), kOnlyAfter);
}

bool CAlphaAerialRammingAttack::may_be_chosen(const AttackAsked& asked, int32_t number) const {
    const auto* const ai = m_entity ? dynamic_cast<const CAlphaAIComponent*>(m_entity->way(Way::kAI)) : nullptr;
    return (!ai || ai->m_layers.may_attack()) && CAerialRammingAttack::may_be_chosen(asked, number);
}

void CAlphaTripleAerialRammingAttack::begins() {
    CAlphaAerialRammingAttack::begins();
    m_rams = 1;
}

bool CAlphaTripleAerialRammingAttack::may_be_chosen(const AttackAsked& asked, int32_t number) const {
    const auto* const ai = m_entity ? dynamic_cast<const CAlphaAIComponent*>(m_entity->way(Way::kAI)) : nullptr;
    const auto* const its = ai ? static_cast<const CCharClassAlphaAIComponent*>(ai->own()) : nullptr;
    if (ai && ai->m_frozen == CAlphaAIComponent::Frozen::kByCharged) return false;
    if (its && ai->m_forced_attack.empty() && its->m_type == CCharClassAlphaAIComponent::Type::kNewborn) return false;
    return CAlphaAerialRammingAttack::may_be_chosen(asked, number);
}

void CAlphaTripleAerialRammingAttack::event_142() {
    if (const auto* const ai = dynamic_cast<const CAlphaAIComponent*>(m_entity->way(Way::kAI)); ai && ai->m_layers.is_in_other()) return;
    const Vector3 from = from_there(false);
    if (!is_free(m_entity, &from) || m_rams >= 3) return;
    stand_here();
    if (m_its) start_action(*m_entity, m_its->m_action.c_str(), kOnlyAfter);
    go_to(State::kWarns);
    ++m_rams;
}

}  // namespace msr::game
