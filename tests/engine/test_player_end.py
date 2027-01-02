"""What the player's end shows and how long each part lasts, against the original's beginning (0x0024F68C) and step of it (0x0024FD90): the calls that each step makes, with what they
are given, and how the player's place and what of the level is hidden are left. Who plays is Samus or the ball. What bursts from the third player goes by her suit and Fusion Mode. The menu is stood in for:
what it is told and asked for, and the color of the upper screen, are compared too. So is what becomes of the effects' volume.
Left out here, on both sides: the music of her end."""
import itertools
import struct

from engine.calls import PAGE, Calls
from engine.game_object_calls import text
from harness.differential import Block, Case, Object, differential
from harness.names import Names

SOURCES = ["src/game/engine/player_end.cpp", "src/game/base/string.cpp", "src/game/base/list.cpp", "src/game/reflection/class.cpp", "src/game/graphics/object_place.cpp", "src/game/math/matrix.cpp",
           "src/game/math/vector3.cpp", "src/game/math/angles.cpp", "src/crt/float_math.cpp", "tests/engine/player_end_level.cpp"]
NOTHING, WANT, AGAIN = PAGE, PAGE + 0x10, PAGE + 0x20                # functions
GAME, ANYTHING, CAMERA = PAGE + 0x1000, PAGE + 0x4000, PAGE + 0x6000
PLAYER, THIRD, LIFE, BOSS_LIFE, CONTROLLER, TREE = (PAGE + 0x7000 + 0x1000 * i for i in range(6))
ITEMS, EFFECTS, EFFECT, EFFECT_ITEM, PARTICLES = (PAGE + 0xF400 + 0x200 * i for i in range(5))   # hers, and the third player's
ITS, MODELS, HANDLES = {PLAYER: PAGE + 0xD000, THIRD: PAGE + 0xD400}, {PLAYER: PAGE + 0xE000, THIRD: PAGE + 0xE400}, PAGE + 0xF000
WHO = {PLAYER: "player", THIRD: "third", CAMERA: "camera"}
DEATH, PLACE = 0x708164, 0x64
NAMES = {DEATH: b"death", 0x75FF50: b"powerdeath", 0x75FF54: b"gravitydeath", 0x75FF58: b"variadeath", 0x75FF5C: b"fusiondeath", 0x7086CC: b"ITEM_GRAVITY_SUIT", 0x708708: b"ITEM_VARIA_SUIT"}
VOLUME = 0x1D70, 0x1D88, 0x1DA0                                      # the effects', what it gains in a second, and to where: the original sets them itself
LEFT_OUT = """0x1a4d30 0x1aac88 0x1cfed0""".split()


def before(calls, case):
    calls.write(ANYTHING, *[ANYTHING] * 0x700)                      # whatever is asked of these is there
    calls.write(GAME, *[ANYTHING] * 0x700)
    for at in (0x76F360, 0x76F340, 0x76F228):
        calls.write(at, ANYTHING)
    calls.write(0x76F314, GAME)
    calls.write(ANYTHING + 0x234, 1)                                # the effect of the finished picture so far
    for at, number in zip(VOLUME, (0x3F400000, 0, 0x3F400000)):
        calls.write(ANYTHING + at, number)
    for i, who in enumerate((PLAYER, THIRD)):
        calls.write(who, *[ANYTHING] * 0x80)
        calls.write(HANDLES + 0x10 * i, 0, 1, who)
        calls.write(who + 0x15C, ITS[who])
        calls.write(who + 0x160, ITS[who])
        calls.write(ITS[who] + 0x30, TREE)
        calls.write(TREE, TREE)
        calls.write(TREE + 0x60, AGAIN)
    calls.write(PLAYER + 0x12C, LIFE)
    calls.write(CONTROLLER, CONTROLLER)
    calls.write(CONTROLLER + 0x4C, WANT)
    calls.write(GAME + 0xF8, HANDLES + 0x10)
    given = case.arguments[-1]
    if isinstance(given, Block):                                    # the step's: her place, its angles and scale, what of that counts, whether she is Samus, and whether there is a level
        words = [calls.word(calls.there(given) + 4 * i) for i in range(26)]
        calls.write(PLAYER + PLACE, *words[:23])
        calls.write(PLAYER + 0x108, 0)
        calls.write(GAME + 0xF0, HANDLES if words[23] else HANDLES + 0x10)
        calls.write(GAME + 0x318, ANYTHING if words[24] else 0)
        calls.write(GAME + 0x1858, 0x100 if words[25] else 0)        # Fusion Mode
        calls.write(THIRD + 0x194, EFFECTS)
        calls.write(EFFECT, 0, 0, 0x0609F001)
        calls.write(EFFECT + 0xE0, 1)                               # left out
        calls.write(EFFECT + 0x114, EFFECT_ITEM)
        calls.write(EFFECT_ITEM + 0x44, PARTICLES)
        for who in WHO:                                             # the models, hidden
            if who in MODELS:
                calls.write(ITS[who] + 0x30, MODELS[who])
                calls.write(MODELS[who], *[TREE] * 0x40)
                calls.write(MODELS[who] + 0xDC, 1)
    else:                                                           # the beginning's: whether there is a boss
        calls.write(ANYTHING + 0x90, HANDLES + 0x20)
        calls.write(HANDLES + 0x20, 0, 1, THIRD if given else 0)
        calls.write(THIRD + 0x124, HANDLES + 0x20)
        calls.write(THIRD + 0x12C, BOSS_LIFE)
        calls.write(BOSS_LIFE + 0x50, 0)
        calls.write(GAME + 0x318, ANYTHING)
        calls.write(ANYTHING + 0x370, 0)                            # past the sounds


def who(calls, register="r0"):
    return WHO[calls.reg(register)]


def floats(calls, at, count):
    return " ".join(f"{calls.word(at + 4 * i):08X}" for i in range(count))


def said(name, *what):
    """What is noted of a call: "who", "s0", "r1", or "r1/4", four numbers at a place."""
    def note(calls):
        words = [name]
        for one in what:
            register, _, count = one.partition("/")
            words.append(who(calls) if one == "who" else floats(calls, calls.reg(register), int(count)) if count else f"{calls.reg(one):08X}")
        calls.note(" ".join(words))
        return 0
    return note


def along(calls):
    calls.note("along " + floats(calls, calls.reg("r0"), 3))
    calls.set("s1", calls.given("side"))
    calls.set("s0", 0x40400000)                                     # which isn't taken
    calls.set("s2", 0x40400000)


def plays(calls):
    calls.expect("part that plays", calls.reg("r0"), ITS[THIRD] if calls.reg("r0") == ITS[THIRD] else MODELS[THIRD])
    calls.note(f"plays {calls.text(calls.word(calls.word(calls.reg('r1'))))} {calls.reg('s0'):08X} {calls.reg('r2')} {calls.reg('r3')} {calls.word(calls.reg('sp'))}")


def named(calls, register="r1"):
    return calls.text(calls.word(calls.word(calls.reg(register))))


def item(calls):
    calls.expect("whose items", calls.reg("r0"), ITEMS)
    calls.note("item " + named(calls))
    calls.set("s0", calls.given("item"))


def effect(calls):
    calls.expect("whose effect", calls.reg("r0"), EFFECTS)
    calls.note("effect " + named(calls))
    return EFFECT


def switches(what):
    def note(calls):
        calls.expect("whose effect", calls.reg("r0"), EFFECTS)
        calls.note(f"{what} {named(calls)} {calls.reg('r2')} {calls.reg('r3')}")
        return 0
    return note


def colors(calls):
    calls.expect("whose color", calls.reg("r0"), PARTICLES)
    calls.note(f"colors {calls.reg('r1')} {calls.reg('r2')} {floats(calls, calls.reg('r3'), 4)}")


def steps(calls):
    calls.note(f"steps {who(calls)} {calls.reg('s0'):08X}")


CALLS = {NOTHING: (None, ""), 0x1A5654: lambda calls: PLAYER, 0x26A488: effect, 0x27109C: lambda calls: ITEMS, 0x1C895C: item, 0x1C5C40: switches("enables"), 0x17FF4C: switches("activates"), 0x1D4054: colors, 0x5A4228: lambda calls: 1, 0x1802CC: lambda calls: 1, 0x1826E8: lambda calls: CONTROLLER,
         0x144CE8: lambda calls: CAMERA, 0x19B850: steps, 0x1EB828: lambda calls: 1, WANT: said("wants", "r1/3"), AGAIN: said("starts again"), 0x198D28: said("picture", "r2/4"), 0x1D80A0: said("hides level"),
         0x382CBC: said("flash", "s0", "r1"), 0x382CF0: said("flashes", "s0"), 0x382BBC: said("flash ends"), 0x1B9B64: said("turn", "who", "r1"), 0x1D73E0: said("put", "who", "r1/3", "r2"),
         0x1D7200: said("face", "who", "r1/3"), 0x1E1FF8: plays, 0x1D6480: said("show", "who", "r1"), 0x1B73A8: said("fog", "r1"), 0x12BB44: said("fog's range", "s0", "s1"), 0x13FDD4: said("fog's color", "r1/4"),
         0x1EF544: along, 0x47A678: said("covers", "r1/4"), 0x1510D8: lambda calls: calls.note(f"silences {calls.reg('r1')} {calls.word(calls.reg('r2'))}"), 0x51D560: said("muffles", "r1"),
         0x12B8B4: said("effect", "r1"), 0x49E630: lambda calls: calls.note(f"asks {calls.reg('r1')} {calls.reg('r2')} {calls.reg('r3')} {calls.word(calls.reg('sp'))}"), **{int(at, 16): (None, "") for at in LEFT_OUT}}


class ProgramNames(Names):
    def before_original(self, original, case):
        super().before_original(original, case)
        for at, name in NAMES.items():
            self._write(at, self._make(name))
        self._before = self._counts()


def left(calls, _case):
    hidden = " ".join(str(calls.byte(at)) for at in (MODELS[PLAYER] + 0xDC, MODELS[THIRD] + 0xDC, EFFECT + 0xE0))
    calls.note("effects " + " ".join(f"{calls.word(ANYTHING + at):08X}" for at in VOLUME))
    calls.note(f"place {floats(calls, PLAYER + PLACE, 22)} {calls.word(PLAYER + PLACE + 0x58):X} {calls.byte(PLAYER + 0x108)} hidden {hidden}")


GLUE = """
#define private public
#include "game/engine/game_modes.h"
#undef private
#include <string>
using namespace msr;
void begin_player(const uint32_t* given);
void begin_boss(bool there);
std::string left_player(), left_boss();
void said(const std::string& what) { note("%s", what.c_str()); }
uint32_t answer(const char* of) { return given(of); }
void calls_during(const char*) {}
namespace msr::game { void begin_music_of_her_end() {} }                 // the music is left out here, on both sides
"""


@differential(0x0024FD90, takes=["pointer", "f32", "pointer"], returns="void", sources=SOURCES, additions=[Calls(CALLS, at=0x0024FD90, before=before, after=left), ProgramNames()], glue=GLUE + """
extern "C" void ours(game::IngameMode* mode, float delta, const uint32_t* player) { begin_player(player), mode->step_end(delta), said(left_player()); }
""")
def step_player_end_0024FD90(rng):
    def number(low, high):
        return struct.pack("<f", rng.uniform(low, high))

    def one(part, left_, delta, samus, level, known, fusion=0, items=(0.0, 0.0)):
        turn = [rng.choice((0.0, 0.03, -0.03, 0.05, rng.uniform(-3, 3))) for _ in range(3)]
        matrix = b"".join(number(-1, 1) * 3 + number(-9000, 9000) for _ in range(3)) + struct.pack("<4f", 0, 0, 0, 1)
        matrix = b"".join(b"".join(number(-1, 1) for _ in range(3)) + number(-9000, 9000) for _ in range(3)) + matrix[48:]
        player = matrix + struct.pack("<6f", *turn, *(rng.uniform(0.5, 2) for _ in range(3))) + struct.pack("<4I", known, samus, level, fusion)
        side = struct.unpack("<I", struct.pack("<f", rng.choice((turn[1], turn[1] + 0.02, rng.uniform(-3, 3)))))[0]
        return Case(Object("IngameMode", m_name=text("INGAME"), m_effect_before=2, m_end=part, m_end_seconds=left_), delta, Block(player), answers={"side": [side], "item": [struct.unpack("<I", struct.pack("<f", each))[0] for each in items]})

    for part, left_, delta in itertools.product(range(1, 7), (1.75, 0.5, 0.4, 0.1, 1 / 30, 0.02, 0.0, -0.01), (1 / 30, 1 / 60, 0.0)):
        yield one(part, left_, delta, rng.random() < 0.7, rng.random() < 0.7, rng.choice((7, 7, 4, 5, 6, 3)))
    for samus, known in itertools.product((1, 1, 1, 0), (3, 4, 5, 6, 7)):
        yield one(1, 0.4, 1 / 30, samus, 1, known)
    for part, samus, level, known in itertools.product((1, 2, 5), (0, 1), (0, 1), (3, 4, 7)):
        yield one(part, 0.0 if part > 1 else 0.02, 1 / 30, samus, level, known)
    for fusion, gravity, varia, _ in itertools.product((0, 1), (0.0, 1.0, -1.0, 0.5), (0.0, 1.0, -1.0, 0.5), range(3)):   # what bursts from the third player
        yield one(2, rng.choice((0.0, -0.01)), 1 / 30, 1, 1, 7, fusion, (gravity, varia))


BEGIN = {0x1802CC: lambda calls: 1, 0x1826E8: (None, ""), 0x1A4D30: (None, ""), 0x451400: said("menu rests"), 0x13CEE4: said("menu", "r1"), 0x1809DC: said("speed", "s0", "s1"),
         0x1C6B84: lambda calls: calls.note(f"camera {calls.text(calls.word(calls.reg('r1')))} {calls.reg('r2')}")}


@differential(0x0024F68C, takes=["pointer", "u32"], returns="void", sources=SOURCES, additions=[Calls(BEGIN, at=0x0024F68C, before=before, after=lambda calls, _: calls.note(f"boss {calls.byte(BOSS_LIFE + 0x50)}")),
              ProgramNames()], glue=GLUE + """
extern "C" void ours(game::IngameMode* mode, uint32_t boss) { begin_boss(boss), mode->begin_end(); said(left_boss()); }
""")
def begin_player_end_0024F68C(rng):
    for part, boss in itertools.product((0, 1, 4), (0, 1)):
        yield Case(Object("IngameMode", m_name=text("INGAME"), m_effect_before=2, m_end=part, m_end_seconds=0.25), boss)
