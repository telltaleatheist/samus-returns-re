#include "game/world/ground_walk.h"

#include <bit>
#include <cmath>
#include <optional>
#include <utility>

#include "crt/arm_float.h"
#include "crt/float_math.h"
#include "game/collision/plane.h"
#include "game/math/angles.h"

namespace msr::game {
namespace {
using plane::canonical, plane::dot, plane::left_of, plane::minus, plane::plus, plane::times;

constexpr float kStraight = 0.001f;                  // from 0x002B8F84, 0x002BB83C

float angle_of(const Vector2& normal) { return crt::f32_atan2(normal.y, normal.x); }
Vector2 right_of(const Vector2& normal) { return {normal.y, -normal.x}; }
Vector2 normal_of(const GroundPath::Line& line) { return left_of(minus(line.to, line.from)); }

GroundWalk::Corner corner_to(const Vector2& way, const Vector2& beyond) {
    const float away = dot(way, beyond);
    if (std::fabs(away) <= kStraight) return GroundWalk::Corner::kStraight;
    return away > 0 ? GroundWalk::Corner::kOuter : GroundWalk::Corner::kInner;
}
}  // namespace

bool GroundWalk::find_line(const GroundPath& path, const Vector2& place, float* share) {
    const int32_t found = path.nearest(place, share, &m_at);
    if (found < 0) return false;
    m_line = found;
    m_now = path.line(uint32_t(found));
    return true;
}

void GroundWalk::begin_on_line(const GroundPath& path, float share, const Vector2& look) {
    m_onward = dot(minus(m_now.to, m_now.from), look) >= 0;
    m_ahead = Corner::kUnknown;
    const float length = path.length(uint32_t(m_line)), first = canonical(share * length), second = canonical(length - share * length);
    m_left = m_onward ? second : first;
    m_gone = m_onward ? first : second;
    look_at_corners(path);
}

// FIX (A): without a line the original goes by one that lies before the list; here it isn't on a curve then.
bool GroundWalk::stay_on_curve(const GroundPath& path, const Vector2& place, bool upright) {
    constexpr float kHardly = 0.1f;                  // from 0x002BB840
    float share;
    const int32_t found = path.nearest(place, &share, &m_at);
    const Line its = found < 0 ? Line{} : path.line(uint32_t(found));
    if (found < 0 || corner_to(right_of(normal_of(its)), normal_of(path.line(path.next(uint32_t(found), m_onward)))) != Corner::kOuter) {
        m_on_curve = false;
        return false;
    }
    const bool at_begin = found == 0 && plane::near(share, 0, kHardly);
    m_line = m_onward ? (at_begin ? int32_t(path.lines()) - 1 : found) : at_begin ? found : found + 1;
    m_now = its;
    m_way = {0, 0};
    begin_curve(path, m_angle, upright);
    return true;
}

void GroundWalk::look_at_corners(const GroundPath& path) {
    if (path.lines() == 0) return;
    m_cut_ahead = m_cut_behind = m_least_angle = m_most_angle = 0;
    m_from = m_onward ? m_now.from : m_now.to;
    m_normal = normal_of(m_now);
    m_way = right_of(m_normal);
    if (!m_onward) m_way = times(m_way, -1.0f);
    const uint32_t line = uint32_t(m_line);
    const bool at_first = !path.m_closed && line == 0, at_last = !path.m_closed && line >= path.lines() - 1;
    const bool at_end = m_left == 0 || m_gone == 0;
    const auto cut = [this](const Vector2& a, const Vector2& b) {
        return canonical(std::fabs(crt::f32_tan(canonical(std::fabs(canonical(angle_of(a) - angle_of(b))) * 0.5f))) * m_radius);
    };
    if (m_onward ? at_last : at_first) {
        m_ahead = Corner::kEnd;
    } else {
        m_next = path.line(path.next(line, m_onward));
        m_next_normal = normal_of(m_next);
        m_ahead = corner_to(m_way, m_next_normal);
    }
    if (m_ahead == Corner::kInner) {
        m_cut_ahead = cut(m_normal, m_next_normal);
        if (at_end && m_goes_back) m_left = canonical(m_left + m_cut_ahead), m_gone = canonical(m_gone - m_cut_ahead);
    }
    if (m_onward ? at_first : at_last) {
        m_behind = Corner::kEnd;
        return;
    }
    m_last = path.line(path.next(line, !m_onward));
    m_last_normal = normal_of(m_last);
    m_behind = corner_to({-m_way.x, -m_way.y}, m_last_normal);
    if (m_behind != Corner::kInner) return;
    m_cut_behind = cut(m_last_normal, m_normal);
    if (at_end && !m_goes_back) m_gone = canonical(m_gone + m_cut_behind), m_left = canonical(m_left - m_cut_behind);
}

void GroundWalk::begin_curve(const GroundPath& path, float angle, bool upright) {
    m_angle = angle;
    const float beyond = nearest_turn(angle_of(m_goes_back ? m_last_normal : m_next_normal), angle);
    m_least_angle = goes_onward() ? beyond : angle;
    m_most_angle = goes_onward() ? angle : beyond;
    if (m_goes_back) {
        m_next = m_now;
        m_line = int32_t(path.next(uint32_t(m_line), goes_onward()));
        m_next_normal = m_normal;
    } else {
        m_last = m_now;
        m_last_normal = m_normal;
    }
    m_on_curve = true;
    m_from = plus(m_from, times(m_way, m_gone));
    take_angle(upright);
    m_now = {m_from, m_from};
}

void GroundWalk::take_angle(bool upright) {
    if (!m_on_curve) return;
    m_normal = upright ? Vector2{0, 1} : Vector2{crt::f32_cos(m_angle), crt::f32_sin(m_angle)};
    m_way = right_of(m_normal);
    if (!m_onward) m_way = times(m_way, -1.0f);
}

bool GroundWalk::go_past_corner(const GroundPath& path, bool upright) {
    const Corner corner = m_goes_back ? m_behind : m_ahead;
    if (!m_on_curve && corner == Corner::kOuter) {
        begin_curve(path, angle_of(m_normal), upright);
        if (upright) go_past_corner(path, upright), look_at_corners(path);
        return true;
    }
    if (!m_on_curve && corner != Corner::kInner && corner != Corner::kStraight) return false;
    m_now = m_goes_back ? m_last : m_next;
    if (!m_on_curve || !m_goes_back) m_line = int32_t(path.next(uint32_t(m_line), goes_onward()));
    const float length = path.length(uint32_t(m_line));
    m_left = m_goes_back ? 0 : length;
    m_gone = m_goes_back ? length : 0;
    m_on_curve = false;
    return false;
}

// FIX (A): in a closed room that is narrower than itself each line ends before it begins, and the original goes round forever; here it ends after kMostCorners.
Vector2 GroundWalk::go(const GroundPath& path, const Vector2& move, const Vector2& toward, bool upright, bool* began_curve, bool* at_end, uint32_t corners) {
    constexpr uint32_t kMostCorners = 1024;          // ours alone
    constexpr int32_t kNothing = 0x34000000;         // 2^-23, as bits
    constexpr float kAcross = 1.0f;
    const float amount = canonical(std::fabs(dot(move, m_way)));
    if (plane::whole(amount) > kNothing) m_goes_back = plane::whole(dot(toward, move)) < kNothing;
    const float forward = m_goes_back ? -amount : amount;
    if (!(m_goes_back && m_on_curve) && amount != 0) turn_toward(path, toward);

    // The rest of the move, past the corner; nothing if it ends before that.
    std::optional<float> rest;
    const auto past = [&] { *began_curve |= go_past_corner(path, upright); };
    if (m_on_curve) {
        m_angle = canonical(m_angle - canonical((goes_onward() ? amount : -amount) / m_radius));
        take_angle(upright);
        if (goes_onward() ? m_angle < m_least_angle : m_angle > m_most_angle) {
            const float more = canonical((goes_onward() ? canonical(m_least_angle - m_angle) : canonical(m_angle - m_most_angle)) * m_radius);
            past();
            look_at_corners(path);
            if (!crt::lt_or_nan(more, 0)) rest = m_goes_back ? -more : more;
        }
    } else {
        m_gone = canonical(m_gone + forward), m_left = canonical(m_left - forward);
        const float left = m_goes_back ? m_gone : m_left, cut = m_goes_back ? m_cut_behind : m_cut_ahead;
        if (left < cut) {
            const float more = canonical(m_goes_back ? left - cut : cut - left);
            if (m_goes_back) m_left = canonical(m_left + more), m_gone = cut;
            else m_left = cut, m_gone = canonical(m_gone - more);
            const Corner corner = m_goes_back ? m_behind : m_ahead;
            const auto turns_too_far = [&] {         // back around a corner that it can't
                const float its = angle_of(m_normal), other = nearest_turn(angle_of(m_goes_back ? m_last_normal : m_next_normal), its);
                if (corner == Corner::kOuter) m_angle = its;
                return m_goes_back && plane::whole(std::fabs(its - other)) >= std::bit_cast<int32_t>(kAcross);
            };
            if (corner == Corner::kEnd) *at_end = true;
            if (corner == Corner::kStraight || ((corner == Corner::kOuter || corner == Corner::kInner) && !turns_too_far())) {
                past();
                if (corner != Corner::kOuter) look_at_corners(path);
                if (!crt::lt_or_nan(std::fabs(more), 0)) rest = more;
            }
        }
    }
    if (rest && corners < kMostCorners) return go(path, times(m_way, *rest), m_way, upright, began_curve, at_end, corners + 1);
    m_at = m_on_curve ? m_from : plus(m_from, times(m_way, m_gone));
    return plus(m_at, times(upright ? Vector2{0, 1} : m_normal, m_radius));
}

void GroundWalk::turn_round(const GroundPath& path) {
    m_onward = !m_onward;
    std::swap(m_left, m_gone);
    if (!m_on_curve) return look_at_corners(path);
    std::swap(m_next, m_last);
    m_line = int32_t(path.next(uint32_t(m_line), !m_onward));
}

void GroundWalk::turn_toward(const GroundPath& path, const Vector2& way) {
    if (path.m_points.empty()) return;
    const Line its = path.line(uint32_t(m_line));
    if ((dot(minus(its.to, its.from), way) >= 0) == m_onward) return;
    turn_round(path);
    m_goes_back = !m_goes_back;
}

}  // namespace msr::game
