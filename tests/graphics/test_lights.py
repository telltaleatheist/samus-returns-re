"""The lights on pixels (src/game/graphics/lights.cpp), against the original's. What a program sets of them is in test_choice.py, and a kept
program's tables in test_told.py."""
import struct

from graphics.commands import commands_end
from graphics.light_registers import steps
from graphics.lights_given import LIGHTS, LightCommands, lights, material_light, number, some_bytes, table
from graphics.no_object import NoObject
from graphics.settings import mixing
from harness.additions import Addition
from harness.differential import Block, Case, Global, Object, differential
from harness.floats import SPECIAL, draw, of

SOURCES = [f"src/game/graphics/{name}.cpp" for name in ("draw", "draw_state", "texture_units", "color_mixing", "fog", "lights", "vertex_numbers", "vertex_format", "pixel_settings", "drawer")] \
    + ["src/game/math/matrix.cpp", "src/crt/float_math.cpp"]
GLUE = '#include "game/graphics/lights.h"\n#include "game/graphics/drawer.h"\n#include "game/graphics/draw.h"\n#include "game/graphics/pixel_settings.h"\n#include "game/graphics/vertex_numbers.h"\nusing namespace msr::game;\n'


# --- a material's colors ---
for _which, _address in (("kOverallColor", 0x0054C130), ("kDiffuseColor", 0x0054C178), ("kFirstHighlightColor", 0x0054C208), ("kSecondHighlightColor", 0x0054C250), ("kOwnColor", 0x0054C1C0)):
    def _cases(rng):
        for _ in range(60):
            yield Case(*(rng.randrange(2) for _ in range(3)), uses=[Global("g_material_light", m_colors=[rng.randrange(2) for _ in range(20)])])
    _cases.__name__ = f"set_material_light_{_address:08X}"
    differential(_address, takes=["u32"] * 3, returns="void", sources=SOURCES, glue=GLUE + f'extern "C" void ours(uint8_t r, uint8_t g, uint8_t b) {{ set_material_light({_which}, {{r, g, b}}); }}')(_cases)


# --- the tables ---
@differential(0x001AD478, takes=["f32", "pointer", "pointer", "u32"], returns="void", sources=SOURCES, glue=GLUE + """
extern "C" void ours(float last_step, uint32_t* to, const float (*values)[256], uint32_t) {
    msr::gfx::LightStep steps[256];
    make_light_table(last_step, *values, steps);
    for (int i = 0; i < 256; ++i) {
        const int step = steps[i].step;
        to[i ? i + 1 : 0] = steps[i].value | uint32_t(step < 0 ? -step : step) << 12 | uint32_t(((*values)[i + 1 & 255] - (*values)[i] < 0 && i < 255) || (i == 255 && last_step < 0)) << 23;
    }
    to[1] = 0x0FFF01C8, to[257] = 0;
}""")
def make_light_table_001AD478(rng):
    block = lambda values: Block(struct.pack("<256I", *(of(v) for v in values)))
    for _ in range(25):
        yield Case(rng.uniform(-1.2, 1.2), Block(bytes(0x408)), block([rng.uniform(-0.2, 1.2) for _ in range(256)]), 1)
        yield Case(0.0, Block(bytes(0x408)), block(sorted(rng.random() for _ in range(256))), 1)
        yield Case(rng.choice((2.0, -2.0, 1e30)), Block(bytes(0x408)), block([rng.choice((0.0, 0.5, 1.0, 4095.5 / 4096, 1e30, -1e30, 1e-30)) for _ in range(256)]), 1)


class Made(Addition):
    """The tables that were made, by the flags that say so."""

    glue = """
#include <string>
#include "game/graphics/lights.h"
extern "C" const char* harness_made() {
    using namespace msr::game;
    static std::string text;
    text.clear();
    for (int which : {kFalloff, kSpot}) {
        text += '|';
        if (which == kFalloff ? g_lights.m_falloff_changed : g_lights.m_spot_changed)
            for (const auto& step : g_light_steps[which]) text += std::to_string(step.value) + ' ' + std::to_string(step.step) + ',';
    }
    return text.c_str();
}
"""

    def after_ours(self, library, case):
        import ctypes
        library.harness_made.restype = ctypes.c_char_p
        return library.harness_made().decode()

    def read_original(self, original, case, value, after):
        lights, text = after[LIGHTS], ""
        for at, changed in ((0x1B4, 0x5BD), (0x5C0, 0x9C9)):
            text += "|"
            if lights[changed]:
                words = struct.unpack_from("<258I", lights, at)
                assert words[1] == 0x0FFF01C8 and words[-1] == 0
                text += "".join(f"{value} {step}," for value, step in steps([words[0], *words[2:-1]]))
        self.text = text
        return value, after

    def after_original(self, original, case):
        return self.text


@differential(0x00171CF0, takes=[], returns="void", sources=SOURCES, additions=[NoObject({0x18BFDC: (None, "")}), Made()],
              glue=GLUE + 'void calls_during(const char*) {}\nextern "C" void ours() { start_lights(); }')
def start_lights_00171CF0(rng):
    yield Case(uses=[Global("g_lights", m_fresnel_alphas=3), Global("g_kept_mixing", m_told=None, m_current=None), Global("g_falloff_values")])


@differential(0x0054BEC4, takes=["f32", "f32", "u32"], returns="void", sources=SOURCES, additions=[Made()], glue=GLUE + 'extern "C" void ours(float from, float to, int i) { set_spot(from, to, i); }')
def set_spot_0054BEC4(rng):
    for i in range(120):
        light, had = rng.randrange(8), [rng.uniform(-1, 1), rng.uniform(-1, 1)]
        new = had if i % 10 == 0 else [had[0] + 0.0009, had[1] - 0.0009] if i % 10 == 1 else [had[0], had[1] + 0.0011] if i % 10 == 2 else [rng.choice((rng.uniform(-1, 1), rng.uniform(-9, 9), draw(rng))) for _ in range(2)]
        if i % 10 == 3:
            new = [4.0, 2.0]                    # both ends at one place
        yield Case(*new, light, uses=[Global("g_lights", **{f"m_given[{light}]": dict(m_kind=2 if rng.random() < 0.95 else 3)}), Global("g_kept_mixing", m_spot=had, m_told=None, m_current=None),
                                      Global("g_falloff_values")])


# --- which lights, and where they are ---
PASS = """
#include <vector>
namespace msr {
struct LightList {
    game::ItemHolder* const* m_all;       // +0x00
    uint32_t m_count;                     // +0x04
};
struct HolderPointers {
    game::ItemHolder* m_all[24];          // +0x00
};
struct LightCommands {
    // +0x00 not kept, 2044 bytes: where the lights are, for each eye
    uint32_t m_unused;                    // +0x7FC
};
extern LightCommands g_light_commands;    // @ 0x0079E6D4
LightCommands g_light_commands;
}
"""


@differential(0x0058D354, takes=["pointer", "pointer"], returns="void", sources=SOURCES, additions=[LightCommands(0x0058D354)], glue=GLUE + PASS + """
extern "C" void ours(Drawer* drawer, const msr::LightList* lights) {
    std::vector<DrawnItem> items(lights->m_count * 2);
    std::vector<DrawnItem*> all;
    for (uint32_t i = 0; i < lights->m_count; ++i) {                      // a model among them isn't looked at
        items[i * 2] = {kModelItem, 1, nullptr}, items[i * 2 + 1] = {kLightItem, uint16_t(i & 1), lights->m_all[i]};
        all.push_back(&items[i * 2]), all.push_back(&items[i * 2 + 1]);
    }
    choose_lights(*drawer, all.data(), uint32_t(all.size()), g_told);
}""")
def choose_lights_0058D354(rng):
    vector = lambda: dict(zip("xyz", (number(rng) for _ in range(3))))
    way = lambda: dict(zip("xyz", (rng.uniform(-1, 1) for _ in range(3))))
    near = lambda: rng.choice((0.0, 1.0, rng.uniform(0, 3000), rng.uniform(0, 3000)))

    def light(kind, corners):
        return Object("SceneLight", m_kind=kind, m_place=vector(), m_direction=way(), m_diffuse=some_bytes(rng, 3), m_highlights=some_bytes(rng, 6), m_nearest=near(), m_farthest=near(),
                      m_angles=[rng.uniform(0, 180), rng.uniform(0, 180)], m_strength=rng.choice((1.0, 1.0, 1.0, 0.5, 0.0, -1.0, draw(rng))), m_strength_too=rng.choice((1.0, 1.0, 0.25)),
                      m_at_corners=corners)
    for i in range(260):
        one = (1, 2, 3)[i % 3]
        those = [Object("ItemHolder", m_drawn=light(one if i < 60 else rng.choice((1, 2, 3, 3, 3, 3, 0, 4, 5)), rng.random() < 0.3 and rng.choice((1, 7)))) for _ in range(rng.choice((0, 1, 1, 2, 5, 12, 24)))]
        view = [number(rng) if i % 4 == 0 else rng.uniform(-1, 1) for _ in range(12)] + [0.0, 0.0, 0.0, 1.0]
        drawer = Object("Drawer", m_camera=Object("CameraView", m_matrices=Object("CameraMatrices")), m_view=view, m_most_pixel_lights=rng.choice((7, 7, 7, 3, 0)), m_most_corner_lights=6,
                        m_shift=vector() if rng.random() < 0.3 else dict(x=0.0, y=0.0, z=0.0))
        listed = Block(b"") if not those else Object("HolderPointers", m_all=[*those, *[None] * (24 - len(those))])
        yield Case(drawer, Object("LightList", m_all=listed, m_count=len(those)), drawer=drawer, steps=[table(rng) for _ in range(5)],
                   uses=[lights(rng), Global("g_kept_mixing", m_spot=[2.0, 2.0], m_told=None, m_current=None, m_light_count=rng.randrange(8)), Global("g_falloff_values"), Global("g_light_commands"),
                         commands_end()])


# --- what the renderer is told ---
@differential(0x00193ADC, takes=[], returns="void", sources=SOURCES, additions=[LightCommands(0x00193ADC)], glue=GLUE + 'extern "C" void ours() { tell_light_uses(g_told); }')
def tell_light_uses_00193ADC(rng):
    nothing = [[(0, 0)] * 256] * 5
    yield Case(uses=[Global("g_lights"), commands_end()], steps=nothing)
    for _ in range(300):
        yield Case(uses=[lights(rng), commands_end()], steps=nothing)


@differential(0x0054CF6C, takes=["u32"], returns="u32", sources=SOURCES, additions=[LightCommands(0x0054CF6C)], glue=GLUE + 'extern "C" uint32_t ours(uint32_t) { tell_light_colors(g_told); return 0; }')
def tell_light_colors_0054CF6C(rng):
    for _ in range(400):
        yield Case(0x20000000, uses=[lights(rng), material_light(rng), Global("g_kept_mixing", m_told=None, m_current=None, m_light_count=rng.randrange(9))], steps=[[(0, 0)] * 256] * 5)


@differential(0x0054CCF0, takes=["u32"], returns="u32", sources=SOURCES, additions=[LightCommands(0x0054CCF0)], glue=GLUE + 'extern "C" uint32_t ours(uint32_t) { tell_pixels(); return 0; }')
def tell_pixels_0054CCF0(rng):
    for _ in range(120):
        program = Object("VertexProgram", m_pixels=Object("PixelSettings", m_lit=rng.getrandbits(1)))
        yield Case(0x20000000, uses=[lights(rng), material_light(rng), mixing(rng), Global("g_kept_mixing", m_told=None, m_current=None, m_light_count=rng.randrange(9)),
                                     Global("g_program_choice", m_current=program)], steps=[table(rng) for _ in range(5)])
