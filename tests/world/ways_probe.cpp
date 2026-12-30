// Our polygons that creatures can go through as tests/world/nav_ways.py asks: a file with blocks, one with polygons and a text with a command to a line, each with its
// length. Numbers are given and told as bits. The answer is a length and a text.
#include <bit>
#include <cstdio>
#include <iostream>
#include <sstream>
#include <string>
#include <vector>

#include "crt/arm_float.h"
#include "game/world/blocks.h"
#include "game/world/ground_path.h"
#include "game/world/level_shapes.h"
#include "game/world/nav_mesh.h"
#include "game/world/nav_search.h"
#include "game/world/sub_areas.h"

using namespace msr;
using namespace msr::game;

namespace msr::game {
float g_time_speed = 1.0f;
void use_camera_shape(const StringId&) {}
void settle_camera_shapes() {}
bool turn_scenery_group(const StringId&, bool, const StringId*) { return true; }
void turn_scenery_at_once(const StringId&, bool) {}
PoolItem* show_block(BlockKind, const Matrix&) { return nullptr; }
void hide_block(PoolItem&) {}
void block_group_has_turned(BlockGroup&, bool) {}
void block_has_changed(const Block&, BlockState, bool) {}
bool block_may_come_back(const Block&) { return true; }
float seconds_of_blocks() { return 0; }
}  // namespace msr::game

namespace {

std::string said;

void add(const char* form, auto... values) {
    char text[200];
    std::snprintf(text, sizeof text, form, values...);
    said += text;
}
uint32_t bits(float x) { return std::bit_cast<uint32_t>(x); }
float number(std::istream& from) {
    uint32_t its = 0;
    from >> std::hex >> its >> std::dec;
    return std::bit_cast<float>(its);
}
Vector2 place(std::istream& from) {
    const float x = number(from);
    return {x, number(from)};
}

void show(const NavMesh& mesh) {
    for (const Vector2& at : mesh.m_corners) add("corner %08x %08x\n", bits(at.x), bits(at.y));
    for (const NavPolygon& polygon : mesh.m_polygons) {
        add("polygon %d %d of", polygon.m_open, polygon.m_is_narrow);
        for (const uint16_t corner : polygon.m_corners) add(" %u", corner);
        for (const NavEdge& edge : polygon.m_edges)
            add(" | %u %u %u %08x %08x %08x", edge.m_number, edge.m_beyond, edge.m_its_edge, bits(edge.m_length), bits(edge.m_along.x), bits(edge.m_along.y));
        said += "\n";
    }
    for (const BoxNode& box : mesh.m_boxes)
        add("box %08x %08x %08x %08x %08x\n", bits(box.m_bounds.least.x), bits(box.m_bounds.least.y), bits(box.m_bounds.most.x), bits(box.m_bounds.most.y), box.m_next);
    for (const NavRoute& route : mesh.m_routes) {
        add("route %s", route.m_name.c_str());
        for (const uint16_t corner : route.m_corners) add(" %u", corner);
        said += "\n";
    }
}

bool part(std::vector<uint8_t>& bytes) {
    uint32_t size;
    if (std::fread(&size, 4, 1, stdin) != 1) return false;
    bytes = std::vector<uint8_t>(size);   // exactly as long, so that a sanitizer sees a read past the end
    return std::fread(bytes.data(), 1, size, stdin) == size;
}

void run(NavMesh& mesh, Blocks& blocks, std::istream& lines) {
    std::string line, what;
    while (std::getline(lines, line)) {
        std::istringstream from(line);
        from >> what;
        if (what == "show") {
            show(mesh);
        } else if (what == "block") {
            uint32_t group = 0, block = 0;
            int state = 0;
            from >> group >> block >> state;
            if (Block* const its = blocks.find(group, block)) blocks.set_state(*its, BlockState(state), true);
            said += "open";
            for (const NavPolygon& polygon : mesh.m_polygons) add(" %d", polygon.m_open);
            said += "\n";
        } else if (what == "go") {
            const float radius = number(from);
            int through = 0;
            const Vector2 begins = place(from), ends = place(from);
            from >> through;
            std::vector<bool> narrow;
            const std::vector<Vector2> way = find_way(mesh, radius, begins, ends, through, &narrow);
            add("way %d", !way.empty());
            for (size_t i = 0; i < way.size(); ++i) add(" %08x %08x %d", bits(way[i].x), bits(way[i].y), int(narrow.at(i)));
            said += "\n";
        } else if (what == "ground") {
            std::string route;
            from >> route;
            GroundAsked asked;
            for (Vector2* each : {&asked.stands_at, &asked.middle, &asked.up}) *each = place(from);
            for (float* each : {&asked.radius, &asked.least_up, &asked.most_after, &asked.most_before}) *each = number(from);
            asked.route = mesh.route(StringId(route.c_str()));
            GroundPath path;
            PathEnd after, before;
            const bool found = find_ground_path(mesh, asked, path, after, before);
            add("ground %d ends %d %d closed %d", found, int(after), int(before), path.m_closed);
            for (const GroundPath::Point& each : path.m_points) add(" | %08x %08x %d", bits(each.at.x), bits(each.at.y), int(each.of));
            said += " long";
            for (const float each : path.m_lengths) add(" %08x", bits(each));
            said += " by";
            for (const uint16_t each : path.m_polygons) add(" %u", each);
            said += "\n";
        } else if (what == "at") {
            const Vector2 point = place(from);
            add("in %u %u\n", mesh.polygon_at(point, false), mesh.polygon_at(point, true));
        }
    }
}

}  // namespace

int main() {
    crt::set_game_float_mode();
    std::vector<uint8_t> of_blocks, file, commands;
    while (part(of_blocks) && part(file) && part(commands)) {
        said.clear();
        LevelShapes shapes;
        Blocks blocks(shapes.m_space);
        if (of_blocks.size() && !blocks.read(of_blocks)) return 1;
        NavMesh mesh;
        std::istringstream lines(std::string(commands.begin(), commands.end()));
        if (mesh.read(file, &blocks))
            run(mesh, blocks, lines);
        else
            said = "damaged\n";
        const auto size = static_cast<uint32_t>(said.size());
        std::fwrite(&size, 4, 1, stdout);
        std::fwrite(said.data(), 1, size, stdout);
        std::fflush(stdout);
    }
}
