// The cutscenes' manager on the requests of tests/world/cutscene_play.py, which has the original's side. The source of the game is compiled into this program with the takes' scenes, the fades, the sounds and the
// menu stood in for by ones that say what they are told. stdin: a request to a line; stdout: what was called, what the manager keeps, and a line with a dot.
#include <algorithm>
#include <bit>
#include <cstdio>
#include <cstdlib>
#include <iostream>
#include <map>
#include <memory>
#include <set>
#include <sstream>
#include <string>
#include <vector>

#include "crt/arm_float.h"
#include "game/combat/shots.h"
#include "game/data/file_reader.h"
#include "game/engine/blackboard.h"
#include "game/engine/fades.h"
#include "game/engine/game_object.h"
#include "game/engine/game_steps.h"
#include "game/graphics/drawer.h"
#include "game/input/input_queue.h"
#include "game/lua/script_garbage.h"
#include "game/menus/ingame_menu.h"
#include "game/reflection/class_table.h"
#include "game/script/script_host.h"
#include "game/sound/game_music.h"
#include "game/sound/game_sounds.h"
#include "game/sound/sound_player.h"
#include "game/world/ability_component.h"
#include "game/world/aim_component.h"
#include "game/world/component.h"
#include "game/world/entity.h"
#include "game/world/entity_lists.h"
#include "game/world/gun_component.h"
#include "game/world/input_component.h"
#include "game/world/life_component.h"
#include "game/world/player_change.h"
#include "game/world/player_life.h"
#include "game/world/projectile_movement.h"
#include "game/world/samus_movement.h"
#include "game/world/scenario.h"
#include "game/world/scenario_entities.h"
#define private public
#include "game/world/cutscene.h"
#undef private

extern "C" {
#include "lauxlib.h"
#include "lua.h"
}

namespace msr::game {
namespace {

uint32_t bits(float value) { return std::bit_cast<uint32_t>(value); }
bool is_skipping();

struct ShimLife : CComponent { float m_life = 1; };
struct ShimInput : CComponent {
    void hear_nothing() { std::puts("the player's parts hear that it begins"); }
    void hear_again() { std::puts("the player's parts hear that it is over"); }
};
struct ShimRectangle { bool m_is_fading = false; };
struct ShimFade {
    void fade_out(float seconds, float alpha, const float*, bool holds) { std::printf("fades out %x %x %d in a skip %d\n", bits(seconds), bits(alpha), holds, is_skipping()); }
    void fade_in(float delay, float seconds, float alpha, const float*) { std::printf("fades in %x %x %x in a skip %d\n", bits(delay), bits(seconds), bits(alpha), is_skipping()); }
    void drop_fade_in() { std::puts("drops the fade in"); }
    ShimRectangle rectangle;
    ShimRectangle* m_rectangle = &rectangle;
    bool m_is_out = false, m_fade_in_waits = false;
};
struct ShimMenu {
    void tell_of_skip(bool tells) { told = tells; }
    bool told = false;
};
struct ShimMenuRef {
    ShimMenu menu;
    ShimMenu* get() { return &menu; }
};
struct ShimGame {
    void ease_speed(float to, float seconds) { std::printf("speed %x %x\n", bits(to), bits(seconds)); }
    Blackboard m_profile_board, m_board, m_checkpoint_board;
    ShimFade m_first_fade;
    ShimMenuRef m_menu_of_play;
};
ShimGame& shim_game() { static ShimGame* const its = new ShimGame; return *its; }
struct { bool m_about_camera = false; } shim_drawer;
struct ShimSounds {
    void end_all(bool a, bool b) { std::printf("sounds end %d %d\n", a, b); }
} shim_sounds;
struct ShimShots {
    void end_all() { std::puts("shots end"); }
} shim_shots;
void shim_music(unsigned, unsigned, float seconds) { std::printf("music ends %x\n", bits(seconds)); }
void shim_samus(ShimGame&, bool, bool, StandsUp, const StringId&, bool) {}
void shim_ball(ShimGame&, bool, bool) {}

const float no_time = 0;
struct ShimLists : EntityLists {
    ShimLists() : EntityLists(no_time) {}
    void settle() { std::puts("settles"); }
};
ShimLists& shim_lists() { static ShimLists* const its = new ShimLists; return *its; }

}  // namespace
}  // namespace msr::game

#define ScreenFade ShimFade
#define CIngameMenu ShimMenu
#define CLifeComponent ShimLife
#define CInputComponent ShimInput
#define g_game (&shim_game())
#define g_drawer (&shim_drawer)
#define g_sounds (&shim_sounds)
#define g_shots shim_shots
#define stop_music(what, then, seconds) shim_music(0, 0, seconds)
#define ask_for_samus shim_samus
#define ask_for_ball shim_ball
#define game_entities shim_lists
#include "../../src/game/world/cutscene.cpp"   // NOLINT

namespace msr::game {
namespace {

bool is_skipping() { return g_cutscenes.is_skipping(); }

struct Kept {                                        // a take as its file has it, and how it goes
    Take take;
    uint32_t steps = 1, left = 0;
    bool stays = false;                              // a skip doesn't end it
};
std::map<std::string, Kept> files;
Kept& of(const Take& take) { return files.at(take.m_name.c_str()); }

std::vector<CEntity*> entities;
std::map<std::string, std::string> launches;         // the take that a script launches

struct Noted : CComponent {
    explicit Noted(size_t which) : number(which) {}
    void step(float delta) override { std::printf("steps %zu %x\n", number, bits(delta)); }
    size_t number;
};

void over(Take& take) { take.m_is_over = true, take.m_is_under_way = false; }

int says(lua_State* L) {
    const std::string name = lua_tostring(L, lua_upvalueindex(1));
    std::printf("script %s", name.c_str());
    for (int i = 1; i <= lua_gettop(L); ++i) lua_isboolean(L, i) ? std::printf(" %d", lua_toboolean(L, i)) : std::printf(" %s", lua_tostring(L, i));
    std::puts("");
    if (const auto at = launches.find(name); at != launches.end()) {
        const std::string what = at->second;
        launches.erase(at);
        g_cutscenes.launch(String(what.c_str()));
    }
    return 0;
}

}  // namespace

CastMember::~CastMember() = default;
bool Take::counts_as_played() const { return !m_can_be_skipped; }
bool Take::someone_stands_for_player() const { return false; }
void Take::begin() { std::printf("begins %s\n", m_name.c_str()), m_is_under_way = true, m_is_over = false, of(*this).left = of(*this).steps; }
void Take::step(float delta) {
    std::printf("plays %s %x\n", m_name.c_str(), bits(delta));
    if (m_is_under_way && delta > 0 && --of(*this).left == 0) over(*this);
}
void Take::end() { std::printf("ends %s\n", m_name.c_str()); }
bool Take::skip() {
    std::printf("skips %s\n", m_name.c_str());
    if (m_is_under_way && !of(*this).stays) over(*this);
    return m_is_over;
}
void Take::pass() {}
void Take::show_actor(const String&, bool, bool) {}
Vector3 Take::ear_between(const Vector3& from, const Vector3&) { return from; }

}  // namespace msr::game

using namespace msr;
using namespace msr::game;

namespace {

struct Words {
    std::istringstream from;
    uint32_t operator()() { uint32_t value = 0; return from >> std::hex >> value, value; }
    std::string text() { std::string its; return from >> its, its == "-" ? "" : its; }
};

void begin() {
    g_cutscenes.end();
    files.clear(), launches.clear();
    ShimGame& game = shim_game();
    for (Blackboard* const each : {&game.m_profile_board, &game.m_board, &game.m_checkpoint_board}) each->clear();
    game.m_first_fade = ShimFade();
    game.m_first_fade.m_rectangle = &game.m_first_fade.rectangle;
    game.m_menu_of_play.menu.told = shim_drawer.m_about_camera = false;
    shim_lists().m_scenario->m_in_flight.clear(), shim_lists().m_player = EntityHandle();
    entities.clear();
    for (size_t i = 0; i < 4; ++i) entities.emplace_back(new CEntity)->add(std::make_unique<Noted>(i));
    g_cutscenes.start([](const String& name, Take& take) {
        const auto at = files.find(name.c_str());
        if (at == files.end()) return false;
        take = at->second.take;
        return true;
    });
}

void kept(Words& next) {
    const std::string name = next.text();
    Kept& its = files[name];
    its.take.m_name = String(name.c_str()), its.take.m_next = String(next.text().c_str());
    for (String* const each : {&its.take.m_end_script, &its.take.m_last_script}) *each = String(next.text().c_str());
    for (bool* const each : {&its.take.m_can_be_skipped, &its.take.m_about_camera, &its.take.m_ends_music, &its.take.m_comes_back}) *each = next();
    its.take.m_enter_factor = std::bit_cast<float>(next());
    its.steps = next(), its.stays = next();
    its.take.m_actors.emplace_back().m_plays = std::make_shared<CastMember>(nullptr);
}

void player(Words& next) {
    static CEntity* const its = new CEntity;
    static ShimLife* const life = new ShimLife;
    static ShimInput* const input = new ShimInput;
    const uint32_t how = next();                     // 0: nobody, 1: without a life part, 2: with one
    its->ways[size_t(Way::kInput)] = input;
    its->ways[size_t(Way::kLife)] = how == 2 ? life : nullptr;
    life->m_life = std::bit_cast<float>(next());
    shim_lists().m_player = how ? EntityHandle(its) : EntityHandle();
}

void listed(const char* what, const std::vector<EntityHandle>& all) {
    std::printf(" %s", what);
    for (const EntityHandle& each : all) std::printf(" %d", int(std::ranges::find(entities, each.get()) - entities.begin()));
}

void show() {
    Cutscenes& its = g_cutscenes;
    std::printf("take '%s' skips %d dark %x asks %x told %d %d about %d", its.m_plays ? its.m_take.m_name.c_str() : "", its.m_skips, bits(its.m_dark_in), bits(its.m_asks_for), shim_game().m_menu_of_play.menu.told,
                its.m_player_told, shim_drawer.m_about_camera);
    listed("steps too", its.m_stepped), listed("soon", its.m_stepped_soon);
    std::printf(" going");
    for (const CEntity* const each : entities) std::printf(" %d", each->is_going);
    std::puts("");
    static const StringId kPlayed("PlayedCutscenes");
    for (Blackboard* const board : {&shim_game().m_board, &shim_game().m_checkpoint_board}) {
        std::printf("played");
        for (const auto& [name, file] : files)
            if (bool was = false; board->get(kPlayed.hash(), StringId(name.c_str()), &was)) std::printf(" %s %d", name.c_str(), was);
        std::puts("");
    }
    std::puts(".");
    std::fflush(stdout);
}

}  // namespace

int main() {
    build_classes();
    crt::set_game_float_mode();
    shim_lists().m_scenario = new Scenario(shim_lists(), StringId("level"), StringId("scenario"));
    lua_State* const L = lua::g_state = luaL_newstate();
    const std::pair<const char*, std::vector<const char*>> scripts[] = {{"Scenario", {"one", "two", "last"}}, {"guicallbacks", {"OnCutsceneStarted", "OnCutsceneFinished"}}};
    for (const auto& [table, functions] : scripts) {
        lua_newtable(L);
        for (const char* const each : functions) {
            lua_pushstring(L, (std::string(table) + "." + each).c_str());
            lua_pushcclosure(L, says, 1);
            lua_setfield(L, -2, each);
        }
        lua_setglobal(L, table);
    }
    for (std::string line; std::getline(std::cin, line);) {
        Words next{std::istringstream(line)};
        const std::string what = next.text();
        if (what == "new") begin();
        else if (what == "file") kept(next);
        else if (what == "player") player(next);
        else if (what == "finished") shim_game().m_profile_board.set(StringId("SETTINGS").hash(), StringId("GAME_COMPLETED"), next() != 0);
        else if (what == "played") {
            const std::string name = next.text();
            shim_game().m_board.set(StringId("PlayedCutscenes").hash(), StringId(name.c_str()), next() != 0);
        } else if (what == "fade") shim_game().m_first_fade.m_is_out = next(), shim_game().m_first_fade.rectangle.m_is_fading = next();
        else if (what == "flies") {
            auto* const its = static_cast<CWeaponMovement*>(std::calloc(1, sizeof(CWeaponMovement)));
            its->entity = entities[next()];
            shim_lists().m_scenario->m_in_flight.push_back(its);
        } else if (what == "adds") g_cutscenes.step_too(*entities[next()]);
        else if (what == "script") {
            const std::string name = next.text();
            launches[name] = next.text();
        } else if (what == "launch") g_cutscenes.launch(String(next.text().c_str()));
        else if (what == "change") g_cutscenes.change(String(next.text().c_str()));
        else if (what == "ask") g_cutscenes.ask_to_skip();
        else if (what == "step") g_cutscenes.step(std::bit_cast<float>(next()));
        show();
    }
}
