"""The effects against the original's: made, started from a widget, and a step of each."""
import binascii

from harness.differential import Case, Name, Object, differential
from harness.memory import name_place
from menus import widgets
from menus.widgets import placement, tested, text, tree

MORE = ["src/game/menus/effects.cpp", "src/game/engine/easing.cpp", "src/crt/random.cpp"]
CLASSES = ["BlinkEffect", "FadeEffect", "MoveEffect", "ShakeEffect"]
NAMES = ["BlinkFX", "FadeFX", "TransformInterpFX", "ShakeFX"]
PLACES = [0x707EF8, 0x7082B0, 0x708EC4, 0x708D04]        # where the original keeps their ids
INCLUDE = '#include "game/menus/effects.h"\n'
GLUE = INCLUDE + """
namespace msr::game {
struct FourNames {
    static constexpr uint32_t k3dsSize = 0x10;
    StringId m_names[4];   // +0x00
};
Vector2 lower_screen() { return {320, 240}; }
}
"""


def named(calls, _case):
    for place, name in zip(PLACES, NAMES):
        calls.write(place, name_place(binascii.crc32(name.encode()) ^ 0xFFFFFFFF))


def named_by_value(calls, case):
    """The original is given the id itself, not where one is."""
    named(calls, case)
    calls.set("r1", calls.word(calls.reg("r1")))


def effect_test(address, call, before=named, **more):
    return tested(address, call, before=before, more_sources=MORE, more_glue=GLUE, **more)


def names():
    return Object("FourNames", m_names=NAMES)


def near(rng, color):
    """A color a widget may have at that moment: that one, nearly that, or another."""
    return [c + rng.choice([0, 0, 0.0005, -0.0011, rng.uniform(-1, 1)]) for c in color]


def color(rng):
    return [rng.choice([0.0, 1.0, -1.0, rng.random(), rng.random()]) for _ in range(4)]


def look(rng):
    p = placement(rng)
    return {k: p[k] for k in ("m_across", "m_down", "m_position", "m_angle", "m_size", "m_scale", "m_depth", "m_color")}


def blink(rng, widget):
    own = color(rng)
    widget.rows[0]["m_own"]["m_color"] = near(rng, own)
    return Object("BlinkEffect", m_is_new=rng.random() < 0.3, m_color=color(rng), m_period=rng.choice([-1.0, 0.0, 0.5, 0.2, 2.0]),
                  m_seconds_left=rng.choice([-1.0, 0.0, 0.03, 0.05, 1.0]), m_widgets_color=own, m_time=rng.uniform(0, 0.5), m_widget=widget)


def fade(rng, widget):
    length = rng.choice([-1.0, 0.0, 0.5, 0.05, 1.0])
    return Object("FadeEffect", m_is_new=rng.random() < 0.3, m_from=color(rng), m_to=color(rng), m_time=rng.choice([0.0, 0.03, rng.uniform(0, 1), length]),
                  m_length=length, m_widget=widget)


def move(rng, widget):
    length = rng.choice([0.0, 0.5, 0.05, 1.0])
    return Object("MoveEffect", m_widget=widget, m_from=look(rng), m_to=look(rng), m_across=rng.randrange(4), m_down=rng.randrange(4), m_curve=rng.choice([1, 2, 2, 3]),
                  m_what=rng.choice([1, 2, 8, 0x10, 0xFFFFFFFF, 0xFFFFFFFF]), m_length=length, m_time=rng.choice([0.0, 0.03, rng.uniform(0, 1), length]),
                  m_is_running=rng.random() < 0.9)


def shake(rng, widget):
    length = rng.choice([0.0, 0.5, 0.05, 1.0])
    return Object("ShakeEffect", m_curve=text(rng.choice(["", "s", "2", "q", "si"])).rows[0], m_strength=rng.choice([0.05, 0.5, 1.0]), m_length=length,
                  m_time=rng.choice([0.0, 0.03, rng.uniform(0, 1)]), m_from=[rng.uniform(-1, 1), rng.uniform(-1, 1)], m_widget=widget)


MAKERS = [blink, fade, move, shake]


# --- made ---
for kind, address in zip(CLASSES, (0x00506C98, 0x00504B34, 0x004EF33C, 0x00516CF4)):
    def new(rng, kind=kind):
        yield Case(Object(kind), tree(rng)["One"], uses=[names()])
    new.__name__ = f"effect_new_{kind}_{address:08X}"
    effect_test(address, f"return new (const_cast<void*>(static_cast<const void*>(w))) {kind}(*static_cast<CDisplayObject*>(const_cast<void*>(a)));",
                takes=("pointer", "pointer"), returns="pointer")(new)

# --- a step ---
for kind, address, make in zip(CLASSES, (0x00506A40, 0x005049C8, 0x004EF0E4, 0x00516BB4), MAKERS):
    def step(rng, make=make):
        for _ in range(300):
            all_ = tree(rng)
            yield Case(make(rng, all_["One"]), rng.choice([0.0, 1 / 30, 1 / 30, rng.uniform(0, 1)]), uses=[all_["Root"], names()])
    step.__name__ = f"effect_step_{kind}_{address:08X}"
    effect_test(address, "reinterpret_cast<Effect*>(w)->step(a);", takes=("pointer", "f32"))(step)

# --- over or not ---
for kind, address, make in zip(CLASSES, (0x005CBB98, 0x005CBB5C, 0x005CB910, 0x005CBC08), MAKERS):
    def over(rng, make=make):
        for _ in range(20):
            yield Case(make(rng, tree(rng)["One"]), uses=[names()])
    over.__name__ = f"effect_is_over_{kind}_{address:08X}"
    effect_test(address, "return reinterpret_cast<Effect*>(w)->is_over();", returns="bool")(over)


# --- from its widget ---
def with_effects(rng, wanted):
    """A widget with up to three effects; the one asked for is there, or there is room for it."""
    all_ = tree(rng)
    one = all_["One"]
    others = [m for m in MAKERS if m is not wanted]
    rng.shuffle(others)
    running = others[:rng.randrange(3)] + [wanted] * (rng.random() < 0.5)
    rng.shuffle(running)
    one.rows[0].update(m_effect_count=len(running), m_effects=[*(m(rng, one) for m in running), *[None] * (3 - len(running))])
    return one, all_["Root"]


def from_widget(address, call, name, wanted, arguments, takes, returns="void", **more):
    def cases(rng):
        for _ in range(80):
            one, root = with_effects(rng, wanted or rng.choice(MAKERS))
            yield Case(one, *arguments(rng), uses=[root, names()])
    cases.__name__ = f"effect_{name}_{address:08X}"
    effect_test(address, call, takes=("pointer", *takes), returns=returns, **more)(cases)


def a_color(rng):
    return Object("Color", **dict(zip("rgba", color(rng))))


COLOR = "*static_cast<const Color*>(a)"
period = lambda rng: rng.choice([-1.0, 0.0, 0.5])
from_widget(0x004A54B8, "return &w->blink();", "blink", blink, lambda rng: [], (), "pointer")
from_widget(0x004A8944, "return &w->fade();", "fade", fade, lambda rng: [], (), "pointer")
from_widget(0x004A80D0, "return &w->move();", "move", move, lambda rng: [], (), "pointer")
from_widget(0x004A8248, "return w->effect(*static_cast<const StringId*>(a));", "by_name", None, lambda rng: [Name(rng.choice(NAMES))], ("pointer",), "pointer",
            before=named_by_value)
from_widget(0x004A8860, f"w->start_blinking({COLOR}, d, e, b);", "start_blinking", blink,
            lambda rng: [a_color(rng), rng.randrange(2), rng.choice([-1.0, 0.0, 0.5]), period(rng)], ("pointer", "u32", "f32", "f32"))
from_widget(0x004A6E70, "w->set_blink_period(a);", "set_blink_period", blink, lambda rng: [period(rng)], ("f32",))
from_widget(0x004A87D8, "w->start_fading(a);", "start_fading", fade, lambda rng: [period(rng)], ("f32",))
from_widget(0x004A8024, f"w->fade_to({COLOR});", "fade_to", fade, lambda rng: [a_color(rng)], ("pointer",))
from_widget(0x004A8828, "return w->is_fading();", "is_fading", fade, lambda rng: [], (), "bool")
from_widget(0x004A82B0, "w->shake(*static_cast<const String*>(a), b, d);", "shake", shake,
            lambda rng: [text(rng.choice(["s", "", "si"])), rng.uniform(0, 1), rng.uniform(0, 1)], ("pointer", "f32", "f32"))

START = "uint16_t({}), {}, Edge({}), Edge({})"


@effect_test(0x004EEFA4, "reinterpret_cast<MoveEffect*>(w)->start(n, *static_cast<const Look*>(a), *static_cast<const Look*>(b), " + START.format(*"defg") + ");",
             takes=("pointer", "pointer", "pointer", "u32", "u32", "u32", "u32", "f32"), names="abdefgn")
def effect_start_move_004EEFA4(rng):
    for _ in range(60):
        yield Case(move(rng, tree(rng)["One"]), Object("Look", **look(rng)), Object("Look", **look(rng)), rng.choice([1, 2]), rng.randrange(32),
                   rng.randrange(4), rng.randrange(4), rng.uniform(0, 2), uses=[names()])


@effect_test(0x004EF0A8, "reinterpret_cast<MoveEffect*>(w)->start(n, *static_cast<const Look*>(a), " + START.format(*"bdef") + ");",
             takes=("pointer", "pointer", "u32", "u32", "u32", "u32", "f32"), names="abdefn")
def effect_start_move_from_its_widget_004EF0A8(rng):
    for _ in range(60):
        yield Case(move(rng, tree(rng)["One"]), Object("Look", **look(rng)), rng.choice([1, 2]), rng.randrange(32), rng.randrange(4), rng.randrange(4),
                   rng.uniform(0, 2), uses=[names()])


# --- colors ---
@differential(0x005003E8, takes=["pointer", "pointer", "pointer", "f32"], returns="void",
              sources=[*widgets.SOURCES[:1], "src/game/math/vector2.cpp", "src/game/math/interpolate.cpp"], glue="""
#include "game/menus/placement.h"
using namespace msr::game;
extern "C" void ours(Color* out, const Color* a, const Color* b, float t) { *out = between(*a, *b, t); }
""")
def color_between_005003E8(rng):
    for _ in range(300):
        yield Case(Object("Color", r=0.0, g=0.0, b=0.0, a=0.0), a_color(rng), a_color(rng), rng.choice([0.0, 1.0, -0.5, 1.5, rng.random(), rng.random()]))
