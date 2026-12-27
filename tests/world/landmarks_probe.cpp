// An entity put at a landmark by a script, on the cases of tests/world/landmarks.py, which has the original's side. stdin: a case to a line; stdout: what is told to whom, how it looks then, and a dot.
#include <bit>
#include <cstdio>
#include <cstdlib>
#include <iostream>
#include <memory>
#include <new>
#include <sstream>
#include <string>
#include <vector>

#include "crt/arm_float.h"
#include "game/camera/camera_component.h"
#include "game/engine/game_object.h"
#include "game/engine/game_steps.h"
#include "game/lua/lua_state.h"
#include "game/minimap/minimap.h"
#include "game/reflection/declare.h"
#include "game/script/native_functions.h"
#include "game/world/entity.h"
#include "game/world/entity_lists.h"
#include "game/world/player_movement.h"
#include "game/world/scenario.h"

using namespace msr;
using namespace msr::game;

namespace {

uint32_t bits(float value) { return std::bit_cast<uint32_t>(value); }
void say(const char* what, const Vector3& at) { std::printf("%s %x %x %x", what, bits(at.x), bits(at.y), bits(at.z)); }

struct Hers : CPlayerMovement {
    void placed(const Vector3& at) override { say("placed", at), std::puts(""); }
    void turned(const Vector3& angles) override { say("faces", angles), std::puts(""); }
    void stop(bool starts_action) override { std::printf("stops %d\n", starts_action); }
    void let_run(bool) override {}
    void landed() override {}
    Vector3 drop_from(const Vector3& from, float below, bool* touches, Touch*) override {
        say("drops", from), std::printf(" %x %d\n", bits(below), touches != nullptr);
        return {from.x, from.y - 50, from.z};
    }
};
struct Camera : CCameraCtrl {
    void aim(float delta, bool jumps) override { std::printf("aims %d %x %d\n", number, bits(delta), jumps), over |= ends; }
    bool is_over() const override { return over; }
    int number = 0;
    bool over = false, ends = false;
};

}  // namespace

int main() {
    build_classes();
    crt::set_game_float_mode();
    g_game = static_cast<GameObject*>(std::calloc(1, sizeof(GameObject)));
    Minimap map;
    lua_State* const L = lua_open();
    for (std::string line; std::getline(std::cin, line);) {
        std::istringstream words(line);
        const auto number = [&words] { uint32_t value = 0; return words >> std::hex >> value, value; };
        const auto real = [&number] { return std::bit_cast<float>(number()); };
        const auto text = [&words] { std::string value; return words >> value, value; };
        const auto vector = [&real] {
            const float x = real(), y = real(), z = real();
            return Vector3{x, y, z};
        };
        CEntity entity, camera_entity;
        Hers moves;
        CCameraComponent camera;
        std::vector<std::unique_ptr<Camera>> cameras;
        entity.name = StringId("hers"), moves.entity = &entity;
        moves.look = moves.way = {0, 0, 0};
        const bool can_move = number(), has_camera = number();
        if (can_move) entity.ways[size_t(Way::kMovement)] = &moves;
        for (uint32_t i = 0, count = number(); i < count; ++i) {
            cameras.push_back(std::make_unique<Camera>());
            Camera& one = *cameras.back();
            one.number = int(i), one.over = number(), one.ends = number(), one.m_eases = number();
            camera.m_at_play.append(&one);
        }
        if (has_camera) camera_entity.ways[size_t(Way::kCamera)] = &camera;
        if (has_camera) game_entities().m_stepped.add(StringId("camera"), &camera_entity);
        const auto level = std::make_unique<Scenario>(game_entities(), StringId("a"), StringId("b"));
        for (int i = 0; i < 2; ++i) {
            LevelPoint point;
            point.name = StringId(text().c_str()), point.at = vector(), point.angles = vector();
            level->m_points.push_back(point);
        }
        game_entities().m_scenario = level.get();
        game_entities().m_stepped.add(entity.name, &entity);
        map.m_jumps = false;
        lua_pushcfunction(L, script::teleport_entity_to_landmark);
        lua_pushstring(L, text().c_str()), lua_pushstring(L, text().c_str());
        lua_pushboolean(L, number()), lua_pushnumber(L, real()), lua_pushboolean(L, number());
        for (int i = 0; i < 3; ++i) lua_pushnumber(L, real());
        if (lua_pcall(L, 8, 0, 0)) std::printf("fails: %s\n", lua_tostring(L, -1)), lua_pop(L, 1);
        say("looks", moves.look), say(" goes", moves.way);
        std::printf(" map %d eases", map.m_jumps);
        for (const auto& each : cameras) std::printf(" %d", each->m_eases);
        std::puts("\n.");
        std::fflush(stdout);
        game_entities().m_stepped.remove(entity.name), game_entities().m_stepped.remove(StringId("camera"));
        game_entities().m_scenario = nullptr;
        entity.ways.fill(nullptr), camera_entity.ways.fill(nullptr), camera.m_at_play.clear();
    }
}
