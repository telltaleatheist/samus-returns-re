"""Where the camera of the player's end wants to be when it gets the camera (0x002EEA40), and when it is over (0x002EE9B8), against the original's. What any controller does as it begins
(0x0024CF88), the one behind it (0x002E9F68) and where the camera is (0x001ED108) are given; that no preset shakes the camera any more (0x001C6B10) is only noted."""
import itertools
import struct

from engine.calls import PAGE, Calls
from harness.differential import Block, Case, Object, differential
from harness.names import Names

SOURCES = ["src/game/camera/death_camera.cpp", "src/game/base/string.cpp", "src/game/reflection/class.cpp", "src/crt/float_math.cpp", "tests/engine/death_camera_level.cpp"]
GAME, PLAYER, LIFE, PART, BEFORE, LEVEL_CAMERA, HANDLES, CONTROLLER, CAMERA = (PAGE + 0x1000 * i for i in range(1, 10))
NAMES = ["", "METROID", "BOSS", "ANIMATED"]
X, Y, Z, HAS_PLAYER, STATE, NEXT, LEVEL, PUSH_X, PUSH_Y = range(9)


class Beside(Calls):
    """The controller stands beside the case's memory, as only what it wants is compared, when it begins as any does."""

    def before_original(self, original, case):
        self.case, self.notes, self._asked, self._ready = case, [], {}, False


def before(calls, case):
    given = case.arguments[-1]
    calls.now = now = [calls.word(calls.there(given) + 4 * i) for i in range(12)]
    calls.write(0x76F314, GAME)
    calls.write(PLAYER + 0x70, now[X])
    calls.write(PLAYER + 0x80, now[Y])
    calls.write(PLAYER + 0x90, now[Z])
    calls.write(PLAYER + 0x12C, LIFE)
    calls.write(LIFE + 0x50, now[STATE] << 8)
    calls.write(PART + 4, HANDLES)
    calls.write(HANDLES, 0, 5, PART)
    calls.write(HANDLES + 0x10, 0, 5, LEVEL_CAMERA)
    calls.write(LEVEL_CAMERA + 0x50, now[LEVEL])
    calls.write(BEFORE + 0x10, BEFORE + 0x20)
    text = NAMES[now[NEXT]].encode() + b"\0"
    calls.uc.mem_write(BEFORE + 0x20, text)
    calls.write(BEFORE + 0x14, len(text) - 1)
    calls.write(BEFORE + 0x140, now[PUSH_X], now[PUSH_Y])
    calls.write(CONTROLLER + 0x8C, HANDLES, HANDLES + 0x10 if now[LEVEL] else 0)


def stands(calls):
    for i, register in enumerate(("s0", "s1", "s2")):
        calls.set(register, calls.now[9 + i])


CALLS = {0x1A5654: lambda calls: PLAYER if calls.now[HAS_PLAYER] else 0, 0x1ED108: stands, 0x2E9F68: lambda calls: BEFORE if calls.now[NEXT] else 0, 0x1802CC: lambda calls: PART, 0x1C6B10: lambda calls: calls.note("shakes end"),
         0x24CF88: lambda calls: calls.note("begins " + " ".join(f"{calls.word(CONTROLLER + 0x58 + 4 * i):08X}" for i in range(6)))}
GLUE = """
#include <string>
void calls_during(const char*) {}
void said(const std::string& what) { note("%s", what.c_str()); }
uint32_t is_over(const uint32_t* given);
void begins(const uint32_t* given);
"""


def given(x, y, z, camera, has_player=1, state=2, next=0, level=0.0, push=(0.0, 0.0)):
    return Block(struct.pack("<3f3If2f3f", x, y, z, has_player, state, next, level, *push, *camera))


@differential(0x002EEA40, takes=["u32", "u32", "pointer"], returns="void", sources=SOURCES, additions=[Beside(CALLS, at=0x002EEA40, before=before), Names()],
              glue=GLUE + 'extern "C" void ours(uint32_t, uint32_t, const uint32_t* given) { begins(given); }')
def death_camera_begin_002EEA40(rng):
    def some(far):
        return [rng.uniform(-far, far) for _ in range(3)]
    for next, has_player, level, far in itertools.product(range(4), (1, 1, 0), (0.0, 0.0, 700.0, 2500.0), (100, 3000)):
        at = some(9000)
        camera = [a + b for a, b in zip(at, some(far))]
        yield Case(CONTROLLER, CAMERA, given(*at, camera, has_player, 2, next, level, some(300)[:2]))


@differential(0x002EE9B8, takes=["u32", "pointer"], returns="u32", sources=SOURCES, additions=[Beside(CALLS, at=0x002EE9B8, before=before), Names()],
              glue=GLUE + 'extern "C" uint32_t ours(uint32_t, const uint32_t* given) { return is_over(given); }')
def death_camera_is_over_002EE9B8(rng):
    for has_player, state in itertools.product((0, 1), (0, 1, 2)):
        yield Case(CONTROLLER, given(1, 2, 3, (4, 5, 6), has_player, state))
