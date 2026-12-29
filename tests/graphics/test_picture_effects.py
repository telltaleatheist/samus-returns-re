"""What is done to the finished picture (src/game/graphics/picture_effects.cpp) against the original's: the copies, every setting, the numbers of
the program and the draw, in order. The settings that only change which effect is chosen are in test_world_fog.py."""
import struct

from engine.calls import PAGE, Calls
from graphics.flat_calls import GLUE, NOTHING, ORIGINAL, SOURCES
from harness.differential import Block, Case, Global, Object, differential
from harness.floats import SPECIAL, of

SOURCES = [*SOURCES, "src/game/graphics/picture_effects.cpp", "src/game/math/matrix.cpp", "src/crt/float_math.cpp"]
MATRIX = 'note("matrix %d %08X", n.m_place, shown(m[0][0]));'
assert MATRIX in GLUE and "void set_texture(int unit, const Texture* t) {" in GLUE
OURS = GLUE.replace(MATRIX, 'std::string all; for (auto& row : m) for (float x : row) all += " " + hex(x); note("matrix %d%s", n.m_place, all.c_str());').replace(
    "namespace msr::game {", """
#include <cstdio>
#include <string>
#include "game/graphics/beside_view.h"
#include "game/graphics/picture_effects.h"
#include "game/graphics/screen_picture.h"
#include "game/graphics/vertex_numbers.h"
namespace msr::game {
const char* asked_for = "pp_mixer";                  // the only program that there is
std::string hex(float x) { char text[9]; std::snprintf(text, sizeof text, "%08X", shown(x + 0.0f)); return text; }
""", 1) + """
namespace msr::game {
void set_texture_border(int unit, int color) { note("border %d %d", unit, color); }
void set_rows(const ProgramNumber& n, int count, const float (*rows)[4], gfx::DrawSettings&) {
    std::string all;
    for (int i = 0; i < count; ++i) for (float x : rows[i]) all += " " + hex(x);
    note("rows %d%s", n.m_place, all.c_str());
}
// Its own test is texture_move_rows_001B46B4: here only that it is asked for no move at all.
void texture_move_rows(float angle, float (&rows)[2][4], const float (&offset)[2], const float (&scale)[2]) {
    const bool still = angle == 0 && offset[0] == 0 && offset[1] == 0 && scale[0] == 1 && scale[1] == 1;
    for (auto& row : rows) for (float& x : row) x = 0;
    rows[0][0] = rows[1][1] = still ? 1.0f : 7.0f;
}
bool tell_changes() { note("tell"); return given("tell") != 0; }
void draw(bool again) { note("draw %d", again); }
const ProgramNumber* number_named(const Shader&, const char* name) {
    static constexpr ProgramNumber all[4] = {{2, 13, 14, ""}, {2, 15, 16, ""}, {2, 17, 17, ""}, {2, 18, 18, ""}};
    static constexpr const char* names[4] = {"uTex0Matrix", "uTex1Matrix", "uTex0Pivot", "uTex1Pivot"};
    for (int i = 0; i < 4; ++i) if (std::string(names[i]) == name) return &all[i];
    return nullptr;
}
VertexProgram* program_of(const Shader&) { static VertexProgram one; return &one; }
Shader* ShaderList::ask(const std::string& name) { static Shader one{.m_number = 3}; return name == asked_for ? &one : nullptr; }
void ShaderList::give_back(Shader*) {}
ScreenPicture* make_picture(const Texture*) {
    static VertexFormat vertices{.m_count = 4};
    static IndexBuffer indices{.m_count = 6};
    static ScreenPicture one;
    one.m_vertices[0] = one.m_vertices[1] = &vertices;
    one.m_indices = &indices;
    return &one;
}
void free_picture(ScreenPicture*) {}
void set_picture_corner(ScreenPicture*, int which, const float (&at)[2]) { note("corner %d %08X %08X", which, shown(at[0]), shown(at[1])); }
void fill_picture(ScreenPicture*) { note("fill"); }
}
namespace {
struct CopyingRenderer : NotingRenderer {
    const void* last = nullptr;
    bool copy_picture(const msr::gfx::PictureCopy& what) override {
        if (what.from) note("copy to %u %u, of the last %d", what.width, what.height, what.from == last);
        last = what.to;
        return true;
    }
};
}
using msr::WorldGiven;
extern "C" void ours(WorldGiven* p, uint32_t, const void*) {
    Shaders all;
    CopyingRenderer renderer;
    g_renderer = &renderer;
    g_picture_effects.start();
    g_picture_effects.draw_bloom(*p->m_drawer, p->m_bloom_color, p->m_color_factor);
    g_picture_effects.end();
    g_shader_list->m_current = g_shaders->m_current;   // the test's own mixer is nothing of the case's
}"""

# Where the case's own things lie, that ours doesn't have: the effect pictures of each size, the shape and what it is made of.
PICTURES, SHAPE, NUMBERS, SHADER, FLAGS, TEXTURES = (PAGE + 0x2000 + 0x200 * i for i in range(6))
ONE = 0x3F800000


def lay_out_mixer(calls, at, vtable, textures, *of_the_program):
    """What the constructors 0x001B8870, 0x001B8AB4 and 0x001B8960 leave in the mixer, or 0x001B8DB8 and 0x001B8BF0 in the other, and what it draws with."""
    this = calls.reg("r0")
    mixer, drawer = this + at, calls.word(this + 0x4C)
    calls.begun, calls.last = False, TEXTURES
    calls.set("r2", TEXTURES)
    calls.write(mixer, vtable)
    calls.write(mixer + 0x08, SHADER, textures)
    calls.write(mixer + 0x1C, len(of_the_program))
    for i, (place, count) in enumerate(of_the_program):
        entry = mixer + 0x20 + i * 0x4C
        calls.write(entry + 4, *((ONE, 0, 0, 0, 0, ONE, 0, 0) if count == 2 else (0, 0, 0, 0)))
        calls.write(entry + 0x44, count, NUMBERS + i * 8)
        calls.uc.mem_write(NUMBERS + i * 8, bytes((0, 2, place, place + count - 1)))
    calls.write(mixer + 0x1E8, 4)
    calls.write(mixer + 0x268, drawer, 1, ONE)
    calls.uc.mem_write(mixer + 0x274, b"\1")
    calls.uc.mem_write(mixer + 0x278, b"\0\1\1")
    calls.write(SHADER + 0x28, 3)
    for at in (0x8AF4, 0x8AF8, 0x8AFC):
        calls.write(drawer + at, SHAPE)
    calls.write(SHAPE + 0x58, SHAPE + 0x180, SHAPE + 0x180, 0, SHAPE + 0x190)
    calls.write(SHAPE + 0x184, 4)
    calls.write(SHAPE + 0x19C, 6)
    for size in range(4):
        calls.write(PICTURES + 0x60 * size + 0x40, 240, 400, TEXTURES + 0x20 * (size + 1), 0, 256, 512)
    calls.write(0x7646AC, FLAGS)
    calls.write(FLAGS + 4, FLAGS)
    # Two constants that the original makes when they are first asked for: a quarter turn either way.
    calls.write(0x70AE8C, 1, 1)
    calls.write(0x77709C, 0, 0, 0xBFC90FDB, 0, 0, 0x3FC90FDB)


def lay_out(calls, _case):
    lay_out_mixer(calls, 0x5C0, 0x006E8920, 2, (13, 2), (15, 2), (17, 1), (18, 1))
    calls.write(0x765F70, 1)                    # and white
    calls.write(0x7C2EB8, ONE, ONE, ONE, ONE)


def note_copy(calls):
    calls.note(f"copy to {calls.reg('r2') // 2} {calls.reg('r3') // 2}, of the last {int(calls.reg('r0') == calls.last)}")
    calls.last = calls.reg("r1")
    return 0


def size_of_texture(calls):
    for register, size in (("r1", 256), ("r2", 512)):
        calls.write(calls.reg(register), size)
    return 0


def corner(calls):
    if calls.begun:
        return 0                                # the second shape, for the other eye
    calls.note(f"corner {calls.reg('r1')} {calls.word(calls.reg('r2')):08X} {calls.word(calls.reg('r2') + 4):08X}")
    return 0


def fill(calls):
    if not calls.begun:
        calls.note("fill")
        calls.begun = True
    return 0


def place(calls):
    """Told twice: 0x0058B0B4 lays the shape down as the flat programs want it, and 0x0058C618 again for these. Ours tells the second alone."""
    calls.placed = getattr(calls, "placed", 0) + 1
    if calls.placed % 2 == 0:
        calls.note(f"matrix {calls.byte(calls.reg('r1') + 2)} " + numbers(calls, 16))
    return 0


def numbers(calls, count):
    """-0 as 0."""
    all_of_them = (calls.word(calls.reg("r2") + 4 * i) for i in range(count))
    return " ".join(f"{0 if x == 0x80000000 else x:08X}" for x in all_of_them)


def set_rows(calls):
    at, count = calls.reg("r3"), calls.reg("r2")
    calls.note(f"rows {calls.byte(calls.reg('r1') + 2)} " + " ".join(f"{0 if (x := calls.word(at + 4 * i)) == 0x80000000 else x:08X}" for i in range(4 * count)))
    return 0


def picture_of_size(calls):
    return PICTURES + 0x60 * calls.reg("r2")


def texture(unit):
    def step(calls):
        got = calls.reg("r0")
        calls.note(f"texture {unit} {256 >> (got - TEXTURES) // 0x20 - 1 if got > TEXTURES else 256 if got else -1}")
        return 0
    return step


def border(unit):
    return lambda calls: calls.note(f"border {unit} {calls.reg('r0')}") or 0


def unit_setting(unit, name):
    return lambda calls: calls.note(f"{name} {unit} {calls.reg('r0')}") or 0


def shader(calls):
    calls.note(f"shader {calls.word(calls.reg('r1') + 0x28)}")
    return 0


def tell(calls):
    calls.note("tell")
    return calls.given("tell")


BLOOM = {**ORIGINAL, 0x1750BC: shader, 0x54A0B8: note_copy, 0x171304: size_of_texture, 0x1724C8: corner, 0x1723A8: fill, 0x19395C: place, 0x1B4DB8: set_rows, 0x5E1000: picture_of_size, 0x1BDC8C: lambda calls: 1,
         0x54A51C: texture(0), 0x54A5DC: texture(1), 0x54A69C: texture(2), 0x54A75C: border(0), 0x54A7B8: border(1), 0x54A814: border(2),
         0x54A874: unit_setting(1, "wrap_t"), 0x54A944: unit_setting(2, "wrap_t"), 0x54A8DC: unit_setting(1, "wrap_s"), 0x54A9AC: unit_setting(2, "wrap_s"),
         0x54AA14: unit_setting(1, "magnify"), 0x54AA6C: unit_setting(1, "minify"), 0x5497F8: tell, 0x54B044: lambda calls: calls.note(f"draw {calls.reg('r0')}") or 0,
         0x152C74: NOTHING, 0x54A008: NOTHING}   # which picture is drawn in, and that it can be read then: ours draws in the finished one


@differential(0x0058FEF8, takes=["pointer", "u32", "u32"], returns="void", sources=SOURCES, additions=[Calls(BLOOM, at=0x0058FEF8, before=lay_out)], glue="""
#include "game/graphics/drawer.h"
#include "game/math/vector3.h"
namespace msr {
struct WorldGiven {
    static constexpr uint32_t k3dsSize = 0xAEC;
    game::Drawer* m_drawer;      // +0x4C
    uint32_t m_picture_view[6];  // +0x6C
    // +0x5C0 not kept, 636 bytes: the mixer, which the test lays out
    Vector3 m_bloom_color;       // +0xABC
    Vector3 m_color_factor;      // +0xAC8
};
}
""" + OURS)
def draw_bloom_0058FEF8(rng):
    def case(color, factor, tell=1):
        number = lambda place: Object("ProgramNumber", m_kind=2, m_place=place, m_last=place)
        drawer = Object("Drawer", m_numbers=dict(m_flat_place=number(25), m_flat_info=number(29)), m_view_width=400.0, m_view_height=240.0, m_flat=rng.getrandbits(1), m_look=rng.randrange(-1, 4), m_camera=None, m_material=None)
        vector = lambda v: dict(zip("xyz", v))
        shader = Object("Shader", m_number=8)
        return Case(Object("WorldGiven", m_drawer=drawer, m_picture_view=[0, 0, 400, 240, 0, ONE], m_bloom_color=vector(color), m_color_factor=vector(factor)), 0, 0,
                    uses=[Global("g_drawer", value=drawer), Global("g_shaders", value=Object("ShadersStandIn", m_current=shader, m_found=shader))], answers={"tell": [tell]})
    yield case((0.2, 0.2, 0.2), (1.0, 1.0, 1.0))
    yield case((0.2, 0.2, 0.2), (1.0, 1.0, 1.0), 0)
    for _ in range(80):                          # past 0.444 a color begins again at 0
        yield case([rng.uniform(0, 1.2) for _ in range(3)], [rng.uniform(0, 1.5) for _ in range(3)])
    for _ in range(20):
        yield case([rng.choice(SPECIAL) for _ in range(3)], [rng.choice(SPECIAL) for _ in range(3)])


# --- while time is slowed ---
MASK_WIDTH = 64
TURNED, SHARE, GUARD_OF_SHARE = 0x765FA0, 0x765FB0, 0x765F7C       # and after SHARE how fast it changes
MOVE = "const bool still = angle == 0 && offset[0] == 0 && offset[1] == 0 && scale[0] == 1 && scale[1] == 1;"
NAMED = OURS[OURS.index("    static constexpr ProgramNumber all[4]"):OURS.index("    return nullptr;\n}\nVertexProgram")]
assert MOVE in OURS and "draw_bloom(*p->m_drawer, p->m_bloom_color, p->m_color_factor);" in OURS and 'note("tell"); ' in OURS
OURS_DRIFT = OURS.replace(NAMED, """    static constexpr ProgramNumber all[6] = {{2, 13, 14, ""}, {2, 15, 16, ""}, {2, 17, 18, ""}, {2, 19, 19, ""}, {2, 20, 20, ""}, {2, 21, 21, ""}};
    static constexpr const char* names[6] = {"uTex0Matrix", "uTex1Matrix", "uTex2Matrix", "uTex0Pivot", "uTex1Pivot", "uTex2Pivot"};
    for (int i = 0; i < 6; ++i) if (std::string(names[i]) == name) return &all[i];
""").replace(MOVE, """note("move %08X, %08X %08X, %08X %08X", shown(angle), shown(offset[0]), shown(offset[1]), shown(scale[0]), shown(scale[1]));
    const bool still = false;""").replace('note("tell"); ', """
    const auto& now = g_picture_effects.m_drift;
    note("tell, turned %08X share %08X %08X", shown(now.turned), shown(now.share), shown(now.share_speed)); """).replace(
    "g_picture_effects.draw_bloom(*p->m_drawer, p->m_bloom_color, p->m_color_factor);", """g_picture_effects.m_drift = {at[0], at[1], at[2]};
    g_picture_effects.draw_phase_drift(*p->m_drawer);""").replace("uint32_t, const void*) {\n    Shaders all;", "uint32_t, const void*, const float* at) {\n    Shaders all;\n    asked_for = \"pp_maskedmixer\";")


def lay_out_drift(calls, _case):
    stands = calls.reg("r3")
    lay_out_mixer(calls, 0x83C, 0x006E898C, 3, (13, 2), (15, 2), (17, 2), (19, 1), (20, 1), (21, 1))
    calls.write(GUARD_OF_SHARE, 1)                # its first value is the case's
    calls.write(TURNED, calls.word(stands))
    calls.write(SHARE, calls.word(stands + 4), calls.word(stands + 8))


def move(calls):
    """0x001B46B4 is compared in its own test."""
    at = [calls.reg("s0"), *(calls.word(calls.reg(r) + 4 * i) for r in ("r1", "r2") for i in (0, 1))]
    calls.note(f"move {at[0]:08X}, {at[1]:08X} {at[2]:08X}, {at[3]:08X} {at[4]:08X}")
    calls.write(calls.reg("r0"), 0x40E00000, 0, 0, 0, 0, 0x40E00000, 0, 0)
    return calls.reg("r0")


class Kept(Calls):
    """What it keeps for the next time lies in the game's data, as do its constants, which it makes anew in each case. The first is compared at tell_drift, the others as they are used."""
    def attach(self, original):
        super().attach(original)
        self.written = original._written

    OWN = ((TURNED, TURNED + 4), (SHARE, SHARE + 8), (0x766008, 0x766038), (0x7C2EC8, 0x7C2EE8))

    def forget(self):
        self.written[:] = [(at, size) for at, size in self.written if not any(start <= at < end for start, end in self.OWN)]


def tell_drift(calls):
    calls.note(f"tell, turned {calls.word(TURNED):08X} share {calls.word(SHARE):08X} {calls.word(SHARE + 4):08X}")
    calls.forget()
    return calls.given("tell")


def drift_rows(calls):
    """What is turned about has two numbers. The original hands on the two behind them in its data as well, which the program doesn't read."""
    if calls.byte(calls.reg("r1") + 2) >= 19:
        calls.note(f"rows {calls.byte(calls.reg('r1') + 2)} {calls.word(calls.reg('r3')):08X} {calls.word(calls.reg('r3') + 4):08X} 00000000 00000000")
        return 0
    return set_rows(calls)


def drift_texture(unit):
    def step(calls):
        got = calls.reg("r0")
        calls.note(f"texture {unit} {256 if got == TEXTURES else calls.word(got + 0x10) & 0xFFFF}")
        return 0
    return step


DRIFT = {**BLOOM, 0x1B46B4: move, 0x1B4DB8: drift_rows, 0x5497F8: tell_drift, 0x307608: lambda calls: 1, 0x54A51C: drift_texture(0), 0x54A5DC: drift_texture(1), 0x54A69C: drift_texture(2),
         0x54AAC0: unit_setting(2, "magnify"), 0x54AB18: unit_setting(2, "minify")}


@differential(0x00590140, takes=["pointer", "u32", "u32", "pointer"], returns="void", sources=SOURCES, additions=[Kept(DRIFT, at=0x00590140, before=lay_out_drift)], glue="""
#include "game/graphics/drawer.h"
namespace msr {
struct WorldGiven {
    static constexpr uint32_t k3dsSize = 0xAEC;
    game::Drawer* m_drawer;      // +0x4C
    uint32_t m_picture_view[6];  // +0x6C
    // +0x83C not kept, 640 bytes: the mixer, which the test lays out
};
}
""" + OURS_DRIFT)
def draw_phase_drift_00590140(rng):
    def case(turned, share, speed, delta, tell=1):
        number = lambda place: Object("ProgramNumber", m_kind=2, m_place=place, m_last=place)
        drawer = Object("Drawer", m_numbers=dict(m_flat_place=number(25), m_flat_info=number(29)), m_view_width=400.0, m_view_height=240.0, m_flat=rng.getrandbits(1), m_look=rng.randrange(-1, 4), m_camera=None,
                        m_material=None, m_mask=Object("Texture", m_width=MASK_WIDTH, m_height=64))
        shader = Object("Shader", m_number=8)
        return Case(Object("WorldGiven", m_drawer=drawer, m_picture_view=[0, 0, 400, 240, 0, ONE]), 0, 0, Block(struct.pack("<3I", of(turned), of(share), of(speed))),
                    uses=[Global("g_drawer", value=drawer), Global("g_shaders", value=Object("ShadersStandIn", m_current=shader, m_found=shader)), Global("g_clock", value=Object("GameClock", m_delta=delta))],
                    answers={"tell": [tell]})
    yield case(0.0, 0.7, 0.05, 1 / 30)
    yield case(0.0, 0.7, 0.05, 1 / 30, 0)
    for share, speed in ((0.7999, 0.05), (0.8, 0.05), (0.7001, -0.05), (0.7, -0.05), (0.75, -0.05)):
        yield case(rng.uniform(0, 7), share, speed, 1 / 30)
    for share in (0.8, 0.7):   # right at a limit, and it stays there
        for speed in (0.05, -0.05):
            yield case(1.0, share, speed, 0.0)
    for _ in range(60):
        yield case(rng.uniform(0, 100), rng.uniform(0.65, 0.85), rng.choice((0.05, -0.05)), rng.choice((1 / 30, 1 / 60, 0.0, 1.0, 5.0)))
    for _ in range(30):
        yield case(*(rng.choice(SPECIAL) for _ in range(4)))
