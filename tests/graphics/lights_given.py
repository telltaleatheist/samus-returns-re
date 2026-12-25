"""The lights' own data, as tests begin with it, and commands for the functions that send the lights' tables: the original has those tables as
commands inside its data, ours beside it."""
import ctypes
import struct

from graphics.commands import Commands
from graphics.light_registers import words_of
from harness.floats import draw
from harness.memory import Global

LIGHTS, MATERIAL_LIGHT = 0x0079EED4, 0x0079FB7C
TABLES = [MATERIAL_LIGHT + 0x14 + i * 0x40C for i in range(3)] + [LIGHTS + 0x1B4, LIGHTS + 0x5C0]
VIEWS, PLACES, KEPT, SIZE_AT = 0x007A0AF8, 0x0079E6D4, 0x00764564, 0x2C      # of the two eyes; what 0x0054C2F0 makes for each, and how long that is
DRAWER_VIEW, OTHER_WAY = 0x8CF8, 0x89E4


def some_bytes(rng, count):
    return [rng.randrange(256) for _ in range(count)]


def number(rng):
    return draw(rng) if rng.random() < 0.05 else rng.choice((0.0, 1.0, rng.uniform(-4, 4), rng.uniform(-20000, 20000)))


def lights(rng, **more):
    """Global g_lights: the first light counts, as always."""
    flag = lambda: rng.getrandbits(1)
    colors = lambda: dict(m_diffuse=some_bytes(rng, 3), m_ambient=[0, 0, 0])
    told = {f"m_told[{i}]": dict(m_number=i, m_weakens=[flag(), flag()], m_highlights=some_bytes(rng, 6), **colors()) for i in range(8)}
    given = {f"m_given[{i}]": dict(m_kind=rng.choice((0, 1, 2, 3, 3)), m_highlights=some_bytes(rng, 8), m_nearest=number(rng), m_farthest=number(rng), m_on=flag(), m_changed=flag(),
                                   m_place=dict(zip("xyz", (number(rng) for _ in range(3)))), m_direction=dict(zip("xyz", (rng.uniform(-1, 1) for _ in range(3)))), **colors())
             for i in range(8)}
    uses = {f"m_uses[{i}]": dict(m_looked_up_by=rng.randrange(8), m_from_zero=flag(), m_scale=rng.randrange(8)) for i in range(4)}
    return Global("g_lights", **{**told, **given, **uses, **dict(m_told_overall=some_bytes(rng, 3), m_counts=[1, *(flag() for _ in range(7))], m_is_spot=[flag() for _ in range(8)],
                  m_falls_off=[flag() for _ in range(8)], m_setup=rng.randrange(8), m_fresnel_alphas=rng.randrange(4), m_first_on=flag(), m_second_on=flag(),
                  m_on_everything=some_bytes(rng, 3), m_falloff_changed=flag(), m_spot_changed=flag(), m_fresnel_for_first=flag(), m_fresnel_for_second=flag()), **more})


def material_light(rng, **more):
    flag = lambda: rng.getrandbits(1)
    return Global("g_material_light", **{**{f"m_tables[{i}]": dict(m_on=flag(), m_changed=flag()) for i in range(3)}, "m_colors": some_bytes(rng, 20), "m_colors_changed": flag(), **more})


def table(rng):
    return [(rng.randrange(4096), rng.randrange(-2047, 2048)) for _ in range(256)]


class LightCommands(Commands):
    """Case(..., steps=[five tables as from table()]); drawer: the case's, for a function that says where the lights are."""

    glue = Commands.glue + """
#include "game/graphics/lights.h"
extern "C" void harness_steps(const int16_t* from) {
    for (auto& table : msr::game::g_light_steps)
        for (auto& step : table) step = {uint16_t(from[0]), from[1]}, from += 2;
}
"""

    def before_ours(self, library, case):
        super().before_ours(library, case)
        numbers = [n for steps in case.given["steps"] for step in steps for n in step]
        library.harness_steps((ctypes.c_int16 * len(numbers))(*numbers))

    def before_original(self, original, case):
        super().before_original(original, case)
        self.steps = [words_of(steps) for steps in case.given["steps"]]
        self.drawer = case.memory.pointer(case.given["drawer"])[0] if "drawer" in case.given else None

    def _place(self, uc):
        super()._place(uc)
        for at, words in zip(TABLES, self.steps):
            uc.mem_write(at, words)
        if self.drawer:
            view = bytes(uc.mem_read(self.drawer + DRAWER_VIEW, 0x40))
            uc.mem_write(VIEWS, view)
            uc.mem_write(VIEWS + 0x80, view)
            uc.mem_write(self.drawer + OTHER_WAY, b"\0")

    def read_original(self, original, case, value, after):
        value, after = super().read_original(original, case, value, after)
        if self.drawer:                         # sent before each draw, by 0x0054CBD8
            size = struct.unpack_from("<I", after[KEPT], SIZE_AT)[0]
            self.words += struct.unpack(f"<{size // 4}I", after[PLACES][:size])
        return value, after
