// Four functions on the requests of tests/world/few_parts.py, which has the original's side. Three sources of the game are compiled
// into this program with the model, her Aeion, the map, the search for an entity and the text of a value stood in for. stdin: a
// request to a line; stdout: what was asked, what came of it, and a line with a dot.
#include <bit>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <iostream>
#include <memory>
#include <sstream>
#include <string>

#include "crt/arm_float.h"
#include "crt/random.h"
#include "game/behavior/node_values.h"
#include "game/behavior/value_behaviors.h"
#include "game/engine/game_object.h"
#include "game/engine/game_steps.h"
#include "game/graphics/frame_drawing.h"
#include "game/graphics/held_model.h"
#include "game/graphics/shader_list.h"
#include "game/math/ease.h"
#include "game/menus/ingame_menu.h"
#include "game/menus/menu_looks.h"
#include "game/menus/menu_manager.h"
#include "game/minimap/minimap.h"
#include "game/reflection/declare.h"
#include "game/resource/graphics_resource.h"
#include "game/resource/resource_manager.h"
#include "game/tunables/samus_tunables.h"
#include "game/world/actor_class.h"
#include "game/world/animation_component.h"
#include "game/world/callbacks_component.h"
#include "game/world/entity.h"
#include "game/world/entity_lists.h"
#include "game/world/gun_component.h"
#include "game/world/inventory_component.h"
#include "game/world/player_info.h"
#include "game/world/samus_model.h"
#include "game/world/special_energy_component.h"
#include "game/world/texture_folders.h"

namespace msr::game {
namespace {

struct ShimDrawn {
    static void say(const char* how, const StringId& material, uint32_t which, const float (&color)[4]) {
        std::printf("%s hers %s %u", how, material.c_str(), which);
        for (const float each : color) std::printf(" %x", std::bit_cast<uint32_t>(each));
    }
    void set_mix_color(const StringId& material, uint32_t which, const float (&color)[4]) { say("is", material, which, color), std::puts(""); }
    void change_mix_color(const StringId& material, uint32_t which, const float (&color)[4], float seconds) { say("goes", material, which, color), std::printf(" %x\n", std::bit_cast<uint32_t>(seconds)); }
} g_drawn;
ShimDrawn* shim_drawn_model() { return &g_drawn; }

bool g_there;
std::string g_holds;
struct ShimEntities {
    CEntity* find(const StringId& name, uint32_t flags) const { return std::printf("finds %s %u\n", name.c_str(), flags), g_there ? &any : nullptr; }
    mutable CEntity any;
};
ShimEntities& shim_entities() {
    static ShimEntities& its = *new ShimEntities;
    return its;
}
bool shim_find_text(const CEntity*, const StringId& name, String* text) {
    std::printf("looks up %s\n", name.c_str());
    if (g_holds == "-") return false;
    return *text = String(g_holds == "~" ? "" : g_holds.c_str()), true;
}

struct ShimAeion {
    void set_amount(float amount, bool quiet = false) { std::printf("fills to %x %d\n", std::bit_cast<uint32_t>(amount), quiet); }
    float amount() const { return 0; }
    float m_most = 0, m_amount = 0;
} g_aeion;
ShimAeion* shim_aeion_of_player() { return &g_aeion; }
struct ShimMap {
    MinimapCell* cell(int32_t x, int32_t y) { return std::printf("cell %d %d\n", x, y), &any; }
    void update_items(MinimapCell& its) { std::puts(&its == &any ? "updates it" : "updates another"); }
    MinimapCell& any = *new MinimapCell;
};
struct ShimMaps { ShimMap* m_shown = new ShimMap; } g_maps;
ShimMaps* const g_shim_minimap = &g_maps;

}  // namespace
}  // namespace msr::game

#define CSpecialEnergyComponent ShimAeion
#define aeion_of_player shim_aeion_of_player
#define g_minimap g_shim_minimap
#include "../../src/game/menus/ingame_menu_aeion.cpp"
#undef CSpecialEnergyComponent
#undef aeion_of_player
#undef g_minimap
#define DrawnModel ShimDrawn
#define drawn_model shim_drawn_model
#include "../../src/game/world/samus_model.cpp"
#undef DrawnModel
#undef drawn_model
#define game_entities shim_entities
#define find_text shim_find_text
#include "../../src/game/behavior/value_behaviors.cpp"
#undef game_entities
#undef find_text

using namespace msr;
using namespace msr::game;

int main() {
    build_classes();
    crt::set_game_float_mode();
    g_game = static_cast<GameObject*>(std::calloc(1, sizeof(GameObject)));
    for (std::string line; std::getline(std::cin, line);) {
        std::istringstream words(line);
        std::string what;
        words >> what >> std::hex;
        const auto next = [&words] { uint32_t its = 0; return words >> its, its; };
        if (what == "suit") {
            static CSamusModelUpdaterComponent& part = *new CSamusModelUpdaterComponent;
            const float seconds = std::bit_cast<float>(next());
            float colors[2][4];
            for (auto& color : colors) for (float& each : color) each = std::bit_cast<float>(next());
            part.mix_suit_colors(colors[0], colors[1], seconds);
        } else if (what == "hears") {
            auto &entity = *new CEntity;             // it stays to the end, as its parts
            auto& part = *new CAnimationComponent;
            auto& hears = *new CCallbacksComponent;
            part.entity = &entity;
            if (next()) entity.ways[size_t(Way::kCallbacks)] = &hears;
            for (int i = 0; i < 2; ++i) part.prepare(), std::printf("hears %s\n", !part.m_listener ? "nobody" : part.m_listener == &hears ? "it" : "another");
        } else if (what == "fills") {
            std::string was;
            words >> was;
            const bool locked = next(), kept = next(), packed = next();
            g_aeion.m_most = std::bit_cast<float>(next());
            auto& menu = *static_cast<CIngameMenu*>(std::calloc(1, sizeof(CIngameMenu)));   // of which only the speed is asked
            auto& board = *new (&g_game->m_board) Blackboard;
            const uint32_t id = StringId("s000_surface").hash();
            const StringId name("AeionAdquired");
            if (was == "no" || was == "yes") board.set(id, name, was == "yes");
            else if (was == "number") board.set(id, name, int32_t{0x12345678});
            Section& its = board.section(id);
            SectionPackage package(&board, name);
            if (packed) its.package = &package;
            its.changed = kept, board.lock(locked);
            menu.fill_aeion();
            std::printf("speed %x rows %u changed %d %d ", std::bit_cast<uint32_t>(menu.m_aeion.m_speed), uint32_t(its.values.entries().size()), its.changed, package.changed);
            if (const NamedValues::Entry* const row = its.values.find(name.hash())) {
                uint32_t value = 0;
                std::memcpy(&value, its.values.values().data() + row->place, row->kind == 'b' ? 1 : 4);
                std::printf("%c %x\n", row->kind, value);
            } else {
                std::puts("none");
            }
        } else {
            CEntityExistsCondition node;
            std::string name, value;
            g_there = next();
            words >> name >> value >> g_holds;
            node.m_name = String(name == "~" ? "" : name.c_str()), node.m_name_value = StringId(value == "~" ? "" : value.c_str());
            const bool holds = node.holds();
            std::printf("exists %d\n", holds);
        }
        std::puts("."), std::fflush(stdout);
    }
    std::_Exit(0);
}
