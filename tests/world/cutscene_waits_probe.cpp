// The cutscenes' manager beside the scene on the requests of tests/world/cutscene_waits.py, which has the original's side. stdin: a command to a line; stdout: what was called, what it keeps, and a line with a dot.
#include <algorithm>
#include <bit>
#include <cstdio>
#include <cstdlib>
#include <iostream>
#include <map>
#include <memory>
#include <new>
#include <sstream>
#include <string>
#include <vector>

#include "crt/arm_float.h"
#include "game/engine/game_object.h"
#include "game/engine/game_steps.h"
#include "game/input/input_queue.h"
#include "game/lua/script_garbage.h"
#include "game/reflection/class_table.h"
#include "game/world/component.h"
#include "game/world/cutscene.h"
#include "game/world/entity_lists.h"

extern "C" {
#include "lauxlib.h"
#include "lua.h"
}

using namespace msr;
using namespace msr::game;

namespace {

struct Seen {                                        // what of the manager is looked at
    bool& plays;
    Take& take;
    std::vector<EntityHandle>&steps, &soon;
    uint16_t& waits;
    String& script;
    InputListener& hears;
};
template <auto kPlays, auto kTake, auto kSteps, auto kSoon, auto kWaits, auto kScript, auto kHears, auto kPlay, auto kFinish>
struct Reached {
    friend Seen seen(Cutscenes& of) { return {of.*kPlays, of.*kTake, of.*kSteps, of.*kSoon, of.*kWaits, of.*kScript, of.*kHears}; }
    friend void play(Cutscenes& of, float delta) { (of.*kPlay)(delta); }
    friend void finish(Cutscenes& of) { (of.*kFinish)(); }
};
Seen seen(Cutscenes& of);
void play(Cutscenes& of, float delta);
void finish(Cutscenes& of);
template struct Reached<&Cutscenes::m_plays, &Cutscenes::m_take, &Cutscenes::m_stepped, &Cutscenes::m_stepped_soon, &Cutscenes::m_waits_for, &Cutscenes::m_heard_script, &Cutscenes::m_input, &Cutscenes::play, &Cutscenes::finish>;

std::vector<CEntity*> entities(6);
struct Act {
    bool adds;
    size_t other;
};
std::map<size_t, Act> acts;

size_t number(const CEntity* of) { return size_t(std::ranges::find(entities, of) - entities.begin()); }

CEntity& one(size_t which);

struct Noted : CComponent {
    ~Noted() override { std::ranges::replace(entities, entity, nullptr); }      // another is made in its place when it is asked for
    void step(float delta) override {
        const size_t its = number(entity);
        std::printf("steps %zu %x\n", its, std::bit_cast<uint32_t>(delta));
        if (const auto act = acts.find(its); act != acts.end()) act->second.adds ? g_cutscenes.step_too(one(act->second.other)) : g_cutscenes.step_no_more(one(act->second.other));
    }
};

CEntity& one(size_t which) {
    CEntity*& its = entities[which];
    if (!its) {
        its = new CEntity;
        its->name = StringId("one");
        its->add(std::make_unique<Noted>());
    }
    return *its;
}

void listed(const char* what, const std::vector<EntityHandle>& all) {
    std::printf("%s", what);
    for (const EntityHandle& each : all) each.get() ? std::printf(" %zu", number(each.get())) : std::printf(" -");
    std::puts("");
}

int says(lua_State* L) {
    const std::string name = lua_tostring(L, lua_upvalueindex(1));
    std::printf("script %s\n", name.c_str());
    if (name == "Scenario.again") g_cutscenes.wait_for(PlayerAction::kJump, String("Scenario.one"));
    return 0;
}

}  // namespace

int main() {
    build_classes();
    crt::set_game_float_mode();
    g_game = static_cast<GameObject*>(std::calloc(1, sizeof(GameObject)));
    lua_State* const L = lua::g_state = luaL_newstate();
    const std::pair<const char*, std::vector<const char*>> scripts[] = {{"Scenario", {"one", "two", "again"}}, {"guicallbacks", {"OnCutsceneFinished"}}};
    for (const auto& [table, functions] : scripts) {
        lua_newtable(L);
        for (const char* const each : functions) {
            lua_pushstring(L, (std::string(table) + "." + each).c_str());
            lua_pushcclosure(L, says, 1);
            lua_setfield(L, -2, each);
        }
        lua_setglobal(L, table);
    }
    const Seen its = seen(g_cutscenes);
    std::unique_ptr<InputQueue> queue;
    for (std::string line; std::getline(std::cin, line);) {
        std::istringstream words(line);
        std::string what, text;
        words >> what >> std::hex;
        const auto next = [&words] { uint32_t value = 0; return words >> value, value; };
        if (what == "layout") {
            for (const ButtonLayout::Row& each : kAnalogLayout.rows) std::printf("%x %x\n", bit_of(each.action), each.inputs);
            std::puts(".");
            std::fflush(stdout);
            continue;
        }
        if (what == "new") {
            g_cutscenes.end();
            queue = std::make_unique<InputQueue>();
            g_input_queue = queue.get();
            acts.clear(), game_entities().m_going.clear();
            for (CEntity* const each : std::vector(entities)) delete each;
        } else if (what == "take") {
            its.plays = true, its.take.m_is_under_way = next(), its.take.m_next = String(next() ? "another" : "");
        } else if (what == "adds") {
            g_cutscenes.step_too(one(next()));
        } else if (what == "removes") {
            g_cutscenes.step_no_more(one(next()));
        } else if (what == "goes") {
            game_entities().delete_later(one(next()));
        } else if (what == "ends") {
            CEntity* const its = &one(next());
            std::erase(game_entities().m_going, its);
            delete its;
        } else if (what == "acts") {
            const size_t which = next();
            words >> text;
            acts[which] = {text == "adds", next()};
        } else if (what == "waits") {
            const auto action = PlayerAction(next());
            words >> text;
            g_cutscenes.wait_for(action, String(text == "-" ? "" : text.c_str()));
        } else if (what == "presses") {
            InputMessage& message = its.hears.m_messages[its.hears.m_count++];
            message.m_event = InputEvent(next()), message.m_input = next();
        } else if (what == "play") {
            play(g_cutscenes, std::bit_cast<float>(next()));
        } else if (what == "finish") {
            finish(g_cutscenes);
        }
        listed("steps too", its.steps), listed("soon", its.soon);
        std::printf("waits %x '%s' for %x heard %u deaf %d listens %zu plays %d\n", its.waits, its.script.c_str(), its.waits ? its.hears.m_inputs : 0, its.hears.m_count, its.waits ? its.hears.m_deaf_steps : 0, queue->m_listeners.size(), its.plays);
        std::puts(".");
        std::fflush(stdout);
    }
}
