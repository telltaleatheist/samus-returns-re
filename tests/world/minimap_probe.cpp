// Our side of tests/world/minimap.py. stdin: what to do, a line each; stdout: what came of it, and a line with a dot.
#include <algorithm>
#include <bit>
#include <cstdio>
#include <cstdlib>
#include <iostream>
#include <map>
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
#include "game/menus/menu_manager.h"
#include "game/minimap/minimap.h"
#include "game/minimap/minimap_drawing.h"
#include "game/script/native_functions.h"
#include "game/graphics/scene_layers.h"
#include "game/world/ball_movement.h"
#include "game/world/entity_lists.h"
#include "game/world/husks.h"
#include "game/world/inventory_component.h"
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

// What the files say, before the map adds to its signs, and the map's grid.
void dump(const MinimapData& its, const MinimapScenario& map) {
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
    for (const MinimapCell& each : map.m_cells) std::printf(" %d", each.m_square ? static_cast<int>(each.m_square - map.m_data.m_squares.data()) : -1);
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

bool many_glow = false;

// All of the signs of the map that is shown, the ways between its squares, and what the board has in those sections.
void dump_signs(Minimap& map, const std::vector<std::string>& sections) {
    std::printf("states %s poison %d %d\n", hex_of(states_of(*map.m_shown)).c_str(), map.m_first_poison, map.m_second_poison);
    int number = 0;
    for (const MinimapSquare& square : map.m_shown->m_data.m_squares) {
        std::printf("%d ways %x", number++, square.m_walls >> 4 ? square.m_ways : 0);
        for (const MinimapSign& sign : square.m_signs)
            std::printf(" | %s %x %d %s %d %d", or_dash(sign.m_picture), sign.m_is, sign.m_layer, sign.m_has_picture ? or_dash(sign.m_shows) : "none", sign.m_is_shown, sign.m_is_dim);
        std::puts("");
    }
    const auto lit = glowing_signs(*map.m_shown);
    many_glow |= lit.size() == 4;               // which of them have one is then how it came about, in the original
    std::printf(many_glow ? "lights many" : "lights");
    if (!many_glow)
        for (const auto& [square, sign] : lit) std::printf(" %td.%td", square - map.m_shown->m_data.m_squares.data(), sign - square->m_signs.data());
    std::puts("");
    for (const std::string& each : sections) {
        const uint32_t id = StringId(each.c_str()).hash();
        std::vector<std::string> lines;
        for (const NamedValues::Entry& entry : g_game->m_board.section(id).values.entries()) {
            NamedValues& values = g_game->m_board.section(id).values;
            char line[400];
            if (entry.kind == 'b') {
                bool its = false;
                values.get(entry.id, &its);
                std::snprintf(line, sizeof line, "%08x b %d", entry.id, its);
            } else if (entry.kind == 'i') {
                int32_t its = 0;
                values.get(entry.id, &its);
                std::snprintf(line, sizeof line, "%08x i %d", entry.id, its);
            } else if (entry.kind == 's') {
                String its("");
                values.get(entry.id, &its);
                std::snprintf(line, sizeof line, "%08x s %s", entry.id, its.c_str());
            } else {
                continue;
            }
            lines.push_back(line);
        }
        std::ranges::sort(lines);
        for (const std::string& line : lines) std::printf("%s %s\n", each.c_str(), line.c_str());
    }
}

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
    g_minimap = &map;
    auto* const items = new CInventoryComponent;
    items->entity = &samus, samus.ways[size_t(Way::kInventory)] = items;
    lua_State* const L = luaL_newstate();
    std::vector<std::string> sections;
    int sounds = 0;
    std::map<std::string, Vector2> sizes;            // of the pictures, by name
    GameObject::s_blackboard_sections.emplace_back(StringId("s110_surfaceb"), StringId("s000_surface"));

    for (std::string line; std::getline(std::cin, line);) {
        Words words{std::istringstream(line)};
        const std::string what = words.text();
        if (what == "read") {
            map.m_maps.clear(), map.m_shown = nullptr;
            const std::vector<MinimapData> read = read_minimaps(words.text().c_str(), ask_for);
            for (const MinimapData& each : read) map.m_maps.emplace_back(MinimapData(each));
            for (size_t i = 0; i < read.size(); ++i) dump(read[i], map.m_maps[i]);
        } else if (what == "walk") {
            map.m_shown = &map.m_maps.at(words.next());
            map.m_shown->m_level = words.next();
            set_states(*map.m_shown, bytes_of(words.text()));
            map.m_shown->m_cells_changed = map.m_shown->m_pins_changed = false;
            map.m_last = nullptr, map.m_last_column = map.m_last_row = Minimap::kNowhere;
            map.m_jumps = map.m_follows_camera = map.m_is_locked = map.m_stays_there = map.m_shows_square = false, map.m_moves_for = map.m_moves_by = 0;
            map.m_mark_column = map.m_mark_row = Minimap::kNowhere, map.m_flashes_for = -1, map.m_flashing = nullptr, map.m_flash_ends = map.m_flash_is_seal = false, sounds = 0;
        } else if (what == "shown") {                        // which map is shown, of which group
            const std::string which = words.text();
            if (which == "begin") {
                g_game->m_board.clear();
                map.m_maps.clear(), map.m_shown = nullptr, map.m_group = String("");
                map.m_pool_rows.clear(), map.m_pool_step = 0;
            } else if (which == "set") {
                MinimapScenario& its = map.m_maps.at(words.next());
                set_states(its, bytes_of(words.text()));
                const std::vector<uint8_t> pins = bytes_of(words.text());
                for (size_t i = 0; i < 10; ++i) its.m_pin_columns[i] = pins[i], its.m_pin_rows[i] = pins[10 + i], its.m_pin_kinds[i] = pins[20 + i];
                its.m_cells_changed = words.next(), its.m_pins_changed = words.next();
                its.m_lit.clear();
                for (MinimapCell& each : its.m_cells)
                    if (each.m_state >= 4) its.light(each, 0.25f, false);
            } else if (which == "board") {
                const uint32_t section = map.m_maps.at(words.next()).m_data.m_name.hash();
                const std::string name = words.text();
                g_game->m_board.set(section, StringId(name.c_str()), bytes_of(words.text()));
            } else if (which == "unknown") {
                const MinimapData& its = map.m_maps.at(words.next()).m_data;
                g_game->m_board.set(its.m_name.hash(), StringId((std::string(its.m_levels[0].c_str()) + "_discovered").c_str()), false);
            } else if (which == "now") {
                map.m_is_locked = words.next(), map.m_wave_is_on = words.next(), map.m_shows_pulse = words.next();
                map.m_flashes_for = words.real(), map.m_flash_ends = words.next(), map.m_mark_flashes_for = words.real(), map.m_mark_ends = words.next();
            } else if (which == "find") {
                const MinimapScenario* const its = map.find(StringId(words.text().c_str()));
                std::printf("found %d\n", its ? static_cast<int>(its - map.m_maps.data()) : -1);
            } else {
                if (which == "show") {
                    const std::string group = words.text();
                    map.show(String(group == "-" ? "" : group.c_str()), StringId(words.text().c_str()), ask_for);
                }
                if (which == "away") map.put_away();
                if (which == "keep") map.keep(g_game->m_board);
                if (which == "back") map.take_back(g_game->m_board);
                std::printf("shown %d %u %s %d %d %d %x %d %x %d\n", map.m_shown ? static_cast<int>(map.m_shown - map.m_maps.data()) : -1, map.m_shown ? map.m_shown->m_level : 0,
                            *map.m_group.c_str() ? map.m_group.c_str() : "-", map.m_is_locked, map.m_wave_is_on, map.m_shows_pulse, std::bit_cast<uint32_t>(map.m_flashes_for), map.m_flash_ends,
                            std::bit_cast<uint32_t>(map.m_mark_flashes_for), map.m_mark_ends);
                for (const MinimapScenario& its : map.m_maps) {
                    bool known = false;
                    const bool is_there = g_game->m_board.get(its.m_data.m_name.hash(), StringId((std::string(its.m_data.m_levels[0].c_str()) + "_discovered").c_str()), &known);
                    const std::string states = hex_of(states_of(its)), cells = kept_in(g_game->m_board, its, "CellsState");
                    std::printf("map %s %s %s %d %d %s %s %s\n", its.m_data.m_name.c_str(), states.empty() ? "-" : states.c_str(),
                                (hex_of(its.m_pin_columns) + hex_of(its.m_pin_rows) + hex_of(its.m_pin_kinds)).c_str(), its.m_cells_changed, its.m_pins_changed, cells.empty() ? "-" : cells.c_str(),
                                kept_in(g_game->m_board, its, "MarkersState").c_str(), is_there ? known ? "1" : "0" : "-");
                }
            }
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
        } else if (what == "seal") {
            const uint32_t moves = words.next();
            const std::string seal = words.text();
            game_entities().m_player = &ball;
            ball.ways[size_t(Way::kInventory)] = items;
            ball.place.put_at(words.vector());
            view->m_now.position = words.vector();
            if (moves == 1) map.show_seal(StringId(seal.c_str()));
            if (moves == 5) map.show_husk(StringId(seal.c_str()));
            if (moves == 6) sounds += map.flash_husk();
            if (moves == 7 || moves == 8) map.end_flash(moves == 8);
            if (moves == 2) map.go_back_to_her(1);
            if (moves == 3) sounds += map.flash_seal();
            if (moves == 4) map.follow_camera(1);
            const float seconds = words.real();
            map.step(seconds, words.next());
            std::printf("%x %x %d %d %d %d", static_cast<uint32_t>(map.m_last_column), static_cast<uint32_t>(map.m_last_row), map.m_follows_camera, map.m_shows_square,
                        (map.m_follows_camera || map.m_shows_square) && map.m_stays_there, sounds);
            const auto say = [](std::initializer_list<float> values) { for (const float each : values) std::printf(" %x", std::bit_cast<uint32_t>(each)); };
            const MinimapData& its = map.m_shown->m_data;
            const Vector2 mark = her_mark_place(its, map.her_column(), map.her_row()), middle = map.looks_at();
            say({mark.x, mark.y});
            if ((map.m_follows_camera || map.m_shows_square) && map.m_moves_for > 0) say({middle.x, middle.y});
            if (map.m_flashes_for >= 0) {
                const MinimapSign& sign = *map.flashing_sign();
                const auto size_of = [&sizes](const MinimapSign& of) {
                    const auto known = sizes.find(of.m_placed_as.c_str());
                    return known == sizes.end() ? kMapSquare : known->second;
                };
                const Color color = flash_color(map.m_flashes_for, map.m_flash_is_seal ? Flash::kSeal : Flash::kHusk);
                const Vector2 size = flash_size(map.m_flashes_for), at = flash_place(sign_place(its, *map.m_flashing, sign, size_of(sign)), size);
                say({map.m_flashes_for, color.r, color.g, color.b, color.a, size.x, size.y, at.x, at.y});
                if (!map.m_flash_is_seal) {
                    const Vector2 husk = sign_place(its, *map.m_flashing, sign, size_of(sign));
                    say({husk.x, husk.y});
                }
            }
            int32_t in_legend = 0;
            g_game->m_board.section(StringId("Legend").hash()).values.get(StringId("systemmechdna").hash(), &in_legend);
            std::printf(" legend %d", in_legend);
            std::puts("");
        } else if (what == "husk") {
            const std::string name = words.text();
            g_husks.resize(1), g_husks[0].name.set(name == "-" ? "" : name.c_str());
            g_husk_in_use = words.next() ? &g_husks[0] : nullptr;
        } else if (what == "finder") {                       // of the map that is shown
            const std::string which = words.text();
            if (which == "size") {                           // of a Metroid's picture, in pixels
                static MenuManager menus;
                g_menus = &menus;
                NamedValues values;
                SpriteSheet& sheet = menus.m_sheets.add_sheet(String("sheet"), 512, 256);
                if (!menus.m_sheets.item(String("Metroid_A"))) menus.m_sheets.add_item(sheet.m_name, String("Metroid_A"), values);
                SpriteFrame& frame = *menus.m_sheets.item(String("Metroid_A"))->m_frames.begin();
                frame.width = static_cast<float>(words.next()) / 512, frame.height = static_cast<float>(words.next()) / 256;
            }
            if (which == "begin" || which == "size") map.m_mark_flashes_for = -1, map.m_marked = nullptr, map.m_mark_ends = false;
            if (which == "find") {
                map.m_last_column = static_cast<int32_t>(words.next()), map.m_last_row = static_cast<int32_t>(words.next());
                map.mark_metroid();
            }
            if (which == "show") map.show_mark();
            if (which == "gone") map.metroid_is_gone(StringId(words.text().c_str()));
            if (which == "step") map.lock(true), map.step(words.real(), 0), map.lock(false);
            std::printf("%x %d", std::bit_cast<uint32_t>(map.m_mark_flashes_for), map.m_mark_ends);
            if (map.m_mark_flashes_for >= 0) {
                const Vector2 at = sign_place(map.m_shown->m_data, *map.m_marked_in, *map.m_marked, size_of_sign(map.m_marked->m_placed_as)), size = flash_size(map.m_mark_flashes_for), corner = flash_place(at, size);
                const Color color = flash_color(map.m_mark_flashes_for, Flash::kMetroid);
                for (const float each : {color.r, color.g, color.b, color.a, size.x, size.y, corner.x, corner.y, at.x, at.y}) std::printf(" %x", std::bit_cast<uint32_t>(each));
            }
            for (const char* const each : {"CurrentMetroidID", "CurrentMetroidScenario"}) {
                String kept{""};
                g_game->m_board.get(StringId("GAME").hash(), StringId(each), &kept);
                std::printf(" %s", kept.c_str() && *kept.c_str() ? kept.c_str() : "-");
            }
            int32_t known = 0;
            if (g_game->m_board.get(StringId("Legend").hash(), StringId("Metroid_A"), &known)) std::printf(" %d\n", known);
            else std::printf(" -\n");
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
        } else if (what == "pins" || what == "pin") {        // of the map that is shown: all of them anew, or one is asked for or changed
            if (what == "pins") {
                map.m_shown = &map.m_maps.at(words.next());
                set_states(*map.m_shown, bytes_of(words.text()));
                const std::vector<uint8_t> pins = bytes_of(words.text());
                for (size_t i = 0; i < 10; ++i) map.m_shown->m_pin_columns[i] = pins[i], map.m_shown->m_pin_rows[i] = pins[10 + i], map.m_shown->m_pin_kinds[i] = pins[20 + i];
            }
            MinimapScenario& its = *map.m_shown;
            const std::string asked = what == "pin" ? words.text() : "";
            its.m_pins_changed = false;
            const int free = its.count_free_pins();
            const auto column = static_cast<int32_t>(asked.empty() || asked == "all" ? 0 : words.next()), row = static_cast<int32_t>(asked.empty() || asked == "all" ? 0 : words.next());
            if (asked == "at") {
                std::printf("%x %x %d %d\n", its.pin_at(column, row), its.has_pin_at(column, row), its.can_hold_pin(column, row), free);
            } else {
                const auto kind = static_cast<uint8_t>(asked == "add" ? words.next() : 0);
                if (asked == "add") its.add_pin(column, row, kind);
                if (asked == "remove") its.remove_pin(column, row);
                if (asked == "all") its.remove_pins();
                std::printf("%s %x", (hex_of(its.m_pin_columns) + hex_of(its.m_pin_rows) + hex_of(its.m_pin_kinds)).c_str(), its.m_pins_changed);
                if (asked == "add" && free) {
                    const Color color = pin_color(kind);
                    const Vector2 at = pin_place(its.m_data, column, row);
                    for (const float each : {color.r, color.g, color.b, color.a, kPinSize.x, kPinSize.y, at.x, at.y}) std::printf(" %x", std::bit_cast<uint32_t>(each));
                }
                std::puts("");
            }
        } else if (what == "all") {
            MinimapScenario& its = map.m_maps.at(words.next());
            const bool scans = words.next();
            set_states(its, bytes_of(words.text()));
            if (scans) its.visit_and_scan_all(true);
            else its.visit_all();
            std::puts(hex_of(states_of(its)).c_str());
        }
        else if (what == "sections") {
            sections.clear();
            for (std::string each; !(each = words.text()).empty();) sections.push_back(each);
            g_game->m_board.clear();
        } else if (what == "set") {
            const std::string section = words.text(), name = words.text(), kind = words.text();
            const uint32_t id = StringId(section.c_str()).hash();
            if (kind == "b") g_game->m_board.set(id, StringId(name.c_str()), words.next() != 0);
            if (kind == "i") g_game->m_board.set(id, StringId(name.c_str()), static_cast<int32_t>(words.next()));
            if (kind == "s") g_game->m_board.set(id, StringId(name.c_str()), String(words.text().c_str()));
        } else if (what == "has") {
            const std::string item = words.text();
            items->set(StringId(item.c_str()), words.real());
        } else if (what == "show") {
            map.m_shown = &map.m_maps.at(words.next());
            map.m_shown->m_level = words.next();
            g_game->m_scenario = StringId(map.m_shown->m_data.m_levels[map.m_shown->m_level].c_str());
            game_entities().m_player = words.next() ? &samus : nullptr;
            set_states(*map.m_shown, bytes_of(words.text()));
            map.m_last_column = static_cast<int32_t>(words.next()), map.m_last_row = static_cast<int32_t>(words.next());
            map.find_poison(nullptr);
            map.m_shown->make_pictures();
            many_glow = false;
            dump_signs(map, sections);
        } else if (what == "sizes") {
            sizes.clear();
            for (std::string each; !(each = words.text()).empty();) {
                const float across = words.real(), down = words.real();
                sizes[each] = {across, down};
            }
        } else if (what == "look") {
            const MinimapScenario& its = *(map.m_shown = &map.m_maps.at(words.next()));
            map.m_first_poison = words.next(), map.m_second_poison = words.next();
            const float progress = words.real();
            const bool is_steady = words.next();
            set_states(*map.m_shown, bytes_of(words.text()));
            const auto say = [](std::initializer_list<float> values) { for (const float each : values) std::printf(" %x", std::bit_cast<uint32_t>(each)); };
            map.m_shown->make_pictures();
            for (const MinimapCell& cell : its.m_cells) {
                const Color color = square_color(cell, progress, is_steady);
                const Vector2 part = square_part(map, cell, is_steady);
                std::printf("cell"), say({color.r, color.g, color.b, color.a, part.x, part.y});
                if (cell.m_square && cell.m_square->m_walls >> 4) {
                    const Color ways = ways_color(map, cell, color);
                    std::printf(" ways"), say({ways.r, ways.g, ways.b, ways.a});
                }
                for (size_t i = 0; cell.m_square && i < cell.m_square->m_signs.size(); ++i) {
                    MinimapSign& sign = cell.m_square->m_signs[i];
                    if (!sign.m_has_picture) continue;
                    sign.m_is_dim = false;
                    const Color its_own = sign_color(*cell.m_square, sign, {0, 0, 0, 0});
                    std::printf(" %d", its_own.a == 0);
                }
                std::puts("");
            }
            for (const MinimapSquare& square : its.m_data.m_squares) {
                std::printf("square");
                if (square.m_walls >> 4) {
                    const Vector2 at = in_the_middle(square_place(its.m_data, square), sizes.at("secret0000"));
                    say({at.x, at.y});
                }
                for (const MinimapSign& sign : square.m_signs) {
                    const auto size = sizes.find(sign.m_placed_as.c_str());
                    const Vector2 at = *sign.m_placed_as.c_str() ? sign_place(its.m_data, square, sign, size == sizes.end() ? kMapSquare : size->second) : Vector2{0, 0};
                    std::printf(" |"), say({at.x, at.y});
                }
                std::puts("");
            }
        } else if (what == "light_from_sign") {
            std::printf("%x %x\n", std::bit_cast<uint32_t>(kGlowFromSign.x), std::bit_cast<uint32_t>(kGlowFromSign.y));
        } else if (what == "mark") {
            const Color color = her_mark_color(words.real());
            const int32_t column = static_cast<int32_t>(words.next()), row = static_cast<int32_t>(words.next());
            const Vector2 at = her_mark_place(map.m_shown->m_data, column, row);
            std::printf("%x %x %x %x %x %x\n", std::bit_cast<uint32_t>(color.r), std::bit_cast<uint32_t>(color.g), std::bit_cast<uint32_t>(color.b), std::bit_cast<uint32_t>(color.a), std::bit_cast<uint32_t>(at.x), std::bit_cast<uint32_t>(at.y));
        } else if (what == "lights") {
            map.m_shown = &map.m_maps.at(words.next());
            MinimapScenario& its = *map.m_shown;
            set_states(its, bytes_of(words.text()));
            its.m_lit.clear(), its.m_wave_clock = -1, its.m_cells_changed = false;
            map.m_wave_is_on = map.m_shows_pulse = false;
            map.m_last_column = static_cast<int32_t>(words.next()), map.m_last_row = static_cast<int32_t>(words.next());
            map.m_pool_step = words.next();
        } else if (what == "wave") {
            const std::string which = words.text();
            MinimapScenario& its = *map.m_shown;
            if (which == "begins") map.begin_wave();
            if (which == "done") map.wave_is_done();
            if (which == "ends") map.end_wave(words.next());
            if (which == "stops") map.stop_wave_clock();
            if (which == "clock") its.m_wave_clock = -1;
            if (which == "pauses") map.pause_wave();
            if (which == "resumes") map.resume_wave(), map.m_pulse_is_hidden = false;
            if (which == "steps") {
                const float seconds = words.real();
                map.step_lights(seconds);
                map.lock(true), map.step(seconds, 0), map.lock(false);
            }
            if (which == "moves" || which == "walks") {       // walks: as no wave is under way
                const int32_t column = static_cast<int32_t>(words.next()), row = static_cast<int32_t>(words.next());
                if (which == "moves") map.move_wave(column, row);
                map.m_last_column = column, map.m_last_row = row;
            }
            std::printf("wave %d %x %d %s\n", map.m_wave_is_on, std::bit_cast<uint32_t>(its.m_wave_clock), its.m_cells_changed, hex_of(states_of(its)).c_str());
            std::printf("pulse %d", map.m_shows_pulse);
            if (map.m_shows_pulse) {
                const Vector2 at = pulse_place(map);
                for (const float each : {map.m_pulse_seconds, map.pulse_alpha(), at.x, at.y}) std::printf(" %x", std::bit_cast<uint32_t>(each));
            }
            std::puts("");
            for (const LitSquare& each : its.m_lit)
                std::printf("lit %d %x %d %x\n", static_cast<int>(each.m_cell - its.m_cells.data()), std::bit_cast<uint32_t>(each.m_seconds), each.m_is_steady, std::bit_cast<uint32_t>(each.m_progress));
        } else if (what == "states") {
            set_states(*map.m_shown, bytes_of(words.text()));
            map.m_shown->m_lit.clear(), map.m_shown->m_wave_clock = -1;
        } else if (what == "pool") {                         // it begins to go down, or goes on by a step, in which what is lit goes on too
            const std::string pool = words.text();
            if (pool != "-") map.pool_begins_to_drain(StringId(pool.c_str()));
            const float left = words.real(), lasts = words.real(), seconds = words.real();
            if (pool == "-") left < 0 ? map.pool_is_drained() : map.pool_drains(left, lasts), map.step_lights(seconds);
            std::printf("step %zu of %zu, poisoned", map.m_pool_step, map.m_pool_rows.size());
            for (size_t i = 0; i < map.m_shown->m_data.m_squares.size(); ++i)
                if (map.is_poisoned(map.m_shown->m_data.m_squares[i])) std::printf(" %zu", i);
            std::puts("");
            dump_signs(map, {});
        } else if (what == "do") {
            const std::string which = words.text();
            MinimapScenario& its = *map.m_shown;
            Blackboard& board = g_game->m_board;
            const auto script = [&](int (*function)(lua_State*)) {
                lua_settop(L, 0);
                lua_pushnumber(L, static_cast<float>(static_cast<int32_t>(words.next())));
                lua_pushnumber(L, static_cast<float>(static_cast<int32_t>(words.next())));
                function(L);
            };
            const uint32_t section = GameObject::blackboard_section_of(g_game->m_scenario).hash();
            if (which == "update") its.update(its.m_cells.at(words.next()));
            if (which == "items") its.update_items(its.m_cells.at(words.next()));
            if (which == "see") {
                MinimapCell& cell = its.m_cells.at(words.next());
                its.set_seen(cell, words.next());
            }
            if (which == "metroid") its.find_metroid(StringId(words.text().c_str()));
            if (which == "poison") {
                const StringId name(words.text().c_str());
                map.find_poison(&name);
            }
            if (which == "know") {
                const StringId sign(words.text().c_str());
                const bool a = words.next(), b = words.next(), c = words.next();
                Minimap::know(sign, a, b, c);
            }
            if (which == "use") Minimap::use(StringId(words.text().c_str()));
            if (which == "doors") Minimap::know_doors(its.m_cells.at(words.next()));
            if (which == "cell") {
                const Vector3 at = words.vector();
                const MinimapCell* const cell = map.cell_at({at.x, at.y});
                std::printf("cell %d\n", cell ? static_cast<int>(cell - its.m_cells.data()) : -1);
            }
            if (which == "door") {
                const Vector3 middle = words.vector();
                const bool for_charge = words.next(), stays_open = words.next();
                board.set(section, StringId("a_door_open"), true);
                if (for_charge) board.set(section, StringId("a_door_dead"), true);
                map.door_opens(middle, for_charge, stays_open);
            }
            if (which == "cover") {
                const Vector3 place = words.vector();
                const float hit_at = words.real();
                map.cover_breaks(place, hit_at, words.next());
            }
            if (which == "uncovered") {
                const Vector3 place = words.vector();
                board.set(section, StringId((words.text() + "_unveiled").c_str()), true);
                map.item_is_uncovered(place);
            }
            if (which == "taken") map.item_is_taken(words.vector());
            if (which == "way") {
                const Vector3 place = words.vector();
                map.way_is_open({place.x, place.y});
            }
            if (which == "seal") map.seal_has_changed();
            if (which == "progress") {
                lua_settop(L, 0);
                lua_pushstring(L, its.m_data.m_name.c_str());
                std::printf("progress %.9g\n", script::progress_on_map(L) ? lua_tonumber(L, -1) : -1.0);
            }
            if (which == "243714") script(script::update_items_on_map);
            if (which == "24490C") script(script::update_items_on_map_at);
            if (which == "244F38") script(script::update_signs_on_map);
            if (which == "2451AC") script(script::update_signs_on_map_at);
            if (which == "245704") script(script::open_way_on_map_to_right);
            if (which == "245680") script(script::open_way_on_map_to_left);
            if (which == "240F60") script(script::show_all_of_maps);
            dump_signs(map, sections);
        }
        std::puts(".");
        std::fflush(stdout);
    }
    std::_Exit(0);
}
