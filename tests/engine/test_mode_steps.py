"""The calls that scripts have put off, in each mode's step: made with the step it was given, and its own answer to whether
the game is paused. The rest of a mode's step isn't ported, so the original's ends where that call is made. And which music a
mode has, that it says first of all as it is entered: the original's enter ends there too."""
import itertools

from engine.game_object_calls import BOARDS, arrange, game, text
from engine.calls import Calls
from harness.differential import Case, Object, differential
from harness.floats import bits
from harness.names import Names

UPDATE, MADE = 0x3E0F28, 0x07610800
MUSIC, MUSIC_CHANGES = 0x07611000, 0x159934
SAVED = ["sp", *(f"r{i}" for i in range(4, 12)), *(f"d{i}" for i in range(8, 16))]
SOURCES = ["src/game/engine/mode_steps.cpp", "src/game/engine/game_modes.cpp", "src/game/base/string.cpp",
           "src/game/reflection/class.cpp", *BOARDS]


def begin(calls, case):
    arrange(calls, case)
    calls.write(0x76F2B4, MADE)                    # the list of the calls
    calls.write(0x76F314, calls.there(case.arguments[2]))
    calls.write(0x76F2C8, MUSIC)
    calls.kept = {name: calls.reg(name) for name in [*SAVED, "lr"]}


def update(calls):
    calls.expect("list", calls.reg("r0"), MADE)
    calls.note(f"update {calls.reg('s0'):08X} {calls.reg('r1')}")
    return end(calls)


def music_changes(calls):
    calls.note(f"choose_mode_sounds {calls.word(MUSIC + 0x34)}")
    return end(calls)


def end(calls):
    """Out of the whole function, as if it were over."""
    for name in SAVED:
        calls.set(name, calls.kept[name])
    calls.set("pc", calls.kept["lr"])
    return calls.RUN


QUIET = (0x13CEE4, 0x26CD94, 0x1802CC, 0x5E1160, 0x19B2E4)       # what comes before it
CALLS = {**{a: (None, "") for a in QUIET}, UPDATE: update, MUSIC_CHANGES: music_changes, 0x44A2FC: lambda calls: calls.given("menus_pause_game")}
GLUE = """
#include "game/engine/game_object.h"
#include "game/engine/game_steps.h"
#include "game/script/script_host.h"
using namespace msr;
void calls_during(const char*) {}
static const game::GameObject* tested;
namespace msr::script {
ScriptHost* g_script_host;
void make_delayed_calls(float delta, bool only_gui) { note("update %08X %d", shown(delta), only_gui); }
bool call(const char*, std::initializer_list<ScriptValue>) { return true; }
}
namespace msr::game {
GameObject* g_game;
bool scenario_is_loading() { return tested->m_scenario_is_loading; }
bool menus_pause_game() { return given("menus_pause_game") != 0; }
void choose_mode_sounds(int32_t number) { note("choose_mode_sounds %d", number); }
void let_world_move(bool) {}
bool free_camera_has_controls() { return false; }
void skip_cutscene() {}
void make_main_camera() {}
void let_camera_go() {}
void make_menu_of_play(ObjectRef&) {}
void tell_of_metroids() {}
void take_away_menu_of_play(ObjectRef&) { note("takes the menu away"); }
void stop_cancel_hum() { note("stops the hum"); }
void unload_all(unsigned what) { note("unloads %u", what); }     // its enter and leave alone do these six
bool cutscene_is_playing() { return false; }
bool cutscene_counts_as_played() { return false; }
void step_played_cutscene(float) {}
void call_59CD00() {}
void count_time_played() {}                                      // after the calls too: tests/script/message_window.py
void step_entities(float) {}                                     // after the calls, so not compared
void step_shots(float) {}
void step_pooled_pictures(float) {}
void step_attack_turns(float) {}
void IngameMode::step_end(float) {}                              // while the player dies, which she doesn't here
void MainMenuMode::enter(const String&) {}                       // in a file of its own, tests/script/menu_scripts.py
void MainMenuMode::leave(const String&) {}
void IngameMenuMode::step(float) {}                              // in a file of their own, test_menu_modes.py
void IngameMenuMode::enter(const String&) {}
void IngameMenuMode::leave(const String&) {}
void MapMenuMode::step(float) {}
void MapMenuMode::enter(const String&) {}
void MapMenuMode::leave(const String&) {}
void CreditsMode::step(float) {}                                 // tests/script/credits_names.py
void CreditsMode::enter(const String&) {}
void CreditsMode::leave(const String&) {}
void CreditsMode::on_start() {}
void CreditsMode::v44() {}
}
extern "C" void ours(game::GameMode* mode, float delta, const game::GameObject* object) {
    tested = object;
    static_cast<game::KIND*>(mode)->KIND::step(delta);
}
"""
DELTAS = (1 / 30, 0.0, -0.5, bits(0x7FC00000))


def steps(address, kind, **members):
    def cases(rng):
        for delta, loading, menus, *values in itertools.product(DELTAS, (0, 1), (0, 1), *members.values()):
            yield Case(Object(kind, m_name=text("NAME"), **dict(zip(members, values))), delta, game(m_scenario_is_loading=loading),
                       answers={"menus_pause_game": [menus]})
    cases.__name__ = f"mode_step_{kind}_{address:08X}"
    differential(address, takes=["pointer", "f32", "pointer"], returns="void", sources=SOURCES,
                 additions=[Calls(CALLS, at=address, before=begin), Names()], glue=GLUE.replace("KIND", kind))(cases)


steps(0x002513FC, "IngameMode", m_paused=(0, 1), m_menu=(dict(link_=None),))
steps(0x002AEFBC, "MainMenuMode")
steps(0x002A68DC, "CutsceneMode", m_paused=(0, 1))
steps(0x002729B4, "LoadingMode", m_paused=(0, 1))

ENTERS = GLUE[:GLUE.index('extern "C"')] + """
extern "C" void ours(game::GameMode* mode, const String* previous, const game::GameObject*) { static_cast<game::KIND*>(mode)->KIND::enter(*previous); }
"""


def enters(address, kind, own):
    def cases(rng):
        for name, previous in itertools.product((own, "MAP_MENU", "NAME"), ("INGAME", "INGAME_MENU", "MAP_MENU", "LOADING", "MAINMENU", "CREDITS", "")):
            yield Case(Object(kind, m_name=text(name)), Object("String", **text(previous)), game())
    cases.__name__ = f"mode_enter_{kind}_{address:08X}"
    differential(address, takes=["pointer", "pointer", "pointer"], returns="void", sources=SOURCES,
                 additions=[Calls(CALLS, at=address, before=begin), Names()], glue=ENTERS.replace("KIND", kind))(cases)


enters(0x00251748, "IngameMode", "INGAME")
enters(0x002DA83C, "IntroLogosMode", "INTRO_LOGOS")
enters(0x00272A70, "LoadingMode", "LOADING")
enters(0x002A6C70, "CutsceneMode", "CUTSCENE")


# --- INGAME is left: for a menu all stays, for the credits its own menu goes, for anything else the level too ---
MENU = 0x07611800
LEFT_OUT = (0x13CEE4, 0x523120, 0x26BEE0, 0x37F778, 0x44A1AC, 0x250B04, 0x16CC58, 0x14E320)     # the buttons' state, the focus and the like, which ours has elsewhere


def begin_leave(calls, case):
    begin(calls, case)
    for at in (0x76F360, 0x76F300, 0x76F290, 0x76F32C):
        calls.write(at, MUSIC)
    calls.write(MENU + 8, MENU)                     # a menu is there, for its HUD's hum
    calls.hud = calls.word(calls.object + 0x5C)
    calls.write(calls.object + 0x5C, MENU)


def stops_hum(calls):
    calls.write(calls.object + 0x5C, calls.hud)     # as both had it
    calls.note("stops the hum")


def leaves_level(calls):
    """Before LOADING: the level goes here, with bits of its own. Ours lets it go as the next one is read."""
    at = calls.there(calls.case.arguments[2]) + 0x310
    calls.expect("what to unload", calls.word(at), 6)
    calls.write(at, 0)


LEAVES = {**{a: (None, "") for a in LEFT_OUT}, 0x4FC730: stops_hum, 0x132594: leaves_level, 0x24EFA0: lambda calls: calls.note("takes the menu away"),
          0x10D144: lambda calls: calls.note(f"unloads {calls.word(calls.reg('r0') + 0x310)}")}


@differential(0x0025194C, takes=["pointer", "pointer", "pointer"], returns="void", sources=SOURCES, additions=[Calls(LEAVES, at=0x0025194C, before=begin_leave), Names()],
              glue=GLUE[:GLUE.index('extern "C"')] + """
extern "C" void ours(game::IngameMode* mode, const String* next, game::GameObject* object) {
    game::g_game = object;
    mode->leave(*next);
    game::g_game = nullptr;
}
""")
def mode_leave_IngameMode_0025194C(rng):
    for next in "LOADING", "INGAME_MENU", "MAP_MENU", "CREDITS", "MAINMENU", "CUTSCENE", "RECOVERY", "INGAME", "", "loading", "MAP_MENU ":
        yield Case(Object("IngameMode", m_name=text("INGAME"), m_menu=dict(link_=None)), Object("String", **text(next)), game(m_unload=0))
