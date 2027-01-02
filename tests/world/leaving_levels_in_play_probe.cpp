// The game itself, without a window: levels that are left, and a Teleport Station that is come to. In Area 4 the script of each lava pool is told as the level goes, and looks for Samus: she is there still as she goes on to
// another level, and as the program ends. At a station's starting point she comes out of it, and can go. Four levels are come to twice, and nothing of the first time is in their scripts. The dump is MSR_DUMP's; saves go into a folder made for this.
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <map>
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

constexpr uint32_t kAsk = 60, kNext = 300, kStation = 600, kBack = 1000, kEnd = 1300, kLast = kEnd + 8 * 260, kDone = kLast + 300;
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
// Levels whose scripts keep something while they are there, each come to twice: what its script has the second time is what it had the first, as it is read anew.
struct Visit {
    const char *level, *start;
};
constexpr Visit kVisits[] = {{"s090_area9", "ST_FromArea10"}, {"s100_area10", "ST_FromArea09"}, {"s110_surfaceb", "ST_FromAreaSurfaceB"}, {"s000_surface", "ST_FromArea01"},
                             {"s090_area9", "ST_FromArea10"}, {"s100_area10", "ST_FromArea09"}, {"s110_surfaceb", "ST_FromAreaSurfaceB"}, {"s000_surface", "ST_FromArea01"}};
constexpr uint32_t kStays = 260, kLook = 250;
const StringId kOfBefore("OfTheLevelBefore");

// Its values by name, with how many a table has; then what is in the level and turned on.
std::string values_of(const char* level) {
    const std::string look = std::string("local all = {} for name, its in pairs(") + level + R"() do if type(its) ~= 'function' then
        local count = 0 if type(its) == 'table' then for _ in pairs(its) do count = count + 1 end its = 'table ' .. count end
        table.insert(all, name .. '=' .. (type(its) == 'userdata' and 'userdata' or tostring(its))) end end table.sort(all) return table.concat(all, ' '))";
    std::string all = luaL_dostring(lua::g_state, look.c_str()) ? "" : lua_tostring(lua::g_state, -1);
    return lua_settop(lua::g_state, 0), all;
}
// As its functions leave what they keep, and more.
void change_values(const char* level) {
    const std::string change = std::string("local its = ") + level + R"( its.OfTheLevelBefore = true its.bAfterOmegasKilledMusicChange = true its.sg_vignette_01_visible = true its.iMetroidTotalCountIncrements = 7
        its.fSafeFarPlaneFactor = 3 its.bAfterCredits = true)";
    check(!luaL_dostring(lua::g_state, change.c_str()), std::string("the script of ") + level + " is there");
    g_game->m_volatile_board.set(kOfBefore.hash(), kOfBefore, true);
}
bool script_is_there(const char* level) {
    lua_getglobal(lua::g_state, level);
    const bool there = lua_istable(lua::g_state, -1);
    return lua_pop(lua::g_state, 1), there;
}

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
    if (frame >= kEnd && frame < kLast) {
        static std::map<std::string, std::string> first;
        const size_t which = (frame - kEnd) / kStays;
        const Visit& its = kVisits[which];
        if ((frame - kEnd) % kStays == 0) go(its.level, its.start);
        if ((frame - kEnd) % kStays == kLook) {
            check(is_in(its.level), std::string("she is in ") + its.level);
            const std::string values = values_of(its.level);
            if (const auto [there, is_new] = first.try_emplace(its.level, values); is_new) std::printf("  %s\n", values.c_str());
            else check(there->second == values, std::string("its script has what it had the first time") + (there->second == values ? "" : ": " + values));
            if (which) check(!script_is_there(kVisits[which - 1].level) && !g_game->m_volatile_board.has_section(kOfBefore.hash()), "nothing is left of the script of the level before, nor of what was only for that");
            change_values(its.level);
            no_script_failed("there");
        }
    }
    if (frame == kLast) go(kArea4, kByLava);
    if (frame == kDone) check(is_in(kArea4) && lava_is_on(), "she is by the lava at the end"), no_script_failed("on the way to it");
    if (frame == kEnd - 1) check(is_in(kArea4) && lava_is_on(), "she is by the lava again"), no_script_failed("on the way");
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
        run_game(kDone + 1, input, *files, nullptr, &looks);
        script::on_report = {};
        no_script_failed("as the program ends in a level with lava");
    }
    std::filesystem::remove_all(folder);
    std::printf("%d right, %d wrong\n", right, wrong);
    if (right != 46 || wrong) std::fprintf(stderr, "%s%d right, %d wrong\n", wrong_ones.c_str(), right, wrong);
    return right == 46 && !wrong ? 0 : 1;
}
