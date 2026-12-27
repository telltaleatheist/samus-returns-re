"""What the tests of the game object and of its modes share: what stands for the functions that aren't ported (calls.py), the
objects of the original that ours has no part of, and the object at rest."""
import zlib

from engine.calls import PAGE, Calls
from harness.differential import Block, Object, differential
from harness.heap import Heap
from harness.names import Names

BOARDS = ["src/game/engine/blackboard.cpp", "src/game/base/named_values.cpp", "src/game/base/memory_stream.cpp", "src/game/base/list.cpp"]
SOURCES = ["src/game/engine/easing.cpp", "src/game/engine/game_modes.cpp", "src/game/engine/game_object.cpp",
           "src/game/base/string.cpp", "src/game/reflection/class.cpp", *BOARDS,
           "tests/engine/game_object_input.cpp"]

# --- the original's side: the objects that ours has no part of, one to 0x1000 bytes ---
FUNCTION = [PAGE + 0x10 * i for i in range(32)]
MODE_VTABLE = PAGE + 0x800
RENDERER, LOADER, CUTSCENES, OTHER, HANDLE, PLAYER, CAMERA, DEVICES, PAD, CLOCK, NODES = (PAGE + 0x1000 * i for i in range(1, 12))
SOUND = PAGE + 0x10000
POINTERS = {0x76F360: RENDERER, 0x76F340: SOUND, 0x76F268: LOADER, 0x76F320: CUTSCENES, 0x76F300: DEVICES, 0x76F368: CLOCK,
            **{at: OTHER for at in (0x76F218, 0x76F228, 0x76F230, 0x76F244, 0x76F250, 0x76F258, 0x76F260, 0x76F278, 0x76F280, 0x76F290,
                                    0x76F298, 0x76F2A0, 0x76F2AC, 0x76F2C0, 0x76F2C8, 0x76F32C)}}
SLOTS = {0x08: "void TestMode::step(float)", 0x10: "void TestMode::enter(const String&)",
         0x14: "void TestMode::leave(const String&)",
         0x24: "bool TestMode::steps_while_paused() const", 0x28: "bool TestMode::is_paused() const",
         0x2C: "bool TestMode::toggle_pause()", 0x30: "void TestMode::on_start()", 0x38: "void TestMode::on_stick(float, float)",
         0x3C: "void TestMode::on_back()"}
PLACES = {0x08: "s0", 0x10: "r1:string", 0x14: "r1:string", 0x38: "s0 s1"}
MODE_CALLS = {FUNCTION[i]: (row, PLACES.get(slot, "")) for i, (slot, row) in enumerate(SLOTS.items())}
SOUND_MANAGER, SOUND_PLAYER, CONTROLLER_CLASS, PAD_IS_THERE, PAD_IS_HELD, FREE = FUNCTION[16:22]
FREE_CAMERA = 0x1234


def script(calls):
    """0x0018406C: the function, the kinds of its arguments, the arguments."""
    kinds = calls.text(calls.reg("r1"))
    stack = calls.reg("sp")
    values = [calls.reg("r2"), calls.reg("r3"), calls.word(stack), calls.word(stack + 4)][:len(kinds)]
    calls.note(" ".join(["call", calls.text(calls.reg("r0")), *(calls.text(v) if k == "s" else k + str(v)
                                                                      for k, v in zip(kinds, values))]))
    return calls.RUN if not kinds and calls.done_in("slow motion's end") else 0


def fade(calls):
    which = {0x75C: "first", 0x78C: "second"}[calls.reg("r0") - calls.object]
    calls.note(f"step_{which}_fade {calls.reg('s0'):08X}")


def pause_told(calls):
    calls.expect("renderer's +0x20C", calls.word(RENDERER + 0x20C), 0x3F800000)
    calls.note(f"tell_renderer_of_pause {calls.byte(RENDERER + 0x23D):08X}")
    return calls.RUN


def motion_blur(calls):
    calls.expect("shader constant", calls.reg("r1"), 0x7050F0)
    calls.note(f"set_motion_blur {calls.word(calls.reg('r2')):08X}")


def pause_text(calls):
    calls.expect("text", calls.text(calls.reg("r3")), "PAUSED")
    calls.expect("place", (calls.reg("r1"), calls.reg("r2")), (200, 120))
    calls.note("draw_pause_text")


def raw_time(calls):
    calls.set("s0", calls.given("raw"))


def request(calls):
    calls.expect("request", calls.reg("r1"), calls.object + 0x284)
    calls.note(f"load_scenario {calls.string(calls.reg('r1') + 0x18)}")


STEP = {
    0x1274E8: ("void pause_sounds(bool)", "r1"), 0x13B028: ("void pause_sound_group_(unsigned)", "r1"),
    0x13AF84: ("void set_sound_volume_(unsigned, float, float)", "r1 s0 s1"),
    0x120140: ("void step_cutscenes(float)", "s0"), 0x1496D4: ("void load_cutscenes_asked_for()", ""), FREE: (None, ""),
    0x115EF8: pause_told, 0x13D93C: motion_blur,
    0x144CE8: lambda calls: CAMERA if calls.given("free_camera_has_controls") else 0, 0x1826E8: lambda calls: CAMERA,
    CONTROLLER_CLASS: lambda calls: FREE_CAMERA, 0x11F074: lambda calls: FREE_CAMERA if calls.given("other_camera") == 0 else 1,
    0x19B850: ("void step_free_camera(float)", "s0 r1=0"), 0x126AEC: ("bool menus_hide_pause_text()", ""),
    0x1D00AC: lambda calls: 240, 0x1D00A0: lambda calls: 400, 0x12B860: pause_text,
    0x126DE4: ("void step_menus(float)", "s0"), 0x1152EC: fade, 0x12BBCC: ("void MenuFade::step(float)", "s0"),
    0x120558: ("void TransitionFade::step(float)", "s0"),
    0x1218EC: ("void step_blocks(float)", "s0"),
    0x1255F8: ("void step_1255F8(float)", "s0"), 0x1211E8: ("void step_1211E8(float)", "s0"),
    0x12C7F8: raw_time, 0x11483C: ("void step_effects()", ""),
    SOUND_MANAGER: ("void step_sound_manager(float)", "s0"), 0x1755F0: ("bool loading_screen_is_active()", ""),
    SOUND_PLAYER: ("void step_sound_player(float)", "s0"), 0x17F5A0: ("void turn_off_player_input()", "r1=0"),
    0x12BD58: ("bool scenario_needs_no_restart(const String&)", "r0:string"),
    0x1362DC: ("void show_loading_screen(bool)", "r1"),
    0x18406C: script, 0x116450: request,
    0x116338: ("void add_and_delete_entities()", ""), 0x11FC88: ("void step_save_thread(float)", "s0"),
    0x116CB0: ("void finish_save_or_load()", ""), PAD_IS_THERE: lambda calls: 1, PAD_IS_HELD: (None, ""),
    0x156B64: ("void tell_player_mode_changed(const String&, const String&)", "r1:string r2:string"), **MODE_CALLS,
    0x2ED658: ("void skip_cutscene()", ""),
    0x59CD00: ("void call_59CD00()", "r1=0x118"), 0x25E790: ("void CreditsMode::on_start()", ""),
    **{step: (None, "") for step in (0x2AEFBC, 0x262E98, 0x2DA5E0, 0x2B1B48, 0x2A68DC)},      # the real modes' own steps
}
# Declared for ours only: what fills the notes of the functions above, and of the start.
OURS = """
namespace msr::game {
ScreenFade::ScreenFade(int32_t order, bool waits) : m_rectangle(nullptr) { note("make_fade %d %d", order, waits); }
ScreenFade::~ScreenFade() {}
void ScreenFade::step(float d) { note("step_%s_fade %08X", this == &tested->m_first_fade ? "first" : "second", shown(d)); }
void ScreenFade::fade_out(float seconds, float alpha, const float color[3], bool holds) {
    note("fade_out_%s %08X %08X %08X %08X %08X %d", this == &tested->m_first_fade ? "first" : "second", shown(seconds), shown(alpha), shown(color[0]),
         shown(color[1]), shown(color[2]), holds);
}
void tell_renderer_of_pause(bool paused) { note("tell_renderer_of_pause %08X", shown(paused)); }
void set_motion_blur(float strength) { note("set_motion_blur %08X", shown(strength)); }
void draw_pause_text() { note("draw_pause_text"); }
void load_scenario(const ScenarioRequest& r) { note("load_scenario %s", r.m_scenario.c_str()); }
bool cutscene_is_loading() { return given("cutscene_is_loading") != 0; }
bool cutscene_is_playing() { return given("cutscene_is_playing") != 0; }
bool free_camera_has_controls() { return given("free_camera_has_controls") != 0 && given("other_camera") == 0; }
float sound_volume(SoundGroup group) { return group == kSoundGroup0 ? std::bit_cast<float>(given("menu_sound_volume")) : -2.0f; }
void pause_sound_group(SoundGroup group) { pause_sound_group_(group); }
void set_sound_volume(SoundGroup group, float volume, float seconds) { set_sound_volume_(group, volume, seconds); }
float GameClock::elapsed_seconds() const { return std::bit_cast<float>(given("raw")); }
GameClock::GameClock() {}
"""
QUIET = ["read_language_texts", "read_item_drops", "load_item_drop_models",
         "give_renderer_its_callbacks", "end_cutscenes", "end_item_drops", "close_menus", "drop_entities", "drop_effects", "drop_camera_presets",
         "tell_renderer_speed_is_kept"]
MODES = ["IngameMode", "MainMenuMode", "IngameMenuMode", "MapMenuMode", "CutsceneMode", "CreditsMode", "IntroLogosMode",
         "RecoveryMode", "LoadingMode"]
OURS += """
void choose_mode_sounds(int32_t n) { note("choose_mode_sounds %d", n); }
void let_world_move(bool now) { note("let_world_move %d", now); }
bool menus_pause_game() { return given("menus_pause_game") != 0; }
"""
for mode in MODES:
    OURS += f"void {mode}::step(float) {{}}\nvoid {mode}::enter(const String&) {{}}\n"
    if mode != "RecoveryMode":             # which has none
        OURS += f"void {mode}::leave(const String&) {{}}\n"
OURS += """
}
namespace msr::script {
ScriptHost* g_script_host;
void load_start_up_scripts(ScriptHost&) { note("load_start_up_scripts"); }
bool call(const char* function, std::initializer_list<ScriptValue> values) {
    char line[512];
    int length = std::snprintf(line, sizeof line, "call %s", function);
    for (const ScriptValue& value : values) {
        if (const auto* text = std::get_if<const char*>(&value))
            length += std::snprintf(line + length, sizeof line - size_t(length), " %s", *text);
        else if (const auto* on = std::get_if<bool>(&value))
            length += std::snprintf(line + length, sizeof line - size_t(length), " b%d", *on);
        else
            std::abort();
    }
    note("%s", line);
    return true;
}
// Without values: with them it is compared in tests/script/script_calls.py.
void call_slow_motion_end(const String& function, const String&, const SlowMotionValues*) {
    note("call %s", function.c_str());
    calls_done("slow motion's end");
}
}
namespace msr::game {
void MainMenuMode::v44() {}
void CreditsMode::v44() {}
void IntroLogosMode::set_up() { note("IntroLogosMode::set_up"); }
}
"""
INCLUDE = """
#include "crt/random.h"
#include "game/engine/frame_steps.h"
#include "game/engine/game_clock.h"
#include "game/engine/game_object.h"
#include "game/engine/game_steps.h"
#include "game/script/script_host.h"
#include "game/script/slow_motion_end.h"
namespace msr::game {
// vtable 0x%08X
struct TestMode : GameMode {
    TestMode() : GameMode("") {}
    void step(float) override;
    void enter(const String&) override;
    void leave(const String&) override;
    bool steps_while_paused() const override;
    bool is_paused() const override;
    bool toggle_pause() override;
    void on_start() override;
    void on_stick(float, float) override;
    void on_back() override;
};
}
""" % MODE_VTABLE
SUPPORT = """
using namespace msr::game;
static GameObject* tested;
void calls_during(const char* name) { tested->ask_for_mode(msr::String(name)); }
int32_t msr::crt::random() { return 0; }
namespace msr::game {
uint32_t g_step_count;
GameClock* g_clock = static_cast<GameClock*>(std::malloc(sizeof(GameClock)));
}
void set_back(uint64_t input);
void listener_added(const InputListener* listener) { note("listen %d", listener == &tested->m_input); }
static const bool room = (GameObject::s_modes.reserve(16), true);   // not in a case, where it would count
static void begin(GameObject* object, std::initializer_list<GameMode*> modes) {
    tested = object;
    GameObject::s_modes.clear();
    for (GameMode* mode : modes)
        if (mode) GameObject::s_modes.push_back(mode);
    if (!room) std::abort();
    set_back(given("back"));
}
"""


def text(value):
    data = value.encode()
    return {"text_": Block(data + b"\0"), "length_": len(data), "hash_": zlib.crc32(data) ^ 0xFFFFFFFF}


def test_mode(name, **flags):
    return Object("TestMode", m_name=text(name),
                  **{**dict(m_hears_start=0, m19=1, m_hears_stick=0, m_start_is_forbidden=0, m_hears_back=0), **flags})


def game(mode=None, **members):
    """The object, at rest."""
    return Object("GameObject", **{**dict(
        m_mode=mode, m_previous_mode=text("BEFORE"), m_mode_is_asked_for=0, m_mode_asked_for=text(""), m_unload=5, m_unload_packs=1,
        m_request=dict(m_asked=0, m_level=text("s_level"), m_scenario=text("s_scenario"), m_player_name="Samus", m59=0,
                       m70=0),
        m_free_camera_step=0.125, m_speed=0.5, m_slow_seconds_left=0.0, m_ease_back_seconds=0.25,
        m_slow_end_function=text(""), m_slow_end_kinds=text(""), m_slow_end_values=None,
        m_speed_easing=dict(m_from=1.0, m_to=1.0, m_length=0.0, m_difference=0.0, m_time=0.0, m_curve=text(""), m_last=1.0),
        m_scenario_is_loading=0, m_skip_recovery_once=0, m_motion_blur=1.0, m_free_camera_stops_time=0, m_game_time=10.0,
        m_transition_fade=Object("TransitionFade"), m_menu_fades_sound=0, m_sound_is_paused=0, m_input=dict(m_count=0)), **members})


def arrange(calls, case):
    """What the original's side reads that ours doesn't keep."""
    for at, value in POINTERS.items():
        calls.write(at, value)
    calls.write(0x76F314, calls.object)
    for slot, function in zip(SLOTS, MODE_CALLS):
        calls.write(MODE_VTABLE + slot, function)
    calls.uc.mem_write(0x7050D4 + 0x18, b"\1")                     # the shader constant's name is made already
    calls.write(0x70EBF8, 0x3F800000)
    calls.write(OTHER, OTHER + 0x100, 0)
    calls.write(OTHER + 0x108, SOUND_MANAGER)
    calls.write(SOUND, SOUND + 0x100)
    calls.write(SOUND + 0x110, SOUND_PLAYER)
    calls.write(SOUND + 0x1D70, calls.given("menu_sound_volume"))
    calls.write(LOADER + 0x44, calls.given("cutscene_is_loading"))
    playing = calls.given("cutscene_is_playing")                   # 1: it says so; 2: by the text it plays
    calls.write(CUTSCENES, CUTSCENES + 0x100 if playing or case.given.get("cutscenes_made") else 0,
                CUTSCENES + 0x80 if playing == 2 else 0)
    calls.write(CUTSCENES + 0x80, 0x41 if playing == 2 else 0)
    calls.write(CUTSCENES + 0x100 + 0xF4, int(playing == 1))
    calls.write(HANDLE + 8, PLAYER)
    calls.write(PLAYER + 0x13C, OTHER)
    calls.write(CAMERA, CAMERA + 0x200)
    calls.write(CAMERA + 0x174, 1)
    calls.write(CAMERA + 0x208, CONTROLLER_CLASS)
    calls.write(DEVICES, PAD)
    calls.write(PAD, PAD + 0x100)
    calls.write(PAD + 0x10, calls.given("back"), 0)
    calls.write(PAD + 0x114, PAD_IS_THERE, PAD_IS_HELD)
    if case.arguments[0].type != "GameObject":                     # a mode by itself
        return
    calls.write(calls.object + 0xFC, HANDLE)
    calls.write(calls.object + 0x18AC, 0, 1, NODES + 0x800, NODES + 0x800, NODES + 0xA00)     # one cutscene asked for
    calls.write(NODES + 0x800, *[0] * 6)
    calls.write(NODES + 0xA00, NODES + 0xB00)
    calls.write(NODES + 0xB24, FREE)
    modes = [calls.there(mode) for mode in case.arguments[-4:] if mode]
    for i, mode in enumerate(modes):
        calls.write(NODES + 8 * i, mode, NODES + 8 * i + 8 if i + 1 < len(modes) else 0)
    calls.write(calls.object + 0x26C, len(modes), NODES if modes else 0, NODES + 8 * len(modes) - 8 if modes else 0)


def tested(address, calls, call, takes=("pointer", "f32"), returns="void", before=arrange, after=None, heap=Heap):
    """A test of a function of the object's, given it, what else it takes, then up to four modes."""
    noted = Calls(calls, at=address, before=before, after=after)
    others = takes[1:]
    names = "abcd"[:len(others)]
    types = {"f32": "float", "u32": "uint32_t", "pointer": "const void*"}
    parameters = "".join(f", {types[t]} {n}" for t, n in zip(others, names))
    missing = {row[0]: None for row in STEP.values() if isinstance(row, tuple) and row[0]} | \
              {row[0]: None for row in calls.values() if isinstance(row, tuple) and row[0]}
    quiet = "".join(f'namespace msr::game {{ void {name}() {{ note("{name}"); }} }}\n' for name in QUIET
                    if f"void {name}()" not in missing)
    definitions = Calls(dict(enumerate((row, "") for row in missing))).definitions
    return differential(address, takes=[*takes, *["pointer"] * 4], returns=returns, sources=SOURCES,
                        additions=[noted, Names(), heap()],
                        glue=f"""{INCLUDE}{SUPPORT}{definitions}{quiet}{OURS}
extern "C" {types.get(returns, returns)} ours(GameObject* g{parameters}, GameMode* m0, GameMode* m1, GameMode* m2,
                                              GameMode* m3) {{
    begin(g, {{m0, m1, m2, m3}});
    {call}
}}
""")


def wanted(**members):
    return dict(m_asked=1, m_level=text("s_level"), m_scenario=text("s_scenario"), m_player_name="Samus",
                **{**dict(m59=0, m70=0), **members})
