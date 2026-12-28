// The camera: where it is, where it looks, its matrices, and the space it sees. docs/scene.md, "The camera".
#include <bit>
#include <cmath>

#include "crt/arm_float.h"
#include "crt/float_math.h"
#include "game/graphics/beside_view.h"
#include "game/graphics/drawer.h"
#include "game/graphics/scene.h"
#include "game/graphics/screen_point.h"
#include "game/math/directions.h"

namespace msr::game {

using crt::canonical;

namespace {

constexpr float kPi = 0x1.921fb6p+1f;
constexpr float kHalfTurnInverse = 0x1.6c16c2p-8f;   // 1 / 180
constexpr float kFullTurnInverse = 0x1.6c16c2p-9f;   // 1 / 360
constexpr float kStraight = 1.6666666f;              // @ 0x001B2650, the top screen's width by its height

Vector3 sum(const Vector3& a, const Vector3& b) { return {canonical(a.x + b.x), canonical(a.y + b.y), canonical(a.z + b.z)}; }
Vector3 difference(const Vector3& a, const Vector3& b) { return {canonical(a.x - b.x), canonical(a.y - b.y), canonical(a.z - b.z)}; }
float length(const Vector3& v) { return std::sqrt(v.x * v.x + v.y * v.y + v.z * v.z); }
Vector3 across(const Vector3& a, const Vector3& b) {
    return {canonical(a.y * b.z - a.z * b.y), canonical(a.z * b.x - a.x * b.z), canonical(a.x * b.y - a.y * b.x)};
}

// @ 0x0053B7DC, through three points
Plane plane(const Vector3& a, const Vector3& b, const Vector3& c) {
    const Vector3 normal = one_long(across(difference(b, a), difference(c, a)));
    return {normal, canonical(-(a.x * normal.x + a.y * normal.y) - a.z * normal.z)};
}

WholePlane whole_plane(const Plane& side) {
    const auto& [normal, distance] = side;
    return {{crt::to_s32(normal.x * 1000.0f), crt::to_s32(normal.y * 1000.0f), crt::to_s32(normal.z * 1000.0f)}, crt::to_s32(distance * 10000.0f)};
}

// How far it is past that side, in whole numbers.
int32_t past_side(const Bounds& bounds, const WholePlane& side) {
    uint32_t past = side.distance;   // may wrap
    for (int i = 0; i < 3; ++i) past += uint32_t(side.normal[i]) * uint32_t(bounds.m_whole_center[i]);
    return int32_t(past);
}

}  // namespace

Matrix projection(float field, float width_by_height, float nearest, float farthest) {
    const float by = 1.0f / crt::f32_tan(field * 0.5f);
    Matrix out{};
    out.rows[0][0] = canonical(by);
    out.rows[1][1] = canonical(by / width_by_height);
    out.rows[2][2] = canonical(farthest / (farthest - nearest));
    out.rows[2][3] = -1.0f;
    out.rows[3][2] = canonical((farthest * nearest) / (farthest - nearest));
    return out;
}

float field_down(float degrees, float width_by_height) {
    const float down = crt::f32_atan(crt::f32_tan(degrees * kPi * kHalfTurnInverse * 0.5f) / width_by_height);
    return down * 2.0f * 180.0f * 0x1.45f306p-2f;
}

CameraView::CameraView() : DrawnItem{kCameraItem, 1, reinterpret_cast<ItemHolder*>(this)} {   // it is its own holder; nothing looks there
    m_height_at_1 = m_width_at_1 = 0.0f;
    for (WholePlane& side : m_whole_sides) side = {};
    const float half = m_field * kPi * kFullTurnInverse;
    m_sine = crt::f32_sin(half);
    m_cosine = crt::f32_cos(half);
    m_cosine_inverse = 1.0f / m_cosine;
    m_cosine_squared = m_cosine * m_cosine;
    m_tangent = m_cosine_inverse * m_sine;
}

void CameraView::make_matrices() {
    delete m_matrices;
    m_matrices = new CameraMatrices;
}

void CameraView::set_field(float degrees) {
    m_field = degrees;
    const float wider = degrees * kPi * kFullTurnInverse + 0x1.1df46ap-6f;   // a degree
    m_sine = crt::f32_sin(wider);
    m_cosine = crt::f32_cos(wider);
    m_cosine_squared = canonical(m_cosine * m_cosine);
    m_cosine_inverse = canonical(1.0f / m_cosine);
    m_tangent = canonical(m_cosine_inverse * m_sine);
    const float half = degrees * 0.5f * kPi * kHalfTurnInverse;
    m_width_at_1 = canonical(crt::f32_sin(half) / crt::f32_cos(half));
    m_field_down = canonical(field_down(degrees, m_width_by_height) * 0x1.1df46cp-6f);
    const float half_down = m_field_down * 0.5f;
    m_height_at_1 = canonical(crt::f32_sin(half_down) / crt::f32_cos(half_down));
}

void CameraView::look_back(const Vector3& eye, float field, float farthest) {
    m_eye = eye;
    const float away = std::fabs(eye.z);
    m_distance = away > 1.0f ? away : 1.0f;
    look_back(field, 10.0f, farthest);
}

void CameraView::look_back(float field, float nearest, float farthest) {
    m_nearest = nearest;
    m_scale = farthest;
    m44 = m_distance;
    m_ahead = {0, 0, -1};
    m_target = sum(m_eye, ahead_by(m_distance));
    set_field(field);
    turn_axes();
}

void CameraView::set_eye(const Vector3& eye) {
    if (m_is_carried) return;
    if (m_keeps_target) {
        const Vector3 target = sum(m_eye, ahead_by(m_distance));
        m_eye = eye;
        aim(difference(target, eye));
        turn_axes();
    } else {
        m_eye = eye;
    }
    m_target = sum(m_eye, ahead_by(m_distance));
}

void CameraView::set_target(const Vector3& target) {
    if (m_is_carried && !m_keeps_target) return;
    aim(difference(target, m_eye));
    m_target = target;
    turn_axes();
}

Vector3 CameraView::ahead_by(float distance) const { return scaled(m_ahead, distance); }

void CameraView::aim(const Vector3& way) {
    const float distance = length(way);
    m_distance = distance > 1.0f ? distance : 1.0f;
    m_ahead = one_long(way);
}

void CameraView::turn_axes() {
    m_up = {0, 1, 0};
    const auto more = [](float x, int32_t than) { return std::bit_cast<int32_t>(std::fabs(x)) > than; };
    if (more(m_up.x * m_ahead.x + m_up.y * m_ahead.y + 0.0f * m_ahead.z, 0x3F7FBE77)) m_up = {0, 0, 1};   // 0.999: straight up or down
    const float roll = m_is_carried ? m_carried_roll : m_roll;
    if (more(roll, 0x3A83126F)) m_up = placed(turn_about(m_ahead, -roll), m_up);   // 0.001
    m_right = one_long(across(m_ahead, m_up));
    m_up = across(m_right, m_ahead);
}

void CameraView::work_out() {
    m_was_carried = m_is_carried;
    Vector3 target = sum(m_eye, ahead_by(m_distance));
    float field_down = m_field_down;
    if (m_is_carried) {
        const Matrix turn = turn_by(m_carrier_angles);
        const Vector3 eye = placed(turn, m_carried_eye);
        m_eye = sum(eye, m_carrier);
        Vector3 way;
        if (m_keeps_target) {
            way = difference(target, eye);   // not from where the camera is: its carrier's place is left out
        } else {
            const Vector3 to = placed(turn, m_carried_target);
            way = difference(to, eye);
            target = sum(to, m_carrier);
        }
        const float distance = length(way);
        m_distance = distance < 1.0f ? 1.0f : canonical(distance);
        m_ahead = one_long(way);
        field_down = m_carried_field;
        m44 = m_distance;
    }
    turn_axes();
    m_target = sum(m_eye, ahead_by(m_distance));
    m_matrices->m_eye = m_eye;
    m_matrices->m_view = look_at(m_eye, target, m_up);   // 0x005573BC
    const float least = 0.0f;                            // at 0x007647C4, which nothing sets
    m_matrices->m_projection = projection(field_down > least ? field_down : least, kStraight * kStraight / m_width_by_height, m_nearest, m_scale);   // 0x005573F0
    find_sides();
}

void CameraView::find_sides() {
    float farthest = m_scale;
    // It sees less far, the less it looks along z.
    if (const float slanted = g_drawer->m_slanted_view; slanted > 0.0f) {
        constexpr float kSlanted = 0.85f;   // at 0x0070B6FC
        float along = (std::fabs(-m_ahead.z) - kSlanted) / (1.0f - kSlanted);
        if (along < 0.0f) along = 0.0f;
        farthest = farthest * along + slanted * 2000.0f * (1.0f - along);
    }
    struct Corners {
        Vector3 up_left, up_right, down_left, down_right;
    };
    const auto corners_at = [&](float distance, float width_at_1) {
        const Vector3 middle = sum(m_eye, ahead_by(distance));
        const Vector3 right = scaled(m_right, width_at_1 * distance), up = scaled(m_up, m_height_at_1 * distance);
        const Vector3 above = sum(middle, up), below = difference(middle, up);
        return Corners{difference(above, right), sum(above, right), difference(below, right), sum(below, right)};
    };
    const Corners far = corners_at(farthest, m_width_at_1), near = corners_at(m_nearest, m_width_at_1);
    m_sides[0] = plane(near.up_left, far.up_right, far.up_left);
    m_sides[1] = plane(near.down_left, far.down_left, far.down_right);
    m_sides[2] = plane(near.down_left, far.up_left, far.down_left);
    m_sides[3] = plane(near.up_right, far.down_right, far.up_right);
    m_sides[4] = plane(far.up_left, far.up_right, far.down_right);
    m_sides[5] = plane(near.up_right, near.up_left, near.down_left);
    for (int i = 0; i < 6; ++i) m_whole_sides[i] = whole_plane(m_sides[i]);
    if (g_points_beside == 0) return;
    const float wider = m_width_at_1 * beside_factor();
    const Corners wide_far = corners_at(farthest, wider), wide_near = corners_at(m_nearest, wider);
    m_beside_sides[0] = whole_plane(plane(wide_near.down_left, wide_far.up_left, wide_far.down_left));
    m_beside_sides[1] = whole_plane(plane(wide_near.up_right, wide_far.down_right, wide_far.up_right));
}

namespace {

// @ 0x001BE20C: against the cone around the field. 1 outside, 0 across its edge, -1 inside.
int against_cone(const Vector3& center, float radius, const CameraView& view) {
    const Vector3 from = difference(center, view.m_eye);
    const float ahead = view.m_ahead.x * from.x + view.m_ahead.y * from.y + view.m_ahead.z * from.z;
    float beside = from.x * from.x + from.y * from.y + from.z * from.z - ahead * ahead;   // squared
    if (beside < 0.0f) beside = 0.0f;
    // One over the square root, by its bits and one step nearer.
    const float guess = std::bit_cast<float>(0x5F375A86 - (std::bit_cast<int32_t>(beside) >> 1));
    const float distance = view.m_cosine * (1.0f / ((1.5f - beside * 0.5f * guess * guess) * guess) - view.m_tangent * ahead);
    return distance > radius ? 1 : crt::ge_or_nan(distance, -radius) ? 0 : -1;
}

}  // namespace

bool sphere_is_seen(const Vector3& center, float radius, const CameraView* view) {
    if (std::bit_cast<int32_t>(radius) < 0x38D1B717) return true;
    const int cone = against_cone(center, radius, *view);
    if (cone) return cone < 0;
    for (const Plane& side : view->m_sides)
        if ((side.distance + side.normal.x * center.x) + (side.normal.y * center.y + side.normal.z * center.z) > radius) return false;
    return true;
}

bool is_seen(Bounds& bounds, const CameraView& view, bool touching) {
    for (int tried = 0; tried < 6; ++tried) {
        const int32_t past = past_side(bounds, view.m_whole_sides[bounds.m_hid_by]);
        if (past > bounds.m_whole_radius || (!touching && past == bounds.m_whole_radius)) return false;
        if (++bounds.m_hid_by == 6) bounds.m_hid_by = 0;
    }
    return true;
}

bool would_be_seen(const Bounds& bounds, const CameraView& view) {
    for (const WholePlane& side : view.m_whole_sides)
        if (past_side(bounds, side) >= bounds.m_whole_radius) return false;
    return true;
}

bool is_seen_beside(const Bounds& bounds, const CameraView& view) {
    constexpr int kLeft = 2, kRight = 3;
    for (int i = 0; i < 6; ++i)
        if (past_side(bounds, i == kLeft || i == kRight ? view.m_beside_sides[i - kLeft] : view.m_whole_sides[i]) > bounds.m_whole_radius) return false;
    return true;
}

namespace {

// Of what the camera doesn't see, the models and lights that the wider view has. They aren't told, so that to the game they stay unseen. After all others: where room is short, they are left out.
void gather_beside(PassObject* const* all, uint32_t count, const CameraView& view, List<DrawnItem*>& items) {
    if (g_points_beside == 0) return;
    for (DrawnItem* const each : items) each->m_beside = false;
    for (uint32_t i = 0; i < count; ++i) {
        PassObject& object = *all[i];
        if (object.m_seen || object.m_left_out || !object.m_can_be_unseen || object.m_bounds.m_has_none || !is_seen_beside(object.m_bounds, view)) continue;
        DrawnItem* const item = object.item();
        if (item->m_kind != kModelItem && item->m_kind != kLightItem) continue;
        item->m_beside = true;
        items.append(item);
    }
}

}  // namespace

void ItemGatherer::gather(PassObjects& objects, List<DrawnItem*>& items, bool as_before) {
    uint32_t count = 0;
    PassObject* const* const all = objects.all(&count);
    items.clear();
    for (uint32_t i = 0; i < count; ++i) {
        PassObject& object = *all[i];
        if (as_before) {
            if (object.m_seen) items.append(object.item());
            continue;
        }
        const bool seen = !object.m_can_be_unseen || object.m_bounds.m_has_none || is_seen(object.m_bounds, *m_camera->m_view, true);
        object.make_ready(seen);
        if (seen && !object.m_left_out) items.append(object.item());
    }
    gather_beside(all, count, *m_camera->m_view, items);
}

DrawnItem* SceneCamera::item() { return m_view; }

Vector3 SceneCamera::place() {
    if (m_view->m_was_carried && m_view->m_is_carried) return m_view->m_eye;
    const float(&rows)[4][4] = m_place.m_matrix.rows;
    return {rows[0][3], rows[1][3], rows[2][3]};
}

void SceneCamera::set_place(const Vector3& place) {
    if (!m_place.move_to(place)) return;
    m_moved = true;
    m_bounds.set_center(this->place());
}

void SceneCamera::set_angles(const Vector3& angles) {
    if (m_place.turn_to(angles)) m_moved = true;
}

void SceneCamera::step(float) {
    if (!m_on) return;
    if (m_view->m_was_carried) {
        set_place(m_view->m_eye);
        m_refilled = true;
    }
    if (m_moved) {
        m_moved = false;
        m_bounds.set_center(place());
        m_refilled = true;
    }
    if (m_refilled) {
        set_angles(angles_to(difference(place(), m_view->m_target)));
        m_view->set_eye(place());
        m_view->work_out();
        m_refilled = false;
    }
}

void SceneCamera::look_back(const Vector3& eye, float field, float farthest) {
    set_place(eye);
    m_view->look_back(eye, field, farthest);
    m_refilled = true;
}

void SceneCamera::look_at(const Vector3& target) {
    m_view->set_eye(place());
    m_view->set_target(target);
    m_refilled = true;
    step(0.0f);
}

void SceneCamera::look_along(const Vector3& way) {
    const Vector3 target = sum(place(), scaled(way, 10.0f));
    m_view->set_eye(place());
    m_view->set_target(target);
    m_refilled = true;
    step(0.0f);
    step(0.0f);
}

}  // namespace msr::game
