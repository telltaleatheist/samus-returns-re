#include "game/world/polygon_path.h"

#include <cmath>
#include <optional>
#include <utility>

#include "game/collision/collider.h"
#include "game/collision/find_contact.h"
#include "game/collision/plane.h"
#include "game/collision/shape_tests.h"
#include "game/collision/space.h"
#include "game/math/matrix.h"

namespace msr::game {
namespace {
using plane::canonical, plane::dot, plane::minus, plane::plus, plane::times, plane::xy;

constexpr float kLeastUp = -1.0f;                     // any slope, but for what rounding makes steeper
constexpr uint32_t kMostWalked = 65536;              // FIX (A): on an open outline of one edge, or one without length, the original goes on forever

struct Stop {
    Vector2 at{0, 0};
    uint32_t edge = 0;
};

float length_of(const Vector2& way) { return canonical(std::sqrt(canonical(dot(way, way)))); }
Vector2 unit(const Vector2& way) {
    const float length = length_of(way);
    return length != 0 ? Vector2{canonical(way.x / length), canonical(way.y / length)} : way;
}

struct Outline {
    const Polygon& its;
    Space* const within;

    uint32_t edges() const { return its.m_corners.size() - (its.m_closed ? 0 : 1); }
    GroundPath::Line edge(uint32_t number) const {
        const Polygon::Corner* const corners = its.m_corners.begin();
        return {corners[number].at, corners[number + 1 == its.m_corners.size() ? 0 : number + 1].at};
    }
    uint32_t after(uint32_t number) const { return number == edges() - 1 ? 0 : number + 1; }
    uint32_t before(uint32_t number) const { return (number ? number : edges()) - 1; }

    // Where a line meets the edge of `within`.
    bool meets(const GroundPath::Line& line, EightTouches& found) const {
        SegmentShape shape;
        shape.m_from = line.from, shape.m_to = line.to;
        within->test_shape(kAi, shape, scale_matrix(1, 1, 1), &found, kOutlinesOnly);
        return found.m_count != 0;
    }

    // Of the first two such places the one nearer to `to`.
    std::optional<Vector2> nearest_meeting(const GroundPath::Line& line, const Vector2& to) const {
        EightTouches found;
        if (!meets(line, found)) return std::nullopt;
        const auto square_to = [&to](const Vector2& at) { const Vector2 way = minus(at, to); return canonical(dot(way, way)); };
        const Vector2 first = xy(found.m_touches[0].m_contact.m_at), second = xy(found.m_touches[1].m_contact.m_at);
        return found.m_count > 1 && square_to(first) > square_to(second) ? second : first;
    }

    // That far along it from a place on an edge. @ 0x006BEA98, 0x006BEC00
    Stop walk(float most, uint32_t number, const Vector2& from, bool onward) const {
        const GroundPath::Line first = edge(number);
        const Vector2 along = minus(first.to, first.from);
        const float share = canonical(canonical(dot(along, minus(from, first.from))) / canonical(dot(along, along)));
        Vector2 now = share < 0 ? first.from : share <= 1.0f ? plus(first.from, times(along, share)) : first.to;
        Stop stop;
        float left = most;
        for (uint32_t i = 0; i < kMostWalked && left > 0; ++i) {
            const GroundPath::Line line = edge(number);
            if (kLeastUp > plane::left_of(minus(line.to, line.from)).y) break;
            const Vector2 end = onward ? line.to : line.from;
            const float length = length_of(minus(now, end));
            stop.edge = number;
            if (left <= length) {
                const Vector2 way = onward ? minus(line.to, line.from) : minus(line.from, line.to);
                const float whole = length_of(way);
                stop.at = plus(now, times({canonical(way.x / whole), canonical(way.y / whole)}, left));
                return stop;
            }
            left = canonical(left - length);
            stop.at = now = end;
            number = onward ? after(number) : before(number);
        }
        return stop;
    }

    // One edge's part of a path from `begin` to `end`. Where it comes into `within` the path begins anew, and where it leaves that, it ends: then true. @ 0x0059BB60
    bool take(uint32_t number, const Stop& begin, const Stop& end, float half_side, bool looks, GroundPath& path) const {
        constexpr auto kWall = GroundPath::Of::kWall;
        const GroundPath::Line line = edge(number);
        EightTouches found;
        if (looks && meets(line, found)) {
            const Touch *near = &found.m_touches[0], *far = near;
            Vector2 way = minus(line.to, line.from);
            const bool two = found.m_count == 2;
            if (two) {
                far = &found.m_touches[1];
                const auto square_to = [&line](const Touch& touch) { const Vector2 its_way = minus(xy(touch.m_contact.m_at), line.from); return canonical(dot(its_way, its_way)); };
                if (square_to(*near) > square_to(*far)) std::swap(near, far);
            }
            const float into = canonical(dot(xy(near->m_contact.m_toward), way));
            if (into > 0) {
                way = unit(way);
                path.clear();
                path.add(plus(xy(near->m_contact.m_at), times(way, half_side)), kWall);
            }
            if (two || into <= 0) {
                path.add(minus(xy((two ? far : near)->m_contact.m_at), times(unit(way), half_side)), kWall);
                return true;
            }
            if (found.m_count == 1 && number == end.edge) path.add(end.at, kWall);
            return false;
        }
        if (path.lines() == 0 && number == begin.edge) {
            path.add(begin.at, kWall);
        } else if (number == end.edge) {
            path.add(line.from, kWall);
            path.add(end.at, kWall);
        }
        if (number != begin.edge && number != end.edge) path.add(line.from, kWall);
        return false;
    }

    void take_all(const Stop& begin, const Stop& end, float half_side, bool looks, GroundPath& path) const {
        uint32_t number = begin.edge;
        do {
            if (take(number, begin, end, half_side, looks, path)) return;
            number = after(number);
        } while (number != end.edge);
        take(number, begin, end, half_side, looks, path);
    }

    // Both ends on one edge, in that order.
    bool is_straight(const Stop& begin, const Stop& end) const {
        if (begin.edge != end.edge) return false;
        const GroundPath::Line line = edge(begin.edge);
        return canonical(dot(minus(line.to, line.from), minus(end.at, begin.at))) > 0;
    }
};

}  // namespace

// FIX (A): without the outline or the edge the original reads through null or what isn't there.
bool follow_polygon(const PolygonAsked& asked, GroundPath& path) {
    constexpr auto kWall = GroundPath::Of::kWall;
    if (!asked.outline || asked.outline->m_corners.size() < 2) return false;
    const Outline outline{*asked.outline, asked.within};
    if (asked.edge >= outline.edges()) return false;
    if (asked.most_after >= 0 && asked.most_before >= 0) {
        const Stop end = outline.walk(asked.most_after, asked.edge, asked.stands_at, true), begin = outline.walk(asked.most_before, asked.edge, asked.stands_at, false);
        if (!outline.is_straight(begin, end)) return outline.take_all(begin, end, asked.half_side, asked.within, path), true;
        Vector2 from = begin.at, to = end.at;
        if (EightTouches found; asked.within && outline.meets({from, to}, found)) {
            const Vector2 way = minus(to, from);
            for (uint32_t i = 0; i < found.m_count; ++i) {
                const Contact& each = found.m_touches[i].m_contact;
                (canonical(dot(xy(each.m_toward), way)) > 0 ? from : to) = xy(each.m_at);
            }
        }
        path.add(from, kWall);
        path.add(to, kWall);
        return true;
    }

    // All of it, or from where it meets the edge of `within` on the one side to where it does on the other, without keeping off that. Its own edge is looked at once only, as far as where it stands.
    Stop begin{{0, 0}, asked.edge}, end{{0, 0}, asked.edge};
    std::optional<Vector2> met;
    if (asked.within) {
        met = outline.nearest_meeting({outline.edge(asked.edge).from, asked.stands_at}, asked.stands_at);
        while (!met && (begin.edge = outline.before(begin.edge)) != asked.edge) {
            const GroundPath::Line line = outline.edge(begin.edge);
            met = outline.nearest_meeting(line, line.to);
        }
    }
    if (!met) {
        for (const Polygon::Corner& each : asked.outline->m_corners) path.add(each.at, kWall);
        if (asked.outline->m_closed) path.close();
        return true;
    }
    begin.at = *met;
    met = outline.nearest_meeting({asked.stands_at, outline.edge(asked.edge).to}, asked.stands_at);
    while (!met && (end.edge = outline.after(end.edge)) != asked.edge) {
        const GroundPath::Line line = outline.edge(end.edge);
        met = outline.nearest_meeting(line, line.from);
    }
    if (met) end.at = *met;                          // where it meets none it ends at 0, 0, as in the original
    if (outline.is_straight(begin, end)) {
        path.add(begin.at, kWall);
        path.add(end.at, kWall);
    } else {
        outline.take_all(begin, end, 0, false, path);
    }
    return true;
}

}  // namespace msr::game
