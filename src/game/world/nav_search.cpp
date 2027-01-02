#include "game/world/nav_search.h"

#include <algorithm>
#include <cmath>
#include <deque>

#include "crt/arm_float.h"
#include "game/collision/plane.h"

namespace msr::game {

using crt::canonical;
using plane::minus;
using plane::plus;
using plane::times;

namespace {
constexpr size_t kMost = 150;                        // polygons looked at, and those waiting
constexpr float kHardly = 0.001f;

float length(const Vector2& way) { return canonical(std::sqrt(plane::dot(way, way))); }
Vector2 to_the_left(const Vector2& way) { return {-canonical(way.y), way.x}; }   // @ 0x0020FC48
bool near(const Vector2& a, const Vector2& b) { return plane::near(a.x, b.x, kHardly) && plane::near(a.y, b.y, kHardly); }

// A polygon that the search came into, by which of its edges, and where on that.
struct Step {                                        // 0x18 bytes. @ 0x0053BB14
    uint16_t polygon = NavMesh::kNowhere;            // +0x00
    uint8_t edge = NavEdge::kNoEdge;                 // +0x02
    Vector2 at{0, 0};                                // +0x04
    float gone = 0;                                  // +0x0C, from the beginning
    float to_go = 0;                                 // +0x10, straight
    const Step* before = nullptr;                    // +0x14
};

// Those waiting, the shortest way first. A heap as the original's library keeps it: which of two alike comes first goes by that.
class Waiting {
 public:
    std::vector<Step*> all;

    void add(Step* step) {
        all.push_back(step);
        rise(all.size() - 1, 0, step);
    }
    void drop_first() {
        Step* const last = all.back();
        all.pop_back();
        if (!all.empty()) sink(0, last);
    }
    void sort() {
        for (size_t i = all.size() / 2; i-- > 0;) sink(i, all[i]);
    }

 private:
    static bool longer(const Step* a, const Step* b) { return a->gone + a->to_go > b->gone + b->to_go; }   // @ 0x006B9194

    void rise(size_t at, size_t top, Step* step) {
        while (at > top && longer(all[(at - 1) / 2], step)) {
            all[at] = all[(at - 1) / 2];
            at = (at - 1) / 2;
        }
        all[at] = step;
    }
    void sink(size_t at, Step* step) {
        const size_t top = at;
        size_t below = 2 * at + 2;
        for (; below < all.size(); below = 2 * at + 2) {
            if (longer(all[below], all[below - 1])) --below;
            all[at] = all[below];
            at = below;
        }
        if (below == all.size()) all[at] = all[below - 1], at = below - 1;
        rise(at, top, step);
    }
};

// One of the edges that a way goes through, as far as it may go to either side there, and the corner that it turns at.
struct Gate {                                        // 0x20 bytes. @ 0x006B83CC
    Vector2 left, right;                             // +0x04, +0x0C
    Vector2 corner{0, 0};                            // +0x14
    bool turns = false;                              // +0x1C
    bool is_narrow = false;                          // +0x1D, the polygon beyond is
    uint16_t polygon = NavMesh::kNowhere;            // +0x00, that one; none where the way begins and ends
};

class Search {                                       // 0x1304 bytes, at *0x0076F238. @ 0x00181D80
 public:
    Search(const NavMesh& mesh, float radius, const Vector2& from, const Vector2& to, bool through)
        : m_mesh(mesh), m_radius(crt::le_or_nan(radius, 0.0f) ? 0.0f : radius), m_from(from), m_to(to), m_through(through),
          m_begins(mesh.polygon_at(from, through)) {
        const Vector2 way = minus(to, from);
        m_far = length(way);
        m_along = {canonical(way.x / m_far), canonical(way.y / m_far)};
    }
    bool run();                                      // @ 0x006B8408
    bool begins_nowhere() const { return m_begins == NavMesh::kNowhere; }
    std::vector<Vector2> way(std::vector<bool>& narrow, std::vector<uint16_t>& polygons) const;   // @ 0x006BF6F0

 private:
    bool is_closed(uint16_t polygon) const { return !m_through && !m_mesh.polygon(polygon).m_open; }
    Vector2 place_on(const NavEdge& edge) const;     // @ 0x006BF550
    bool is_wide_enough(const Step& step, const NavEdge& edge) const;                 // @ 0x005DB598
    bool ends_at_wall(uint16_t polygon, uint8_t edge, bool after) const;              // @ 0x005DB674
    uint8_t beside(uint16_t polygon, uint8_t edge, bool after) const;
    Vector2 off_corner(const NavEdge& wall, const NavEdge& other) const;              // in 0x006BF6F0
    void add_gates(const Step& step, const Step* after, std::vector<Gate>& gates) const;   // in 0x006BF6F0

    const NavMesh& m_mesh;                           // +0x04
    Waiting m_waiting;                               // +0x08
    std::vector<const Step*> m_done;                 // +0x264
    std::deque<Step> m_steps;                        // +0x4C0
    float m_radius;                                  // +0x12D8
    Vector2 m_from, m_to;                            // +0x12E0, +0x12EC
    bool m_through;                                  // +0x12DC
    uint16_t m_begins;                               // +0x12E8
    float m_far;                                     // +0x12F8
    Vector2 m_along;                                 // +0x12FC
};

// Where on that edge, seen from the polygon beyond, the way is nearest to the line from the beginning to the end.
Vector2 Search::place_on(const NavEdge& entered) const {
    const NavEdge& edge = m_mesh.edge(entered.m_beyond, entered.m_its_edge);
    if (!m_mesh.leads_on(edge, m_through)) return {0, 0};
    const NavCorners ends = m_mesh.corners(entered.m_beyond, entered.m_its_edge);
    const Vector2& first = m_mesh.at(ends.from);
    const Vector2 middle = plus(first, times(minus(m_mesh.at(ends.to), first), 0.5f)), of_way = plus(m_from, times(minus(m_to, m_from), 0.5f));
    const Vector2 between = minus(middle, of_way);
    // Two lines' nearest points, each by its middle and half its length. @ 0x005388C0
    const float half = canonical(m_far * 0.5f - m_radius), its_half = canonical(edge.m_length * 0.5f - m_radius);
    const float same = plane::dot(m_along, edge.m_along), on_way = plane::dot(m_along, between), on_edge = plane::dot(edge.m_along, between);
    const float apart = 1.0f - same * same;
    float at = 0;
    if (apart != 0) {
        at = canonical((on_way - on_edge * same) / apart);
        if (-half > at)
            at = -half;
        else if (at > half)
            at = half;
    }
    float its = canonical(at * same - on_edge);
    if (its < -its_half)
        its = -its_half;
    else if (its > its_half)
        its = its_half;
    return plus(middle, times(edge.m_along, its));
}

uint8_t Search::beside(uint16_t polygon, uint8_t edge, bool after) const {
    const auto count = uint8_t(m_mesh.polygon(polygon).m_corners.size());
    if (after) return edge == count - 1 ? 0 : uint8_t(edge + 1);
    return uint8_t((edge == 0 ? count : edge) - 1);
}

// Whether there is a wall at that end of it: around the corner, from polygon to polygon, one doesn't come to the one beyond.
bool Search::ends_at_wall(uint16_t polygon, uint8_t number, bool after) const {
    if (polygon >= m_mesh.m_polygons.size() || number >= m_mesh.polygon(polygon).m_corners.size()) return true;
    const NavEdge& edge = m_mesh.edge(polygon, number);
    if (!m_mesh.leads_on(edge, true)) return true;
    const NavEdge* next = &m_mesh.edge(polygon, beside(polygon, number, after));
    if (!m_mesh.leads_on(*next, m_through)) return true;
    if (plane::near(plane::dot(next->m_along, edge.m_along), 1.0f, kHardly)) return false;   // straight on
    while (edge.m_beyond != next->m_beyond) {
        const uint16_t there = next->m_beyond;
        next = &m_mesh.edge(there, beside(there, next->m_its_edge, after));
        if (!m_mesh.leads_on(*next, m_through)) return true;
    }
    return false;
}

bool Search::is_wide_enough(const Step& step, const NavEdge& edge) const {
    if (!m_mesh.leads_on(edge, true)) return false;
    return edge.m_length >= m_radius * 2.0f || !ends_at_wall(step.polygon, edge.m_number, false) || !ends_at_wall(step.polygon, edge.m_number, true);
}

bool Search::run() {
    const uint16_t begins = m_begins, ends = m_mesh.polygon_at(m_to, m_through);
    if (begins == NavMesh::kNowhere || is_closed(begins) || ends == NavMesh::kNowhere || is_closed(ends)) return false;
    if (begins == ends) return true;
    const Step& first = m_steps.emplace_back(Step{begins, NavEdge::kNoEdge, m_from, 0, length(minus(m_to, m_from)), nullptr});
    m_done.push_back(&first);
    const auto count_of = [&](uint16_t polygon) { return uint8_t(m_mesh.polygon(polygon).m_corners.size()); };
    // Out of the first polygon it goes through any edge, however narrow.
    for (uint8_t i = 0; i < count_of(begins); ++i) {
        const NavEdge& edge = m_mesh.edge(begins, i);
        if (!m_mesh.leads_on(edge, m_through)) continue;
        const Vector2 at = place_on(edge);
        m_waiting.add(&m_steps.emplace_back(Step{edge.m_beyond, edge.m_its_edge, at, length(minus(at, m_from)), length(minus(m_to, at)), &first}));
    }
    while (!m_waiting.all.empty()) {
        const Step& step = *m_waiting.all[0];
        if (step.polygon == ends) return true;
        m_waiting.drop_first();
        if (m_done.size() == kMost) return false;
        m_done.push_back(&step);
        for (uint8_t i = 0; i < count_of(step.polygon); ++i) {
            const NavEdge& edge = m_mesh.edge(step.polygon, i);
            if (!m_mesh.leads_on(edge, m_through) || !is_wide_enough(step, edge)) continue;
            bool is_done = false;
            for (const Step* const each : m_done) is_done |= each->polygon == edge.m_beyond;
            if (is_done) continue;
            const Vector2 at = place_on(edge);
            const Step its{edge.m_beyond, edge.m_its_edge, at, canonical(length(minus(at, step.at)) + step.gone), length(minus(m_to, at)), &step};
            Step* waits = nullptr;
            for (Step* const each : m_waiting.all)
                if (each->polygon == edge.m_beyond) {
                    waits = each;
                    break;
                }
            if (waits && its.gone + its.to_go < waits->gone + waits->to_go) {
                *waits = its;
                m_waiting.sort();
                continue;
            }
            // A longer way to one that waits already waits beside it.
            if (m_steps.size() == kMost || m_waiting.all.size() == kMost) return false;
            m_waiting.add(&m_steps.emplace_back(its));
        }
    }
    return false;
}

// How far to go off a corner between two walls: the radius away from both.
Vector2 Search::off_corner(const NavEdge& wall, const NavEdge& other) const {
    const Vector2 by = plus(times(to_the_left(other.m_along), m_radius), times(to_the_left(wall.m_along), m_radius));
    const auto within = [&](float x) { return x <= -m_radius ? -m_radius : crt::lt_or_nan(x, m_radius) ? x : m_radius; };
    return {within(by.x), within(by.y)};
}

// The edge that this step came in by, as one gate; or two, where the way goes past a corner that it keeps off. `after` is the step that follows it.
void Search::add_gates(const Step& step, const Step* after, std::vector<Gate>& gates) const {
    const Step& before = *step.before;
    const NavEdge& edge = m_mesh.edge(step.polygon, step.edge);
    const uint16_t there = edge.m_beyond;
    const NavCorners ends = m_mesh.corners(there, edge.m_its_edge);
    Vector2 left = m_mesh.at(ends.from), right = m_mesh.at(ends.to);
    const bool left_wall = ends_at_wall(step.polygon, step.edge, true), right_wall = ends_at_wall(step.polygon, step.edge, false);
    const auto wall = [&](uint16_t polygon, uint8_t number, bool next) -> const NavEdge& { return m_mesh.edge(polygon, beside(polygon, number, next)); };
    Vector2 off_left{0, 0}, off_right{0, 0};
    if (left_wall) off_left = off_corner(wall(step.polygon, step.edge, true), wall(there, edge.m_its_edge, false));
    if (right_wall) off_right = off_corner(wall(step.polygon, step.edge, false), wall(there, edge.m_its_edge, true));
    const Vector2 far_left = plus(left, off_left), far_right = plus(right, off_right), along = times(edge.m_along, m_radius);
    if (left_wall) left = minus(left, along);
    if (right_wall) right = plus(right, along);

    const Vector2 inward = to_the_left(edge.m_along);
    const bool left_in = plane::dot(inward, off_left) >= 0, right_in = plane::dot(inward, off_right) >= 0;
    bool takes_left = true, takes_right = true;
    if (!(left_in && right_in) && before.edge != NavEdge::kNoEdge) {
        const Vector2 its = to_the_left(m_mesh.edge(before.polygon, before.edge).m_along);
        if (!left_in) takes_left = plane::dot(its, off_left) >= 0;
        if (!right_in) takes_right = plane::dot(its, off_right) >= 0;
    }
    if ((left_in || right_in) && after) {
        const Vector2 its = to_the_left(m_mesh.edge(after->polygon, after->edge).m_along);
        if (left_in) takes_left = plane::dot(its, off_left) <= 0;
        if (right_in) takes_right = plane::dot(its, off_right) <= 0;
    }
    const bool is_narrow = m_mesh.polygon(there).m_is_narrow;
    const Gate usual{left, right, {0, 0}, false, is_narrow, there};
    Gate one = usual, other = usual;                 // from the end back
    if (takes_left) (left_in ? one : other).left = far_left;
    if (takes_right) (right_in ? one : other).right = far_right;
    if (near(one.left, other.left) && near(one.right, other.right)) {
        gates.push_back(one);
        return;
    }
    const bool is_last = !after, is_first = !before.before;
    if (!is_last)
        gates.push_back(one);
    else if (!(left_in && right_in))
        gates.push_back(usual);
    if (!is_first)
        gates.push_back(other);
    else if ((left_in || right_in) && !(is_last && !(left_in && right_in)))
        gates.push_back(usual);
}

// A string through the gates, pulled tight: which of them it turns at. @ 0x006BEFB0
void pull(std::vector<Gate>& gates) {
    Vector2 from = gates[0].left, left = gates[0].left, right = gates[0].right;
    size_t left_at = 0, right_at = 0;
    const auto side = [&](const Vector2& a, const Vector2& b) {
        const Vector2 its = minus(a, from), other = minus(b, from);
        return its.x * other.y - other.x * its.y;
    };
    gates[0].turns = true;
    gates[0].corner = from;
    for (size_t i = 1; i < gates.size(); ++i) {
        const Vector2 next_left = gates[i].left, next_right = gates[i].right;
        if (!crt::lt_or_nan(0.0f, side(next_right, right))) {
            if (!near(from, right) && !(side(next_right, left) > 0)) {
                gates[left_at].turns = true;
                gates[left_at].corner = from = right = left;
                i = right_at = left_at;
                continue;
            }
            right = next_right;
            right_at = i;
        }
        if (!crt::lt_or_nan(side(next_left, left), 0.0f)) {
            if (!near(from, left) && !(side(next_left, right) < 0)) {
                gates[right_at].turns = true;
                gates[right_at].corner = from = left = right;
                i = left_at = right_at;
                continue;
            }
            left = next_left;
            left_at = i;
        }
    }
    gates.back().corner = gates.back().left;
    gates.back().turns = true;
}

// FIX (A): of more than 150 gates or places, or 128 polygons, the original writes past its room for them.
std::vector<Vector2> Search::way(std::vector<bool>& narrow, std::vector<uint16_t>& polygons) const {
    if (m_waiting.all.empty()) {
        narrow.assign(2, false);
        return {m_from, m_to};
    }
    std::vector<Gate> gates{{m_to, m_to}};
    const Step* after = nullptr;
    for (const Step* step = m_waiting.all[0]; step->before; step = step->before) {
        add_gates(*step, after, gates);
        after = step;
    }
    gates.push_back({m_from, m_from});
    pull(gates);
    std::vector<Vector2> places;
    for (size_t i = gates.size(); i-- > 0;) {
        if (gates[i].polygon != NavMesh::kNowhere) polygons.push_back(gates[i].polygon);
        if (!gates[i].turns) continue;               // a narrow polygon that the way only passes: the original marks a copy of the place before, which it throws away (0x006C04B8)
        places.push_back(gates[i].corner);
        narrow.push_back(gates[i].is_narrow);
    }
    return places;
}

std::vector<Vector2> search_way(const NavMesh& mesh, float radius, const Vector2& from, const Vector2& to, bool through_blocks, std::vector<bool>& narrow, std::vector<uint16_t>& polygons) {
    Search search(mesh, radius, from, to, through_blocks);
    if (search.run()) return search.way(narrow, polygons);
    if (!search.begins_nowhere()) return {};
    narrow.assign(2, false);
    return {from, to};
}
}  // namespace

std::vector<Vector2> find_way(const NavMesh& mesh, float radius, const Vector2& from, const Vector2& to, bool through_blocks, std::vector<bool>* narrow) {
    std::vector<bool> marks;
    std::vector<uint16_t> polygons;
    if (!narrow) narrow = &marks;
    narrow->clear();
    return search_way(mesh, radius, from, to, through_blocks, *narrow, polygons);
}

bool find_way(NavMesh& mesh, float radius, const Vector2& from, const Vector2& to, bool through_blocks, FoundWay& out) {
    std::vector<bool> narrow;
    std::vector<uint16_t> polygons;
    const std::vector<Vector2> found = search_way(mesh, radius, from, to, through_blocks, narrow, polygons);
    if (found.empty()) return false;
    out.lines.assign(1, {});
    for (const Vector2& each : found) out.lines[0].push_back(plane::flat(each));
    out.narrow = std::move(narrow);
    out.polygons = std::move(polygons);
    out.is_good = true;
    out.listen_to(&mesh);
    return true;
}

// A level's polygons go after its creatures; one that isn't the level's now tells nobody any more.
void FoundWay::listen_to(NavMesh* mesh) {
    if (m_mesh && m_mesh == g_nav_mesh) m_mesh->stop_listening(*this);
    m_mesh = mesh;
    if (mesh) mesh->listen(*this);
}

void FoundWay::polygon_changed(uint16_t number) {
    if (!m_mesh->polygon(number).m_open && std::ranges::find(polygons, number) != polygons.end()) is_good = false;
}

}  // namespace msr::game
