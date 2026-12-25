"""The fades against the original's: the rectangle's color over time, the two over the whole screen, the one behind the menus and
the one between two places; and the script functions that ask for them. Drawing them is a note of the color on both sides."""
import itertools
import struct

from engine.calls import PAGE, Calls
from engine.fade_calls import FADES, HEADERS, OTHER, OURS, POOL, SOURCES, WORLD, arrange, mode_stubs, rectangle_color, shown
from engine.game_object_calls import test_mode
from harness.differential import Block, Case, Global, Object, differential
from harness.floats import SPECIAL, bits, draw
from harness.heap import Heap
from harness.memory import ALLOCATOR
from harness.names import Names

STEP = 1 / 30
NAN, NEGATIVE_NAN = bits(0x7FC00000), bits(0xFFC00000)
SECONDS = [0.0, -0.0, 0.0005, 0.001, 0.0011, -0.001, -0.0011, 0.03, bits(0x3D088888), bits(0x3D088889), bits(0x3D08888A), 0.034,
           0.0343, 0.3, 0.66, 1.0, 2.5, -1.0, bits(0x7F800000), NAN, NEGATIVE_NAN]
ALPHAS = [0.0, 0.2489, 0.249, 0.25, 0.26, 0.5, 1.0, 2.0, -1.0, NAN, NEGATIVE_NAN]


def fade_test(address, call, takes=(), parameters="", into=0, calls=FADES, after_calls="", sources=(), returns="void", heap=()):
    def before(noted, case):
        game = next((g for g in case.uses if g.name == "g_game"), None)
        arrange(noted, case, game.rows[0]["value"] if game else None)
        if into:                       # the original's gets the object that lies in the middle of the case's
            noted.uc.mem_write(noted.object + 0xE2, bytes(2))
            noted.set("r0", noted.object + into)
    noted = Calls(calls, at=address, before=before)
    return differential(address, takes=["pointer", *takes], returns=returns, sources=[*SOURCES, *sources], additions=[noted, Names(), *heap],
                        glue=HEADERS + noted.definitions + OURS + WORLD + mode_stubs() + after_calls +
                        f'extern "C" {"void" if returns == "void" else "uint32_t"} ours(void* p{parameters}) {{ {call} }}')


def color(rng=None):
    return Block(struct.pack("<4f", *(rng.uniform(-0.2, 1.2) if rng else 0.0 for _ in range(4))))


def rectangle(**members):
    return Object("FadeRectangle", **{**dict(m_order=-25000, m_shape=Object("FadeShape", m_picture=Object("ScreenPicture", m_hidden=1)), m_shown=1, m_is_fading=0, m_time=0.0, m_length=0.0,
                                             m_from=dict(r=0.0, g=0.25, b=1.0, a=0.0), m_to=dict(r=1.0, g=0.5, b=0.0, a=0.26), m_stands_still=0),
                                      **members})


# --- the rectangle ---
@fade_test(0x0015505C, "static_cast<FadeRectangle*>(p)->start(s, *from, *to);", ["f32", "pointer", "pointer"],
           ", float s, const FadeColor* from, const FadeColor* to", into=0x10)
def fade_rectangle_starts_0015505C(rng):
    for seconds, alpha in itertools.product(SECONDS, ALPHAS):
        colors = [Object("FadeColor", r=draw(rng), g=rng.random(), b=rng.random(), a=a) for a in rng.sample((alpha, 0.0), 2)]
        yield Case(rectangle(), seconds, *colors)
    for value in SPECIAL:
        yield Case(rectangle(), value, Object("FadeColor", r=value, g=0.0, b=0.0, a=0.0), Object("FadeColor", r=0.0, g=0.0, b=value, a=value))


@fade_test(0x0057EAE4, "static_cast<FadeRectangle*>(p)->step(d);", ["f32"], ", float d", into=0x10)
def fade_rectangle_steps_0057EAE4(rng):
    for length, time, still, seen in itertools.product((0.0, STEP, 0.04, 0.2, 1.0, -1.0, NAN), (0.0, 0.01, 0.1, 0.19, 1.0, 5.0), (0, 1), (0, 1)):
        yield Case(rectangle(m_length=length, m_time=time, m_stands_still=still, m_shown=seen, m_is_fading=rng.randrange(2)), STEP)
    for delta in (0.0, 1 / 60, 0.1, 3.0, -STEP, -3.0, NAN, NEGATIVE_NAN):
        yield Case(rectangle(m_length=0.5, m_time=0.2), delta)
    for _ in range(300):
        ends = [dict(r=draw(rng), g=draw(rng), b=rng.random(), a=rng.random()) for _ in range(2)]
        yield Case(rectangle(m_length=rng.uniform(0, 1), m_time=rng.uniform(0, 1), m_from=ends[0], m_to=ends[1]), rng.uniform(0, 0.1))


# --- the screen's ---
def screen(waits_in_pause=0, **members):
    in_rectangle = {k: members.pop(k) for k in list(members) if k in ("m_is_fading", "m_stands_still")}
    return Object("ScreenFade", **{**dict(m_rectangle=rectangle(**in_rectangle), m_waits_in_pause=waits_in_pause, m_fade_in_waits=0,
                                          m_color=[0.5, 0.25, 0.125], m_alpha=0.25, m_seconds=0.4, m_delay=0.1, m_waited=0.0, m_is_out=0), **members})


HELD = [{"cutscene_holds_fades": [n]} for n in (0, 1)]


@fade_test(0x0014369C, "static_cast<ScreenFade*>(p)->fade_out(s, a, color, holds);", ["f32", "f32", "pointer", "u32"],
           ", float s, float a, const float* color, uint32_t holds")
def fade_out_0014369C(rng):
    for seconds, holds, held in itertools.product(SECONDS, (0, 1), HELD):
        yield Case(screen(), seconds, 0.25, color(), holds, answers=held)
    for alpha in ALPHAS:
        yield Case(screen(), rng.random(), alpha, color(rng), 1)


@fade_test(0x0015C8F8, "static_cast<ScreenFade*>(p)->fade_in(delay, s, a, color);", ["f32", "f32", "f32", "pointer"],
           ", float delay, float s, float a, const float* color")
def fade_in_0015C8F8(rng):
    for delay, held in itertools.product((0.0, -0.0, 0.1, -0.1, 1.0, bits(1), NAN), HELD):
        for seconds in (0.0, 0.3, NAN):
            yield Case(screen(m_is_out=1, m_waited=3.0), delay, seconds, 0.25, color(rng), answers=held)


@fade_test(0x001435D8, "static_cast<ScreenFade*>(p)->begin_fade_in(s, a, color);", ["f32", "f32", "pointer"],
           ", float s, float a, const float* color")
def fade_in_begins_001435D8(rng):
    for seconds, alpha in itertools.product(SECONDS, (0.25, 1.0, NAN)):
        yield Case(screen(m_is_out=1, m_waited=3.0), seconds, alpha, color(rng))


@fade_test(0x00251F98, "static_cast<ScreenFade*>(p)->drop_fade_in();")
def fade_in_is_dropped_00251F98(rng):
    for waits in (0, 1):
        yield Case(screen(m_fade_in_waits=waits, m_waited=1.0))


def in_game(mode):
    return [Global("g_game", value=Object("GameObject", m_mode=mode))]


@fade_test(0x001152EC, "static_cast<ScreenFade*>(p)->step(d);", ["f32"], ", float d")
def fade_steps_001152EC(rng):
    for waits, delay, waited, delta in itertools.product((0, 1), (0.1, STEP), (0.0, 0.0667, 0.09), (STEP, 0.0, 0.2, NAN)):
        yield Case(screen(m_fade_in_waits=waits, m_delay=delay, m_waited=waited, m_is_out=1), delta)
    for stops, fading, still, paused in itertools.product((0, 1), (0, 1), (0, 1), (None, 0, 1)):
        mode = None if paused is None else test_mode("INGAME")
        yield Case(screen(stops, m_is_fading=fading, m_stands_still=still), STEP, uses=in_game(mode), answers={"TestMode::is_paused": [paused or 0]})


class LooseHeap(Heap):
    """Doesn't compare how many blocks nothing leads to: the list of what a layer shows is such."""

    def after_ours(self, library, case):
        return super().after_ours(library, case)["freed"]

    def after_original(self, original, case):
        return super().after_original(original, case)["freed"]


def layer_objects(calls, _case):
    """The renderer's table of what its layers show, one slot long, and its allocator."""
    calls.write(0x76F360, OTHER)
    calls.write(OTHER + 0x210, POOL)
    calls.write(POOL, 0, ALLOCATOR, 5, 0, POOL + 0x100, 1, 1, 0, 0, 0, 0, 0)
    calls.write(0x76F2D8, OTHER + 0x800)
    calls.write(0x76FFF8, 1)           # a number of 0x0015514C is made already


def picture_name(calls):
    if name := calls.text(calls.reg("r1")):
        calls.note(f"texture {name}")
    calls.write(calls.reg("r0"), PAGE + 0x900)
    return calls.reg("r0")


def placed(calls):
    calls.note("place_picture")
    for row in range(4):
        calls.note(shown(calls, calls.reg("r1") + 16 * row))


def on_top_screen(calls):
    calls.expect("layer", calls.reg("r2"), 2)
    calls.note("show_on_top_screen")


def no_picture(calls):
    """The picture has a test of its own."""
    calls.write(calls.reg("r0") + 0x44, 0)


MADE = {0x1B2D94: picture_name, 0x1B3180: (None, ""), 0x1B17B8: lambda calls: PAGE + 0xA00, 0x586C70: no_picture,
        0x1DD3F0: placed, 0x153AA4: rectangle_color, 0x19B1B4: on_top_screen}
noted = Calls(MADE, at=0x001153DC, before=layer_objects)


@differential(0x001153DC, takes=["pointer", "u32", "u32"], returns="pointer", sources=SOURCES, additions=[noted, Names(), LooseHeap()],
              glue=HEADERS + "#include <new>\n" + Calls(FADES).definitions + OURS + WORLD + mode_stubs() + """
extern "C" void* ours(void* p, int32_t order, uint32_t waits) {
    return new (p) ScreenFade(order, waits != 0);
}""")
def fade_is_made_001153DC(rng):
    for order, waits in ((-25000, 0), (-20000, 1)):
        yield Case(Object("ScreenFade"), order & 0xFFFFFFFF, waits)


# --- behind the menus ---
def menu(**members):
    return Object("MenuFade", **{**dict(m_is_out=0, m_time=0.0, m_seconds=0.0, m_runs=0), **members})


@fade_test(0x00594B94, "static_cast<MenuFade*>(p)->fade_out(s);", ["f32"], ", float s")
def menu_fades_out_00594B94(rng):
    for seconds, runs in itertools.product(SECONDS, (0, 1)):
        yield Case(menu(m_runs=runs, m_time=1.0), seconds)


@fade_test(0x00156C4C, "static_cast<MenuFade*>(p)->fade_in(s);", ["f32"], ", float s")
def menu_fades_in_00156C4C(rng):
    for seconds, runs in itertools.product(SECONDS, (0, 1)):
        yield Case(menu(m_runs=runs, m_is_out=1, m_time=1.0), seconds)


@fade_test(0x0012BBCC, "static_cast<MenuFade*>(p)->step(d);", ["f32"], ", float d")
def menu_fade_steps_0012BBCC(rng):
    for runs, out, seconds, time in itertools.product((0, 1), (0, 1), (0.0, 0.001, -0.001, 0.0011, -0.0011, 0.5, NAN), (0.0, 0.2, 0.49, 0.6)):
        yield Case(menu(m_runs=runs, m_is_out=out, m_seconds=seconds, m_time=time), STEP)
    for delta in (0.0, 0.25, -1.0, NAN, NEGATIVE_NAN):
        yield Case(menu(m_runs=1, m_is_out=1, m_seconds=0.75, m_time=0.1), delta)


# --- between two places ---
def transition(delay, left):
    return Object("TransitionFade", m_delay=delay, m_left=left)


@fade_test(0x00335F48, "static_cast<TransitionFade*>(p)->start();")
def transition_starts_00335F48(rng):
    yield Case(transition(-1.0, -1.0))


@fade_test(0x00120558, "static_cast<TransitionFade*>(p)->step(d);", ["f32"], ", float d")
def transition_steps_00120558(rng):
    for delay, left, camera in itertools.product((-1.0, 0.0, -0.0, 0.02, STEP, 0.5, NAN), (-1.0, 0.0, 0.02, 0.8, NAN), (0, 1, 2)):
        yield Case(transition(delay, left), STEP, answers={"camera": [camera]})
    yield Case(transition(0.5, 0.5), NAN)


@differential(0x001205F4, takes=["pointer"], returns="pointer", sources=SOURCES, additions=[Calls(FADES), Names()],
              glue=HEADERS + "#include <new>\n" + Calls(FADES).definitions + OURS + WORLD +
              mode_stubs() + 'extern "C" void* ours(void* p) { return new (p) TransitionFade; }')
def transition_is_made_001205F4(rng):
    yield Case(Object("TransitionFade"))


# --- the scripts' ---
def argument(calls):
    calls.expect("kinds", calls.text(calls.reg("r1")), "f")
    if calls.given("there"):
        calls.write(calls.reg("r2"), calls.given("argument"))
    return calls.given("there")


def answer(calls):
    calls.expect("kinds", calls.text(calls.reg("r1")), "b")
    calls.note(f"answer {calls.reg('r2')}")
    return 1


SCRIPT_FUNCTIONS = ("fade_out", "fade_out_behind_menus", "fade_in", "set_scenario_fade_in_time", "transition_fade_out", "transition_fade_in",
                    "step_first_fade", "is_in_fade_out")
SCRIPT = {**FADES, 0x2251B8: argument, 0x227890: answer}
READ = "struct lua_State;\nnamespace msr::script {\n" + "".join(f"int {n}(lua_State*);\n" for n in SCRIPT_FUNCTIONS) + """
namespace arguments {
bool read(lua_State*, int first, bool more, const char* format, void* const* out) {
    if (first || more || std::strcmp(format, "f")) note("read %d %d %s", first, more, format);
    if (!given("there")) return false;
    *static_cast<float*>(out[0]) = std::bit_cast<float>(given("argument"));
    return true;
}
}
int push_values(lua_State*, std::initializer_list<ScriptValue> values) {
    note("answer %d", std::get<bool>(*values.begin()));
    return int(values.size());
}
}
"""


def script_test(address, name, reads=True):
    def cases(rng):
        for there, value, out in itertools.product((1, 0) if reads else (1,), (0.0, 0.05, 0.6, -1.0) if reads else (0.0,), (0, 1)):
            game = Object("GameObject", m_mode=None, m_first_fade=dict(
                m_rectangle=rectangle(), m_waits_in_pause=0, m_fade_in_waits=1, m_color=[0.0] * 3, m_alpha=0.25, m_seconds=0.5, m_delay=0.02,
                m_waited=0.0, m_is_out=out), m_transition_fade=transition(-1.0, -1.0), m_fade_in_seconds=-1.0)
            yield Case(game, uses=[Global("g_game", value=game)], answers={"there": [there], "argument": [struct.unpack("<I", struct.pack("<f", value))[0]]})
    cases.__name__ = f"script_{name}_{address:08X}"
    fade_test(address, f"return uint32_t(script::{name}(nullptr));", calls=SCRIPT, after_calls=READ, sources=["src/game/script/fade_calls.cpp"], returns="u32")(cases)


script_test(0x002227D0, "fade_out")
script_test(0x00224BD0, "fade_out_behind_menus")
script_test(0x0022179C, "fade_in")
script_test(0x002458E8, "set_scenario_fade_in_time")
script_test(0x00233560, "transition_fade_out", reads=False)
script_test(0x0023055C, "transition_fade_in", reads=False)
script_test(0x00234078, "step_first_fade")
script_test(0x0022810C, "is_in_fade_out", reads=False)
