// The game itself, without a window, in the first level: its actors bring their scripts along, and Samus goes through the three tutorials there. In each place the script's function is called,
// the tutorial's part asks for its message, she does what it teaches by the stick and the buttons, the message is taken away, and as she leaves the place is gone for good. What scripts ask
// for that isn't ported is listed. The dump is MSR_DUMP's; saves go into a folder made for this.
#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <initializer_list>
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
#include "game/world/blocks.h"
#include "game/world/entity_lists.h"
#include "game/world/input_component.h"
#include "game/world/level_loading.h"
#include "game/world/movement.h"
#include "game/world/scenario.h"
#include "game/world/samus_movement.h"
#include "game/world/script_component.h"
#include "game/world/tutorial_component.h"
#include "game/world/tutorial_message.h"
#include "platform/fs/storages.h"

using namespace msr;
using namespace msr::game;

namespace {

constexpr uint32_t kAsk = 60, kPut = 200, kEach = 120, kHangs = 260;
struct Tutorial {
    const char* trigger;
    const char* table;
    Vector2 from, block;                                   // where she is put, and the block in her way
};
constexpr Tutorial kTutorials[] = {{"TG_Tutorial_Missile", "TutorialMissile", {630, 2526.6f}, {700, 2400}},
                                   {"TG_Tutorial_Aiming", "TutorialAiming", {1700, 2326.6f}, {2200, 2800}},
                                   {"TG_Tutorial_Shoot", "TutorialMissileAiming", {3300, 3026.6f}, {3700, 3500}}};
constexpr uint32_t kSteps = kPut + 3 * kEach + kHangs;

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

CTutorialComponent* tutorial_of(const Tutorial& its) {
    for (const EntityHandle& handle : static_cast<const Scenario*>(game_entities().m_scenario)->m_actors)
        if (const CEntity* const each = handle.get())
            for (CComponent* const part : each->parts)
                if (auto* const found = dynamic_cast<CTutorialComponent*>(part); found && found->m_trigger == its.trigger) return found;
    return nullptr;
}

Block* block_at(const Vector2& at) {
    for (const auto& group : g_level_blocks->m_groups)
        for (Block& each : group->m_blocks)
            if (each.m_at.x == at.x && each.m_at.y == at.y) return &each;
    return nullptr;
}

void look_around() {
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
    for (const Tutorial& each : kTutorials)
        check(actor(each.trigger) && tutorial_of(each) && block_at(each.block) && count_calls(each.table, "OnEnter") && count_calls(each.table, "OnExit"), std::string(each.table) + " has its two functions, its part and a block");
    check(begun.empty(), "none of them was called yet");
}

void next(uint32_t step, CEntity& samus) {
    static Vector3 start;
    static EntityHandle its_entity, its_trigger;
    static CTutorialComponent* part;
    static uint32_t hung = 0;
    if (step == 0) start = samus.place.place(), look_around();
    const uint32_t which = std::min(step / kEach, 2u), n = step - which * kEach;
    const Tutorial& now = kTutorials[which];
    const std::string table = now.table;
    auto* const input = dynamic_cast<CInputComponent*>(samus.way(Way::kInput));
    Block* const block = block_at(now.block);
    if (!input || !block) return;
    const auto push = [&](std::initializer_list<uint64_t> keys, float by) { for (const uint64_t key : keys) input->m_listener.take({key, InputEvent::kHeld, 0.0f, by}); };
    const auto press = [&](uint64_t key, uint32_t first, uint32_t last, uint32_t at) {
        if (at >= first && at <= last) input->m_listener.take({key, at == first ? InputEvent::kPressed : at < last ? InputEvent::kHeld : InputEvent::kReleased, 0.0f, 1.0f});
    };
    const auto is_done = [&](const char* how) { check(part->m_done == part->m_done_at && g_tutorial_message == TutorialMessage::kNone && its_trigger.get(), table + ": " + how + ", which counts, and the message is gone"); };
    const auto leaves = [&](uint32_t at) {
        if (at == 0) samus.put_at(start);
        if (at != 10) return;
        bool kept = false;
        const StringId name(which == 0 ? "entity_tutorial_missile_done" : "entity_tutorial_aiming_done");   // the last two share it, as nothing gives the last its own in a level
        check(begun[table + ".OnExit"] == 1 && !its_entity.get() && !its_trigger.get() && g_game->m_board.get(section_of_level(), name, &kept) && kept, table + ".OnExit was called once, and the place is gone for good");
        check(!g_level_blocks->m_listener, "nobody hears of blocks any more");
    };
    if (n == 0) {
        part = tutorial_of(now);
        if (!part) return check(false, table + " is there");
        for (const EntityHandle& handle : static_cast<const Scenario*>(game_entities().m_scenario)->m_actors) {
            if (handle.get() == part->entity) its_entity = handle;
            if (handle.get() == actor(now.trigger)) its_trigger = handle;
        }
        if (which == 2) g_level_blocks->set_state(*block, BlockState::kBroken, true);   // a missile opens that way in play
        samus.put_at({now.from.x, now.from.y, start.z});
    }
    if (which < 2) {
        if (n == 20) {
            check(begun[table + ".OnEnter"] == 1 && part->m_is_inside && part->m_done == 0, table + ".OnEnter was called once, and the tutorial has begun");
            check(g_tutorial_message == (which == 0 ? TutorialMessage::kMissile : TutorialMessage::kAiming), "it asks for its message");
            check(block->m_state != BlockState::kBroken, "a block is in her way");
        }
        if (n > 4 && n < 8) push({kInputStickX}, 1);
        if (which == 0) press(kInputR, 22, 45, n), press(kInputY, 32, 34, n);
        else {
            press(kInputL, 30, 70, n), press(kInputY, 60, 62, n);
            if (n > 31 && n < 70) push({kInputStickX, kInputStickXFull, kInputStickY, kInputStickYFull}, 0x1.6a09e6p-1f);
            if (n == 45) check(g_tutorial_message == TutorialMessage::kAimingHeld && part->m_done == 0, "while she aims it asks for the next");
        }
        if (n == 90) check(block->m_state == BlockState::kBroken, "she breaks it"), is_done("she broke a block");
        if (n >= 100) leaves(n - 100);
        return;
    }
    const auto* const movement = dynamic_cast<const CSamusMovement*>(samus.way(Way::kMovement));
    const bool hangs = movement && movement->m_moves_as == MovesAs::kHangs;
    if (!hung) {
        push({kInputStickX}, 1), press(kInputB, 20, 42, n);
        if (hangs) hung = n;
        if (n == 90) check(false, "she hangs from the edge");
        return;
    }
    const uint32_t since = n - hung;
    if (since == 120) check(begun[table + ".OnEnter"] == 1 && part->m_is_inside && hangs && g_tutorial_message == TutorialMessage::kNone, table + ".OnEnter was called once, and nothing is said while she hangs there for a short time");
    if (since == 160) check(hangs && part->m_done == 0 && g_tutorial_message == TutorialMessage::kMissileAiming, "after five seconds it asks for its message");
    press(kInputL, 165, 200, since);
    if (since > 166 && since < 200) push({kInputStickX, kInputStickXFull}, -0x1.6a09e6p-1f), push({kInputStickY, kInputStickYFull}, 0x1.6a09e6p-1f);
    if (since == 195) check(hangs, "she still hangs"), is_done("she aimed freely");
    if (since >= 205) leaves(since - 205);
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
    constexpr int kChecks = 27;
    std::printf("%d right, %d wrong\n", right, wrong);
    if (right != kChecks || wrong) std::fprintf(stderr, "%s%d right, %d wrong\n", wrong_ones.c_str(), right, wrong);
    return right == kChecks && !wrong ? 0 : 1;
}
