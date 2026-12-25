"""The three functions that draw a picture over the screen, a sprite and a text, against the original's: every call they make in order with what it is
given, and what they leave in memory. The matrices they give are compared bit by bit."""
import itertools

from engine.calls import Calls
from graphics.drawing_calls import HEADERS, STEPS, matrix, mix_color, rows, said, vector
from harness.differential import Case, Global, Object, differential
from harness.floats import SPECIAL, bits, draw

SOURCES = ["src/game/graphics/flat_items.cpp", "src/game/math/matrix.cpp"]
MATRIX = ["src/game/math/matrix.cpp"]
ITEMS = """
// What the drawer hands them, and the part of the painter that settling is given.
namespace msr {
struct PictureItem {
    game::ScreenPicture* m_picture;   // +0x04
};
struct SpriteItem {
    game::FlatSprite* m_sprite;   // +0x04
};
struct TextItem {
    game::FlatText* m_text;       // +0x04
};
extern uint32_t g_commands_end;   // @ 0x0076CA5C, where the original's next command goes: the test's calls write none
uint32_t g_commands_end;
struct View {
    float m_width;                // +0x08
    float m_height;               // +0x0C
};
}
"""



def no_slider(calls):
    calls.set("s0", 0)


ORIGINAL = {
    0x5497F8: said("tell_changes"), 0x54B044: said("draw %d", "r0"), 0x54AF38: said("draw_as_set"), 0x192D74: said("drop_kept_state"),
    0x1707C8: said("blend_equation %d", "r0"), 0x1709C0: said("blend_factors %d %d", "r0", "r1"), 0x1714DC: said("magnify 0 %d", "r0"),
    0x171534: said("minify 0 %d", "r0"), 0x54A51C: said("texture 0 %d", "r0+16:2"), 0x171C8C: mix_color, 0x1B49C4: said("vertices %d", "r0+4"),
    0x1B4830: said("indices %d", "r0+12"), 0x54A180: said("tell_state"), 0x54ABDC: said("tell_textures"), 0x54AE98: said("tell_first_texture"),
    0x54CCF0: said("tell_mixing"), 0x54D6B8: said("tell_stage_colors"), 0x54CECC: said("tell_fog"), 0x54BA94: said("tell_switches"), 0x19395C: matrix,
    0x152C54: lambda calls: 0,                                    # 3D is off
    0x549F8C: lambda calls: calls.case.given["allows_3d"], 0x549B50: no_slider,
}


def items(address, call, second):
    steps = Calls(ORIGINAL)
    return differential(address, takes=["pointer", second], returns="void", sources=SOURCES, additions=[steps], glue=HEADERS + STEPS + ITEMS + call)


def shared(rng, screen, takes_color=1, has_place=True):
    """The painter, and what lies outside of it."""
    program = Object("VertexProgram", m_pixels=Object("PixelSettings", m_takes_color=takes_color))
    place = Object("ProgramNumber", m_place=rng.randrange(96)) if has_place else None
    painter = Object("Drawer", m_view_width=rng.choice((400.0, 320.0)), m_view_height=240.0, m_eye=rng.choice((-1, 0, 1)), m_draws=rng.randrange(9),
                     m_numbers=dict(m_flat_place=place), m_look=rng.choice((-1, 0, 1, 1, 2)))
    return painter, [Global("g_draw_request", m_screen=screen), Global("g_commands_end"), Global("g_program_choice", m_current=program)]


def look(rng):
    vertices = [Object("VertexFormat", m_count=n) for n in rng.sample(range(1, 9), 2)]
    return dict(m_texture=rng.choice((None, Object("Texture", m_width=rng.randrange(1, 1025)))), m_vertices=vertices, m_vertices_now=rng.getrandbits(1),
                m_indices=Object("IndexBuffer", m_count=rng.randrange(99)), m_blend_equation=rng.randrange(5), m_blend_source=rng.randrange(10),
                m_blend_target=rng.randrange(10), m_look=rng.choice((-1, 0, 1, 1, 2)), m_smooth=rng.getrandbits(1), m_settled=rng.random() < 0.3,
                m_color=[rng.randrange(256) for _ in range(4)])


@items(0x0058BFA0, 'extern "C" void ours(msr::game::Drawer* p, const msr::PictureItem* i) { msr::game::draw_screen_picture(*p, *i->m_picture); }', "pointer")
def draw_screen_picture_0058BFA0(rng):
    for screen, per_eye, to, mode, hidden in itertools.product((0, 1, 2), (0, 1), (0, 1, 2), (0, 1, 2), (0, 0, 0, 1)):
        for _ in range(4):
            painter, uses = shared(rng, screen)
            picture = Object("ScreenPicture", m_place=rows(rng), m_on_screen=rows(rng), m_shown_to=to,
                            m130=mode, m_hidden=hidden, m_per_eye=per_eye, **look(rng))
            yield Case(painter, Object("PictureItem", m_picture=picture), uses=uses, answers={"tell_changes": [rng.random() < 0.8]}, allows_3d=rng.getrandbits(1))


def placed(rng, type, item, member):
    """A sprite and a text take the same steps, with what they keep in other places."""
    for i in range(400):
        painter, uses = shared(rng, rng.randrange(3), takes_color=i % 3 != 0, has_place=i % 7 != 0)
        thing = Object(type, m_place=vector(rng), m_scale=vector(rng), m_on_screen=rows(rng), **look(rng))
        yield Case(painter, Object(item, **{member: thing}), uses=uses, answers={"tell_changes": [rng.random() < 0.8]}, allows_3d=0)


@items(0x0058B3E0, 'extern "C" void ours(msr::game::Drawer* p, const msr::SpriteItem* i) { msr::game::draw_sprite(*p, *i->m_sprite); }', "pointer")
def draw_sprite_0058B3E0(rng):
    yield from placed(rng, "FlatSprite", "SpriteItem", "m_sprite")


@items(0x0058B7D0, 'extern "C" void ours(msr::game::Drawer* p, const msr::TextItem* i) { msr::game::draw_text(*p, *i->m_text); }', "pointer")
def draw_text_0058B7D0(rng):
    yield from placed(rng, "FlatText", "TextItem", "m_text")


@items(0x005899DC, 'extern "C" void ours(msr::game::Drawer* p, uint32_t told) { msr::game::draw_item(*p, told != 0); }', "u32")
def draw_item_005899DC(rng):
    for told, changes, eye in itertools.product((0, 1), (0, 1), (-1, 0, 1)):
        yield Case(Object("Drawer", m_eye=eye, m_draws=5), told, answers={"tell_changes": [changes]}, allows_3d=0)


# --- the matrices ---
def shapes(rng):
    """The view's sizes: the screens', then any."""
    yield from ((400.0, 240.0), (320.0, 240.0), (0.0, 240.0), (400.0, 0.0), (-1.0, 240.0), (0.0, 0.0), (bits(0x7FC12345), 1.0))
    yield from ((draw(rng), draw(rng)) for _ in range(300))


def settling(address, item):
    return differential(address, takes=["pointer", "pointer"], returns="void", sources=SOURCES, additions=[Calls(ORIGINAL)], glue=HEADERS + STEPS + ITEMS + f"""
extern "C" void ours(msr::game::{item}* item, const msr::View* view) {{
    msr::game::Drawer painter;
    painter.m_view_width = view->m_width;
    painter.m_view_height = view->m_height;
    msr::game::settle(*item, painter);
}}""")


@settling(0x005DF478, "ScreenPicture")
def settle_screen_picture_005DF478(rng):
    for i, (width, height) in enumerate(shapes(rng)):
        yield Case(Object("ScreenPicture", m_place=rows(rng, i % 2 == 0), m_settled=i % 9 == 8), Object("View", m_width=width, m_height=height))


def settled(rng, type):
    for i, (width, height) in enumerate(shapes(rng)):
        yield Case(Object(type, m_place=vector(rng, i % 2 == 0), m_scale=vector(rng, i % 2 == 0), m_settled=i % 9 == 8), Object("View", m_width=width, m_height=height))


@settling(0x005DF4D8, "FlatSprite")
def settle_sprite_005DF4D8(rng):
    yield from settled(rng, "FlatSprite")


@settling(0x005DF5A0, "FlatText")
def settle_text_005DF5A0(rng):
    yield from settled(rng, "FlatText")


# 54 callers, every one a bl.
@differential(0x001DD414, takes=["pointer"] * 3, returns="void", sources=MATRIX, glue="""
#include "game/math/matrix.h"
extern "C" void ours(msr::Matrix* out, const msr::Matrix* a, const msr::Matrix* b) { *out = msr::product(*a, *b); }
""")
def product_001DD414(rng):
    for value in SPECIAL:
        a, b = (Object("Matrix", **rows(rng)) for _ in range(2))
        yield Case(Object("Matrix"), Object("Matrix", rows=[value] + [1.0] * 15), b)
        yield Case(Object("Matrix"), a, Object("Matrix", rows=[value] + [1.0] * 15))
    for i in range(400):
        a = Object("Matrix", **rows(rng, i % 2))
        yield Case(rng.choice((Object("Matrix"), a)), a, Object("Matrix", **rows(rng, i % 2)))
