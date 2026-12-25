"""The two modes of an open menu against the original's: their steps, enters and leaves, and what the game itself does for one: its
sound fades, and the time that is displaced isn't shown. What each calls is compared in order, with what it is given."""
import itertools

from engine.calls import PAGE, Calls
from engine.fade_calls import FADES, HEADERS, MUSIC, OURS, SOUND, SOURCES, arrange, mode_stubs
from engine.game_object_calls import test_mode, text
from harness.differential import Case, Global, Object, differential
from harness.floats import bits, of
from harness.heap import Heap
from harness.names import Names

MADE, PLAYER_DATA, NODES, DEBUG_MENU = (PAGE + 0x1000 * i for i in range(11, 15))
CLOCK_DELTAS = (1 / 30, 0.0, 0.1, 0.24, 0.25, 0.3, -0.5, bits(0x7FC00000), bits(0xFFC00000))

BLUR_NAMES = (0x75FD64, 0x75FD6C, 0x7586F0, 0x7586F8)      # "BLUR_LEVEL", a name for each function, after the word that says it's made


def update(calls):
    calls.expect("list", calls.reg("r0"), MADE)
    calls.note(f"update {calls.reg('s0'):08X} {calls.reg('r1')}")


def blur(calls):
    calls.expect("shader constant", calls.reg("r1") in BLUR_NAMES, True)
    calls.expect("other parts", [calls.word(calls.reg("r2") + 4 * i) for i in (1, 2, 3)], [0, 0, 0])
    calls.note(f"set_menu_blur {calls.word(calls.reg('r2')):08X}")


def scene_moves(calls):
    calls.expect("pass", calls.reg("r2"), 0)
    calls.note(f"let_world_move {calls.reg('r1')}")


def displaced_time(calls):
    calls.expect("last argument", calls.reg("r2"), 1)
    calls.note(f"show_displaced_time {calls.reg('r1')}")


def debug_menu(calls):
    return DEBUG_MENU if calls.given("debug_menu") else 0


def sounds_paused(calls):
    calls.expect("kinds", calls.word(calls.reg("r2")) if calls.reg("r2") else 1, 1)
    calls.note(f"pause_sounds {calls.reg('r1')}")


MENU_CALLS = {
    **FADES, 0x3E0F28: update, 0x13D93C: blur, 0x19B2E4: scene_moves,
    0x591684: ("void step_world(float)", "s0 r1=0"), 0x13CEE4: ("void tell_renderer_of_menu(bool)", "r1"),
    0x449AE0: ("void call_449AE0()", ""), 0x1E9878: lambda calls: PLAYER_DATA, 0x125F00: lambda calls: 0, 0x1EB828: lambda calls: 1, 0x403E9C: displaced_time,
    0x159934: lambda calls: calls.note(f"choose_mode_sounds {calls.word(MUSIC + 0x34)}"),
    0x1A4D30: debug_menu, 0x4563F4: ("void close_debug_menu_()", "r1=1"),
    0x13CF08: ("void set_music_volume(float)", "s0"), 0x13AF84: ("void set_sound_volume_(unsigned, float, float)", "r1 s0 s1"),
    0x13B028: ("void pause_sound_group_(unsigned)", "r1"), 0x51D434: ("void resume_sound_group_(unsigned)", "r1"),
    0x1274E8: sounds_paused,
}
STUBS = """
namespace msr::script { void make_delayed_calls(float delta, bool only_gui) { note("update %08X %d", shown(delta), only_gui); } }
namespace msr::game {
GameMode* GameObject::find_mode(const String& name) const {
    for (GameMode* mode : s_modes)
        if (mode->m_name == name.c_str()) return mode;
    return nullptr;
}
void set_menu_blur(float strength) { note("set_menu_blur %08X", shown(strength)); }
void let_world_move(bool moves) { note("let_world_move %d", moves); }
void let_music_volume_change() { note("let_music_volume_change"); }
bool time_is_displaced() { return given("displaced") != 0; }
void show_displaced_time(bool shown) { note("show_displaced_time %d", shown); }
float sound_volume(SoundGroup group) { return std::bit_cast<float>(given(group == kSoundGroup5 ? "volume" : "other volume")); }
void set_sound_volume(SoundGroup group, float volume, float seconds) { set_sound_volume_(group, volume, seconds); }
void pause_sound_group(SoundGroup group) { pause_sound_group_(group); }
void resume_sound_group(SoundGroup group) { resume_sound_group_(group); }
void pause_sounds(bool paused) { note("pause_sounds %d", paused); }
void close_debug_menu() { if (given("debug_menu")) close_debug_menu_(); }
}
"""


def surroundings(calls, case):
    game = next(g for g in case.uses if g.name == "g_game").rows[0]["value"]
    arrange(calls, case, game)
    calls.write(0x76F2B4, MADE)
    for at in (0x76F300, 0x76F32C):
        calls.write(at, MADE)
    for at in BLUR_NAMES:
        calls.write(at - 4, 1)
    calls.write(0x7708B8, of(0.3))               # the tunable; ours gets it in music_volume.cpp
    calls.write(0x70EBF8, 0x3F000000 if calls.given("displaced") else 0x3F800000)
    at = calls.there(game)
    calls.write(MUSIC + 0x4EC, 0xFFFFFFFF)
    modes = [calls.there(mode) for mode in case.arguments[2:] if mode]
    for i, mode in enumerate(modes):
        calls.write(NODES + 8 * i, mode, NODES + 8 * i + 8 if i + 1 < len(modes) else 0)
    calls.write(at + 0x26C, len(modes), NODES if modes else 0, NODES + 8 * len(modes) - 8 if modes else 0)
    calls.write(SOUND + 0x1D70, calls.given("other volume"))
    calls.write(SOUND + 0x1D84, calls.given("volume"))


def volume_may_change(calls, case):
    """Leaving the map gives the music's volume free: a byte of an object that ours has no part of."""
    if case.arguments[0].type == "MapMenuMode" and calls.byte(MUSIC + 0x4ED) == 0:
        calls.note("let_music_volume_change")


TUNABLES = ["src/game/tunables/world_tunables.cpp", "src/game/tunables/tunable.cpp", "src/game/reflection/class.cpp", "tests/engine/music_volume.cpp"]


def menu_test(address, name, call, takes=(), parameters=""):
    def register(cases):
        cases.__name__ = name
        noted = Calls(MENU_CALLS, at=address, before=surroundings, after=volume_may_change)
        return differential(address, takes=["pointer", *takes], returns="void", sources=["src/game/engine/menu_modes.cpp", *SOURCES, *TUNABLES],
                            additions=[noted, Names(), Heap()],
                            glue=HEADERS + '#include "game/tunables/world_tunables.h"\n' + noted.definitions + OURS + STUBS +
                            mode_stubs("IngameMenuMode", "MapMenuMode") + f"""
static const bool room = (GameObject::s_modes.reserve(4), true);   // not in a case, where it would count
extern "C" void ours(void* p{parameters}, GameMode* m0, GameMode* m1) {{
    GameObject::s_modes.clear();
    for (GameMode* mode : {{m0, m1}})
        if (room && mode) GameObject::s_modes.push_back(mode);
    {call}
}}
""")(cases)
    return register


def game(is_out=0, **members):
    return Object("GameObject", **{**dict(m_mode=None, m_first_fade=dict(m_rectangle=None, m_is_out=is_out), m_menu_fades_sound=0, m_sound_is_paused=1,
                                          m_volume_before=0.5), **members})


def uses(delta=1 / 30, there=None, **members):
    return [Global("g_game", value=there or game(**members)), Global("g_clock", value=Object("GameClock", m_delta=delta))]


def steps(address, kind):
    @menu_test(address, f"menu_step_{kind}_{address:08X}", f"static_cast<{kind}*>(p)->step(delta);", ["f32", "pointer", "pointer"], ", float delta")
    def cases(rng):
        for clock, out, blur_now in itertools.product(CLOCK_DELTAS, (0, 1), (0.0, 0.3, 1.0, bits(0x7FC00000))):
            yield Case(Object(kind, m_name=text("NAME"), m_blur=blur_now), rng.choice((1 / 30, 0.25)), None, None, uses=uses(clock, is_out=out))


def other_modes(there):
    return [test_mode("LOADING"), test_mode("INGAME")] if there else [test_mode("LOADING"), None]


def enters(address, kind):
    @menu_test(address, f"menu_enter_{kind}_{address:08X}", f"static_cast<{kind}*>(p)->enter(*previous);", ["pointer"] * 3, ", const String* previous")
    def cases(rng):
        for previous, displaced, fades in itertools.product(("INGAME", "MAP_MENU", "MAINMENU", "ingame", ""), (0, 1), (0, 1)):
            for own in ("INGAME_MENU", "MAP_MENU"):
                yield Case(Object(kind, m_name=text(own), m_blur=0.7), Object("String", **text(previous)), None, None,
                           uses=uses(rng.random(), m_menu_fades_sound=fades), answers={"displaced": [displaced], "volume": [of(rng.random())]})


def leaves(address, kind):
    @menu_test(address, f"menu_leave_{kind}_{address:08X}", f"static_cast<{kind}*>(p)->leave(*next);", ["pointer"] * 3, ", const String* next")
    def cases(rng):
        for to, function, closes, there, fades in itertools.product(("INGAME", "MAINMENU", "LOADING"), ("", "Menu.OnLeft"), (0, 1), (0, 1), (0, 1)):
            yield Case(Object(kind, m_name=text("NAME"), m_blur=0.7, m_leave_function=text(function), m_closes_menus=closes),
                       Object("String", **text(to)), *other_modes(there), uses=uses(m_menu_fades_sound=fades),
                       answers={"displaced": [rng.getrandbits(1)], "debug_menu": [rng.getrandbits(1)]})


def gives_back(address, kind):
    @menu_test(address, f"menu_give_back_game_{kind}_{address:08X}", f"static_cast<{kind}*>(p)->give_back_game();", ["pointer"] * 2)
    def cases(rng):
        for closes, displaced, fades in itertools.product((0, 1), repeat=3):
            yield Case(Object(kind, m_name=text("NAME"), m_closes_menus=closes), None, None, uses=uses(m_menu_fades_sound=fades),
                       answers={"displaced": [displaced]})


for test, one, other in ((steps, 0x2D70F4, 0x273858), (enters, 0x2D7288, 0x27398C), (leaves, 0x2D7370, 0x273A70), (gives_back, 0x2D7070, 0x2737E0)):
    test(one, "IngameMenuMode")
    test(other, "MapMenuMode")


def of_game(address, name, call):
    @menu_test(address, name, f"static_cast<GameObject*>(p)->{call};", ["u32", "pointer", "pointer"], ", uint32_t on")
    def cases(rng):
        for on, before, volume in itertools.product((0, 1), (0, 1), (0.0, 0.8, bits(0x7FC00000))):
            for displaced in (0, 1):
                there = game(m_menu_fades_sound=before)
                yield Case(there, on, None, None, uses=uses(there=there),
                           answers={"displaced": [displaced], "volume": [of(volume)], "other volume": [of(0.125)]})


of_game(0x00270AB0, "game_fade_sound_for_menu_00270AB0", "fade_sound_for_menu(on != 0)")
of_game(0x00271724, "game_show_phase_displacement_00271724", "show_phase_displacement(on != 0)")
