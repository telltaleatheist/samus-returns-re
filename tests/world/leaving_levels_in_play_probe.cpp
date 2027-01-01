// The game itself, without a window: levels that are left, and a Teleport Station that is come to. In Area 4 the script of each lava pool is told as the level goes, and looks for Samus: she is there still as she goes on to
// another level, and as the program ends. At a station's starting point she comes out of it, and can go. The dump is MSR_DUMP's; saves go into a folder made for this.
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <random>
#include <string>

#include "lauxlib.h"
#include "lua.h"

#include "app/run_game.h"
#include "game/engine/game_object.h"
#include "game/engine/game_steps.h"
#include "game/file/pack_manager.h"
#include "game/lua/script_garbage.h"
#include "game/reflection/class.h"
#include "game/script/report.h"
#include "game/script/script_host.h"
#include "game/tunables/balance_file.h"
#include "game/world/entity_lists.h"
#include "game/world/input_component.h"
#include "game/world/teleporter_component.h"
#include "game/world/trigger_component.h"
#include "platform/fs/storages.h"

using namespace msr;
using namespace msr::game;

namespace {

constexpr uint32_t kAsk = 60, kNext = 300, kStation = 600, kBack = 1000, kEnd = 1300;
constexpr const char *kArea4 = "s040_area4", *kByLava = "ST_Gamma_001C_Checkpoint";
int right = 0, wrong = 0;
std::string wrong_ones, failed;

void check(bool good, const std::string& what) {
    std::printf("%s: %s\n", good ? "ok" : "WRONG", what.c_str());
    ++(good ? right : wrong);
    if (!good) wrong_ones += "WRONG: " + what + "\n";
}
void no_script_failed(const std::string& when) { check(failed.empty(), "no script fails " + when + (failed.empty() ? "" : ": " + failed)), failed.clear(); }

bool lava_is_on() {
    const CEntity* const pool = game_entities().find(StringId("TG_Lava_001"), EntityLists::kAsScripts);
    const auto* const its = pool ? dynamic_cast<const CTriggerComponent*>(pool->way(Way::kTrigger)) : nullptr;
    return its && its->m_was_on;
}
bool is_in(const char* level) { return g_game->m_scenario == StringId(level) && !g_game->m_scenario_is_loading && game_entities().m_player.get(); }
void go(const char* level, const char* start) { script::call("Game.LoadScenario", {"c10_samus", level, start, "", 1.0f}); }

void at_step(uint32_t frame) {
    if (frame == kAsk) {
        script::call("Init.InitGameBlackboard");
        for (const auto& [name, level] : {std::pair{"LE_Teleporter_04_01", kArea4}, std::pair{"LE_Teleporter_00_01", "s000_surface"}}) g_game->m_board.set(teleport_locations().hash(), StringId(name), String(level));
        g_game->ask_for_mode(String("INGAME"));
        g_game->ask_for_scenario(String("c10_samus"), String(kArea4), String(kByLava), StringId("samus"), 0, String(""), String(""));
        g_game->m_skip_recovery_once = true;
    }
    if (frame == kNext) {
        failed.clear();
        check(is_in(kArea4) && lava_is_on(), "she is in Area 4, by the lava");
        luaL_dostring(lua::g_state, "s040_area4.OnExit = function() told_of_exit = (told_of_exit or 0) + (Game.GetEntity('TG_Lava_001') and 1 or 100) end");
        go("s050_area5", "ST_SaveStation_001");
    }
    if (frame == kStation) {
        check(is_in("s050_area5"), "she goes to the level below");
        no_script_failed("as she leaves the lava's level");
        lua_getglobal(lua::g_state, "told_of_exit");
        const char* const told = lua_tostring(lua::g_state, -1);
        check(told && told == std::string("1"), "the level's script was told once that she leaves, while its things were there");
        lua_pop(lua::g_state, 1);
        go(kArea4, "ST_Teleporter_04_01");
    }
    static uint32_t came = 0, free = 0;
    if (frame > kStation + 1 && frame < kBack && is_in(kArea4)) {
        const auto* const input = dynamic_cast<const CInputComponent*>(game_entities().m_player.get()->way(Way::kInput));
        if (!came) came = frame, check(input->is_input_ignored(), "she comes out of the Teleport Station, and can't move yet");
        if (!free && !input->is_input_ignored()) free = frame;
    }
    if (frame == kBack) {
        check(came && free > came + 60 && free < came + 250, "she can after " + std::to_string(free - came) + " steps");
        go(kArea4, kByLava);
    }
    if (frame == kEnd) check(is_in(kArea4) && lava_is_on(), "she is by the lava again"), no_script_failed("on the way");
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
    const std::filesystem::path folder = std::filesystem::temp_directory_path() / ("msr-leaving-in-play-" + std::to_string(std::random_device()()));
    std::filesystem::remove_all(folder);
    std::filesystem::create_directories(folder);
    {
        const auto saves = open_save_files(folder.string() + "/");
        const auto files = file::start_files(rom.get(), saves.get());
        build_classes();
        if (!files->sets_read || !load_tunables(files->devices)) return std::fprintf(stderr, "the dump's files can't be read\n"), 1;
        PcInput input{ControlSettings{}};
        MadeUpInput looks{{}};
        script::on_report = [](const script::Report& report) {
            if (report.kind == script::Report::kCallFailed) failed += report.name + " ";
        };
        run_game(kEnd + 1, input, *files, nullptr, &looks);
        script::on_report = {};
        no_script_failed("as the program ends in a level with lava");
    }
    std::filesystem::remove_all(folder);
    std::printf("%d right, %d wrong\n", right, wrong);
    if (right != 9 || wrong) std::fprintf(stderr, "%s%d right, %d wrong\n", wrong_ones.c_str(), right, wrong);
    return right == 9 && !wrong ? 0 : 1;
}
