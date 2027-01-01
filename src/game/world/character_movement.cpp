#include "game/world/character_movement.h"

#include <algorithm>
#include <bit>
#include <cmath>
#include <limits>

#include "crt/arm_float.h"
#include "game/collision/collider.h"
#include "game/collision/find_contact.h"
#include "game/collision/plane.h"
#include "game/collision/shape.h"
#include "game/collision/shape_tests.h"
#include "game/reflection/declare.h"
#include "game/tunables/samus_tunables.h"
#include "game/world/action_tags.h"
#include "game/world/animation_component.h"
#include "game/world/collision_component.h"
#include "game/world/entity.h"
#include "game/world/level_shapes.h"

namespace msr::game {

using crt::canonical;
using plane::near;
using plane::whole;

namespace {

const uint32_t kMaintain = name_hash("Maintain Frame"), kFrame = name_hash("Frame");

float dot(const Vector3& a, const Vector3& b) { return a.x * b.x + a.y * b.y + a.z * b.z; }

void lose(Vector3& speed, const Vector3& toward, float into) {
    speed = {canonical(speed.x - canonical(toward.x * into)), canonical(speed.y - canonical(toward.y * into)), canonical(speed.z - canonical(toward.z * into))};
}

// The turn's own scale, if it has grown away from the entity's, is set right.
void scale_back(Matrix& turned, float scale) {
    if (whole(scale) <= 0x33D6BF95) return;              // 1e-7
    constexpr float kOff = 0x1.4f8b58p-17f;              // 1e-5
    const Vector3 has = scale_of(turned);
    if (near(has.x, scale, kOff) && near(has.y, scale, kOff) && near(has.z, scale, kOff)) return;
    if (whole(has.x) <= whole(kOff) || whole(has.y) <= whole(kOff) || whole(has.z) <= whole(kOff)) return;
    turned = product(turned, scale_matrix(canonical(scale / has.x), canonical(scale / has.y), canonical(scale / has.z)));
}

// How far a box must go to be off what touches it there, along x or y, whichever is less; the direction is away from what is touched. @ 0x0032AB10
Vector2 way_out(const Vector3& at, const Vector3& direction, const Bounds3& box) {
    const auto along = [](float place, float to, float least, float most) { return to > 0 ? canonical(place - least) : to < 0 ? canonical(place - most) : 0; };
    const Vector2 way{along(at.x, direction.x, box.least.x, box.most.x), along(at.y, direction.y, box.least.y, box.most.y)};
    const float x = std::fabs(way.x), y = std::fabs(way.y);
    if (x > 0 && (y == 0 || y > x)) return {way.x, 0};
    return {0, way.y};
}

}  // namespace

void StepFrame::go(float scale, const Vector3& speed, const Vector3& added) {
    Matrix there = product(to.matrix(), turn);
    if (scale == 1.0f)
        make_rows_one_long(there);
    else
        scale_back(there, scale);
    const Vector3 start = to.place();
    const float squared = canonical(seconds * seconds);
    const auto along = [&](float Vector3::*axis) {
        const float carried_to = canonical(start.*axis + carried.*axis);
        return canonical(canonical(carried_to + canonical(speed.*axis * seconds)) + canonical(canonical(added.*axis * 0.5f) * squared));
    };
    there.rows[0][3] = along(&Vector3::x);
    there.rows[1][3] = along(&Vector3::y);
    there.rows[2][3] = along(&Vector3::z);
    to.take_matrix(there);
}

void StepFrame::put(CEntity& entity) const {
    entity.place = to;
    entity.was_placed = true;
}

constinit CClass CCharacterMovement::s_class = an_abstract_class<CCharacterMovement, CMovementComponent>("CCharacterMovement");
void CCharacterMovement::declare(Declare<CCharacterMovement>&) {}

CCollisionComponent* CCharacterMovement::colliders() const { return static_cast<CCollisionComponent*>(entity->way(Way::kCollision)); }

void CCharacterMovement::step(float delta) {
    smart_object.m_collider = {}, smart_object.m_contact.m_says = 0;
    CMovementComponent::step(delta);
    take_collider_of_action();
    count_crushing(delta);
}

// By another name than the one in use. Without such a tag the usual one is back.
void CCharacterMovement::take_collider_of_action() {
    static const StringId kChange("Change Character Collider");
    static const uint32_t kCollider = name_hash("Collider");
    m_by_action = nullptr;
    CAnimationComponent* const acts = animation_of(*entity);
    NamedValues* const says = acts && acts->m_tree ? acts->tag(kChange) : nullptr;
    CCollisionComponent* const its = colliders();
    if (!says || !its || !m_usual) return;           // FIX (A): without a collider the original reads through null
    its->place(*m_usual, false);
    String name;
    says->get(kCollider, &name);
    if (const StringId to(name.c_str()); to != m_usual->m_name) m_by_action = its->find(to);
}

// The last one takes the place of one that goes, and has its turn there.
void CCharacterMovement::count_crushing(float delta) {
    for (size_t i = 0; i < crushed_by.size();) {
        Crushing& each = crushed_by[i];
        if (each.by && each.seconds > 0) {
            each.seconds = canonical(each.seconds - delta);
            if (each.seconds > 0) {
                ++i;
                continue;
            }
        }
        if (i + 1 < crushed_by.size()) each = crushed_by.back();
        crushed_by.pop_back();
    }
}

void CCharacterMovement::take_step(float delta) {
    CMovementComponent::take_step(delta);
    if (m1B4 > 0) m1B4 = canonical(m1B4 - delta), m1B4 = 0 < m1B4 ? m1B4 : 0;
    was_on_ground = on_ground;
    find_collider();
}

void CCharacterMovement::stop(bool starts_action) {
    CMovementComponent::stop(starts_action);
    crushed_by.clear();
    fall_has_no_end = false;
    m_by_action = nullptr;
}

void CCharacterMovement::air_changed() {
    if (!in_air || !on_ground) return;
    on_ground = false;
    ground_changed();
}

Collider* CCharacterMovement::usual_collider() {
    static const StringId kCharacter("Character");
    CCollisionComponent* const its = colliders();
    return its ? its->find(kCharacter) : nullptr;
}

void CCharacterMovement::find_collider() {
    if (m_by_action || m_usual) {
        collider();
    } else if (Collider* const found = usual_collider()) {
        use_collider(found);
    }
}

Collider* CCharacterMovement::collider() {
    Collider* const used = m_by_action ? m_by_action : m_usual;
    if (CCollisionComponent* const its = colliders(); used && its && m_usual) its->place(*m_usual, false);
    return used;
}

float CCharacterMovement::half_side() const {
    Collider* const used = m_by_action ? m_by_action : m_usual;
    if (!used) return 0;
    if (used->m_bounds_are_old) used->find_bounds();
    const float wide = used->m_bounds.most.x - used->m_bounds.least.x, high = used->m_bounds.most.y - used->m_bounds.least.y;
    return canonical((crt::le_or_nan(wide, high) ? high : wide) * 0.5f);
}

void CCharacterMovement::ground_changed() {
    if (!on_ground) return;
    if (in_air) {
        in_air = false;
        air_changed();
    }
    finish_fall();
}

void CCharacterMovement::end_fall() {
    if (canonical(speed.y + kSpeedUp) < 0) return;       // it falls
    if (fall_has_no_end) finish_fall();
}

void CCharacterMovement::finish_fall() {
    if (is_flying()) return;
    fall_has_no_end = action_has(*entity, "Ignore Fall End");
    if (fall_has_no_end) return;
    const ActionAsked asked = fall_end();
    if (asked.name.empty()) return;
    if (CAnimationComponent* const its = animation_of(*entity)) its->play_named(asked.name, asked.seconds, asked.keeps_seconds, asked.frame, true);
    fall_ended();
}

ActionAsked CCharacterMovement::fall_end() const {
    static const StringId kTweak("Tweak Fall End Action"), kFallEnd("fallend");
    const CAnimationComponent* const its = animation_of(*entity);
    NamedValues* const says = its ? its->tag(kTweak) : nullptr;
    ActionAsked asked;
    if (!says) {
        asked.name = kFallEnd;
        return asked;
    }
    names_action(*says, &asked.name);
    says->get(kMaintain, &asked.keeps_seconds);
    return asked;
}

void CCharacterMovement::find_ground_height(StepFrame& frame) {
    if (Collider* const usual = !ground.m_collider && is_flying() && g_level_shapes ? usual_collider() : nullptr) {
        constexpr float kFlattest = -0.3f, kFar = 3000.0f;      // from 0x00329F24, 0x00329F20
        Touch far;
        if (find_ground(g_level_shapes->m_space, m1C8, *usual, entity->place.place(), {down(), kFar, std::numeric_limits<float>::max(), 0, kFlattest}, nullptr, &far)) keep_touch(far);
    }
    const Collider* const its = ground.m_collider.get();
    if (!its || !its->m_shape) return;
    Vector3 place = frame.to.place();
    if (its->m_shape->kind() != ShapeKind::kPolygons) {
        place.z = ground.m_contact.m_at.z;
    } else {
        const auto& polygons = static_cast<const PolygonsShape&>(*its->m_shape).m_polygons;
        if (const uint32_t number = ground.m_edge >> 16 & 0x7FFF; number < polygons.size())
            place.z = canonical(polygons.begin()[number].m18 + product(its->m_place, its->m_shape->m_place).rows[2][3]);
    }
    last_ground_height = place.z;
    frame.to.put_at(place);
}

bool CCharacterMovement::find_ground_below(const Vector3& place, float depth, Vector3* at) {
    constexpr float kAbove = 40.0f;
    constexpr uint32_t kSteepest = 0xBE4CCCCD;       // -0.2
    if (!g_level_shapes) return false;
    const Vector2 from{canonical(place.x + 0.0f), canonical(place.y + kAbove)}, to{canonical(place.x - 0.0f), canonical(place.y - canonical(depth + kAbove))};
    SoonestTouch below;
    if (!g_level_shapes->m_space.test_line(entity->m38 & 0xFFFF, {from, to, {canonical(to.x - from.x), canonical(to.y - from.y)}}, &below)) return false;
    if (std::bit_cast<uint32_t>(below.m_touch.m_contact.m_toward.y) <= kSteepest) return false;
    keep_touch(below.m_touch);
    *at = {place.x, below.m_touch.m_contact.m_at.y, place.z};
    return true;
}

void CCharacterMovement::stand_at(const Vector3& place) {
    const bool falls = !action_has(*entity, "Ignore Gravity");
    StepFrame frame;
    frame.to.put_at(place);
    find_collider();
    const Collider* const usual = usual_collider();
    if (usual && usual->m_shape) {
        const float under = usual->m_shape->box(usual->m_shape->m_place).least.y;
        if (Vector3 at; falls && !is_flying() && find_ground_below(place, -under, &at)) frame.to.put_at({at.x, canonical(at.y - under), at.z});
    }
    if (!action_has(*entity, "Ignore Rail")) find_ground_height(frame);
    entity->put_at(frame.to.place());
}

ActionAsked CCharacterMovement::to_run(bool only_after) const {
    static const StringId kToRun("To Run");
    const CAnimationComponent* const its = animation_of(*entity);
    NamedValues* const says = its ? its->tag(kToRun) : nullptr;
    ActionAsked asked;
    asked.only_after = only_after;
    if (!says || !names_action(*says, &asked.name)) return asked;
    says->get(kMaintain, &asked.keeps_seconds);
    if (!asked.keeps_seconds) says->get(kFrame, &asked.frame);
    return asked;
}

bool CCharacterMovement::find_room(Vector3& place, uint16_t layers, Shape* shape) {
    constexpr float kSmaller = 0.999f, kFarther = 1.01f, kNothing = 1e-5f;
    if (!g_level_shapes) return false;
    if (const Collider* const its = shape ? nullptr : usual_collider()) shape = its->m_shape.get();
    const std::unique_ptr<Shape> body = shape ? shape->copy() : nullptr;
    if (!body) return false;                         // FIX (A): the original goes on with null
    const Bounds3 bounds = shape->box(shape->m_place);
    BoxShape box;
    box.m_least = plane::xy(bounds.least), box.m_most = plane::xy(bounds.most);
    body->scale(kSmaller);
    Vector3 at = place;
    for (int tries = 0; tries < 3; ++tries) {
        const Matrix there = place_and_scale(at, {1, 1, 1});
        EightTouches touches;
        if (g_level_shapes->m_space.test_shape(layers, *body, there, nullptr)) g_level_shapes->m_space.test_shape(layers, box, there, &touches, kOutlinesOnly);
        if (!touches.m_count) {                      // so inside something larger there is room, too: the box meets no outline
            place = at;
            return true;
        }
        // The shortest way out of any one of them, or, for a direction that gives none, toward where it touches.
        Vector2 out{0, 0};
        float least = CTunableCharacterMovement::s_tunable.fix_position_default_tolerance;
        const auto take = [&](const Vector2& way) {
            const float x = std::fabs(way.x), y = std::fabs(way.y), length = x > y ? x : y;
            if (whole(x + y) <= whole(kNothing) || !(length < least)) return false;
            out = way, least = length;
            return true;
        };
        bool any = false;
        for (uint32_t i = 0; i < touches.m_count; ++i) {
            const Contact& contact = touches.m_touches[i].m_contact;
            const Vector3 from{canonical(contact.m_at.x - at.x), canonical(contact.m_at.y - at.y), canonical(contact.m_at.z - at.z)};
            any |= take(way_out(from, contact.m_normal, bounds)) || take(way_out(from, {-from.x, -from.y, -from.z}, bounds));
        }
        if (!any) return false;
        if (const float squared = canonical(canonical(out.x * out.x) + out.y * out.y); whole(squared) < whole(1.0f)) {
            const float longer = canonical(1.0f / canonical(std::sqrt(squared)));
            out = {canonical(out.x * longer), canonical(out.y * longer)};
        }
        at = {canonical(at.x + canonical(out.x * kFarther)), canonical(at.y + canonical(out.y * kFarther)), canonical(at.z + 0.0f)};
    }
    return false;
}

void CCharacterMovement::stop_way_into(const Touch& touch, const MoveRound& round) const {
    const Vector3& toward = touch.m_contact.m_toward;
    MoveState& state = round.m_state;
    if (state.m_round + 1 == round.m_options.m_rounds) {
        bool stops = round.m_options.m0C == 1 && touch.m_contact.m_share >= round.m_step.m_margin_share;
        if (round.m_options.m0C == 2) {
            for (uint32_t i = 0; i < state.m_count && !stops; ++i)
                stops = !is_crushed_by(state.m_touches[i]) && dot(state.m_touches[i].m_contact.m_toward, toward) < 0;
        }
        if (stops) {
            state.m_carried_speed = state.m_way_speed = {0, 0, 0};
            return;
        }
    }
    for (Vector3* const each : {&state.m_carried_speed, &state.m_way_speed})
        if (const float into = canonical(dot(*each, toward)); !(into < 0)) lose(*each, toward, into);
}

bool CCharacterMovement::touched(const Touch& touch, const MoveRound& round) {
    stop_way_into(touch, round);
    const Vector3& toward = touch.m_contact.m_toward;
    if (const float into = canonical(dot(round.m_state.m_speed, toward)); !(into < 0)) lose(round.m_state.m_speed, toward, into);
    return true;
}

void CCharacterMovement::keep_smart_object(const MoveRound& round) {
    static const StringId kSmartObject("smartobject");
    if (round.m_state.m_round != 0) return;
    const auto found = std::ranges::find_if(round.m_touches, [](const Touch& each) { return each.m_collider && each.m_collider->m_name == kSmartObject; });
    if (found != round.m_touches.end()) smart_object = *found;
}

bool CCharacterMovement::can_crush(const Touch& touch) const {
    const uint32_t layers = on_ground ? kCharacterEnemy : kCharacterEnemy | kCharacterFrozen;
    // FIX (A): the original reads the layers of a collider that is gone.
    return touch.m_collider && (touch.m_collider->m_layers & layers) && touch.m_contact.m_toward.y <= 0;
}

bool CCharacterMovement::is_crushed_by(const Touch& touch) const {
    return touch.m_collider && std::ranges::any_of(crushed_by, [&touch](const Crushing& one) { return one.by.get() == touch.m_collider.get(); });
}

void CCharacterMovement::remember_crushing(const Handle<Collider>& by, float seconds) {
    const auto known = std::ranges::find_if(crushed_by, [&by](const Crushing& each) { return each.by.get() == by.get(); });
    if (known == crushed_by.end())
        crushed_by.push_back({by, seconds});
    else if (!(known->seconds > seconds))
        known->seconds = seconds;
}

void CCharacterMovement::find_crushing(const MoveState& state) {
    if (state.m_count <= 1) return;
    const std::span all(state.m_touches.data(), state.m_count);
    for (const Touch& one : all) {
        if (!can_crush(one)) continue;
        for (const Touch& other : all) {
            if (!other.m_collider || one.m_collider.get() == other.m_collider.get()) continue;
            constexpr uint32_t kSolid = 0x21B;           // from 0x0032BC58
            if (!((one.m_collider->m_layers | other.m_collider->m_layers) & kSolid)) continue;
            if (whole(dot(one.m_contact.m_toward, other.m_contact.m_toward)) >= 0x3F7FFFFE) continue;   // from the same side
            remember_crushing(one.m_collider, 0.05f);    // from 0x0032BC4C
        }
    }
}

const Shape* CCharacterMovement::shape() const {
    const Collider* const used = m_by_action ? m_by_action : m_usual;
    return used ? used->m_shape.get() : nullptr;
}

}  // namespace msr::game
