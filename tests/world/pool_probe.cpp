// The part of a pool of acid, on the requests of tests/world/pool.py, which has the original's side. stdin: a request to a line; stdout: what it calls and keeps, and a line with a dot.
#include <bit>
#include <cstdio>
#include <cstdlib>
#include <iostream>
#include <memory>
#include <new>
#include <sstream>
#include <string>

#include "crt/arm_float.h"
#include "game/engine/game_object.h"
#include "game/engine/game_steps.h"
#include "game/graphics/held_model.h"
#include "game/lua/lua_state.h"
#include "game/lua/script_garbage.h"
#include "game/reflection/class_table.h"
#include "game/world/entity.h"
#include "game/world/entity_lists.h"
#include "game/world/hazardous_pool.h"
#include "game/world/level_loading.h"
#include "game/world/model_component.h"
#include "game/world/scenario_entities.h"
#include "panels_noted.h"
#include "sounds_noted.h"

using namespace msr;
using namespace msr::game;

namespace {

const StringId kGame("GAME"), kPlayer("PLAYER"), kKey("CheckPointKey");
uint32_t bits(float value) { return std::bit_cast<uint32_t>(value); }

struct Words {
    std::istringstream line;
    uint32_t next() { uint32_t value = 0; return line >> std::hex >> value, value; }
    float real() { return std::bit_cast<float>(next()); }
};

struct Pool {
    explicit Pool(Words& given) {
        entity.name = StringId("LE_HazarousPool"), entity.waits_for_group = false;
        const bool on = given.next();
        entity.on = on, held.m_object.m_shown = held.m_object.m_on = on;
        const bool has_model = given.next();
        model.entity = &entity, model.m_held = has_model ? &held : nullptr, entity.ways[size_t(Way::kModelUpdater)] = &model;
        const float x = given.real(), y = given.real();
        entity.place.put_at({x, y, 0});
        part->entity = &entity, entity.parts.append(part);
        for (float* const each : {&part->m_speed, &part->m_most_speed, &part->m_fill_speed, &part->m_acceleration, &part->m_lasts}) *each = given.real();
        part->pre_begin_play();
    }
    ~Pool() { model.m_held = nullptr, entity.ways.fill(nullptr); }

    void obey(const std::string& what, Words& given) {
        Blackboard& board = g_game->m_board;
        if (what == "begin" || what == "reset") {
            if (const uint32_t was = given.next(); was < 2) board.set(section_of_level(), part->m_kept_as, was == 1);
            what == "begin" ? part->begin_play() : part->player_is_reset(board);
        } else if (what == "step") part->step(given.real());
        else if (what == "drain") part->drain();
        else if (what == "fill") part->fill();
        else if (what == "activate") {
            MemoryStream values;
            if (const uint8_t on = uint8_t(given.next()); on < 2) values.write(&on, 1);
            part->activate(values);
        } else if (what == "enabled") part->is_enabled = given.next();
        else if (what == "locked") board.lock(given.next());
        else if (what == "seal") board.set(kGame.hash(), StringId("CurrentDNAMechID"), String("LE_Seal")), board.set(kGame.hash(), StringId("CurrentDNAMechScenario"), String("s000"));
        if (String key(""); board.get(kPlayer.hash(), kKey, &key)) {
            std::printf("keeps %s\n", key.c_str());
            board.remove(kPlayer.hash());
        }
    }

    void show() {
        const CHazarousPoolComponent& p = *part;
        const Vector3 at = entity.place.place();
        std::printf("part %x %x %x %x %x %x %x %x %x %d %d %d %d '%s' at %x %x %x on %d model %d %d\n", bits(p.m_speed), bits(p.m_most_speed), bits(p.m_fill_speed), bits(p.m_acceleration), bits(p.m_lasts), bits(p.m_seconds_left),
                    bits(p.m_full_at.x), bits(p.m_full_at.y), bits(p.m_full_at.z), p.m_is_drained, p.m_drains, p.m_fills, p.m_is_there, p.m_kept_as.c_str(), bits(at.x), bits(at.y), bits(at.z), entity.on, held.m_object.m_shown, held.m_object.m_on);
        Blackboard& board = g_game->m_board;
        bool there = false;
        std::printf("kept %s", board.get(section_of_level(), p.m_kept_as, &there) ? there ? "b1" : "b0" : "-");
        for (const char* const name : {"CurrentDNAMechID", "CurrentDNAMechScenario"})
            if (String text(""); board.get(kGame.hash(), StringId(name), &text)) std::printf(" s'%s'", text.c_str());
            else std::printf(" -");
        int32_t most = 0;
        std::puts(board.get(kGame.hash(), StringId("CurrentDNAMechMax"), &most) ? (" i" + std::to_string(most)).c_str() : " -");
    }

    CEntity entity;
    HeldModel held;
    CModelUpdaterComponent model;
    CHazarousPoolComponent* part = new CHazarousPoolComponent;      // the entity's to delete
};

void add_call(lua_State* L, const char* table, const char* function) {
    lua_newtable(L);
    lua_pushstring(L, (std::string(table) + "." + function).c_str());
    lua_pushcclosure(L, [](lua_State* state) {
        std::printf("script %s %s", lua_tostring(state, lua_upvalueindex(1)), lua_tostring(state, 1));
        if (lua_gettop(state) > 1) std::printf(" %d", lua_toboolean(state, 2));
        std::puts("");
        return 0;
    }, 1);
    lua_setfield(L, -2, function);
    lua_setglobal(L, table);
}

}  // namespace

int main() {
    build_classes();
    listen_to_sounds();
    crt::set_game_float_mode();
    g_game = static_cast<GameObject*>(std::calloc(1, sizeof(GameObject)));
    for (Blackboard* const board : {&g_game->m_board, &g_game->m_checkpoint_board}) new (board) Blackboard;
    g_game->m_scenario = StringId("s000");
    lua::g_state = lua::new_state();
    add_call(lua::g_state, "Scenario", "EnableHazarous");
    add_call(lua::g_state, "CurrentScenario", "OnHazarousPoolDrain");
    std::unique_ptr<Pool> pool;
    for (std::string line; std::getline(std::cin, line);) {
        Words given{std::istringstream(line)};
        std::string what;
        given.line >> what;
        if (what == "new") {
            pool.reset();
            g_game->m_board.lock(false), g_game->m_board.clear();
            pool = std::make_unique<Pool>(given);
            begin_panels();
        } else pool->obey(what, given);
        pool->show();
        say_sounds();
        say_panels();
        std::puts(".");
        std::fflush(stdout);
    }
}
