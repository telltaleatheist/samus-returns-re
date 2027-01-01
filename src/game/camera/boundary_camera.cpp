#include "game/camera/boundary_camera.h"

#include <algorithm>
#include <cmath>

#include "crt/arm_float.h"
#include "crt/float_math.h"
#include "game/base/string_id.h"
#include "game/camera/camera_component.h"
#include "game/collision/collider.h"
#include "game/collision/find_contact.h"
#include "game/collision/line_tests.h"
#include "game/collision/polygon_tests.h"
#include "game/collision/shape_tests.h"
#include "game/engine/game_object.h"
#include "game/engine/game_steps.h"
#include "game/graphics/scene_layers.h"
#include "game/reflection/declare.h"
#include "game/world/entity.h"
#include "game/world/entity_lists.h"
#include "game/world/interpolation_component.h"
#include "game/world/level_shapes.h"
#include "game/world/sub_areas.h"

namespace msr::game {
namespace {

using crt::canonical;

constexpr float kPi = 0x1.921fb6p+1f, kHalfTurnInverse = 0x1.6c16c2p-8f, kPiInverse = 0x1.45f306p-2f;
constexpr float kWidthByHeight = 1.6666666f;         // @ 0x001B2650
constexpr float kLeast = 0.00001f;                   // at 0x006C5678

Vector3 kept(const Vector3& v) { return {canonical(v.x), canonical(v.y), canonical(v.z)}; }

// How high a camera sees that sees so wide, in degrees. @ 0x001F814C
float field_down(float degrees) {
    const float down = crt::f32_atan(crt::f32_tan(degrees * kPi * kHalfTurnInverse * 0.5f) / kWidthByHeight);
    return down * 2.0f * 180.0f * kPiInverse;
}

// Keeps the first contact, and wants no more. vtable 0x006E75A8
class FirstMet : public ShapeListener {
 public:
    uint32_t touched(uint32_t, const Contact& contact) override {    // @ 0x006B9360
        m_contact = contact;
        return kTouched | kEnough;
    }
    Contact m_contact;
};

// From one end of the view to the other, and where it meets the region.
struct Probe {
    Vector2 from, to;
    Vector2 at{0, 0};
    Vector2 normal{0, 0};
};

}  // namespace

constinit CClass CCameraBoundaryCtrl::s_class = a_class<CCameraBoundaryCtrl, CCameraCtrl>("CCameraBoundaryCtrl");

void CCameraBoundaryCtrl::aim(float delta, bool jumps) {
    look_for();
    come_nearer(delta, jumps);
    look_at_followed(jumps);
    if (!jumps || !(m_part->m_wait > 0) || m_part->m_waits_for != this) return;
    m_part->m_wait = -1.0f;
    m_interp = m_part->m_current_interp = m_own_interp;
    m_part->m_interp_change = 4.0f;
}

void CCameraBoundaryCtrl::step(float delta) {
    CCameraCtrl::step(delta);
    forget_region_before();
}

void CCameraBoundaryCtrl::forget_region_before() {
    const Collider* const region = m_part->m_region.get();
    if (!m_part->m_region_before || !region || !region->m_shape || !g_level_shapes) return;
    const Vector3 eye = m_now.position;
    const Corners seen = seen_from(eye, canonical(m_followed.z + target_offset().z));
    const float wide = (seen[kRightTop].x - seen[kLeftTop].x) * 0.495f, high = (seen[kRightTop].y - seen[kRightBottom].y) * 0.495f;
    BoxShape view;
    view.m_least = {canonical(eye.x - wide), canonical(eye.y - high)};
    view.m_most = {canonical(eye.x + wide), canonical(eye.y + high)};
    const Matrix place = product(region->m_place, region->m_shape->m_place);
    if (!(test_shapes(&view, scale_matrix(1, 1, 1), region->m_shape.get(), place, nullptr, kOutlinesOnly) & kTouched)) {
        if (g_sub_areas) g_sub_areas->leave_before();
        m_part->m_region_before = nullptr;
    }
}

// FIX (A): the original reads through null for a region whose shape isn't of polygons. docs/fixes.md
bool CCameraBoundaryCtrl::find_region(const Vector3& place, bool& outside) {
    outside = false;
    if (!g_level_shapes) return false;
    Collider* const now = m_part->m_region.get();
    const bool held = g_sub_areas && g_sub_areas->m_camera_is_held;
    if (held) {
        if (g_sub_areas->m_camera_held_in == (now ? now->m_name : StringId())) return false;
    } else if (now && now->m_space && now->m_layers == kCameraRed && now->m_shape && now->m_shape->kind() == ShapeKind::kPolygons &&
               one_polygon_holds(static_cast<const PolygonsShape&>(*now->m_shape), {place.x, place.y})) {
        return false;
    }
    Collider* const next = held ? g_level_shapes->camera(g_sub_areas->m_camera_held_in)
                                : polygons_at(g_level_shapes->m_camera_space, kCameraRed, {m_followed.x, m_followed.y}, now);
    if (!next) {
        outside = now != nullptr;
        return false;
    }
    m_part->m_region_before = now;
    m_part->m_region = next;
    return g_sub_areas && g_sub_areas->follow_camera(next->m_name);
}

void CCameraBoundaryCtrl::come_nearer(float delta, bool) {
    if (m_part->m_wait > 0) m_part->wait_on(*this, m_own_interp, 4.0f, delta);
}

void CCameraBoundaryCtrl::look_at_followed(bool jumps) {
    if (m_stands_still) return;
    const Vector3 to_target = target_offset(), to_eye = eye_offset();
    Vector3 target = kept({m_followed.x + to_target.x, m_followed.y + to_target.y, m_followed.z + to_target.z});
    const Vector3 eye = kept({m_followed.x + to_eye.x, m_followed.y + to_eye.y, m_followed.z + to_eye.z});
    const Vector3 way{target.x - eye.x, target.y - eye.y, target.z - eye.z};
    const float by = 1.0f / (std::sqrt(way.x * way.x + way.y * way.y + way.z * way.z) + 0.0001f);
    m_wanted.direction = kept({way.x * by, way.y * by, way.z * by});
    m_wanted.position = eye;
    const auto go_there = [this] { m_now.position = m_wanted.position, m_now.direction = m_wanted.direction; };
    if (jumps) {
        go_there();
        bool outside = false;
        find_region(m_followed, outside);
    }
    if (m_keeps_to_region) keep_inside(target);
    if (jumps) go_there();

    // At a corner of the region the push can go from one side to the other from step to step: the camera stays then.
    const auto hold = [](float last, float& wanted, float last_push, float push, float near) {
        const bool holds = std::fabs(last - wanted) <= near && std::fabs(last_push - push) > 2.0f;
        if (holds) wanted = last;
        return holds;
    };
    m_holds_x = hold(m_last_wanted.x, m_wanted.position.x, m_last_push.x, m_push.x, 2.0f);
    m_holds_y = hold(m_last_wanted.y, m_wanted.position.y, m_last_push.y, m_push.y, 4.0f);
    m_last_wanted = m_wanted.position;
    m_last_push = m_push;
}

void CCameraBoundaryCtrl::keep_inside(Vector3& target) {
    const Vector3 offset = target_offset();
    const StringId before = m_part->m_region ? m_part->m_region->m_name : StringId();
    bool outside = false;
    m_region_changed = find_region(kept({target.x - offset.x, target.y - offset.y, target.z - offset.z}), outside);
    const bool held = g_sub_areas && g_sub_areas->m_camera_is_held;
    if (const Collider* const region = m_part->m_region.get(); region != m_last_region) {
        if (m_last_region && m_was_held == held) m_region_changed = true;
        m_last_region = region;
    }
    m_was_held = held;

    if (m_region_changed || m_change_waits) {
        const ScreenFade& fade = g_game->m_first_fade;
        // In plain sight it stands still for a step.
        if (!m_change_waits && !fade.m_rectangle->m_is_fading && !fade.m_fade_in_waits) {
            m_change_waits = true;
            m_wanted.position = m_now.position;
            return;
        }
        m_change_waits = false;
        if (changes_region_fast()) {
            m_part->wait_for(*this, 10.0f, -1.0f, 0.01f);
        } else {
            const CameraChange its = g_sub_areas ? g_sub_areas->camera_change(before, m_part->m_region ? m_part->m_region->m_name : StringId()) : CameraChange{};
            m_part->wait_for(*this, 0, -1.0f, 0.01f);
            m_part->wait_for(*this, its.m_interp > 0 ? its.m_interp : 8.0f, 4.0f, its.m_seconds > 0 ? its.m_seconds : 0.3f);
        }
    }

    // FIX (A): the original reads through null for a region without a shape. docs/fixes.md
    if (!m_part->m_region || !m_part->m_region->m_shape) return;
    if (outside && m_last_wanted.y < target.y) target.y = m_wanted.position.y = m_last_wanted.y;
    Vector3 eye = m_wanted.position;
    std::ranges::copy(seen_from(eye, target.z), m_corners);
    Vector2 push = push_in(kBoth);
    if (eases_push()) {
        const float share = m_last_push_share, rest = canonical(1.0f - share);
        const auto part = [&](float last, float now) { return canonical(canonical(now * rest) + canonical(last * share)); };
        push = share < 1 ? Vector2{part(m_push.x, push.x), part(m_push.y, push.y)} : m_push;
        const float more = canonical(share * 1.5f);
        m_last_push_share = !(more > 0) ? 0.0f : more < 0.5f ? more : 0.5f;
    } else {
        m_last_push_share = 0.01f;
    }
    m_push = push;
    const auto move = [&](float x, float y) {
        eye.x = canonical(eye.x + x), eye.y = canonical(eye.y + y);
        move_corners(x, y);
    };
    move(m_push.x, m_push.y);

    if (float up = lift(); up != 0) {
        const float most = most_lift();
        const float top = m_corners[kRightTop].y, bottom = m_corners[kRightBottom].y;
        CEntity* const player = game_entities().m_player.get();   // FIX (A): the original takes it for there
        if (m_push.y == 0) {
            take_lift(most, up);
        } else if (player) {
            const float y = seen_place(*player).y, half = player->mCC.y * 0.5f;
            const auto within = [most](float x) { return x <= kLeast ? kLeast : x >= most ? most : x; };
            // Pushed up, the player in the lower half: as far as there is room under the player's feet.
            if (m_push.y > 0 && (top + bottom) * 0.5f > y) {
                const float room = within(canonical(std::fabs(y - 35.0f - half - bottom)));
                up = up <= kLeast ? kLeast : up >= room ? room : up;
                take_lift(room, up);
            } else if (m_push.y < 0) {
                const float room = within(canonical(std::fabs(y + 20.0f + half - top)));
                up = up <= -room ? -room : up >= kLeast ? kLeast : up;
                take_lift(room, up);
            }
        }
        move(0, up);
        // A little smaller, so that a side that only touches the region isn't pushed again.
        m_corners[kRightTop].x = canonical(m_corners[kRightTop].x - 1.0f);
        m_corners[kLeftTop].x = canonical(m_corners[kLeftTop].x + 1.0f);
        m_corners[kRightTop].y = canonical(m_corners[kRightTop].y - 1.0f);
        m_corners[kRightBottom].y = canonical(m_corners[kRightBottom].y + 1.0f);
        const float back = push_in(kUpAndDown).y;
        m_push.y = canonical(m_push.y + back);
        move(0, back);
    }
    m_wanted.position = eye;
}

void CCameraBoundaryCtrl::move_corners(float x, float y) {
    for (Vector3& corner : m_corners) corner.x = canonical(corner.x + x), corner.y = canonical(corner.y + y);
}

CCameraBoundaryCtrl::Corners CCameraBoundaryCtrl::seen_from(const Vector3& eye, float level) {
    if (m_camera) m_seen_field = m_camera->m_object.m_view->m_field;
    const float half = m_seen_field * kPi * kHalfTurnInverse * 0.5f, away = eye.z - level;
    const float wide = canonical(crt::f32_tan(half) * away - kUnminded.x);
    const float high = canonical(crt::f32_tan(field_down(half * 180.0f * kPiInverse) * kPi * kHalfTurnInverse) * away - kUnminded.y);
    const float right = canonical(eye.x + wide), left = canonical(eye.x - wide), top = canonical(eye.y + high), bottom = canonical(eye.y - high);
    return {{{right, top, level}, {left, top, level}, {right, bottom, level}, {left, bottom, level}}};
}

Vector2 CCameraBoundaryCtrl::push_in(Way way) const {
    const float left = m_corners[kLeftTop].x, right = m_corners[kRightTop].x, top = m_corners[kRightTop].y, bottom = m_corners[kRightBottom].y;
    const float most_across = (right - left) * 0.5f, most_up = (top - bottom) * 0.65f, middle = (bottom + top) * 0.5f;
    // The four sides both ways: 0 to 3 up and down, 4 to 7 across.
    enum { kLeftUp, kRightUp, kLeftDown, kRightDown, kTopToLeft, kBottomToLeft, kTopToRight, kBottomToRight, kCount };
    std::array<Probe, kCount> lines{{{{left, bottom}, {left, top}}, {{right, bottom}, {right, top}}, {{left, top}, {left, bottom}}, {{right, top}, {right, bottom}},
                                     {{right, top}, {left, top}}, {{right, bottom}, {left, bottom}}, {{left, top}, {right, top}}, {{left, bottom}, {right, bottom}}}};
    std::array<float, kCount> push{};        // from the line's end back to where it meets the region
    uint32_t met = 0;                        // a bit for each

    const Collider& region = *m_part->m_region.get();
    const Matrix place = product(region.m_place, region.m_shape->m_place);
    FirstMet first;
    const auto meets = [&](const Probe& p) {
        return test_line({p.from, p.to, {p.to.x - p.from.x, p.to.y - p.from.y}}, *region.m_shape, place, &first) & kTouched;
    };
    const auto take_normal = [&](Probe& p) { p.normal = {first.m_contact.m_normal.x, first.m_contact.m_normal.y}; };
    const auto take_place = [&](Probe& p) { p.at = {first.m_contact.m_at.x, first.m_contact.m_at.y}; };
    const auto try_across = [&](int i) {     // only what is steep enough counts there
        Probe& p = lines[i];
        if (!meets(p)) return false;
        take_normal(p);
        if (!(std::fabs(p.normal.y) <= std::fabs(p.normal.x))) return false;
        take_place(p);
        push[i] = canonical(p.at.x - p.to.x);
        met |= 1u << i;
        return true;
    };
    const auto try_in_the_middle = [&](int i) {
        push[i] = 0;
        lines[i].from.y = lines[i].to.y = middle;
        return try_across(i);
    };

    if (way & kUpAndDown) {
        for (int i = kRightDown; i >= kLeftUp; --i) {
            Probe& p = lines[i];
            if (!meets(p)) continue;
            take_place(p);
            take_normal(p);
            push[i] = canonical(p.at.y - p.to.y);
            met |= 1u << i;
        }
        // When one side is pushed much more than the other, only the lesser push counts. The bits below its own go too.
        if (std::fabs(push[kLeftUp] - push[kRightUp]) > most_up) {
            const bool left_counts = push[kLeftUp] > push[kRightUp];
            met &= left_counts ? ~3u : ~1u;
            push[left_counts ? kRightUp : kLeftUp] = 0;
        }
        if (std::fabs(push[kLeftDown] - push[kRightDown]) > most_up) {
            const bool left_counts = push[kLeftDown] < push[kRightDown];
            met &= left_counts ? ~0xFu : ~7u;
            push[left_counts ? kRightDown : kLeftDown] = 0;
        }
    }
    if (way & kAcross) {
        for (int i = kBottomToRight; i >= kTopToLeft; --i) try_across(i);
        // The same across, but the greater push is looked for again at the middle of the view.
        bool all_in_the_middle = true;
        if (std::fabs(push[kTopToLeft] - push[kBottomToLeft]) > most_across) {
            if (push[kTopToLeft] > push[kBottomToLeft] && !(met & 1u << kRightDown)) {
                met &= ~0x1Fu;
                try_in_the_middle(kTopToLeft);
            } else if (!(met & 1u << kRightUp)) {
                met &= ~0x3Fu;
                try_in_the_middle(kBottomToLeft);
            }
        }
        if (std::fabs(push[kTopToRight] - push[kBottomToRight]) > most_across) {
            if (push[kTopToRight] > push[kBottomToRight] && !(met & 1u << kRightUp) && met != 0x81) {
                met = 0;
                all_in_the_middle = !try_in_the_middle(kBottomToRight);
            } else if (!(met & 1u << kLeftDown)) {
                met &= ~0x7Fu;
                try_in_the_middle(kTopToRight);
            }
        }
        if (all_in_the_middle && met <= 0xF) {
            for (int i = kBottomToRight; i >= kTopToLeft; --i) {
                lines[i].from.y = lines[i].to.y = middle;
                try_across(i);
            }
        }
    }

    // Pushed down or up, and across from one corner only: the region bends there, and one of the two is enough.
    const auto steep = [&](int across, int up) { return std::fabs(lines[across].normal.x) >= std::fabs(lines[up].normal.y); };
    const auto at_ceiling = [&](int across, int up) {
        const Probe& p = lines[up];
        const bool across_counts = steep(across, up) && (!(std::fabs(p.normal.y) >= std::fabs(p.normal.x)) || p.at.y < middle);
        return across_counts ? Vector2{push[across], 0} : Vector2{0, push[up]};
    };
    const auto at_floor = [&](int across, int down) { return steep(across, down) ? Vector2{push[across], 0} : Vector2{0, push[down]}; };
    switch (met) {
        case 0x00: return {0, 0};
        case 0x11: case 0x13: return at_ceiling(kTopToLeft, kLeftUp);
        case 0x42: case 0x43: return at_ceiling(kTopToRight, kRightUp);
        case 0x24: case 0x2C: return at_floor(kBottomToLeft, kLeftDown);
        case 0x88: case 0x8C: return at_floor(kBottomToRight, kRightDown);
        default: break;
    }
    const auto more = [](float a, float b) { return a > b ? a : b; };
    const auto less = [](float a, float b) { return a < b ? a : b; };
    return {canonical(more(push[kTopToLeft], push[kBottomToLeft]) + less(push[kTopToRight], push[kBottomToRight])),
            canonical(less(push[kLeftUp], push[kRightUp]) + more(push[kLeftDown], push[kRightDown]))};
}

}  // namespace msr::game
