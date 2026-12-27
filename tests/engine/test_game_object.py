"""The game object against the original's: the step and the order of its calls, the start, asking for a mode and the change,
slow motion. What none of it has ported yet is a note of the call on both sides (calls.py)."""
import itertools

from engine.game_object_calls import MODE_CALLS, RENDERER, SLOTS, STEP, arrange, game, script, test_mode, tested, text, wanted
from harness.differential import Block, Case, Name, Object
from harness.floats import bits, of
from harness.heap import Heap
from harness.memory import ALLOCATOR


# --- the step ---
STEP_TEST = tested(0x0010C688, STEP, "g->step(a);")
EARLY = {"cutscene_is_loading": [1]}
FLOATS = [0.0, 1 / 30, 0.4, 0.999, 1.0, 1.5, -0.25, 0.0005]


@STEP_TEST
def game_step_0010C688(rng):
    delta = 1 / 30
    # nothing, a mode, a mode that says every combination of what it can
    yield Case(game(), delta, None, None, None, None)
    for paused, steps, camera, other, hidden, screen in itertools.product((0, 1), repeat=6):
        mode = test_mode("INGAME")
        yield Case(game(mode), delta, mode, None, None, None, answers={
            "TestMode::is_paused": [paused], "TestMode::steps_while_paused": [steps], "free_camera_has_controls": [camera], "other_camera": [other],
            "menus_hide_pause_text": [hidden], "loading_screen_is_active": [screen], "raw": [bits(0x3D088889)]})
    # the two early ends, and a mode asked for meanwhile
    for loading, scenario, asked in itertools.product((0, 1), repeat=3):
        mode, next = test_mode("INGAME"), test_mode("CREDITS")
        yield Case(game(mode, m_scenario_is_loading=scenario, m_mode_is_asked_for=asked, m_mode_asked_for=text("CREDITS"),
                        m_request=wanted()), delta,
                   mode, next, None, None, answers={"cutscene_is_loading": [loading]})
    # a mode asked for in the mode's own step is entered in the same step, and steps in the next
    mode, next = test_mode("INGAME"), test_mode("CREDITS")
    yield Case(game(mode), delta, mode, next, None, None, during={"TestMode::step": "CREDITS"})
    # the speed: easing, slow motion that ends, or that goes on; the mode's step gets the old delta, and a request made there stands
    for left, length, time, function, asks in itertools.product((0.0, 0.02, 1 / 30, 0.5), (0.0, 0.01, 1.0), (0.0, 0.5),
                                                                ("", "Slow.End"), (0, 1)):
        mode, next = test_mode("INGAME"), test_mode("CREDITS")
        easing = dict(m_from=0.25, m_to=0.75, m_length=length, m_difference=0.5, m_time=time,
                      m_curve=text("i" if asks else ""), m_last=0.75)
        yield Case(game(mode, m_slow_seconds_left=left, m_speed_easing=easing, m_slow_end_function=text(function),
                        m_slow_end_kinds=text("")),
                   0.0125, mode, next, None, None, answers={"raw": [bits(0x3D088889)]},
                   during={"slow motion's end": "CREDITS"} if asks and function else {})
    # START, the other button and the sticks
    for start, back, hears in itertools.product((0, 1, 2), (0, 1, 2), itertools.product((0, 1), repeat=3)):
        mode = test_mode("INGAME", m_hears_start=hears[0], m_hears_stick=hears[1], m_hears_back=hears[2])
        messages = [(0x400000, 2, 0.5), (0x800000, 2, -0.75), (4, 1, 1.0), (0x400, 1, 1.0), (0x100000, 1, 1.0),
                    (0x200000, 1, 1.0), (0x1000, 1, 1.0)]
        messages += [(8, start, 1.0)] * bool(start) + [(1, back, 1.0)] * bool(back)
        rng.shuffle(messages)
        yield Case(game(mode, m_input=heard(messages)), delta, mode, None, None, None, answers={"back": [1]})
    for back in (1, 2, 8, 0x400000):                             # the back button is the pad's own, and comes first
        mode = test_mode("INGAME", m_hears_start=1, m_hears_stick=1, m_hears_back=1)
        yield Case(game(mode, m_input=heard([(back, 1, 0.5), (8, 3, 1.0), (1, 1, 1.0), (back, 3, 0.25)])), delta, mode,
                   None, None, None, answers={"back": [back]})
    yield Case(game(m_input=heard([(8, 1, 1.0)])), delta, None, None, None, None)
    # what the real modes do with START
    for kind in ("MainMenuMode", "CreditsMode", "IntroLogosMode", "RecoveryMode"):
        for hears in (0, 1):
            mode = Object(kind, m_name=text("MODE"), m_hears_start=hears, m_hears_stick=1, m_hears_back=1)
            yield Case(game(mode, m_input=heard([(8, 1, 1.0), (1, 1, 1.0)])), delta, mode, None, None, None,
                       answers={"back": [1]})
    for twenty, once, playing in itertools.product((0, 1), (0, 1), (0, 1, 2)):
        mode = Object("CutsceneMode", m_name=text("CUTSCENE"), m_hears_start=1, m_hears_stick=0, m_hears_back=0,
                      m_paused=0, m20=twenty, m21=once)
        yield Case(game(mode, m_input=heard([(8, 1, 1.0)])), delta, mode, None, None, None,
                   answers={"cutscene_is_playing": [playing]}, cutscenes_made=1)
    # the free camera stops time: the mode is paused with it, once
    for paused in ([0, 0, 1], [0, 0], [1], [0, 1, 1]):
        mode = test_mode("INGAME")
        yield Case(game(mode, m_free_camera_stops_time=1), delta, mode, None, None, None,
                   answers={"TestMode::is_paused": paused})
    # motion blur
    for amount, before, playing, made in itertools.product(FLOATS, (0.0, 0.0005, 0.7, 1.0), (0, 1, 2), (0, 1)):
        yield Case(game(m_motion_blur=before), amount, None, None, None, None, answers={"cutscene_is_playing": [playing]},
                   cutscenes_made=made)
    # sound faded for a menu
    for asked, done, volume in itertools.product((0, 1), (0, 1),
                                                 (0.0, 0.001, 0.0011, -0.001, -0.0011, 1.0, bits(0x7FC00000))):
        yield Case(game(m_menu_fades_sound=asked, m_sound_is_paused=done), delta, None, None, None, None,
                   answers={"menu_sound_volume": [of(volume)]})
    yield Case(game(m_transition_fade=None), delta, None, None, None, None)
    # a scenario asked for
    for name, once, m59, m70, fits in itertools.product(
            ("INGAME", "MAINMENU", "CREDITS", "CUTSCENE", "INGAME_MENU", "ingame"), *[(0, 1)] * 4):
        mode = test_mode(name)
        yield Case(game(mode, m_skip_recovery_once=once, m_request=wanted(m59=m59, m70=m70)), delta, mode, None, None, None,
                   answers={"scenario_needs_no_restart": [fits]})
    yield Case(game(m_request=wanted()), delta, None, None, None, None, last=True)


def heard(messages):
    return dict(m_count=len(messages), **{f"m_messages[{i}]": dict(m_input=a, m_event=b, m_value=c) for i,
                                          (a, b, c) in enumerate(messages)})


# --- the change of mode ---
CHANGE = {a: STEP[a] for a in (0x156B64, 0x18406C, *(f for f, slot in zip(MODE_CALLS, SLOTS) if slot in (0x10, 0x14)))}
ENTER, LEAVE = "TestMode::enter", "TestMode::leave"


@tested(0x001302DC, CHANGE, "g->change_mode();", takes=("pointer",))
def game_change_mode_001302DC(rng):
    def case(now, asked, during=None, is_asked=1, **more):
        modes = [test_mode("INGAME"), test_mode("CREDITS"), test_mode("INGAME_MENU"), None]
        by_name = {m.rows[0]["m_name"]["text_"].data[:-1].decode(): m for m in modes if m}
        return Case(game(by_name.get(now), m_mode_is_asked_for=is_asked, m_mode_asked_for=text(asked)), *modes,
                    during=during or {}, **more)
    for now in (None, "INGAME", "CREDITS"):
        for asked in ("INGAME", "CREDITS", "INGAME_MENU", "NOWHERE", "", "ingame", "CREDIT"):
            for during in ({}, {LEAVE: "INGAME_MENU"}, {ENTER: "INGAME_MENU"}, {LEAVE: "INGAME", ENTER: "NOWHERE"},
                           {LEAVE: "NOWHERE"},
                           {"tell_player_mode_changed": "INGAME_MENU"}):
                yield case(now, asked, during)
    yield case("INGAME", "CREDITS", is_asked=0, last=True)


# --- asking, slow motion and the free camera ---
def slow(rng, mode=None, function=None, **members):
    function = rng.choice(("", "Slow.End")) if function is None else function
    return game(mode, m_slow_end_function=text(function), m_slow_end_kinds=text(""), m_speed=rng.uniform(0, 2),
                m_slow_seconds_left=rng.random(),
                m_kept_speed=rng.random(), **members)


NONE = [None] * 4


@tested(0x0012F7C8, {}, "g->ask_for_mode(*static_cast<const msr::String*>(a));", takes=("pointer", "pointer"))
def game_ask_for_mode_0012F7C8(rng):
    for asked, before in itertools.product((0, 1), ("", "INGAME", "CREDITS")):
        for name in ("CREDITS", "", "A mode there is none of"):
            yield Case(game(m_mode_is_asked_for=asked, m_mode_asked_for=text(before)), Object("String", **text(name)), *NONE)


@tested(0x0026FA00, {}, "g->take_back_mode_request();", takes=("pointer",))
def game_take_back_mode_request_0026FA00(rng):
    for asked in (0, 1):
        yield Case(game(m_mode_is_asked_for=asked, m_mode_asked_for=text("CREDITS")), *NONE)


@tested(0x0026E894, {a: STEP[a] for a, slot in zip(MODE_CALLS, SLOTS) if slot in (0x28, 0x2C)},
        "g->set_free_camera_stops_time(a != 0);", takes=("pointer", "u32"))
def game_set_free_camera_stops_time_0026E894(rng):
    for stops, paused, before in itertools.product((0, 1), repeat=3):
        mode = test_mode("INGAME")
        yield Case(game(mode, m_free_camera_stops_time=before), stops, mode, None, None, None,
                   answers={"TestMode::is_paused": [paused]})
        yield Case(game(m_free_camera_stops_time=before), stops, *NONE)


SLOW = {0x18406C: script}


@tested(0x001809DC, SLOW, "g->ease_speed(a, b);", takes=("pointer", "f32", "f32"))
def game_ease_speed_001809DC(rng):
    for seconds in (0.0, -0.0, 1.0, -1.0, bits(0x7FC00000), bits(1)):
        for function in ("", "Slow.End"):
            yield Case(slow(rng, function=function), rng.random(), seconds, *NONE)


@tested(0x0026C6BC, SLOW, "g->set_speed_for(a, b);", takes=("pointer", "f32", "f32"))
def game_set_speed_for_0026C6BC(rng):
    for seconds in (0.0, -0.0, 1.0, -1.0, bits(0x7FC00000), bits(1)):
        for function in ("", "Slow.End"):
            yield Case(slow(rng, function=function), rng.random(), seconds, *NONE)


def name_there(calls, case):
    """The original takes the curve's name itself, not the place of its handle."""
    arrange(calls, case)
    calls.set("r1", calls.word(calls.reg("r1")))


@tested(0x0026DB9C, SLOW, "g->ease_speed_for(b, c, *static_cast<const msr::StringId*>(a));",
        takes=("pointer", "pointer", "f32", "f32"), before=name_there)
def game_ease_speed_for_0026DB9C(rng):
    for seconds, function, curve in itertools.product((0.0, 1.0), ("", "Slow.End"), ("", "o", "ii")):
        yield Case(slow(rng, function=function), Name(curve), rng.random(), seconds, *NONE)


@tested(0x00143A60, SLOW, "g->end_slow_motion();", takes=("pointer",))
def game_end_slow_motion_00143A60(rng):
    for function in ("", "Slow.End"):
        for during in ({}, {"slow motion's end": "CREDITS"}):
            yield Case(slow(rng, function=function), *NONE, during=during)


@tested(0x0026E910, {}, "g->call_at_slow_motion_end(static_cast<const char*>(a), static_cast<const char*>(b), nullptr);",
        takes=("pointer", "pointer", "pointer"),
        before=lambda calls, case: (arrange(calls, case), calls.set("r3", 0)))
def game_call_at_slow_motion_end_0026E910(rng):
    for function, kinds in itertools.product(("Slow.End", ""), ("", "bfis")):
        yield Case(slow(rng), Block(function.encode() + b"\0"), Block(kinds.encode() + b"\0"), *NONE)


@tested(0x0026BEE0, {}, "g->keep_speed();", takes=("pointer",),
        before=lambda calls, case: (arrange(calls, case), calls.write(RENDERER + 0x20C, 0)),
        after=lambda calls, _case: calls.note("tell_renderer_speed_is_kept" if calls.word(RENDERER + 0x20C) == 0x3F800000
                                              else "nothing"))
def game_keep_speed_0026BEE0(rng):
    for _ in range(4):
        yield Case(slow(rng), *NONE)


@tested(0x0026CD94, {}, "g->give_back_speed();", takes=("pointer",))
def game_give_back_speed_0026CD94(rng):
    for _ in range(4):
        yield Case(slow(rng), *NONE)


# --- the start, and being made ---
class LooseHeap(Heap):
    """Doesn't compare how many blocks nothing leads to: the original's list of modes, and what our object doesn't keep, are such."""

    def after_ours(self, library, case):
        return super().after_ours(library, case)["freed"]

    def after_original(self, original, case):
        return super().after_original(original, case)["freed"]


def keeps(calls):
    return calls.reg("r0")


def message_array(calls):
    """The listener's messages and the blackboards are made; the other arrays are of what ours doesn't keep."""
    return calls.RUN if calls.reg("r1") in (0x12040C, 0x114D0C) else calls.reg("r0")


NOT_KEPT = {a: keeps for a in (0x12D8BC, 0x1C310C, 0x115B40, 0x1337E8, 0x15AEA8, 0x16E9C8, 0x16E950, 0x12CF3C, 0x134A50,
                               0x13C7BC, 0x16EA10,
                               0x12DA2C, 0x12195C, 0x1215BC, 0x180C6C, 0x125844, 0x115674)}


def make_fade(calls):
    """What 0x001153DC leaves, but for the rectangle, which its own test compares."""
    calls.note(f"make_fade {calls.reg('r1') - (1 << 32 if calls.reg('r1') >> 31 else 0)} {calls.reg('r2')}")
    at = calls.reg("r0")
    for offset, value in ((0, bytes(6)), (8, bytes(0x1C)), (0x24, b"\1")):
        calls.uc.mem_write(at + offset, value)
    return at


def player_info(calls):
    """CPlayerInfo is made by the original, but for three parts with names that ours doesn't keep."""
    return calls.RUN


@tested(0x0010DF68, {**NOT_KEPT, 0x115B40: player_info, 0x135AA4: keeps, 0x1353F4: keeps, 0x136AD4: keeps, 0x1153DC: make_fade, 0x2FDF80: message_array}, "new (g) GameObject;", takes=("pointer",), heap=LooseHeap,
        before=None)
def game_new_0010DF68(rng):
    # What the original doesn't set, ours starts at 0 (docs/fixes.md).
    yield Case(Object("GameObject", m_unload=0, m_unload_packs=0, m_speed_easing=dict(m_last=0.0), m_sound_is_paused=0,
                      m_volume_before=0.0, m_menu_fade=dict(m_is_out=0)), *NONE, last=True)


def fade_out(calls):
    which = {0x75C: "first", 0x78C: "second"}[calls.reg("r0") - calls.object]
    color = " ".join(f"{calls.word(calls.reg('r1') + 4 * i):08X}" for i in range(3))
    calls.note(f"fade_out_{which} {calls.reg('s0'):08X} {calls.reg('s1'):08X} {color} {calls.reg('r2')}")


SCRIPTS = "init scenario camerafxpresets cutscenes husks enemies sound".split()


def start_script(calls):
    at = calls.given("script")
    calls.expect("script", calls.string(calls.reg("r1")), f"system/scripts/{SCRIPTS[at]}.lua")
    if at == 0:
        calls.note("load_start_up_scripts")


def listener(calls):
    calls.note(f"listen {int(calls.reg('r1') == calls.object + 0x7D8)}")


def modes_added(calls, _case):
    calls.expect("modes", calls.word(calls.object + 0x26C), 9)
    node = calls.word(calls.object + 0x270)
    while node:
        mode, node = calls.word(node), calls.word(node + 4)
        calls.note(f"mode {calls.string(mode + 4)} {''.join(str(calls.byte(mode + 0x18 + i)) for i in range(5))}")


START = {
    0x11F844: ("void read_language_texts()", ""), 0x11E3E0: (None, ""), 0x133C60: (None, ""),
    0x11E314: ("void read_item_drops()", ""),
    0x12355C: ("void load_item_drop_models()", ""), 0x14369C: fade_out,
    0x134F7C: start_script, 0x122150: listener,
    0x12BA70: ("void give_renderer_its_callbacks()", "r1=0x1143F4"), 0x13FDA8: (None, "r1=0x114434"),
    0x13389C: keeps, 0x140934: (None, ""),
}


def before_start(calls, case):
    arrange(calls, case)
    calls.write(calls.object + 0x26C, 0, 0, 0, ALLOCATOR)


@tested(0x0010D6B8, START, """g->start();
    for (const GameMode* m : GameObject::s_modes)
        note("mode %s %d%d%d%d%d", m->m_name.c_str(), m->m_hears_start, m->m19, m->m_hears_stick, m->m_start_is_forbidden,
             m->m_hears_back);""",
        takes=("pointer",), heap=LooseHeap, before=before_start, after=modes_added)
def game_start_0010D6B8(rng):
    yield Case(game(m_speed=0.75), *NONE, answers={"script": list(range(7))}, last=True)
