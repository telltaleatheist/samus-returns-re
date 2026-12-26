// The game itself, without a window, in the first level: its actors bring their scripts along, and Samus is held in each of the three triggers of the tutorials, whose functions for going
// in and out are then called. Each asks the tutorial's own part of an entity for the function of the same name, which isn't ported, and stops there. What scripts ask for that isn't ported
// is listed. The dump is MSR_DUMP's; saves go into a folder made for this.
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <map>
#include <random>
#include <string>
#include <utility>

#include "app/run_game.h"
#include "game/engine/game_object.h"
#include "game/engine/game_steps.h"
#include "game/file/pack_manager.h"
#include "game/lua/lua_api.h"
#include "game/lua/script_garbage.h"
#include "game/reflection/class.h"
#include "game/script/report.h"
#include "game/script/script_host.h"
#include "game/tunables/balance_file.h"
#include "game/world/entity_lists.h"
#include "game/world/movement.h"
#include "game/world/scenario.h"
#include "game/world/script_component.h"
#include "platform/fs/storages.h"

using namespace msr;
using namespace msr::game;

namespace {

constexpr uint32_t kAsk = 60, kPut = 200, kHold = 60;
struct Tutorial {
    const char* trigger;
    const char* table;
};
constexpr Tutorial kTutorials[] = {{"TG_Tutorial_Missile", "TutorialMissile"}, {"TG_Tutorial_Aiming", "TutorialAiming"}, {"TG_Tutorial_Shoot", "TutorialMissileAiming"}};
constexpr uint32_t kSteps = kPut + (2 * std::size(kTutorials) + 1) * kHold;

int right = 0, wrong = 0;
std::string wrong_ones;
uint32_t step_now = 0;
std::map<std::string, int> begun;                          // the tutorials' functions
std::string runs = "no tutorial";                          // the one that runs now
std::map<std::string, std::string> failed;                 // each with Lua's words

void check(bool good, const std::string& what) {
    std::printf("%s: %s\n", good ? "ok" : "WRONG", what.c_str());
    ++(good ? right : wrong);
    if (!good) wrong_ones += "WRONG: " + what + "\n";
}

// Stands before a script's function, which it goes on with: its name, then the function.
int counted(lua_State* L) {
    const std::string name = lua_tostring(L, lua_upvalueindex(1));
    ++begun[name];
    runs = name;
    lua_pushvalue(L, lua_upvalueindex(2));
    lua_insert(L, 1);
    lua_call(L, lua_gettop(L) - 1, LUA_MULTRET);
    runs = "no tutorial";
    return lua_gettop(L);
}

bool count_calls(const char* table, const char* function) {
    lua_State* const L = lua::g_state;
    const std::string name = std::string(table) + "." + function;
    if (!script::find_function(L, name.c_str())) return false;
    lua_getfield(L, LUA_GLOBALSINDEX, table);
    lua_pushstring(L, name.c_str());
    lua_pushvalue(L, -3);
    lua_pushcclosure(L, counted, 2);
    lua_setfield(L, -2, function);
    lua_pop(L, 2);
    return true;
}

const CEntity* actor(const char* name) {
    for (const EntityHandle& handle : static_cast<const Scenario*>(game_entities().m_scenario)->m_actors)
        if (const CEntity* const each = handle.get(); each && each->name == StringId(name)) return each;
    return nullptr;
}

void next(uint32_t step, CEntity& samus) {
    static Vector3 start;
    if (step == 0) {
        start = samus.place.place();
        int with = 0, loaded = 0;
        for (const EntityHandle& handle : static_cast<const Scenario*>(game_entities().m_scenario)->m_actors) {
            const CScriptComponent* const its = handle.get() ? script_of(*handle.get()) : nullptr;
            if (!its || !*its->m_name.c_str()) continue;
            ++with;
            lua_getfield(lua::g_state, LUA_GLOBALSINDEX, its->m_name.c_str());
            loaded += lua_istable(lua::g_state, -1);
            lua_pop(lua::g_state, 1);
        }
        std::printf("  %d actors with a script of their own\n", with);
        check(with && loaded == with, "the actors' scripts are there");
        for (const Tutorial& each : kTutorials) check(actor(each.trigger) && count_calls(each.table, "OnEnter") && count_calls(each.table, "OnExit"), std::string(each.table) + " has its two functions");
        check(begun.empty(), "none of them was called yet");
    }
    const uint32_t part = step / kHold;
    const Tutorial* const in = part % 2 && part / 2 < std::size(kTutorials) ? &kTutorials[part / 2] : nullptr;
    const CEntity* const trigger = in ? actor(in->trigger) : nullptr;
    samus.put_at(trigger ? trigger->place.place() : start);
    dynamic_cast<CMovementComponent*>(samus.way(Way::kMovement))->set_speed({0, 0, 0});
    if (step % kHold != kHold - 1 || part == 0) return;
    const char* const table = kTutorials[(part - 1) / 2].table;
    const std::string function = std::string(table) + (in ? ".OnEnter" : ".OnExit");
    const std::string stops = std::string("Property '") + (in ? "OnEnter" : "OnExit") + "' not found";
    check(begun[function] == 1 && failed[function].ends_with(stops), function + " was called once, and asked for the function of the tutorial's part");
}

void at_step(uint32_t frame) {
    GameObject& game = *g_game;
    step_now = frame;
    if (frame == kAsk) {
        check(script::call("Init.InitGameBlackboard"), "the game's script fills the blackboard for a new game");
        game.ask_for_mode(String("INGAME"));
        game.ask_for_scenario(String("c10_samus"), String("s000_surface"), String("StartPoint0"), StringId("samus"), 0, String(""), String(""));
        game.m_skip_recovery_once = true;       // the game would restart first
    }
    if (CEntity* const samus = frame >= kPut ? game_entities().m_player.get() : nullptr) next(frame - kPut, *samus);
}

}  // namespace

// The run asks this one each step what is pressed; here it looks instead.
msr::MadeUpInput::~MadeUpInput() = default;
void msr::MadeUpInput::step(uint32_t frame, PcInput&) { at_step(frame); }

int main() {
    const char* const dump = std::getenv("MSR_DUMP");
    std::string why;
    const auto rom = dump ? open_dump_files(dump, &why) : nullptr;
    if (!rom) return std::fprintf(stderr, "MSR_DUMP can't be read: %s\n", why.c_str()), 1;
    const std::filesystem::path folder = std::filesystem::temp_directory_path() / ("msr-scripts-in-play-" + std::to_string(std::random_device()()));
    std::filesystem::create_directories(folder);
    script::on_report = [](const script::Report& report) {
        std::printf("  step %u, %s: ", step_now, runs.c_str());
        if (report.kind == script::Report::kNotPorted) std::printf("asks for %s, 0x%06X, which isn't ported\n", report.name.c_str(), report.address);
        else std::printf("%s %s: %s\n", report.kind == script::Report::kLoadFailed ? "can't load" : "an error in", report.name.c_str(), report.detail.c_str()), failed[report.name] = report.detail, runs = "no tutorial";
    };
    {
        const auto saves = open_save_files(folder.string() + "/");
        const auto files = file::start_files(rom.get(), saves.get());
        build_classes();
        if (!files->sets_read || !load_tunables(files->devices)) return std::fprintf(stderr, "the dump's files can't be read\n"), 1;
        PcInput input{ControlSettings{}};
        MadeUpInput looks{{}};
        run_game(kSteps, input, *files, nullptr, &looks);
    }
    script::on_report = {};
    std::filesystem::remove_all(folder);
    constexpr int kChecks = 12;
    std::printf("%d right, %d wrong\n", right, wrong);
    if (right != kChecks || wrong) std::fprintf(stderr, "%s%d right, %d wrong\n", wrong_ones.c_str(), right, wrong);
    return right == kChecks && !wrong ? 0 : 1;
}
