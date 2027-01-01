#include "game/world/nav_mesh.h"

#include <algorithm>
#include <cmath>

#include "game/collision/plane.h"
#include "game/world/blocks.h"

namespace msr::game {
using plane::canonical;

NavMesh* g_nav_mesh = nullptr;

namespace {
constexpr size_t kHead = 8;
}  // namespace

const NavEdge& NavMesh::edge(uint32_t of, uint32_t number) const {
    static const NavEdge none;                       // 0x00779B90
    const List<NavEdge>& edges = polygon(of).m_edges;
    return number < edges.size() ? edges.begin()[number] : none;
}

NavCorners NavMesh::corners(uint32_t of, uint32_t edge) const {
    const List<uint16_t>& its = polygon(of).m_corners;
    if (edge >= its.size()) return {kNowhere, kNowhere};
    return {its.begin()[edge], its.begin()[edge + 1 < its.size() ? edge + 1 : 0]};
}

// A file may have a polygon without a word about its edges; then it has none.
bool NavMesh::read_polygon(data::FileReader& file, NavPolygon& polygon) const {
    const auto count = file.take<int32_t>();
    for (int32_t i = 0; i < count && file.good(); ++i) {
        const auto corner = uint16_t(file.take<uint32_t>());
        if (corner >= m_corners.size()) return false;
        polygon.m_corners.append(corner);
    }
    if (!file.good() || count >= NavEdge::kNoEdge) return false;
    if (count <= 0) return true;
    const auto told = file.take<int32_t>();
    if (told <= 0) return file.good();
    const auto put = [&](uint8_t number, uint16_t beyond, uint8_t its_edge) {
        const Vector2 from = at(polygon.m_corners[number]), to = at(polygon.m_corners[number + 1 < count ? number + 1 : 0]);
        const Vector2 way = plane::minus(to, from);
        const float length = canonical(std::sqrt(plane::dot(way, way)));
        polygon.m_edges[number] = {number, beyond, its_edge, length, {canonical(way.x / length), canonical(way.y / length)}};   // 0x001B3330
    };
    polygon.m_edges.resize(uint32_t(count));
    for (int32_t i = 0; i < told && file.good(); ++i) {
        const auto number = file.take<uint32_t>(), beyond = file.take<uint32_t>(), its_edge = file.take<uint32_t>();
        if (uint8_t(number) >= count) return false;
        put(uint8_t(number), uint16_t(beyond), uint8_t(its_edge));
    }
    for (int32_t i = 0; i < count; ++i)
        if (polygon.m_edges[uint32_t(i)].m_number == NavEdge::kNoEdge) put(uint8_t(i), NavEdge::kNoPolygon, NavEdge::kNoEdge);
    return file.good();
}

void NavPolygon::set_open(bool open) {
    if (m_open == open) return;
    m_open = open;
    if (m_mesh) m_mesh->tell(m_number);
}

void NavMesh::listen(NavListener& who) {
    if (std::ranges::find(m_told, &who) == m_told.end()) m_told.push_back(&who);
}

void NavMesh::stop_listening(const NavListener& who) { std::erase(m_told, &who); }

void NavMesh::tell(uint16_t number) const {
    for (size_t i = 0; i < m_told.size(); ++i) m_told[i]->polygon_changed(number);
}

// FIX (A): the original reads on past the end of a damaged file, and takes numbers of corners, edges and polygons that there aren't.
bool NavMesh::read(data::Bytes bytes, Blocks* blocks) {
    data::FileReader file(bytes);
    file.skip(kHead);
    const auto corners = file.take<int32_t>();
    for (int32_t i = 0; i < corners && file.good(); ++i) m_corners.append(file.take<Vector2>());
    const auto count = file.take<int32_t>();
    if (!file.good() || count >= int32_t(kNowhere) || (count > 0 && size_t(count) > file.left())) return false;
    if (count > 0) m_polygons.resize(uint32_t(count));   // at once, as blocks keep where theirs is
    for (NavPolygon& polygon : m_polygons) {
        polygon.m_number = static_cast<uint16_t>(&polygon - m_polygons.begin()), polygon.m_mesh = this;
        const auto group = file.take<uint8_t>(), block = file.take<uint8_t>();
        polygon.m_is_narrow = file.flag();
        if (group != 0xFF || block != 0xFF) {
            polygon.m_of_block = true;
            polygon.m_open = false;
            if (Block* const its = blocks ? blocks->find(group, block) : nullptr) its->m_fills = &polygon;   // 0x00191BEC
        }
        if (!read_polygon(file, polygon)) return false;
    }
    for (const NavPolygon& its : m_polygons)
        for (const NavEdge& edge : its.m_edges)
            if (edge.leads_on() && (edge.m_beyond >= m_polygons.size() || edge.m_its_edge >= polygon(edge.m_beyond).m_corners.size())) return false;
    const auto boxes = corners > 0 && count > 0 ? file.take<uint32_t>() : 0;
    for (uint32_t i = 0; i < boxes && file.good(); ++i) {
        const auto next = file.take<uint32_t>();
        m_boxes.append({file.take<Bounds2>(), next});
    }
    const auto routes = file.take<int32_t>();
    for (int32_t i = 0; i < routes && file.good(); ++i) {
        NavRoute route{StringId(file.text())};
        const auto its = file.take<int32_t>();
        for (int32_t k = 0; k < its && file.good(); ++k) route.m_corners.append(uint16_t(file.take<uint32_t>()));
        m_routes.append(route);
    }
    const auto groups = file.good() ? file.take<int32_t>() : 0;
    for (int32_t i = 0; i < groups && file.good(); ++i) {
        NavFloors floors{StringId(file.text())};
        const auto its = file.take<int32_t>();
        for (int32_t k = 0; k < its && file.good(); ++k) {
            const auto from = file.take<Vector2>(), to = file.take<Vector2>();
            for (int number = 0; number < 4; ++number) file.take<int32_t>();
            floors.m_floors.append({from, to});
        }
        m_floors.append(floors);
    }
    return file.good();
}

const NavRoute* NavMesh::route(const StringId& name) const {
    for (uint32_t i = m_routes.size(); i-- > 0;)
        if (m_routes.begin()[i].m_name == name) return &m_routes.begin()[i];
    return nullptr;
}

const NavFloors* NavMesh::floors(const StringId& name) const {
    for (uint32_t i = m_floors.size(); i-- > 0;)
        if (m_floors.begin()[i].m_name == name) return &m_floors.begin()[i];
    return nullptr;
}

// Round the corner at the wall's end: from polygon to polygon until an edge leads nowhere.
// FIX (A): in a damaged file no edge there may be a wall, and the original goes round forever; here there is none after it then.
NavPlace NavMesh::wall_after(NavPlace wall) const {
    if (wall.polygon == kNowhere || wall.edge == NavEdge::kNoEdge) return {};
    for (uint32_t i = 0; i <= m_polygons.size(); ++i) {
        wall.edge = uint8_t(wall.edge + 1 == int(polygon(wall.polygon).m_corners.size()) ? 0 : wall.edge + 1);
        const NavEdge& next = edge(wall.polygon, wall.edge);
        if (!leads_on(next, false)) return wall;
        wall = {next.m_beyond, next.m_its_edge};
    }
    return {};
}

// FIX (A): as wall_after.
NavPlace NavMesh::wall_before(NavPlace wall) const {
    if (wall.polygon == kNowhere || wall.edge == NavEdge::kNoEdge) return {};
    for (uint32_t i = 0; i <= m_polygons.size(); ++i) {
        wall.edge = uint8_t((wall.edge == 0 ? polygon(wall.polygon).m_corners.size() : wall.edge) - 1);
        const NavEdge& next = edge(wall.polygon, wall.edge);
        if (!leads_on(next, false)) return wall;
        wall = {next.m_beyond, next.m_its_edge};
    }
    return {};
}

// How often a line to one side crosses its edges.
bool NavMesh::holds(uint32_t number, const Vector2& point) const {
    if (number >= m_polygons.size() || polygon(number).m_corners.size() < 3) return false;
    bool inside = false;
    for (uint32_t i = 0; i < polygon(number).m_corners.size(); ++i) {
        const NavCorners edge = corners(number, i);
        const Vector2 &from = at(edge.from), &to = at(edge.to);
        if (!(to.y <= point.y && point.y < from.y) && !(from.y <= point.y && point.y < to.y)) continue;
        const float across = canonical(canonical(from.x - to.x) * canonical(point.y - to.y));
        if (canonical(across / canonical(from.y - to.y)) > canonical(point.x - to.x)) inside = !inside;
    }
    return inside;
}

uint16_t NavMesh::polygon_at(const Vector2& point, bool through_blocks) const {
    uint16_t found = kNowhere;
    if (m_boxes.empty()) {
        for (uint32_t i = 0; i < m_polygons.size() && found == kNowhere; ++i)
            if (holds(i, point)) found = uint16_t(i);
    } else {
        visit(m_boxes, {point, point}, [&](uint32_t number) {
            if (!holds(uint16_t(number), point)) return true;
            found = uint16_t(number);
            return false;
        });
    }
    return found != kNowhere && (through_blocks || polygon(found).m_open) ? found : kNowhere;
}

}  // namespace msr::game
