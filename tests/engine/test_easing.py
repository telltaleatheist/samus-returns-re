"""Easings and their curves against the original's."""
import zlib

from engine.calls import Calls
from harness.differential import Block, Case, Name, Object, differential
from harness.floats import SPECIAL, bits
from harness.heap import Heap
from harness.names import Names

SOURCES = ["src/game/engine/easing.cpp", "src/game/base/string.cpp"]
LETTERS = "2CIOPRSadioqrsz"
NEAR = [bits(b) for b in (0x3DCCCCCC, 0x3DCCCCCD, 0x3DCCCCCE)]     # 0.1, where `d` begins
RANDOM = {0x00103580: lambda calls: calls.given("random")}
INCLUDE = """
#include "crt/random.h"
#include "game/engine/easing.h"
void calls_during(const char*) {}
int32_t msr::crt::random() { return static_cast<int32_t>(given("random")); }
"""


def text(value):
    data = value.encode()
    return {"text_": Block(data + b"\0"), "length_": len(data), "hash_": zlib.crc32(data) ^ 0xFFFFFFFF}


def numbers(rng):
    return {"random": [rng.getrandbits(31) for _ in range(8)]}


def curves(rng, many):
    return ["", *LETTERS, "x", "2x", "ii", *("".join(rng.choices(LETTERS, k=rng.randrange(2, 6))) for _ in range(many))]


@differential(0x0013C23C, takes=["pointer", "f32"], returns="f32", sources=SOURCES, additions=[Calls(RANDOM), Names()],
              glue=INCLUDE + """
extern "C" float ours(const char* letters, float t) { return msr::game::follow_curve(t, letters); }
""")
def follow_curve_0013C23C(rng):
    for curve in curves(rng, 100):
        for t in [*SPECIAL, *NEAR, *(rng.random() for _ in range(20)), rng.uniform(-3, 3)]:
            yield Case(Block(curve.encode() + b"\0"), t, answers=numbers(rng))
    for _ in range(400):         # at the end, where what is next to 0 or 1 becomes that
        yield Case(Block("".join(rng.choices(LETTERS, k=rng.randrange(3, 12))).encode() + b"\0"), 1.0, answers=numbers(rng))
        yield Case(Block(b"r\0"), 1.0, answers={"random": [rng.choice((0, 1, 0x7FFE, 0x7FFF, rng.getrandbits(15)))]})


def take_name(calls, _case):
    """The original takes the name itself, not the place of its handle."""
    calls.set("r1", calls.word(calls.reg("r1")))


@differential(0x00151908, takes=["pointer", "pointer", "f32", "f32", "f32"], returns="void", sources=SOURCES,
              additions=[Calls(RANDOM, at=0x00151908, before=take_name), Names(), Heap()], glue=INCLUDE + """
extern "C" void ours(msr::game::Easing* easing, const msr::StringId* curve, float from, float to, float seconds) {
    easing->start(from, to, seconds, *curve);
}
""")
def easing_start_00151908(rng):
    for before in ("", "2", "sz"):
        for curve in curves(rng, 20):
            yield Case(Object("Easing", m_curve=text(before)), Name(curve), rng.uniform(-4, 4), rng.uniform(-4, 4),
                       rng.random(), answers=numbers(rng))
    for a in SPECIAL:
        yield Case(Object("Easing", m_curve=text("")), Name("o"), a, rng.choice(SPECIAL), rng.choice(SPECIAL))


@differential(0x00128654, takes=["pointer", "f32"], returns="f32", sources=SOURCES, additions=[Calls(RANDOM), Names()],
              glue=INCLUDE + """
extern "C" float ours(msr::game::Easing* easing, float seconds) { return easing->step(seconds); }
""")
def easing_step_00128654(rng):
    def easing(curve, **members):
        given = dict(m_from=rng.uniform(-2, 2), m_length=rng.choice((0.0, 0.5, 2.0)), m_difference=rng.uniform(-2, 2),
                     m_time=rng.random(), m_last=7.5)
        return Object("Easing", m_curve=text(curve), **{**given, **members})
    for curve in curves(rng, 20):
        for _ in range(8):
            yield Case(easing(curve), rng.choice((0.0, 1 / 30, 0.5, rng.random())), answers=numbers(rng))
    for special in SPECIAL:
        for name in ("m_from", "m_length", "m_difference", "m_time"):
            yield Case(easing("", **{name: special}), 0.25)
        yield Case(easing("i"), special)
