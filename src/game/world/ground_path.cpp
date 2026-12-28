#include "game/world/ground_path.h"

#include <cmath>
#include <limits>
#include <vector>

#include "crt/arm_float.h"
#include "game/collision/contact.h"
#include "game/collision/line_tests.h"
#include "game/collision/plane.h"

namespace msr::game {
namespace {
using plane::canonical, plane::dot, plane::minus, plane::over_length, plane::plus, plane::times, plane::xy;

constexpr float kReach = 10.0f;                      // of the line through the ground, to each side
constexpr float kSame = 0.1f, kNear = 0.001f, kFarthest = std::numeric_limits<float>::max();
constexpr uint32_t kMostPolygons = 128;              // that a path may go by
constexpr uint32_t kMostTried = 1024;                // ours alone, for damaged files

using Side = GroundPath::Line;

// How far a place is from a line, squared, and where on the line it is nearest. @ 0x005CDC24, 0x00522B90, 0x0053B5E0
float square_to_line(const GroundPath::Line& line, const Vector2& place, Vector2& at) {
    const auto square_to = [&place](const Vector2& to) { const Vector2 way = minus(place, to); return dot(way, way); };
    const Vector2 along = minus(line.to, line.from);
    const float square = dot(along, along);
    // How far along the line it is, times the line's length; the original's order of the sums, which a rounding shows.
    const float gone = canonical(canonical(along.y * line.from.y) + canonical(-dot(place, along) + along.x * line.from.x));
    const bool before = square == 0.0f || -gone <= 0, behind = !before && -gone > square;
    at = before ? line.from : line.to;
    if (before || behind) return square_to(at);
    const float by = canonical(1.0f / square);
    at = plus(line.from, times(times(along, -gone), by));
    return square_to(at);
}

// An edge's ends; nothing for one that isn't there. @ 0x005CE318
bool side_of(const NavMesh& mesh, const NavPlace& wall, Side& side) {
    if (wall.edge == NavEdge::kNoEdge || wall.edge >= mesh.polygon(wall.polygon).m_corners.size()) return false;
    const NavCorners its = mesh.corners(wall.polygon, wall.edge);
    side = {mesh.at(its.from), mesh.at(its.to)};
    return true;
}

bool is_near(const Vector2& a, const Vector2& b) {   // @ 0x00522ED0
    return plane::near(a.x, b.x, kNear) && plane::near(a.y, b.y, kNear);
}

// The wall that a line goes into, from this polygon on through the open ones. It tries all edges of each, so a wall found later counts. @ 0x005AB07C
// FIX (A): in a damaged file a line may go round forever; the original's stack runs over, here it ends after kMostTried polygons.
bool wall_ahead(const NavMesh& mesh, const Line& line, uint16_t polygon, NavPlace& wall, Contact& contact, uint32_t& tried) {
    bool found = false;
    if (polygon == NavMesh::kNowhere || tried++ >= kMostTried) return found;
    for (uint32_t i = 0; i < mesh.polygon(polygon).m_corners.size(); ++i) {
        const NavCorners its = mesh.corners(polygon, i);
        if (!line_meets_segment(line, mesh.at(its.from), mesh.at(its.to), contact)) continue;
        const NavEdge& edge = mesh.edge(polygon, i);
        if (mesh.leads_on(edge, false)) {
            found = wall_ahead(mesh, line, edge.m_beyond, wall, contact, tried);
        } else {
            wall = {polygon, uint8_t(i)};
            found = true;
        }
    }
    return found;
}

GroundPath::Of made_of(const NavMesh& mesh, const NavPlace& wall) {
    const uint16_t beyond = mesh.edge(wall.polygon, wall.edge).m_beyond;
    const bool block = mesh.polygon(wall.polygon).m_of_block || (beyond != NavEdge::kNoPolygon && mesh.polygon(beyond).m_of_block);
    return block ? GroundPath::Of::kBlock : GroundPath::Of::kWall;
}

// One way along the walls, from one of them on.
struct Walk {
    const NavMesh& mesh;
    const GroundAsked& asked;
    std::vector<uint16_t>& passed;
    bool onward;                                     // by wall_after, or by wall_before

    // Away from the end of that wall again, by its radius if the wall is that long.
    void step_back(const NavPlace& wall, Vector2& at) const {
        if (!(asked.radius > 0)) return;
        Side side;
        side_of(mesh, wall, side);
        const Vector2 back = onward ? minus(side.from, side.to) : minus(side.to, side.from);
        const float length = canonical(std::sqrt(dot(back, back)));
        if (crt::lt_or_nan(length, asked.radius)) return;
        at = plus(at, times({canonical(back.x / length), canonical(back.y / length)}, asked.radius));
    }

    bool pass(uint16_t polygon) const {
        if (passed.size() >= kMostPolygons) return false;
        passed.push_back(polygon);
        return true;
    }

    // `at` is where it ends, `last` the wall there. @ 0x005AAA88
    PathEnd go(float most, const NavPlace& first, const Vector2& from, Vector2& at, NavPlace& last) const {
        float left = asked.radius > 0 ? canonical(most - asked.radius) : most;
        NavPlace here = first, before = first;
        Vector2 now = from;
        for (bool at_first = true;; at_first = false) {
            if (!(most < 0) && !(left > 0)) return PathEnd::kNone;
            if (!pass(here.polygon)) return PathEnd::kNone;
            const uint16_t beyond = mesh.edge(here.polygon, here.edge).m_beyond;
            if (beyond != NavEdge::kNoPolygon && !pass(beyond)) return PathEnd::kNone;
            Side side;
            side_of(mesh, here, side);
            if (asked.least_up > plane::left_of(minus(side.to, side.from)).y) {
                step_back(before, at);
                return PathEnd::kSteep;
            }
            const NavPlace next = onward ? mesh.wall_after(here) : mesh.wall_before(here);
            if (next.polygon == NavEdge::kNoPolygon || next.edge == NavEdge::kNoEdge) return PathEnd::kNone;
            if (asked.route && !asked.route->m_corners.empty()) {
                const NavCorners its = mesh.corners(next.polygon, next.edge);
                const uint16_t corner = onward ? its.from : its.to;
                bool in_route = false;
                for (const uint16_t each : asked.route->m_corners) in_route = in_route || each == corner;
                if (!in_route) {
                    step_back(before, at);
                    return at_first ? PathEnd::kRouteAtOnce : PathEnd::kRoute;
                }
            }
            const bool all_round = !at_first && here == first;
            const Vector2 end = all_round ? from : onward ? side.to : side.from;
            float length = 0;
            if (most >= 0) {
                const Vector2 way = minus(now, end);
                length = canonical(std::sqrt(dot(way, way)));
                if (left <= length) {
                    const Vector2 along = onward ? minus(side.to, side.from) : minus(side.from, side.to);
                    const float whole = canonical(std::sqrt(dot(along, along)));
                    at = plus(now, times({canonical(along.x / whole), canonical(along.y / whole)}, left));
                    last = here;
                    return PathEnd::kLength;
                }
            }
            at = end;
            if (most >= 0) left = canonical(left - length);
            last = here;
            if (all_round) return PathEnd::kAllRound;
            now = end;
            before = here;
            here = next;
        }
    }
};

}  // namespace

// FIX (A): of a line that isn't there the original reads what lies beside the list.
GroundPath::Line GroundPath::line(uint32_t number) const {
    if (number >= m_points.size()) return {};
    return {m_points.begin()[number].at, m_points.begin()[number + 1 == m_points.size() ? 0 : number + 1].at};
}

bool GroundPath::height_at(float x, float& height) const {
    const uint32_t count = lines();
    if (!count) return false;
    const Line first = line(0), last = line(count - 1);
    if (!(first.from.x < x)) return height = first.from.y, true;
    if (!(x < last.to.x)) return height = last.to.y, true;
    for (uint32_t i = 0; i < count; ++i) {
        const Line each = line(i);
        if (!(each.from.x <= x && x <= each.to.x)) continue;
        const float share = canonical(canonical(x - each.from.x) / canonical(each.to.x - each.from.x));
        return height = canonical(each.from.y + canonical(canonical(each.to.y - each.from.y) * share)), true;
    }
    return false;
}

uint32_t GroundPath::next(uint32_t number, bool onward) const {
    if (onward) return number == lines() - 1 ? 0 : number + 1;
    return (number == 0 ? lines() : number) - 1;
}

int32_t GroundPath::nearest(const Vector2& to, float* share, Vector2* at, OnLine* other) const {
    int32_t found = -1;
    *share = 0;
    if (other) *other = {};
    float best = kFarthest;
    for (uint32_t i = 0; i < lines(); ++i) {
        const Line its = line(i);
        Vector2 there;
        const float far = canonical(std::sqrt(square_to_line(its, to, there)));
        const auto share_of = [&] {
            const Vector2 whole = minus(its.to, its.from), part = minus(there, its.from);
            const float length = canonical(std::sqrt(dot(whole, whole)));   // 0x005CDBFC
            return plane::whole(length) <= 0x34000000 ? 0.0f : canonical(std::sqrt(dot(part, part)) / length);
        };
        if (other && !(best < canonical(far - kSame)) && !(canonical(far + kSame) < best)) {
            *other = {int32_t(i), share_of()};
            continue;
        }
        if (!(far < best)) continue;
        best = far, found = int32_t(i), *at = there, *share = share_of();
        if (other) *other = {};
    }
    return found;
}

// FIX (A): the greatest number too for a line that isn't there, where the original goes round forever.
float GroundPath::along(const OnLine& from, const Vector2& from_at, const OnLine& to, const Vector2& to_at, bool onward) const {
    const auto straight = [](const Vector2& a, const Vector2& b) { const Vector2 way = minus(b, a); return canonical(std::sqrt(dot(way, way))); };
    if (from.line < 0 || to.line < 0 || uint32_t(from.line) >= lines() || uint32_t(to.line) >= lines()) return kFarthest;
    if (from.line == to.line) {
        if (!(to.share < canonical(from.share - kNear)) && !(canonical(from.share + kNear) < to.share)) return 0;
        if (!m_closed) return (onward ? to.share < from.share : from.share < to.share) ? kFarthest : straight(from_at, to_at);
        const Line its = line(uint32_t(from.line));
        const Vector2 way = onward ? minus(to_at, from_at) : minus(from_at, to_at);
        if (0 < dot(minus(its.to, its.from), way)) return straight(from_at, to_at);
        float all = 0;
        for (uint32_t i = 0; i < lines(); ++i) all = canonical(length(i) + all);
        return all;
    }
    if (!m_closed && (onward ? to.line < from.line : from.line < to.line)) return kFarthest;
    const auto corner = [&](uint32_t number) { const Line its = line(number); return onward ? its.from : its.to; };
    const uint32_t last = uint32_t(to.line);
    uint32_t now = next(uint32_t(from.line), onward);
    float gone = straight(from_at, corner(now));
    for (; now != last; now = next(now, onward)) gone = canonical(length(now) + gone);
    return canonical(straight(corner(last), to_at) + gone);
}

float GroundPath::distance(uint32_t number, const Vector2& from, Vector2* at) const {
    Vector2 there;
    const float far = canonical(std::sqrt(square_to_line(line(number), from, there)));
    if (at) *at = there;
    return far;
}

void GroundPath::clear() {
    m_points.clear();
    m_closed = false;
    m_lengths.clear();
    m_polygons.clear();
}

void GroundPath::add(const Vector2& at, Of of) {
    m_points.append({at, of});
    const uint32_t lines = m_points.size() - (m_closed ? 0 : 1);
    if (lines == 0) return;
    const Vector2 along = minus(m_points[lines < m_points.size() ? lines : 0].at, m_points[lines - 1].at);
    m_lengths.append(canonical(std::sqrt(dot(along, along))));   // 0x005CDBFC
}

// FIX (A): without a point the original reads what lies before the list; here it stays without a line.
void GroundPath::close() {
    m_closed = true;
    if (m_points.empty()) return;
    const uint32_t last = m_points.size() - 1;
    const Vector2 along = minus(m_points[0].at, m_points[last].at);
    m_lengths[last] = canonical(std::sqrt(dot(along, along)));
}

bool find_ground_path(const NavMesh& mesh, const GroundAsked& asked, GroundPath& path, PathEnd& after, PathEnd& before) {
    after = before = PathEnd::kNone;
    const Vector2 there = asked.stands_at;
    Vector2 middle = asked.middle;
    if (std::fabs(there.x - middle.x) < kSame && std::fabs(there.y - middle.y) < kSame) middle = plus(middle, times(asked.up, kReach));
    const Vector2 down = times(over_length(minus(there, middle)), kReach);
    Line line{minus(there, down), plus(there, down), {}};
    line.along = minus(line.to, line.from);
    NavPlace wall;
    Contact contact;
    uint32_t tried = 0;
    if (!wall_ahead(mesh, line, mesh.polygon_at(line.from, false), wall, contact, tried)) return false;

    const Vector2 from = xy(contact.m_at);
    std::vector<uint16_t> passed;
    Vector2 end = there, begin = there;
    NavPlace last = wall, first = wall;
    after = Walk{mesh, asked, passed, true}.go(asked.most_after, wall, from, end, last);
    const auto add = [&](const Vector2& at, const NavPlace& of) { path.add(at, made_of(mesh, of)); };
    Vector2 added = begin;
    // Where each wall begins, from the one after `at` to the last, but for those hardly away from the one before.
    // FIX (A): in a damaged file the last may not come, and the original goes on forever; here it ends after kMostTried walls.
    const auto add_corners = [&](NavPlace at, bool any) {
        for (uint32_t i = 0; i < kMostTried; ++i) {
            at = mesh.wall_after(at);
            Side side;
            if (at.polygon != NavMesh::kNowhere && side_of(mesh, at, side) && !(any && is_near(added, side.from))) {
                add(side.from, at);
                added = side.from, any = true;
            }
            if (at == last) return;
        }
    };
    if (after == PathEnd::kAllRound) {
        add_corners(last, false);
        path.close();
    } else {
        before = Walk{mesh, asked, passed, false}.go(asked.most_before, wall, from, begin, first);
        if (after == PathEnd::kNone || before == PathEnd::kNone) {
            path.add(there, GroundPath::Of::kWall);
            path.add(there, GroundPath::Of::kWall);
            return true;
        }
        add(begin, first);
        added = begin;
        if (last != first) add_corners(first, true);
        if (last == first || !is_near(added, end)) add(end, last);
    }
    for (const uint16_t each : passed) path.m_polygons.append(each);
    return true;
}

}  // namespace msr::game
