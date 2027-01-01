// Samus hangs from an edge: how it is found, how she takes hold, and how she lets go. docs/movement.md, "Samus hangs from an edge".
#include <algorithm>
#include <bit>
#include <cmath>
#include <limits>
#include <span>
#include <utility>

#include "crt/arm_float.h"
#include "game/collision/edges.h"
#include "game/collision/find_contact.h"
#include "game/collision/shape.h"
#include "game/engine/game_object.h"
#include "game/graphics/animation_tree.h"
#include "game/world/action_tags.h"
#include "game/world/aim_component.h"
#include "game/world/animation_component.h"
#include "game/world/blocks.h"
#include "game/world/entity.h"
#include "game/world/entity_lists.h"
#include "game/world/fx_component.h"
#include "game/world/gun_component.h"
#include "game/world/held_player.h"
#include "game/world/inventory_component.h"
#include "game/world/level_shapes.h"
#include "game/world/player_change.h"
#include "game/world/life_component.h"
#include "game/world/player_stick.h"
#include "game/world/samus_movement.h"

namespace msr::game {

using crt::canonical;
using plane::whole;

namespace {

constexpr float kAhead = 40, kAbove = 63.5f;         // where she looks for an edge, from her place
constexpr float kQuarter = 0x1.921fb6p+0f;           // half pi
constexpr Vector3 kStill{0, 0, 0};

float dot(const Vector3& a, const Vector3& b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
Vector3 plus(const Vector3& a, const Vector3& b) { return {canonical(a.x + b.x), canonical(a.y + b.y), canonical(a.z + b.z)}; }
Vector3 minus(const Vector3& a, const Vector3& b) { return {canonical(a.x - b.x), canonical(a.y - b.y), canonical(a.z - b.z)}; }
Vector3 times(const Vector3& a, float by) { return {canonical(a.x * by), canonical(a.y * by), canonical(a.z * by)}; }
Vector3 negated(const Vector3& a) { return {-a.x, -a.y, -a.z}; }

// Where the line from one point to another goes through what is touched, taken as endless and flat. False when both are on one side. @ 0x0053B610, 0x0053B89C
bool crosses(const Vector3& from, const Vector3& to, const Contact& touched, Vector3* at) {
    const Vector3 &normal = touched.m_normal, &on = touched.m_at;
    const float past = canonical(-(normal.z * on.z) - (on.x * normal.x + on.y * normal.y));
    const auto above = [&](const Vector3& point) { return canonical((normal.y * point.y + normal.z * point.z) + (past + normal.x * point.x)); };
    const float first = above(from), last = above(to);
    if ((first < 0) == (last < 0)) return false;
    *at = plus(from, times(minus(to, from), canonical(first / canonical(first - last))));
    return true;
}

bool touches_circle(uint32_t layers, const Vector3& middle, float radius, TouchListener* listener) {
    CircleShape circle;
    circle.m_radius = radius;
    return g_level_shapes->m_space.test_shape(layers, circle, place_and_scale(middle, {1, 1, 1}), listener);
}

// The stick itself, also while another is forced on her.
Vector2 stick_of(const CEntity& entity) {
    const auto* const its = dynamic_cast<const PlayerStick*>(entity.way(Way::kInput));
    const StickNow now = its ? its->stick() : StickNow{};
    return {now.x, now.y};
}

// Whether a stick that was held there has come back to the middle since, or was there from the start.
bool let_go_of(float held, float now) {
    constexpr float kLeast = 0x1.0624dep-10f;
    return (held - kLeast <= 0 && held + kLeast >= 0) || (held < 0 && now >= 0) || (held > 0 && now <= 0);
}

bool is_off_zero(float of) {
    constexpr float kLeast = 0x1.0624dep-10f;        // 0.001
    return of - kLeast > 0 || of + kLeast < 0;
}

// In the fights with the Queen and Manic Miner Bot no edge holds her. From 0x0036EB08 on.
bool is_boss_without_edges() {
    static const StringId kQueen("queen"), kMinerBot("manicminerbot");
    const CEntity* const boss = g_game->m_entities ? g_game->m_entities->m_boss.get() : nullptr;
    return boss && boss->actor_class && (boss->actor_class->name == kQueen || boss->actor_class->name == kMinerBot);
}

}  // namespace

bool CSamusMovement::find_edge(const Vector3& point, const Vector3& way, Edge* edge) const {
    constexpr int32_t kNearlyOne = 0x3F7D70A4;       // 0.99
    const float wide = entity->mC0, around = canonical(wide * 1.05f);
    ThreeTouches touches;
    if (!touches_circle(stopping, point, around, &touches)) return false;
    if (touches.m_count > 2) {
        touches = ThreeTouches();
        if (!touches_circle(stopping, point, canonical(around * 0.5f), &touches)) return false;
    }
    if (touches.m_count != 2) return false;
    const Touch *top = nullptr, *wall = nullptr;
    for (const Touch& each : std::span(touches.m_touches.data(), 2)) {
        if (each.m_collider->m_whose == Whose::kEntitys) return false;
        const Vector3& normal = each.m_contact.m_normal;
        if (whole(normal.y) > kNearlyOne) top = &each;
        else if (whole(std::abs(normal.x)) > kNearlyOne && dot(negated(normal), way) >= 0) wall = &each;
    }
    if (!top || !wall) return false;

    const Vector3 beside = times(way, wide), far = times(beside, 2);
    Vector3 place, at;
    if (!crosses(minus(point, far), plus(point, far), wall->m_contact, &place)) return false;
    place = plus(place, times(wall->m_contact.m_normal, wide));
    const Vector3 high{0, canonical(wide * 3.0f), 0};
    if (!crosses(minus(place, high), plus(place, high), top->m_contact, &at)) return false;
    if (!touches_circle(stopping, plus(at, beside), wide, nullptr) || touches_circle(stopping, place, canonical(wide * 0.5f), nullptr)) return false;
    *edge = {at, place, *wall};
    return true;
}

bool CSamusMovement::take_hold(StepFrame& frame) {
    static const StringId kInit("hanginit"), kInitBack("hanginitback");
    if (m_moves_as == MovesAs::kHangs) return false;
    auto* const hers = dynamic_cast<CAimComponent*>(entity->way(Way::kAim));
    if (!hers || is_boss_without_edges() || !is_off_zero(way.x) || !in_air || !is_off_zero(speed.y) || !(speed.y < 0)) return false;
    if (action_has(*entity, "Hang") || action_has(*entity, "Grapple") || lets_go_seconds > 0 || action_has(*entity, "Ignore Hang")) return false;
    if (const CLifeComponent* const life = life_of(*entity); (life && life->is_dead()) || hers->m_direction == kAimDown) return false;

    const Vector3 from = frame.to.place();
    Edge edge;
    if (!find_edge({canonical(from.x + canonical(way.x * kAhead)), canonical(from.y + kAbove), canonical(from.z + 0.0f)}, way, &edge)) return false;
    Touch level = edge.wall;
    level.m_contact.m_toward.y = 0;
    if (const Block* const block = find_block(level); block && block->m_kind == BlockKind::kWeight) return false;
    if (const CSamusGunComponent* const breaks = own_gun(); breaks && breaks->break_block(edge.wall)) return false;
    if (!g_game->m_edges_hold) return false;
    constexpr float kLeastDeep = 250;
    SegmentShape down;
    down.m_from = {edge.at.x, edge.at.y}, down.m_to = {edge.at.x, canonical(edge.at.y - kLeastDeep)};
    if (g_level_shapes->m_space.test_shape(stopping, down, place_and_scale({0, 0, 0}, {1, 1, 1}), nullptr)) return false;   // @ 0x005DE218

    frame.to.put_at({edge.place.x, canonical(edge.at.y - kAbove), edge.place.z});
    frame.m60 = frame.carried = kStill;
    set_speed(kStill);
    added = kStill;
    const Vector3& away = edge.wall.m_contact.m_normal;
    m_hanging.m_edge = edge.at, m_hanging.m_away = away, m_hanging.m_on = edge.wall.m_collider, m_hanging.m_gone = false;

    const bool freely = hers->m_state == AimState::kFree;
    bool looks_away = false;                         // or, as she aims freely, she aims away from the wall
    if (freely) {
        looks_away = (away.x > 0 && look.x > 0) || (away.x <= 0 && look.x <= 0);
    } else if (const float angle = frame.from.angles().y; away.x > 0) {
        looks_away = whole(angle) > whole(1.5f);
    } else if (away.x <= 0) {
        looks_away = std::bit_cast<uint32_t>(angle) > std::bit_cast<uint32_t>(-1.5f);
    }
    if (CAnimationComponent* const its = animation_of(*entity)) its->play(looks_away ? kInitBack : kInit, freely && !looks_away ? 0.0f : -1.0f, 0x40 | kOnlyAfter);
    if (freely) hers->end_free();
    const float side = away.x > 0 ? 1.0f : -1.0f;
    frame.to.take_angles({0, looks_away ? side * kQuarter : -side * kQuarter, 0});
    look = {side, 0, 0};
    if (in_air) in_air = false, air_changed();
    if (!on_ground) on_ground = true, ground_changed();
    return true;
}

void SamusHanging::collider_changed(const Collider&, bool) {
    CSamusMovement::Edge edge;
    if (!m_whose->find_edge(m_edge, negated(m_away), &edge)) m_gone = true;
}

// --- her states ---

void CSamusMovement::change_state(StepFrame* frame) {
    const MovesAs next = std::exchange(m_wanted, MovesAs::kNone);
    if (next == MovesAs::kNone || next == m_moves_as) return;
    if (m_moves_as == MovesAs::kHangs) end_hanging();
    if (m_moves_as == MovesAs::kGrapples) m_grapple.m_point.clear();   // @ 0x003F843C
    m_moves_as = next;
    if (next == MovesAs::kHangs) begin_hanging();
    if (next == MovesAs::kGrapples) begin_grapple(frame);
}

void CSamusMovement::ask_for(MovesAs next) { m_wanted = next; }

// As the ball takes her place she lets go at once.
void CSamusMovement::stops_playing(CEntity* next) {
    if (!next) return;
    m_wanted = MovesAs::kUsual;
    if (!m_steps_as) change_state();
}

// The dead one steps as usual, but outside of its step she plays no fall (its +0x18, 0x003CB620).
void CSamusMovement::dies() {
    let_go_of_grapple(true);
    leave_grapple();
    ask_for(MovesAs::kDead);
}

// What was asked for outside of a step, by the jump button, comes only now.
void CSamusMovement::step_state(StepFrame& frame) {
    m_steps_as = true;
    if (m_wanted != MovesAs::kNone) change_state(&frame);
    for (int left = 10; left; --left) {              // the next one steps at once
        if (m_moves_as == MovesAs::kHangs) step_hanging(frame);
        else if (m_moves_as == MovesAs::kGrapples) step_grapple(frame);
        else step_usual(frame);
        if (m_wanted == MovesAs::kNone) break;
        change_state(&frame);
    }
    m_steps_as = false;
}

void CSamusMovement::step_usual(StepFrame& frame) {
    if (m_moves_as != MovesAs::kGrapples && grapples_now()) m_wanted = MovesAs::kGrapples;
    else if (take_hold(frame)) m_wanted = MovesAs::kHangs;
    else step_up(frame);
}

Collider* CSamusMovement::harmed_collider() {
    if (hangs_by_grapple() && entity->way(Way::kAnimation) && !plays_action(*entity, "grapplehang")) return nullptr;
    return collider();
}

// --- low edges ---

bool CSamusMovement::may_step_up() const {
    return !on_ground && in_air && !action_has(*entity, "Hang") && !action_has(*entity, "Climbing") && !(lets_go_seconds > 0) && !action_has(*entity, "Ignore Hang");
}

// She has to look and move toward it, and what she touches has to be level or upright.
bool CSamusMovement::find_low_edge(const MoveState& state) {
    static const StringId kUp("borderup");
    constexpr uint32_t kSteep = 0xBF666666;          // -0.9
    const Touch& on = state.m_ground;
    const Collider* const what = on.m_collider.get();
    if (!what) return false;
    if (what != g_level_shapes->m_walls_in_use && what->m_whose != Whose::kBlocks) return m_at_low_edge;
    const auto is_none = [](float of) { return canonical(of - 0.1f) <= 0 && canonical(of + 0.1f) >= 0; };
    const Vector3 &at = on.m_contact.m_at, &toward = on.m_contact.m_toward, &normal = on.m_contact.m_normal;
    if (crt::le_or_nan(canonical(entity->place.matrix().rows[0][2] * toward.x), 0) || crt::le_or_nan(canonical(look.x * toward.x), 0)) return m_at_low_edge;
    if ((!is_none(normal.x) && !is_none(normal.y)) || gives_way(on)) return m_at_low_edge;
    if (const CSamusGunComponent* const breaks = own_gun(); breaks && breaks->would_break(on)) return m_at_low_edge;
    if (how_much > 0) {
        const float asked = canonical(way.x * toward.x), moves = canonical(state.m_carried_speed.x + state.m_way_speed.x);
        if (!(0 <= asked)) return m_at_low_edge;
        if (std::bit_cast<uint32_t>(toward.y) > kSteep && crt::gt_or_nan(canonical(moves * toward.x), 0)) return m_at_low_edge;
    }

    const CAnimationComponent* const its = animation_of(*entity);
    const Action* const up = its ? its->find_moving(kUp) : nullptr;   // FIX (A): without an animation part the original reads through null
    if (!up) return m_at_low_edge;
    const Matrix moves = its->motion(0, std::numeric_limits<float>::max(), up, false, true, kMotionPlace);
    const Vector3 by = msr::turned(turn_by(entity->place.angles()), {moves.rows[0][3], moves.rows[1][3], moves.rows[2][3]});
    Collider* const usual = usual_collider();
    if (!usual || !usual->m_shape) return m_at_low_edge;   // FIX (A): the same
    const Bounds3 box = usual->m_shape->box(usual->m_shape->m_place);
    const float wide = box.most.x;
    const Vector3 from = minus({canonical(at.x + canonical(look.x * wide)), canonical(at.y - box.least.y), at.z}, by), &now = state.m_place;
    const auto is_near = [wide](float it, float to) { return canonical(it - wide) <= to && canonical(it + wide) >= to; };
    if (!is_near(from.x, now.x) || !is_near(from.y, now.y) || !is_near(from.z, now.z)) return m_at_low_edge;
    Vector3 there{0, 0, 0};
    if (!has_room_after(kUp, usual->m_shape.get(), m1C8, from, &there)) return m_at_low_edge;
    m_at_low_edge = true;
    m_low_edge_from = from;
    m_low_edge_look = look;
    return true;
}

bool CSamusMovement::step_up(StepFrame& frame) {
    static const StringId kUp("borderup");
    if (!m_at_low_edge || !may_step_up()) return false;
    const float side = m_low_edge_look.x;
    if (crt::le_or_nan(canonical(entity->place.matrix().rows[0][2] * side), 0) || crt::le_or_nan(canonical(look.x * side), 0)) return false;
    CAnimationComponent* const its = animation_of(*entity);
    if (!its || !its->play(kUp, 0, 0x40)) return false;
    for (ObjectPlace* const each : {&frame.from, &frame.to}) {
        each->put_at(m_low_edge_from);
        each->take_angles({0, canonical(side * kQuarter), 0});
    }
    frame.turn = scale_matrix(1, 1, 1);
    frame.m60 = frame.carried = kStill;
    set_speed(kStill);
    added = kStill;
    if (in_air) in_air = false, air_changed();
    if (!on_ground) on_ground = true, ground_changed();
    return true;
}

void CSamusMovement::begin_hanging() {
    if (Collider* const its = m_hanging.m_on.get()) its->add(m_hanging);
    m_hanging.m_stand = kStill;
    m_hanging.m_seconds = 0;
    if (entity->way(Way::kInput)) m_hanging.m_held = stick_of(*entity);
    m_hanging.m_held_then = {0, 0};
    m_hanging.m_let_go_x = m_hanging.m_let_go_y = m_hanging.m_let_go_x_then = m_hanging.m_let_go_y_then = m_hanging.m_aimed_freely = false;
}

void CSamusMovement::end_hanging() {
    m_hanging.m_seconds = 0;
    seconds_in_air = canonical(late_jump + 0x1p-23f);   // too late for a jump
    if (Collider* const its = m_hanging.m_on.get()) its->remove(m_hanging);
    m_hanging.m_on = {};
}

// The stick with which she took hold does nothing until it was let go; the one with which she aimed freely, neither.
void CSamusMovement::hear_stick_hanging() {
    SamusHanging& its = m_hanging;
    const Vector2 now = stick_of(*entity);
    const bool aims_freely = action_has(*entity, "Analog Aim");
    if (its.m_aimed_freely && !aims_freely) its.m_held_then = now, its.m_let_go_x_then = its.m_let_go_y_then = false;
    its.m_aimed_freely = aims_freely;
    its.m_let_go_x |= let_go_of(its.m_held.x, now.x);
    its.m_let_go_y |= let_go_of(its.m_held.y, now.y);
    its.m_let_go_x_then |= let_go_of(its.m_held_then.x, now.x);
    its.m_let_go_y_then |= let_go_of(its.m_held_then.y, now.y);
}

bool CSamusMovement::may_climb() const {
    const CAimComponent* const hers = aim();
    return !action_has(*entity, "Climbing") && hers && hers->m_state != AimState::kFree && !action_has(*entity, "Ignore Climb");
}

// Whether a shape, a tenth smaller, touches something there. That it is made smaller and larger again leaves it a little off, as in the original. @ 0x005AFB00
bool CSamusMovement::is_blocked_at(const Vector3& place, uint16_t layers, Shape* shape) const {
    constexpr float kSmaller = 1.0f - 0.1f;
    if (const Collider* const hers = m_by_action ? m_by_action : m_usual; !shape && hers) shape = hers->m_shape.get();
    if (!shape || !g_level_shapes) return false;     // FIX (A): without a shape the original reads through null
    shape->scale(kSmaller);
    const bool touches = g_level_shapes->m_space.test_shape(layers, *shape, place_and_scale(place, {1, 1, 1}), nullptr);
    shape->scale(canonical(1.0f / kSmaller));
    return touches;
}

// Whether an action would carry her to where there is room, once what is left of the one at play has; and at half of the way, already as high.
bool CSamusMovement::has_room_after(const StringId& action, Shape* shape, uint16_t layers, const Vector3& from, Vector3* there) const {
    const CAnimationComponent* const its = animation_of(*entity);
    Matrix moves = scale_matrix(1, 1, 1);
    if (!its || !its->motion_of(action, &moves)) return false;
    const Matrix after = product(product(entity->place.matrix(), its->motion_left(kMotionTurn)), moves);
    const Vector3 at{after.rows[0][3], after.rows[1][3], after.rows[2][3]}, way = minus(at, entity->place.place());
    if (is_blocked_at({canonical(from.x + canonical(way.x * 0.5f)), canonical(from.y + way.y), canonical(from.z + 0.0f)}, layers, shape)) return false;
    if (is_blocked_at(plus(from, way), layers, shape)) return false;
    *there = at;
    return true;
}

// Touched in the last step, at the height of her body; or, when she didn't move at all, within 30 of her. Turned away from it she turns round at once.
bool CSamusMovement::stands_at_wall() {
    const auto is_upright = [](float x) { return whole(x) > 0x3F666666 || std::bit_cast<uint32_t>(x) > 0xBF666666; };   // 0.9
    const auto is_against = [this](float x) { return (x > 0 && way.x < 0) || (x < 0 && way.x > 0); };
    if (const Contact& on = m_wall.m_contact; m_wall.m_collider && is_against(on.m_normal.x) && is_upright(on.m_toward.x)) {
        if (Collider* const hers = collider()) {
            if (hers->m_bounds_are_old) hers->find_bounds();
            if (on.m_at.y < hers->m_bounds.most.y && on.m_at.y > hers->m_bounds.least.y) return true;
        }
    }
    if (real_speed_length != 0) return false;
    Collider* const hers = collider();
    if (!hers || !hers->m_shape || !g_level_shapes) return false;   // FIX (A): without a shape the original reads through null
    constexpr float kBack = 1, kThere = 31;
    SoonestTouch first;
    const Vector3 from = minus(entity->place.place(), times(way, kBack));
    if (!g_level_shapes->m_space.test_way(stopping, *hers->m_shape, place_and_scale(from, {1, 1, 1}), {canonical(way.x * kThere), canonical(way.y * kThere)}, &first)) return false;
    const Contact& on = first.m_touch.m_contact;
    if (!is_upright(on.m_normal.x) || !is_against(on.m_normal.x) || !is_upright(on.m_toward.x)) return false;
    const CAnimationComponent* const its = animation_of(*entity);
    if (its && !(its->m_tree && its->m_tree->m149)) {
        turn_round();
        return true;
    }
    if (!its) return false;                          // FIX (A): the original reads through null
    const Matrix after = product(entity->place.matrix(), product(its->m_motion, its->motion_left(kMotionTurn)));
    return !is_against(crt::lt_or_nan(after.rows[0][2], 0) ? -1.0f : 1.0f);   // @ 0x00345280
}

// Not where she would have room herself, and not while a Metroid drains her.
CSamusMovement::Gap CSamusMovement::find_gap() {
    static const StringId kOneUp("climb1m2mb"), kTwoUp("climb2m2mb"), kBall("ITEM_MORPH_BALL");
    if (crt::le_or_nan(std::abs(way.x), 0) || in_air || action_has(*entity, "Hang")) return Gap::kNone;
    const CAimComponent* const hers = aim();
    if (!hers || hers->m_state == AimState::kFree || holds_player() || !stands_at_wall()) return Gap::kNone;
    const CEntity* const ball = g_game->m_entities ? g_game->m_entities->m_second_player.get() : nullptr;
    const auto* const items = dynamic_cast<const CInventoryComponent*>(entity->way(Way::kInventory));
    if (!ball || !items || whole(items->amount(kBall)) < whole(1.0f)) return Gap::kNone;
    const auto* const balls = dynamic_cast<const CCharacterMovement*>(ball->way(Way::kPlayerMovement));
    if (!balls) return Gap::kNone;                   // FIX (A): the original reads through null
    const Collider* const round = balls->m_by_action ? balls->m_by_action : balls->m_usual;
    Shape* const small = round ? round->m_shape.get() : nullptr;

    const Vector3 from = entity->place.place();
    Vector3 there{0, 0, 0};
    Gap found = Gap::kOneUp;
    if (!has_room_after(kOneUp, small, m1C8, from, &there)) {
        Edge edge;
        if (!has_room_after(kTwoUp, small, m1C8, from, &there) || !find_edge(plus(from, {canonical(way.x * kAhead), kAbove, 0}), way, &edge)) return Gap::kNone;
        found = Gap::kTwoUp;
    }
    const float back = canonical(canonical(from.x - there.x) * 0.5f);
    const Vector3 hers_there = minus(there, from_samus_to_ball(*g_game->m_entities, *this));
    if (!is_blocked_at(hers_there, m1C8, nullptr) && !is_blocked_at(plus(hers_there, {back, 0, 0}), stopping, nullptr)) return Gap::kNone;
    set_speed(kStill);
    added = kStill;
    return found;
}

// Where only the Morph Ball has room she becomes it: the action's own event asks for the change. Not while a Metroid drains her.
bool CSamusMovement::climb(StepFrame& frame) {
    static const StringId kClimb("hangclimb"), kClimbAsBall("hangclimb2mb"), kBall("ITEM_MORPH_BALL");
    CAnimationComponent* const its = animation_of(*entity);
    if (!its) return false;
    const Collider* const hers = m_by_action ? m_by_action : m_usual;
    Vector3 there{0, 0, 0};
    if (lets_go_seconds > 0 || action_has(*entity, "Ignore Hang")) return false;
    if (has_room_after(kClimb, hers ? hers->m_shape.get() : nullptr, m1C8, frame.from.place(), &there)) {
        m_hanging.m_stand = there;
        its->play(kClimb, 0, kAgain);
        landed();
        return true;
    }
    CEntity* const ball = g_game->m_entities ? g_game->m_entities->m_second_player.get() : nullptr;
    auto* const balls = ball ? dynamic_cast<CCharacterMovement*>(ball->way(Way::kPlayerMovement)) : nullptr;
    if (!balls || !has(kBall) || holds_player()) return false;
    balls->find_collider();
    const Collider* const round = balls->m_by_action ? balls->m_by_action : balls->m_usual;
    if (!has_room_after(kClimbAsBall, round ? round->m_shape.get() : nullptr, m1C8, frame.from.place(), &there)) return false;
    m_hanging.m_stand = there;
    begin_ball(*its, kClimbAsBall, 1, 0, false);
    landed();
    return true;
}

// Of an action's events, those that her way to move hears. Nothing on the cartridge has 161: it is the climb's own motion that carries her up.
void CSamusMovement::happened(int16_t kind) {
    static const StringId kShotEnd("hangshotend"), kHighJump("highjump");
    if (kind == 4) return ask_for_ball(*g_game, true, false);
    if (kind == 19) {                                                 // 0x002C872C
        if ((space_jumps > 0 && action_has(*entity, "Spin Jump")) || action_has(*entity, "Hang") || !(speed.y > 0)) return;
        auto* const effects = dynamic_cast<CFXComponent*>(entity->way(Way::kFX));
        if (effects && has(StringId("ITEM_HIGH_JUMP_BOOTS"))) effects->enable(kHighJump, true, true);
        return;
    }
    if (m_moves_as != MovesAs::kHangs) return;
    if (kind == 161) {
        entity->place.put_at(m_hanging.m_stand);
        entity->was_placed = true;
    } else if (kind == 169) {
        const CGunComponent* const hers = gun();
        if (CAnimationComponent* const its = animation_of(*entity); its && !(hers && hers->mC8)) its->play(kShotEnd);
    }
}

void CSamusMovement::raise_gun_hanging(CAnimationComponent& its) {
    static const StringId kFireInit("hangshotfireinit"), kFullBody("FullBody");
    const CGunComponent* const hers = gun();
    if (!hers || !hers->mC8 || action_has(*entity, "Cant Fire") || action_has(*entity, "Hang Shot") || plays_action(*entity, "blockhang")) return;
    if (plays_action(*entity, "meleehang")) {
        const AnimationTree::Named* const named = its.m_tree->named(kFullBody);
        if (!named || named->nodes.empty() || named->nodes[0]->m_playing.m14 < 20) return;
    }
    its.play(kFireInit, 0.12f);
}

void CSamusMovement::step_hanging(StepFrame& frame) {
    step_usual(frame);
    m_hanging.m_seconds = canonical(m_hanging.m_seconds + frame.seconds);
    CAnimationComponent* const its = animation_of(*entity);
    CAimComponent* const hers = dynamic_cast<CAimComponent*>(entity->way(Way::kAim));
    if (!hers || !its) return;
    hear_stick_hanging();
    if (!action_has(*entity, "Hang")) {
        m_wanted = MovesAs::kUsual;
        return;
    }
    set_speed(kStill);
    if (m_hanging.m_gone || !m_hanging.m_on) {
        jump_from_edge();
        return;
    }
    raise_gun_hanging(*its);

    const bool let_go = m_hanging.m_let_go_x_then && m_hanging.m_let_go_y_then;
    if (let_go && hers->m_direction == kAimUp && may_climb()) {
        climb(frame);
    } else if (let_go && hers->m_direction == kAimDown && may_climb()) {
        jump();
    }
    if (!let_go || !m_hanging.m_let_go_x || !m_hanging.m_let_go_y) return;
    const Vector2 stick = stick_of(*entity);
    const bool to_wall = (m_hanging.m_away.x > 0 && stick.x < 0) || (m_hanging.m_away.x < 0 && stick.x > 0);
    if (!to_wall || !may_climb()) return;
    if (stick.y >= 0) {
        climb(frame);
    } else {
        hers->m_direction = kAimDown;
        jump();
    }
}

CSamusMovement::Answer CSamusMovement::jump_from_edge() {
    static const StringId kFalls("hang2fall"), kSpin("spinjumpinit"), kBoots("ITEM_HIGH_JUMP_BOOTS");
    constexpr float kSeconds = 0.2f;                 // before she takes hold again
    CAnimationComponent* const its = animation_of(*entity);
    const CAimComponent* const hers = aim();
    if (!its || !hers) return Answer::kUsual;
    const Vector3 away = angles_along(m_hanging.m_away);
    const uint8_t aims = hers->m_direction;
    const bool holds = !m_hanging.m_gone && m_hanging.m_on;
    if (action_has(*entity, "Climbing")) return Answer::kUsual;
    if (holds && (aims == kAimNone || aims == kAimUp)) {
        if (!may_climb()) return Answer::kUsual;
        StepFrame frame;
        frame.from = frame.to = entity->place;
        if (!climb(frame)) return Answer::kNothing;
        frame.put(*entity);
        return Answer::kJumped;
    }

    const CGunComponent* const gun_part = gun();
    if (holds && how_much > 0 && may_spin() && (aims == kAimFrontUp || aims == kAimFront)) {
        its->play(kSpin, -1.0f, kOnlyAfter);
        const float across = whole(how_much) >= whole(0.5f) ? canonical(running_jump_x * way.x) : speed.x;
        set_speed({across, has(kBoots) ? high_jump_y : jump_y, speed.z});
        entity->face(away);
    } else {
        its->play(kFalls, 0, kAgain);
        set_speed({speed.x, 0, speed.z});
        if (hers->m_direction != kAimFrontDown) {
            entity->face(negated(away));
            its->forget_motion();
        }
    }
    lets_go_seconds = kSeconds;
    m_wanted = MovesAs::kUsual;
    return Answer::kJumped;
}

}  // namespace msr::game
