"""How a picture on a screen is made, placed, colored and gets its vertices, against the original's: all it holds after the call,
its two sets of vertices and its indices too."""
import itertools
import struct

from engine.calls import PAGE, Calls
from harness.differential import Block, Case, Global, Object, differential
from harness.floats import SPECIAL, draw, of

SOURCES = ["src/game/graphics/screen_picture.cpp", "src/game/math/matrix.cpp"]
OURS = """
#include <cstring>
#include "crt/arm_float.h"
#include "game/graphics/screen_picture.h"
using namespace msr;
using namespace msr::game;
void calls_during(const char*) {}
namespace msr::game {
struct Corners {
    float m_all[8];              // +0x00
};
extern Corners g_corners;        // @ 0x00764E58, what the original's constructor works out and ours has as constants
Corners g_corners;
TextureStates g_textures;
TextureRequest g_texture_requests[3];
const Texture* g_current_textures[3];
TextureChanges g_texture_changes;
IndexBufferChoice g_index_buffer;
VertexFormatChoice g_vertex_format;
ProgramChoice g_program_choice;
ColorMixing g_color_mixing;
KeptMixing g_kept_mixing;
Drawer* g_drawer;
DrawDefaults g_draw_defaults;
VertexFormat* make_vertices(uint32_t bytes, const void* data, uint32_t flags) { note("vertices %d %d %d", bytes, data != nullptr, flags); return nullptr; }
IndexBuffer* make_indices(uint32_t bytes, const void* data, uint32_t flags) { note("indices %d %d %d", bytes, data != nullptr, flags); return nullptr; }
void free_vertices(VertexFormat*) {}
void free_indices(IndexBuffer*) {}
void set_indices(IndexBuffer*, uint32_t count, uint32_t numbers, const void* data) {
    const auto* const i = static_cast<const uint16_t*>(data);
    note("set_indices %d %X %d %d %d %d %d %d", count, numbers, i[0], i[1], i[2], i[3], i[4], i[5]);
}
void set_attribute(VertexFormat* format, VertexUse use, uint32_t offset, uint32_t numbers, const void* data, uint32_t bytes) {
    if (!format) {                         // the constructor's test: only the corners' places
        if (use == kPlace) std::memcpy(&g_corners, data, bytes);
        return;
    }
    note("attribute %d %d %X %X %X", format->m_count, use, offset, numbers, bytes);
    for (uint32_t i = 0; i < bytes / 4; ++i) note("%08X", shown(static_cast<const float*>(data)[i]));
}
void settle_vertices(VertexFormat* format) { if (format) note("settle %d", format->m_count); }
}
"""


def makes_buffer(what):
    """The data of a buffer to make is given by its size alone; what is made is left out, as ours gives none."""
    def make(calls):
        calls.note(f"{what} {calls.reg('r1')} {int(calls.reg('r2') != 0)} {calls.reg('r3')}")
        calls.write(calls.reg("r0"), 0)
    return make


def set_indices(calls):
    data, _bytes = (calls.word(calls.reg("sp") + 4 * i) for i in range(2))
    indices = [int.from_bytes(calls.uc.mem_read(data + 2 * i, 2), "little") for i in range(6)]
    calls.note(f"set_indices {calls.reg('r1')} {calls.reg('r3'):X} " + " ".join(map(str, indices)))


def set_attribute(calls):
    numbers, data, size = (calls.word(calls.reg("sp") + 4 * i) for i in range(3))
    calls.note(f"attribute {calls.word(calls.reg('r0') + 4)} {calls.reg('r1')} {calls.reg('r3'):X} {numbers:X} {size:X}")
    for i in range(size // 4):
        calls.note(f"{calls.word(data + 4 * i):08X}")


CALLS = {0x1B2FE0: lambda calls: calls.reg("r0"), 0x1B4AD0: makes_buffer("vertices"), 0x1B488C: makes_buffer("indices"), 0x1B493C: set_indices, 0x193768: set_attribute,
         0x19366C: lambda calls: calls.note(f"settle {calls.word(calls.reg('r0') + 4)}")}


def corners(calls, _case):
    """What 0x00172544 fills and what an initializer (0x005EB1B4) puts right."""
    at = 0x764E58
    for i, value in enumerate(CORNERS):
        calls.write(at + 4 * i, value)
    calls.write(0x764C98, 0x40)


def corner_values():
    import struct
    across = [struct.unpack("<f", struct.pack("<f", x - struct.unpack("<f", struct.pack("<f", 0.5 / 800))[0]))[0] for x in (-1.0, 1.0)]
    up = [struct.unpack("<f", struct.pack("<f", struct.unpack("<f", struct.pack("<f", 0.5 / 480))[0] + y))[0] for y in (-1.0, 1.0)]
    order = [across[0], up[0], across[0], up[1], across[1], up[1], across[1], up[0]]
    return [struct.unpack("<I", struct.pack("<f", v))[0] for v in order]


CORNERS = corner_values()


def picture_test(address, call, takes=(), parameters="", returns="void", before=None):
    noted = Calls(CALLS, at=address, before=before)
    result = {"void": "void", "pointer": "void*"}[returns]
    return differential(address, takes=["pointer", *takes], returns=returns, sources=SOURCES, additions=[noted],
                        glue=OURS + f'extern "C" {result} ours(void* p{parameters}) {{ auto* const picture = static_cast<ScreenPicture*>(p); {call} }}')


def picture(rng, **members):
    return Object("ScreenPicture", **{**dict(m_place=dict(rows=[draw(rng) for _ in range(16)]), m_vertices=[Object("VertexFormat", m_count=n) for n in (1, 2)],
                                          m_on_texture=[draw(rng) for _ in range(8)], m_settled=1, m_color=[1, 2, 3, 4]), **members})


@picture_test(0x00554638, "color_picture_within(picture, *reinterpret_cast<const float(*)[4]>(color));", ["pointer"], ", const float* color")
def color_picture_within_00554638(rng):
    for value in (*SPECIAL, -0.5, 0.3, 1.5):
        yield Case(picture(rng), Block(struct.pack("<4I", *(of(x) for x in rng.sample((value, 0.5, value, 1.0), 4)))))


@picture_test(0x001E66DC, "set_picture_blending(picture, int(equation), int(source), int(target));", ["u32"] * 3, ", uint32_t equation, uint32_t source, uint32_t target")
def set_picture_blending_001E66DC(rng):
    for smooth, target in itertools.product((0, 1), (1, 7)):
        yield Case(picture(rng, m_smooth=smooth), 2, 6, target)


@picture_test(0x005546A4, "set_picture_smooth(picture, picture->m_smooth);")
def set_picture_smooth_005546A4(rng):
    for smooth, target in itertools.product((0, 1), (1, 7)):
        yield Case(picture(rng, m_smooth=smooth, m_blend_target=target))


@picture_test(0x00153A88, "set_second_color(picture, int(given));", ["u32"], ", uint32_t given")
def set_second_color_00153A88(rng):
    for now, given in itertools.product((0, 1), repeat=2):
        yield Case(picture(rng, m130=now, m_hidden=0), given)


@picture_test(0x001DD3F0, "place_picture(picture, *place);", ["pointer"], ", const Matrix* place")
def place_picture_001DD3F0(rng):
    for _ in range(20):
        yield Case(picture(rng), Object("Matrix", rows=[draw(rng) for _ in range(16)]))


@picture_test(0x00153AA4, "const float c[4] = {r, g, b, a}; color_picture(picture, c);", ["f32"] * 4, ", float r, float g, float b, float a")
def color_picture_00153AA4(rng):
    for value in SPECIAL:
        yield Case(picture(rng), *rng.sample((value, 0.5, value, 1.0), 4))
    for _ in range(300):
        yield Case(picture(rng), *(rng.uniform(-0.1, 1.2) for _ in range(4)))


@picture_test(0x001724C8, "set_picture_corner(picture, int(which), *reinterpret_cast<const float(*)[2]>(on_texture));", ["u32", "pointer"], ", uint32_t which, const float* on_texture")
def set_picture_corner_001724C8(rng):
    for which, waits in itertools.product((0xFFFFFFFF, 0, 1, 2, 3, 4), (0, 1)):
        yield Case(picture(rng, m_hidden=waits), which, Block(struct.pack("<2I", of(draw(rng)), of(draw(rng)))))


@picture_test(0x001723A8, "fill_picture(picture);", before=corners)
def fill_picture_001723A8(rng):
    for waits, now, kind in itertools.product((0, 1), (0, 1), (0, 1, 2)):
        yield Case(picture(rng, m_hidden=waits, m_vertices_now=now, m130=kind))


@picture_test(0x00172544, """
    ScreenPicture* const made = make_picture(nullptr);
    *picture = *made;
    fill_picture(made);
    free_picture(made);
    return p;""", returns="pointer")
def make_picture_00172544(rng):
    yield Case(Object("ScreenPicture"), uses=[Global("g_corners")])
