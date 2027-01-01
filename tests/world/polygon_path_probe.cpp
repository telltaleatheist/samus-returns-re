// A creature's path along the outline that it stands on, on the requests of tests/world/polygon_path.py, which has the original's side. stdin: hex of a level's colliders and of those of the spawn point's edge, and
// then a command to a line until an empty one; stdout: a line for each.
#include <bit>
#include <cstdio>
#include <iostream>
#include <sstream>
#include <string>
#include <vector>

#include "crt/arm_float.h"
#include "game/collision/collider.h"
#include "game/collision/shape.h"
#include "game/collision/space.h"
#include "game/world/polygon_path.h"

using namespace msr;
using namespace msr::game;

namespace {

std::vector<ColliderRow> colliders_of(const std::string& hex) {
    std::vector<uint8_t> bytes;
    for (size_t i = 0; i + 1 < hex.size(); i += 2) bytes.push_back(static_cast<uint8_t>(std::stoul(hex.substr(i, 2), nullptr, 16)));
    std::vector<ColliderRow> rows;
    if (!read_colliders(bytes, true, rows)) std::printf("damaged\n");
    return rows;
}

void answer(const PolygonsShape& level, Space& edge, std::istream& given) {
    const auto number = [&given] { uint32_t its = 0; given >> std::hex >> its; return std::bit_cast<float>(its); };
    uint32_t on = 0, within = 0;
    given >> std::hex >> on >> within;
    PolygonAsked asked;
    asked.outline = polygon_of(level, on), asked.edge = on & 0xFFFF;
    asked.stands_at.x = number(), asked.stands_at.y = number();
    asked.half_side = number(), asked.most_after = number(), asked.most_before = number();
    asked.within = within ? &edge : nullptr;
    GroundPath path;
    std::printf("%d", follow_polygon(asked, path));
    std::printf(" closed %d", path.m_closed);
    for (const GroundPath::Point& each : path.m_points) std::printf(" | %08x %08x %d", std::bit_cast<uint32_t>(each.at.x), std::bit_cast<uint32_t>(each.at.y), int(each.of));
    std::printf(" long");
    for (const float each : path.m_lengths) std::printf(" %08x", std::bit_cast<uint32_t>(each));
    std::printf("\n");
}

}  // namespace

int main() {
    crt::set_game_float_mode();
    std::string walls, edges, line;
    while (std::getline(std::cin, walls) && std::getline(std::cin, edges)) {
        std::vector<ColliderRow> level = colliders_of(walls), rows = colliders_of(edges);
        Space edge(StringId("edge"));
        for (const ColliderRow& each : rows) edge.add(*each.m_collider);
        edge.sort();
        while (std::getline(std::cin, line) && !line.empty()) {
            std::istringstream given(line);
            answer(static_cast<const PolygonsShape&>(*level.front().m_collider->m_shape), edge, given);
        }
        std::fflush(stdout);
    }
}
