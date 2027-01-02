"""The loading of a level against the original's (0x00116450, with 0x00130790 and 0x0012F9F0 in it): the order of its steps, each a
note of the call and of the file or name it is given; what is asked of the level and the player is answered by the case."""
import itertools
import zlib

from engine.calls import PAGE, Calls
from harness.differential import Block, Case, Global, Object, differential
from harness.heap import Heap
from harness.memory import NO_NAME
from harness.names import Names

OTHER, SOUND, PLAYER, HANDLE, ENTITY, CAMERA, SCENARIO, NODES, TEXTS, LISTS = (PAGE + 0x1000 * i for i in (1, 3, 5, 6, 7, 8, 9, 10, 11, 12))
MODE_VTABLE, V44 = PAGE + 0x800, PAGE + 0x10
LOADS, START = range(0x130790, 0x132594), range(0x12F9F0, 0x1300C8)
SINGLETONS = [0x76F218, 0x76F220, 0x76F228, 0x76F240, 0x76F250, 0x76F268, 0x76F270, 0x76F278, 0x76F280, 0x76F28C, 0x76F2A0, 0x76F2B4,
              0x76F2C8, 0x76F2E0, 0x76F300, 0x76F360, 0x76F368]
# Names that the original's static constructors make.
NAMES = {0x708AAC: "PLAYER", 0x7087CC: "LevelID", 0x708C70: "ScenarioID", 0x708DD8: "StartPoint", 0x7087D8: "LIFE", 0x708DD4: "STARTPOINT",
         0x707EA0: "BABYHATCHLINGCREATION", 0x708C44: "s110_surfaceb", 0x708C04: "s000_surface"}


# --- the original's side ---
class Steps(Calls):
    def done_in(self, name):
        """`during`: a case's load is told to stop in that step."""
        if self.case.given.get("during", {}).get(name):
            self.uc.mem_write(self.object + 0x1378, b"\1")
        return False


def name_at(calls, at):
    return calls.text(calls.word(calls.word(at)))


def noted(name, *kinds, returns=0):
    """A step's row: registers with how each is shown."""
    def step(calls):
        shown = []
        for register, kind in kinds:
            value = calls.reg(register)
            if isinstance(kind, int):
                calls.expect(f"{register} of {name}", value, kind)
            else:
                shown.append({"string": calls.string, "text": calls.text, "name": lambda v: name_at(calls, v), "word": lambda v: f"{v:08X}"}[kind](value))
        calls.note(" ".join([name, *shown]))
        calls.done_in(name)
        return returns(calls) if callable(returns) else returns
    return step


def answered(name, there=1):
    return lambda calls: there if calls.given(name) else 0


def quiet(_calls):
    return 0


def script(calls):
    function, kinds = calls.text(calls.reg("r0")), calls.text(calls.reg("r1"))
    stack = calls.reg("sp")
    values = [calls.reg("r2"), calls.reg("r3"), calls.word(stack), calls.word(stack + 4)]
    calls.note(" ".join(["call", function, *(calls.text(v) if k == "s" else k + str(v) for k, v in zip(kinds, values))]))
    calls.done_in(function)
    return 0 if calls.given(f"{function} fails") else 1


def make_player(calls):
    calls.note("make_player")
    if calls.given("make_player_works"):
        calls.write(calls.object + 0xF0, HANDLE)


def mount(calls):
    """Which also keeps the name of the set; ours has that in the loading itself."""
    calls.note(f"mount_level_packs {name_at(calls, calls.reg('r1'))}")
    calls.set("r0", calls.object + 0x31C)
    calls.set("pc", 0x1D0DD4)                                    # one name set to another
    return calls.RUN


def leave(calls):
    calls.note("leave_scenario")
    calls.write(calls.object + 0x318, 0)


def text_for_loading(calls):
    calls.write(calls.reg("r0"), 0, 0, 0, 0, 0xFFFFFFFF)          # a String, never used


def section(calls):
    calls.write(calls.reg("r0"), NO_NAME)


def start_point(calls):
    calls.expect("the name asked for", name_at(calls, calls.reg("r1")), calls.string(calls.object + 0x2B0))
    return ENTITY if calls.reg("lr") in LOADS and calls.given("start_point_is_there") else 0


def put_player(calls):
    calls.expect("whose place", calls.reg("r0"), ENTITY)
    calls.note(f"put_player_at {calls.string(calls.object + 0x2B0)}")
    calls.set("pc", 0x131E10)                                    # after all that places the player
    return calls.RUN


def into_scenario(calls):
    if calls.reg("lr") == 0x12FAA0:
        calls.note("put_players_in_scenario")
        calls.expect("the first player", calls.reg("r1"), PLAYER if calls.word(calls.object + 0xF0) else 0)


def baby(calls):
    if calls.reg("lr") == 0x12FF94:
        calls.note("start_baby")


def board_text(calls):
    calls.expect("board", calls.reg("r0"), calls.object + 0x4A8)
    calls.note(f"board {calls.word(calls.reg('r1')):08X} {name_at(calls, calls.reg('r2'))} {calls.string(calls.reg('r3'))}")


def board_flag(calls):
    calls.expect("board", calls.reg("r0"), calls.object + 0x4A8)
    calls.note(f"board {calls.word(calls.reg('r1')):08X} {name_at(calls, calls.reg('r2'))} {calls.byte(calls.reg('r3'))}")


def board_remove(calls):
    calls.expect("board", calls.reg("r0"), calls.object + 0x6A8)
    calls.note(f"remove {calls.word(calls.reg('r1')):08X}")


def fade_in(calls):
    calls.expect("fade", calls.reg("r0"), calls.object + 0x75C)
    color = " ".join(f"{calls.word(calls.reg('r1') + i):08X}" for i in (0, 4, 8))
    calls.note(f"fade_in {calls.reg('s0'):08X} {calls.reg('s1'):08X} {calls.reg('s2'):08X} {color}")


def menu_fade_in(calls):
    calls.expect("fade", calls.reg("r0"), calls.object + 0x744)
    calls.note(f"menu_fade_in {calls.reg('s0'):08X}")


def easing(calls):
    calls.expect("easing", calls.reg("r0"), calls.object + 0x344)
    calls.note(f"ease {calls.reg('s0'):08X} {calls.reg('s1'):08X} {calls.reg('s2'):08X} {calls.string(calls.reg('r1'))}")


STEPS = {
    0x1BD4FC: quiet, 0x183F70: quiet, 0x13C738: text_for_loading, 0x191518: quiet, 0x13B938: quiet, 0x143368: quiet, 0x17F530: quiet,
    0x157370: noted("take_player_out_of_scenario", ("r1", PLAYER)), 0x1362DC: noted("show_loading_screen", ("r1", "word")),
    0x1511E0: noted("stop_level_sounds", ("r1", 1), ("r2", 0)), 0x158E38: answered("cutscenes_let_music_end"),
    0x172CA4: noted("end_music", ("s0", "word")), 0x12F4EC: noted("reset_12F4EC"), 0x132594: leave, V44: noted("v44"), 0x130444: make_player,
    0x15C2D4: noted("collect_script_garbage"), 0x132EF8: mount,
    0x144CE8: answered("camera", CAMERA), 0x17F5A0: noted("let_camera_go", ("r1", 1)), 0x13455C: quiet, 0x1344BC: quiet,
    0x14E320: noted("drop_delayed_calls"), 0x13EFC8: noted("begin_drawing_anew"), 0x15CF18: noted("settle_15CF18"),
    0x19E928: lambda calls: SCENARIO if calls.reg("r0") == 0x54C else calls.RUN,      # room for the level itself
    0x142D10: noted("make_shared_effects"),
    0x158614: noted("make_scenario", ("r1", "text"), ("r2", "text"), returns=SCENARIO), 0x14A93C: noted("take_husks_from_board"),
    0x1AE62C: lambda calls: OTHER, 0x1BB780: section, 0x150980: noted("show_minimap_level", ("r1", "string")),
    0x1741D0: noted("set_magnetic", ("r1", "text"), ("r2", "word")), 0x175B10: noted("read_scenery", ("r1", "text"), ("r2", "text"), ("r3", "text")),
    0x151908: easing, 0x143A60: noted("end_slow_motion"), 0x1438B8: noted("forget_kept_player"), 0x156BB8: noted("tell_player_of_level", ("r0", PLAYER)),
    0x145B6C: noted("drop_sub_areas"),
    0x134F7C: noted("load_level_script", ("r1", "string"), ("r2", "string"), ("r3", 0),
                    returns=lambda calls: 0 if calls.given("script_fails") else 1),
    0x1035B8: quiet, 0x166510: noted("read_level_names", ("r1", "text")), 0x1579B4: noted("drop_level_shapes"),
    0x1573BC: noted("read_level_walls", ("r1", "text")), 0x157C80: noted("read_camera_shapes", ("r1", "text")),
    0x14B4CC: noted("read_level_surroundings", ("r1", "string")), 0x1465BC: noted("read_sub_areas", ("r1", "string"), ("r2", "name")),
    0x146058: noted("start_sub_areas"), 0x157940: noted("read_placed_sounds", ("r1", "text")), 0x157910: noted("read_level_actors", ("r1", "text")),
    0x14B6DC: noted("read_level_blocks", ("r1", "text")), 0x14C6A8: quiet, 0x163D3C: noted("light_husk_in_use"),
    0x157320: noted("read_level_ways", ("r1", "text")), 0x161094: noted("gather_loose_things"), 0x1462D4: noted("turn_loose_actors_on", ("r1", 1)),
    0x1445DC: noted("remember_level_was_loaded", ("r1", "string")), 0x14A814: noted("fill_entity_store"),
    0x1335C0: noted("drop_loading_packs"), 0x1BB540: start_point, 0x1D9E7C: put_player, 0x145920: noted("enter_only_sub_area", ("r2", 0)),
    0x1A0A18: board_text, 0x1DB19C: board_flag, 0x18406C: script, 0x144938: noted("reset_player"), 0x145B90: noted("turn_scenery_on"),
    0x15C8F8: fade_in, 0x156C4C: menu_fade_in, 0x1510D8: noted("let_sound_groups_go_on"), 0x14428C: noted("delete_entities_going"),
    0x16D428: noted("sweep_packs"), 0x19D5E4: lambda calls: ENTITY, 0x162564: noted("show_level_camera"),
    0x1544DC: noted("start_player_music"), 0x17A7BC: quiet, 0x16CBF4: noted("hold_level_sounds", ("r1", 1)),
    0x13D93C: noted("tell_shader_of_fade_in"), 0x15237C: quiet, 0x1D7F6C: into_scenario,
    0x1A52D8: noted("start_player_at"), 0x1E9878: baby, 0x14F5AC: noted("tell_minimap_of_start"), 0x15D704: noted("restore_level_things"),
    0x1A47A8: board_remove, 0x13C4F8: lambda calls: calls.note(f"set_input_on {calls.reg('r1')}"),
    0x13AF84: noted("set_sound_volume", ("r1", "word"), ("s0", "word"), ("s1", "word")),
}


def arrange(calls, case):
    import unicorn
    answers = case.given.get("answers", {})
    there = lambda name: answers.get(name, [0])[0]
    calls.uc.mem_write(OTHER, bytes(0xF000))
    for at in SINGLETONS:
        calls.write(at, OTHER)
    calls.write(0x76F340, SOUND)
    calls.write(0x76F314, calls.object)
    for at in (0x76FFB8, 0x76FFC0, 0x76FFD8, 0x76FFE0, 0x7050E4):  # statics of its functions: made already
        calls.write(at, 1)
    for i, (at, text) in enumerate(NAMES.items()):
        entry, data = TEXTS + 0x80 * i, text.encode()
        calls.uc.mem_write(entry + 0x20, data + b"\0")
        calls.write(entry, entry + 0x20, len(data), 0, 0, zlib.crc32(data) ^ 0xFFFFFFFF, 1)
        calls.write(at, entry)
    for at in (0x7049F8, 0x7088C0, 0x70891C):                     # the empty name, and two that only go to what isn't run
        calls.write(at, NO_NAME)
    calls.write(MODE_VTABLE + 0x44, V44)
    calls.write(HANDLE + 8, PLAYER)
    calls.write(calls.object + 0xF0, HANDLE if there("player") else 0, 0, 0, HANDLE if there("player_plays") else 0)
    calls.write(calls.object + 0x318, SCENARIO if there("level") else 0)
    calls.write(PLAYER + 0x60, calls.word(calls.object + 0x318) if there("player_is_here") else 1)
    calls.write(PLAYER + 0x5C, LISTS)
    calls.write(LISTS + 0x38, LISTS + 0x40)
    calls.write(CAMERA + 0x174, OTHER)
    calls.write(SCENARIO + 0xC, calls.object + 0x29C)               # its name: a String begins as a name's entry does
    calls.write(SCENARIO + 0x370, there("music"))
    calls.write(OTHER + 0x144, there("one_sub_area"))
    modes = [calls.there(mode) for mode in case.arguments[2:] if mode]
    for i, mode in enumerate(modes):
        calls.write(NODES + 8 * i, mode, NODES + 8 * i + 8 if i + 1 < len(modes) else 0)
    calls.write(calls.object + 0x26C, len(modes), NODES if modes else 0, NODES + 8 * len(modes) - 8 if modes else 0)
    if not getattr(calls, "listens", False):
        calls.listens = True
        calls.uc.hook_add(unicorn.UC_HOOK_MEM_WRITE, lambda _uc, _kind, _at, _size, value, _data: calls.note(f"tell_sounds_of_loading {value & 1}"),
                          begin=SOUND + 0x1CC5, end=SOUND + 0x1CC5)


# --- ours ---
PLAIN = ["stop_level_sounds", "reset_12F4EC", "drop_delayed_calls", "begin_drawing_anew", "settle_15CF18", "make_shared_effects",
         "take_husks_from_board", "forget_kept_player", "tell_player_of_level", "drop_sub_areas", "drop_level_shapes", "start_sub_areas",
         "light_husk_in_use", "gather_loose_things", "turn_loose_actors_on", "fill_entity_store", "enter_only_sub_area", "reset_player",
         "turn_scenery_on", "let_sound_groups_go_on", "delete_entities_going", "sweep_packs", "hold_level_sounds", "tell_shader_of_fade_in",
         "put_players_in_scenario", "start_baby", "tell_minimap_of_start", "restore_level_things"]
FILES = ["read_level_names", "read_level_walls", "read_camera_shapes", "read_level_surroundings", "read_placed_sounds", "read_level_actors",
         "read_level_blocks", "read_level_ways", "put_player_at"]
GLUE = """
#include "game/engine/game_object.h"
#include "game/engine/game_steps.h"
#include "game/script/script_host.h"
#include "game/world/level_leaving.h"
#include "game/world/level_loading.h"
#include "game/world/level_loading_steps.h"
using namespace msr;
using namespace msr::game;
static bool player;
static GameMode* modes[2];
namespace msr::game {
// vtable 0x%08X
struct LoadMode : GameMode {
    LoadMode() : GameMode("") {}
    bool is_paused() const override;
    bool toggle_pause() override;
    void v44() override;
};
bool LoadMode::is_paused() const { return false; }
bool LoadMode::toggle_pause() { return false; }
void LoadMode::v44() { note("v44"); }
GameMode::~GameMode() {}
GameMode::GameMode(const char*) {}
void GameMode::step(float) {}
void GameMode::enter(const String&) {}
void GameMode::leave(const String&) {}
void GameMode::set_up() {}
bool GameMode::steps_while_paused() const { return false; }
void GameMode::on_start() {}
void GameMode::on_stick(float, float) {}
void GameMode::on_back() {}
void GameMode::v44() {}
GameObject* g_game;
StringId Section::s_id_name{"ID"};
Blackboard::~Blackboard() {}
GameMode* GameObject::find_mode(const String& name) const {
    for (GameMode* const mode : modes)
        if (mode && mode->m_name == name.c_str()) return mode;
    return nullptr;
}
void GameObject::end_slow_motion() { note("end_slow_motion"); calls_done("end_slow_motion"); }
void Easing::start(float from, float to, float seconds, const StringId& curve) { note("ease %%08X %%08X %%08X %%s", shown(from), shown(to), shown(seconds), curve.c_str()); }
void Blackboard::set(uint32_t id, const StringId& name, const String& text) { note("board %%08X %%s %%s", id, name.c_str(), text.c_str()); }
void Blackboard::set(uint32_t id, const StringId& name, bool value) { note("board %%08X %%s %%d", id, name.c_str(), value); }
void Blackboard::remove(uint32_t id) { note("remove %%08X", id); }
void ScreenFade::fade_in(float delay, float seconds, float alpha, const float color[3]) {
    note("fade_in %%08X %%08X %%08X %%08X %%08X %%08X", shown(delay), shown(seconds), shown(alpha), shown(color[0]), shown(color[1]), shown(color[2]));
}
void MenuFade::fade_in(float seconds) { note("menu_fade_in %%08X", shown(seconds)); }
void show_loading_screen(bool on) { note("show_loading_screen %%08X", shown(on)); }
void set_sound_volume(SoundGroup group, float volume, float seconds) { note("set_sound_volume %%08X %%08X %%08X", unsigned(group), shown(volume), shown(seconds)); }
void take_player_out_of_scenario() { if (player && given("player_is_here")) note("take_player_out_of_scenario"); }
void end_music(float seconds) { note("end_music %%08X", shown(seconds)); }
void set_input_on(bool on) { note("set_input_on %%d", on); }
void make_player() { note("make_player"); player = given("make_player_works") != 0; }
void mount_level_packs(const StringId& set) { note("mount_level_packs %%s", set.c_str()); }
void drop_loading_packs(const StringId&) { note("drop_loading_packs"); }
void let_camera_go() { if (given("camera")) note("let_camera_go"); }
void tell_sounds_of_loading(bool loading) { note("tell_sounds_of_loading %%d", loading); }
void make_scenario(const String& level, const String& scenario) { note("make_scenario %%s %%s", level.c_str(), scenario.c_str()); calls_done("make_scenario"); }
void show_minimap_level(const String& level, const String&) { note("show_minimap_level %%s", level.c_str()); calls_done("show_minimap_level"); }
void set_magnetic(bool on) { note("set_magnetic Magnetic %%08X", shown(on)); }
void read_scenery(const String& level, const String& scenario) {
    note("read_scenery %%s %%s %%s", g_game->m_data_path.c_str(), level.c_str(), scenario.c_str());
    calls_done("read_scenery");
}
bool load_level_script(const String& path, const String& name) {
    note("load_level_script %%s %%s", path.c_str(), name.c_str());
    calls_done("load_level_script");
    return given("script_fails") == 0;
}
void read_sub_areas(const String& level, const StringId& scenario) { note("read_sub_areas %%s %%s", level.c_str(), scenario.c_str()); }
void remember_level_was_loaded(const StringId& scenario) {
    char name[64] = {};
    for (size_t i = 0; scenario.c_str()[i]; ++i) name[i] = char(std::toupper(scenario.c_str()[i]));
    note("remember_level_was_loaded %%s", name);
    calls_done("remember_level_was_loaded");
}
bool start_point_is_there(const String&) { return given("start_point_is_there") != 0; }
bool game_has_player() { return given("player_plays") != 0; }
bool first_player_is_there() { return player; }
bool a_player_is_there() { return player || game_has_player(); }
void show_level_camera(const String&) { note("show_level_camera"); }
void start_player_music() { if (a_player_is_there() && given("music")) note("start_player_music"); }
void start_player_at(const String&) { note("start_player_at"); }
bool cutscenes_let_music_end() { return given("cutscenes_let_music_end") != 0; }
bool level_is_there() { return given("level") != 0; }
void leave_scenario(GameObject&) { note("leave_scenario"); }
bool has_one_sub_area() { return given("one_sub_area") != 0; }
bool camera_is_there() { return given("camera") != 0; }
}
void msr::game::collect_script_garbage() { note("collect_script_garbage"); }
bool msr::script::call(const char* function, std::initializer_list<ScriptValue> values) {
    char line[512];
    int length = std::snprintf(line, sizeof line, "call %%s", function);
    for (const ScriptValue& value : values) {
        if (const auto* text = std::get_if<const char*>(&value)) length += std::snprintf(line + length, sizeof line - size_t(length), " %%s", *text);
        else if (const auto* on = std::get_if<bool>(&value)) length += std::snprintf(line + length, sizeof line - size_t(length), " b%%d", *on);
        else std::abort();
    }
    note("%%s", line);
    calls_done(function);
    char fails[96];
    std::snprintf(fails, sizeof fails, "%%s fails", function);
    return given(fails) == 0;
}
msr::script::ScriptHost* msr::script::g_script_host;
void calls_during(const char*) { g_game->m1378 = true; }
""" % MODE_VTABLE
GLUE += "namespace msr::game {\n" + "".join(f'void {name}() {{ note("{name}"); calls_done("{name}"); }}\n' for name in PLAIN)
GLUE += "".join(f'void {name}(const String& a) {{ note("{name} %s", a.c_str()); calls_done("{name}"); }}\n' for name in FILES)
GLUE += """}
extern "C" void ours(GameObject* game, const ScenarioRequest* request, GameMode* first, GameMode* second) {
    g_game = game;
    player = given("player") != 0;
    modes[0] = first;
    modes[1] = second;
    load_scenario(*request);
}"""


# --- the cases ---
def text(value):
    data = value.encode()
    return {"text_": Block(data + b"\0"), "length_": len(data), "hash_": zlib.crc32(data) ^ 0xFFFFFFFF}


def mode(name):
    return Object("LoadMode", m_name=text(name), m_hears_start=0, m19=1, m_hears_stick=0, m_start_is_forbidden=1, m_hears_back=0)


def load(name, level, scenario, /, during=None, fading=1, is_out=0, last=False, before="BEFORE", other=True, members=None, wants=None, **answers):
    now, ingame = mode(name), mode("INGAME") if other and name != "INGAME" else None
    request = Object("ScenarioRequest", **{**dict(m_asked=1, m_level=text(level), m_scenario=text(scenario), m_start_point=text(""), m_player_name="",
                                                  m_camera=text(""), m_fade_in=0, m59=0, m5A=1, m5C=text(""), m70=0, m71=0), **(wants or {})})
    old = dict(m_asked=1, m_level=text("old"), m_scenario=text("older"), m_start_point=text(""), m_player_name="", m_camera=text(""), m5C=text(""))
    game = Object("GameObject", **{**dict(m_mode=now, m_previous_mode=text(before), m_request=old, m_data_path=text("data/"), m_level="old_level",
                                          m_scenario="old_scenario", m31C="", m1378=0, m_menu_of_play=dict(link_=Object("Link", users=1, object=Object("CTypedObject"))), m1398=7, m17F4="one", m17F8="two", m_speed=0.5, m784=0.25,
                                          m_fade_in_seconds=-1.0, m_board=dict(locked_=1),
                                          m_first_fade=dict(m_rectangle=Object("FadeRectangle", m_is_fading=fading), m_is_out=is_out)), **(members or {})})
    more = {"last": True} if last else {}
    return Case(game, request, now, ingame, answers={k: [v] for k, v in answers.items()}, during={during: "stop"} if during else {},
                uses=[Global("g_game", value=game)], **more)


TITLE, LEVEL = ("MAINMENU", "c50_gui", "s010_cockpit"), ("INGAME", "c10_samus", "s010_area1")
STOPS = ["make_shared_effects", "show_minimap_level", "read_scenery", "end_slow_motion", "drop_sub_areas", "load_level_script",
         "Scenario.SetCurrentScenario", "read_level_names", "start_sub_areas", "read_placed_sounds", "read_level_actors", "light_husk_in_use",
         "read_level_ways", "turn_loose_actors_on", "remember_level_was_loaded", "turn_scenery_on", "let_sound_groups_go_on",
         "CurrentScenario.OnLoaded", "delete_entities_going", "begin_drawing_anew", "sweep_packs"]


@differential(0x00116450, takes=["pointer"] * 4, returns="void",
              sources=["src/game/world/level_loading.cpp", "src/game/base/string.cpp", "src/game/reflection/class.cpp"],
              additions=[Steps(STEPS, at=0x00116450, before=arrange), Names(), Heap()], glue=GLUE)
def level_loading_00116450(rng):
    yield load(*TITLE, one_sub_area=1, cutscenes_let_music_end=1)
    yield load(*TITLE, other=False)
    for player, plays, here, level, camera, point, only in itertools.product((0, 1), repeat=7):
        yield load(*LEVEL, player=player, player_plays=plays, player_is_here=here, level=level, camera=camera, start_point_is_there=point,
                   one_sub_area=only, music=rng.getrandbits(1), cutscenes_let_music_end=1, make_player_works=rng.getrandbits(1),
                   wants=dict(m_start_point=text(rng.choice(("", "StartPoint0"))), m_player_name=rng.choice(("", "Samus")), m59=rng.getrandbits(1)))
    for kind, wait, fading, is_out, first in itertools.product((0, 1, 2, 3), (-1.0, 0.0, 0.5), (0, 1), (0, 1), (TITLE, LEVEL)):
        yield load(*first, fading=fading, is_out=is_out, wants=dict(m_fade_in=kind), members=dict(m_fade_in_seconds=wait))
    for camera, there, reload, board in itertools.product(("", "camera01", "Scenario.ShowIt"), (0, 1), (0, 1), (0, 1)):
        yield load(*LEVEL, camera=there, wants=dict(m_camera=text(camera), m59=reload, m71=board))
    for failing, reload in itertools.product(({"script_fails": 1}, {"Scenario.SetCurrentScenario fails": 1}, {"Scenario.InitScenario fails": 1}), (0, 1)):
        yield load(*LEVEL, wants=dict(m59=reload, m71=1), **failing)
    for name in ("s130_throne_room", "s220_mirror_of_fate", "s000_surface", "s110_surfaceb"):
        for now, level in itertools.product(("INGAME", "CREDITS", "CUTSCENE", "RECOVERY"), (0, 1)):
            yield load(now, "c10_samus", name, cutscenes_let_music_end=1, level=level)
    for step, first in itertools.product(STOPS, (TITLE, LEVEL)):
        yield load(*first, during=step, player=1, start_point_is_there=1, one_sub_area=1)
    yield load(*LEVEL, player=1, members=dict(m1378=1))
    yield load(*LEVEL, last=True)


# --- a level is taken down ---
CUTSCENES, CAMERA_TABLE, LISTED, STAGE, PLAYERS = (PAGE + 0xD000 + 0x200 * i for i in range(5))
DELETES, FREES, FORGETS = (PAGE + 0x20 + 0x10 * i for i in range(3))
# What ours has in other steps, or hasn't: the files of cutscenes and packs, whatever was put off in drawing, and the rooms of scenes.
ELSEWHERE = (0x158E38, 0x12F2FC, 0x17F934, 0x134588, 0x16D428, 0x13EFC8, 0x1335C0, 0x13B7FC, 0x1D0DD4, 0x13B938, 0x1437CC, 0x156A1C, 0x1585FC, 0x158518, 0x175A28,
             0x149650, 0x1F09C0, 0x1C3BAC)
THREE = ("first", "second", "third")


def taken_out(calls):
    calls.expect("the scenario", calls.reg("r0"), SCENARIO)
    calls.note(f"out of the scenario: {THREE[(calls.reg('r1') - PLAYERS) // 0x80]}")


def silenced(calls):
    calls.expect("with both", (calls.reg("r1"), calls.reg("r2")), (1, 1))
    calls.note(f"sounds end: {THREE[(calls.reg('r0') - PLAYERS) // 0x80]}")


def empties(calls):
    calls.expect("board", calls.reg("r0"), calls.object + 0x6A8)
    calls.note("the volatile board is emptied")


def last_of_all(calls):
    calls.write(calls.object + 0x17FC, 0)                                       # the menu of play, which ours didn't get


def plain_text(calls):
    calls.set("pc", 0x1913C0)                                                   # the same text in a String of its own
    return calls.RUN


LEAVING = {
    **{at: quiet for at in ELSEWHERE}, 0x1FBA00: plain_text, 0x14CF60: last_of_all,
    0x1511E0: noted("stop_level_sounds", ("r1", 1), ("r2", 0)), 0x144CE8: answered("camera", CAMERA), 0x148C88: noted("drop_camera_controls", ("r0", OTHER)),
    0x14428C: noted("delete_entities_going"), 0x1447DC: noted("delete_entities_waiting"), 0x13C4F8: STEPS[0x13C4F8], FREES: noted("forget_who_steps_in_cutscenes", ("r1", LISTED)),
    0x14322C: noted("let_effects_go"), 0x1DE238: noted("call", ("r1", "text")), 0x157370: taken_out, 0x19B834: silenced, 0x158234: noted("empty_scenario", ("r0", SCENARIO)),
    FORGETS: noted("forget_level_of_camera", ("r0", OTHER)), 0x1433CC: empties, 0x14DF28: noted("forget_flying_drops"), 0x14AD28: noted("unload", ("r1", "string")),
    DELETES: noted("drop_level", ("r0", SCENARIO)), 0x13313C: noted("delete_all_but_players"), 0x130668: noted("drop_all_players"), 0x134E8C: noted("empty_entity_store"),
    0x1AE62C: lambda calls: STAGE, 0x150F94: noted("put_minimap_away", ("r0", STAGE)),
}


def arrange_leaving(calls, case):
    given = {key: values[0] for key, values in case.given["answers"].items()}
    calls.uc.mem_write(OTHER, bytes(0xF000))
    for at in [*SINGLETONS, 0x76F340, 0x76F2AC, 0x76F260, 0x76F328, 0x706390]:
        calls.write(at, OTHER)
    calls.write(0x76F320, CUTSCENES)
    calls.write(CUTSCENES + 0x34, 1, LISTED, LISTED, LISTED + 0x10)             # one that takes steps in cutscenes, and how its place is freed
    calls.write(LISTED + 0x10, LISTED + 0x20 - 0x24)
    calls.write(LISTED + 0x20, FREES)
    calls.write(0x7050E4, 1)
    calls.write(0x7049F8, NO_NAME)
    for i, each in enumerate(THREE):
        here = given.get(each, 0)                                               # 1: elsewhere, 2: in the scenario
        calls.write(calls.object + 0xF0 + 4 * i, HANDLE + 0x20 * i if here else 0)
        calls.write(HANDLE + 0x20 * i + 8, PLAYERS + 0x80 * i)
        calls.write(PLAYERS + 0x80 * i + 0x60, SCENARIO if here == 2 else OTHER)
    calls.write(calls.object + 0x318, SCENARIO if given.get("level") else 0)
    calls.write(SCENARIO, NODES)
    calls.write(NODES + 4, DELETES)
    calls.write(SCENARIO + 0xC, calls.there(case.arguments[1]))                 # its name
    calls.write(CAMERA + 0x174, OTHER)
    calls.write(OTHER, CAMERA_TABLE)
    calls.write(CAMERA_TABLE + 0x80, FORGETS)
    calls.write(calls.object + 0x17FC, HANDLE + 0x80 if given.get("minimap") else 0)
    calls.write(HANDLE + 0x88, STAGE)


def arrange_taking(calls, case):
    arrange_leaving(calls, case)
    calls.set("r1", calls.reg("r2"))


LEAVING_GLUE = """
#include "game/engine/game_object.h"
#include "game/script/script_host.h"
#include "game/world/level_leaving.h"
#include "game/world/level_loading_steps.h"
using namespace msr;
using namespace msr::game;
script::ScriptHost* script::g_script_host;
static const String* name;
static void out_of_it(const char* which) { if (given(which) == 2) note("out of the scenario: %s", which); }
static void silence(const char* which) { if (given(which)) note("sounds end: %s", which); }
namespace msr::game {
GameObject* g_game;
StringId Section::s_id_name{"ID"};
Blackboard::~Blackboard() {}
void Blackboard::clear() { note("the volatile board is emptied"); }
void unload_level_script(const String& its) { note("unload %s", its.c_str()); }
void set_input_on(bool on) { note("set_input_on %d", on); }
bool level_is_there() { return given("level") != 0; }
String name_of_level() { return *name; }
void take_players_out_of_scenario() { out_of_it("first"), out_of_it("second"), out_of_it("third"); }
void stop_sounds_of_players() { silence("first"), silence("second"); }
void drop_camera_controls() { if (given("camera")) note("drop_camera_controls"); }
void forget_level_of_camera() { if (given("camera")) note("forget_level_of_camera"); }
void put_minimap_away() { if (given("minimap")) note("put_minimap_away"); }
"""
LEAVING_GLUE += "".join(f'void {each}() {{ note("{each}"); }}\n' for each in (
    "stop_level_sounds", "delete_entities_going", "delete_entities_waiting", "forget_who_steps_in_cutscenes", "let_effects_go", "empty_scenario", "forget_flying_drops", "drop_level",
    "delete_all_but_players", "drop_all_players", "empty_entity_store"))
LEAVING_GLUE += """}
bool msr::script::call(const char* function, std::initializer_list<ScriptValue>) { note("call %s", function); return true; }
"""


def leaving(at, before, ours):
    return dict(sources=["src/game/world/level_leaving.cpp", "src/game/base/string.cpp", "src/game/reflection/class.cpp"],
                additions=[Steps(LEAVING, at=at, before=before), Names(), Heap()], glue=LEAVING_GLUE + ours)


def level(rng, name, reload, empties_board, *more, **answers):
    given = {**{key: rng.getrandbits(1) for key in ("camera", "minimap")}, **{key: rng.randrange(3) for key in THREE}, **answers}
    asked = dict(m_asked=1, m_level=text("c10_samus"), m_scenario=text("s020_area2"), m_start_point=text(""), m_player_name="", m_camera=text(""), m5C=text(""), m59=reload, m5A=empties_board)
    return Case(Object("GameObject", m_request=asked, m_data_path=text("data/"), m31C="", m_menu_of_play=dict(link_=None)), Object("String", **text(name)), *more,
                answers={key: [value] for key, value in given.items()})


@differential(0x00132594, takes=["pointer", "pointer"], returns="void",
              **leaving(0x00132594, arrange_leaving, 'extern "C" void ours(GameObject* game, const String* its) { name = its; leave_scenario(*game); }'))
def level_left_00132594(rng):
    for name, reload, empties_board, camera, minimap in itertools.product(("s000_surface", "s010_area1", "S", ""), (0, 1), (0, 1), (0, 1), (0, 1)):
        yield level(rng, name, reload, empties_board, level=1, camera=camera, minimap=minimap)


# The original gets the bits second, and the name's place third.
@differential(0x001329FC, takes=["pointer", "pointer", "u32"], returns="void",
              **leaving(0x001329FC, arrange_taking, 'extern "C" void ours(GameObject* game, const String* its, uint32_t with) { name = its; take_level_down(*game, with); }'))
def level_taken_down_001329FC(rng):
    for bits, there, reload, camera in itertools.product(range(16), (0, 1), (0, 1), (0, 1)):
        yield level(rng, rng.choice(("s000_surface", "s110_surfaceb")), reload, rng.getrandbits(1), bits, level=there, camera=camera)
