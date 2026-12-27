// Our side of tests/world/minimap.py. stdin: what to do, a line each; stdout: what came of it, and a line with a dot.
#include <bit>
#include <cstdio>
#include <cstdlib>
#include <iostream>
#include <new>
#include <sstream>
#include <string>
#include <vector>

#include "crt/arm_float.h"
#include "game/camera/camera_component.h"
#include "game/camera/camera_controller.h"
#include "game/engine/blackboard.h"
#include "game/engine/game_object.h"
#include "game/engine/game_steps.h"
#include "game/file/devices.h"
#include "game/minimap/minimap.h"
#include "game/graphics/scene_layers.h"
#include "game/world/ball_movement.h"
#include "game/world/entity_lists.h"
#include "game/world/samus_movement.h"

using namespace msr;
using namespace msr::game;

namespace {

struct Words {
    std::istringstream line;
    uint32_t next() { uint32_t value = 0; return line >> std::hex >> value, value; }
    float real() { return std::bit_cast<float>(next()); }
    Vector3 vector() {
        const float x = real(), y = real(), z = real();
        return {x, y, z};
    }
    std::string text() { std::string its; return line >> its, its; }
};

std::vector<uint8_t> bytes_of(const std::string& hex) {
    std::vector<uint8_t> out;
    if (hex != "-")
        for (size_t i = 0; i + 1 < hex.size(); i += 2) out.push_back(static_cast<uint8_t>(std::stoul(hex.substr(i, 2), nullptr, 16)));
    return out;
}
template <class List> std::string hex_of(const List& bytes) {
    std::string out;
    for (const uint8_t each : bytes) {
        char two[3];
        std::snprintf(two, sizeof two, "%02x", each);
        out += two;
    }
    return out;
}

struct Sent : file::File {
    explicit Sent(std::vector<uint8_t>&& data) : m_data(std::move(data)) { m_data.shrink_to_fit(); }
    data::Bytes bytes() const override { return m_data; }
    std::vector<uint8_t> m_data;
};
file::FilePtr ask_for(const char* path) {
    std::printf("open %s\n", path);
    std::fflush(stdout);
    std::string line;
    std::getline(std::cin, line);
    return line == "none" ? nullptr : std::make_unique<Sent>(bytes_of(line));
}

const char* or_dash(const StringId& name) { return *name.c_str() ? name.c_str() : "-"; }

void dump(const MinimapScenario& map) {
    const MinimapData& its = map.m_data;
    std::printf("map %s", its.m_name.c_str());
    for (const StringId& each : its.m_levels) std::printf(" %s", or_dash(each));
    const auto two = [](const Vector2& at) { std::printf(" %x %x", std::bit_cast<uint32_t>(at.x), std::bit_cast<uint32_t>(at.y)); };
    for (const Vector2& each : its.m_offsets) two(each);
    for (const Vector2& each : its.m_nudges) two(each);
    std::printf(" %x %x", static_cast<uint32_t>(its.m44), static_cast<uint32_t>(its.m48));
    two(its.m_low), two(its.m_high), two(its.m_square_size);
    std::printf(" %x %x\n", static_cast<uint32_t>(its.m_columns), static_cast<uint32_t>(its.m_rows));
    for (const MinimapSquare& each : its.m_squares) {
        std::printf("square");
        two(each.m_low), two(each.m_high);
        std::printf(" %x %x %x %x\n", each.m_walls, each.m_column, each.m_row, each.m_looks);
        for (const MinimapSign& sign : each.m_signs) {
            std::printf("sign '%s' '%s' '%s' %s %x", sign.m_entity.c_str(), sign.m_kind.c_str(), sign.m_text.c_str(), sign.m_level.c_str(), static_cast<uint32_t>(sign.m2C));
            for (const float at : {sign.m_place.x, sign.m_place.y, sign.m_place.z}) std::printf(" %x", std::bit_cast<uint32_t>(at));
            std::printf(" %x\n", sign.m_is);
        }
    }
    std::printf("grid");
    for (const MinimapCell& each : map.m_cells) std::printf(" %d", each.m_square ? static_cast<int>(each.m_square - its.m_squares.data()) : -1);
    std::puts("");
}

std::vector<uint8_t> states_of(const MinimapScenario& map) {
    std::vector<uint8_t> out;
    for (const MinimapCell& each : map.m_cells) out.push_back(each.m_state);
    return out;
}
void set_states(MinimapScenario& map, const std::vector<uint8_t>& states) {
    for (size_t i = 0; i < states.size(); ++i) map.m_cells.at(i).m_state = states[i];
}
std::string kept_in(Blackboard& board, const MinimapScenario& map, const char* what) {
    std::vector<uint8_t> its;
    return board.get(map.m_data.m_name.hash(), StringId(what), &its) ? hex_of(its) : "none";
}

struct View : CCameraCtrl {};

}  // namespace

int main() {
    build_classes();
    crt::set_game_float_mode();
    g_game = static_cast<GameObject*>(std::calloc(1, sizeof(GameObject)));
    new (&g_game->m_board) Blackboard;
    CEntity samus, ball, elevator, eye;
    CSamusMovement walks;
    CMorphBallMovement rolls;
    walks.entity = &samus, samus.ways[size_t(Way::kMovement)] = &walks;
    rolls.entity = &ball, ball.ways[size_t(Way::kMovement)] = &rolls;
    CCameraComponent camera;
    CameraObject object;
    camera.m_camera = &object;
    eye.ways[size_t(Way::kCamera)] = &camera;
    game_entities().m_waiting.push_back(&eye);
    auto* const view = new View;
    view->m_part = &camera;
    camera.m_at_play.append(view);
    auto& map = *new Minimap;

    for (std::string line; std::getline(std::cin, line);) {
        Words words{std::istringstream(line)};
        const std::string what = words.text();
        if (what == "read") {
            map.m_maps.clear(), map.m_shown = nullptr;
            for (MinimapData& each : read_minimaps(words.text().c_str(), ask_for)) map.m_maps.emplace_back(std::move(each));
            for (const MinimapScenario& each : map.m_maps) dump(each);
        } else if (what == "walk") {
            map.m_shown = &map.m_maps.at(words.next());
            map.m_shown->m_level = words.next();
            set_states(*map.m_shown, bytes_of(words.text()));
            map.m_shown->m_cells_changed = map.m_shown->m_pins_changed = false;
            map.m_last = nullptr, map.m_last_column = map.m_last_row = Minimap::kNowhere;
            map.m_jumps = map.m_follows_camera = map.m_is_locked = map.m_stays_there = false, map.m_moves_for = 0;
        } else if (what == "step") {
            const uint32_t moves = words.next(), has_player = words.next(), as_ball = words.next();
            CEntity& player = as_ball ? ball : samus;
            game_entities().m_player = has_player ? &player : nullptr;
            player.place.put_at(words.vector());
            view->m_now.position = words.vector();
            elevator.place.put_at(words.vector());
            if (words.next()) map.m_jumps = true;
            map.lock(words.next());
            map.m_instead = words.next() ? EntityHandle(&elevator) : EntityHandle();
            g_game->m_request.m_asked = words.next();
            const std::string level = words.text();
            if (moves == 1) map.follow_camera(0.05f);
            if (moves == 2) map.go_back_to_her(0.1f);
            map.step(words.real(), StringId(level == "-" ? "" : level.c_str()).hash());
            std::printf("%d %x %x %x %x %x %x %x %x %x %s\n", map.m_last ? static_cast<int>(map.m_last - map.m_shown->m_data.m_squares.data()) : -1, static_cast<uint32_t>(map.m_last_column),
                        static_cast<uint32_t>(map.m_last_row), map.m_jumps, map.m_follows_camera, map.m_is_locked, map.m_stays_there, map.m_shown->m_cells_changed, map.m_instead.get() != nullptr,
                        std::bit_cast<uint32_t>(map.m_moves_for), hex_of(states_of(*map.m_shown)).c_str());
        } else if (what == "keep" || what == "back") {
            MinimapScenario& its = map.m_maps.at(words.next());
            Blackboard board;
            if (what == "keep") {
                set_states(its, bytes_of(words.text()));
                const std::vector<uint8_t> pins = bytes_of(words.text());
                for (size_t i = 0; i < 10; ++i) its.m_pin_columns[i] = pins[i], its.m_pin_rows[i] = pins[10 + i], its.m_pin_kinds[i] = pins[20 + i];
                its.m_cells_changed = words.next(), its.m_pins_changed = words.next();
                its.keep(board);
            } else {
                for (const char* const each : {"CellsState", "MarkersState"}) {
                    const std::string kind = words.text();
                    const std::vector<uint8_t> value = bytes_of(words.text());
                    if (kind == "c") board.set(its.m_data.m_name.hash(), StringId(each), value);
                    if (kind == "i") board.set(its.m_data.m_name.hash(), StringId(each), 7);
                }
                its.take_back(board);
                std::printf("%s %s ", hex_of(states_of(its)).c_str(), (hex_of(its.m_pin_columns) + hex_of(its.m_pin_rows) + hex_of(its.m_pin_kinds)).c_str());
            }
            std::printf("%s %s %x %x\n", kept_in(board, its, "CellsState").c_str(), kept_in(board, its, "MarkersState").c_str(), its.m_cells_changed, its.m_pins_changed);
        } else if (what == "all") {
            MinimapScenario& its = map.m_maps.at(words.next());
            const bool scans = words.next();
            set_states(its, bytes_of(words.text()));
            if (scans) its.visit_and_scan_all(true);
            else its.visit_all();
            std::puts(hex_of(states_of(its)).c_str());
        }
        std::puts(".");
        std::fflush(stdout);
    }
    std::_Exit(0);
}
