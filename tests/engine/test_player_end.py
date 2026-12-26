"""How long each part of the player's end lasts and when the camera goes on with it, against the original's step of it (0x0024FD90). All that is shown isn't ported, so what it calls
answers nothing. Not compared: the end of the fifth part, where the original asks whether to go on and ours goes on by itself."""
import itertools

from engine.calls import PAGE, Calls
from engine.game_object_calls import text
from harness.differential import Case, Object, differential
from harness.names import Names

SOURCES = ["src/game/engine/player_end.cpp", "src/game/base/string.cpp", "src/game/reflection/class.cpp", "tests/engine/player_end_level.cpp"]
FUNCTION, GAME, ANYTHING, CAMERA = PAGE, PAGE + 0x1000, PAGE + 0x4000, PAGE + 0x6000
SHOWN = """0x12b8b4 0x12bb44 0x13fdd4 0x1510d8 0x17ff4c 0x198d28 0x199158 0x19921c 0x1a4d30 0x1aac88 0x1b73a8 0x1b9b64 0x1c5c40 0x1c895c 0x1cf60c 0x1cf640 0x1cfed0 0x1d4054
0x1d6480 0x1d7200 0x1d73e0 0x1d80a0 0x1d9014 0x1dd400 0x1e1ff8 0x1e49e4 0x1eb828 0x1eca0c 0x1ef544 0x27109c 0x382bbc 0x382cbc 0x382cf0 0x47a678 0x49e630 0x51d560""".split()


def before(calls, _case):
    calls.write(ANYTHING, *[ANYTHING] * 0x700)                      # whatever is asked of these is there
    calls.write(ANYTHING + 0x4C, FUNCTION)
    calls.write(ANYTHING + 0x60, FUNCTION)
    calls.write(ANYTHING + 0x234, 7)                                # the picture's, which it keeps and ours leaves out: it is 7 already
    calls.write(GAME, *[ANYTHING] * 0x700)
    calls.write(GAME + 0xF0, 0, 0)                                  # but no first player
    for at in (0x76F360, 0x76F340):
        calls.write(at, ANYTHING)
    calls.write(0x76F314, GAME)


def steps(calls):
    """0x0019B850: the camera, and then the third player, which ours leaves out."""
    if calls.reg("r0") == CAMERA:
        calls.note(f"camera_steps {calls.reg('s0'):08X}")


CALLS = {FUNCTION: (None, ""), 0x1A5654: lambda calls: ANYTHING, 0x26A488: lambda calls: ANYTHING, 0x5A4228: lambda calls: 1, 0x1802CC: lambda calls: 1, 0x1826E8: lambda calls: ANYTHING, 0x144CE8: lambda calls: CAMERA, 0x19B850: steps,
         **{int(at, 16): (None, "") for at in SHOWN}}


@differential(0x0024FD90, takes=["pointer", "f32"], returns="void", sources=SOURCES, additions=[Calls(CALLS, at=0x0024FD90, before=before), Names()], glue="""
#define private public
#include "game/engine/game_modes.h"
#undef private
using namespace msr;
void calls_during(const char*) {}
void camera_steps(float delta) { note("camera_steps %08X", shown(delta)); }
void goes_on() { std::abort(); }                                    // no case gets there
extern "C" void ours(game::IngameMode* mode, float delta) { mode->step_end(delta); }
""")
def step_player_end_0024FD90(rng):
    for part, left, delta in itertools.product(range(1, 7), (1.75, 0.5, 0.4, 0.1, 1 / 30, 0.02, 0.0, -0.01), (1 / 30, 1 / 60, 0.0)):
        if part < 5 or left > 0:
            yield Case(Object("IngameMode", m_name=text("INGAME"), m64=7, m_end=part, m_end_seconds=left), delta)
