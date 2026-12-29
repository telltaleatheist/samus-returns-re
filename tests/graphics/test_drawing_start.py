"""What drawing starts with, against the original's: the order of the calls and what they are given, and the sign that HOME isn't allowed."""
import struct

from engine.calls import PAGE, Calls
from harness.differential import Block, Case, Global, Object, differential

GLUE = """
#include <utility>
#include "game/graphics/draw_state.h"
#include "game/graphics/flat_pass.h"
#include "game/graphics/frame_drawing.h"
#include "game/graphics/item_pools.h"
#include "game/graphics/quad_buffers.h"
#include "game/graphics/screen_picture.h"
using namespace msr;
using namespace msr::game;
void calls_during(const char*) {}
void note_load(const char* name, int group, int kind) { note("load %s %d %d", name, group, kind); }
void note_shader(const char* name) { note("shader %s", name); }
const void* start_with(Drawer& drawer, const Texture* texture, bool whole);   // drawing_start_stand_ins.cpp
namespace {
ScreenPicture* given_picture;
}
namespace msr::game {
void set_picture_corner(ScreenPicture*, int which, const float (&on)[2]) { note("corner %d %08X %08X", which, shown(on[0]), shown(on[1])); }
void fill_picture(ScreenPicture*) { note("fill"); }
void place_picture(ScreenPicture*, const Matrix& place) { for (const auto& row : place.rows) note("row %08X %08X %08X %08X", shown(row[0]), shown(row[1]), shown(row[2]), shown(row[3])); }
ScreenPicture* make_picture(const Texture* texture) { note("picture %d", texture != nullptr); return given_picture; }
void free_picture(ScreenPicture*) {}
void set_flat(Drawer&, bool on, bool always) { note("flat %d %d", on, always); }
void add_viewport(const ViewportRequest& v) { note("viewport %d %d %d %d", v.m_y, v.m_x, v.m_height, v.m_width); }
void QuadBuffers::start() { note("quads"); }
void QuadBuffers::end() {}
LargeItemPool::LargeItemPool() {}
LargeItemPool::~LargeItemPool() {}
SmallItemPool::~SmallItemPool() {}
void LargeItemPool::reset() { note("large items"); }
void SmallItemPool::reset() { note("small items"); }
Scene::Scene() {}
Scene::~Scene() {}
void Scene::start() {}
ShownRange g_shown;
DrawnItem* g_pass_items[0x400];
QuadBuffers g_quads;
LargeItemPool* g_large_items;
SmallItemPool* g_small_items;
DrawRequest g_draw_request;
TextureStates g_textures;
ViewportRequest g_viewports[50];
DrawState g_draw_state;
KeptMixing g_kept_mixing;
ColorMixing g_color_mixing;
IndexBufferChoice g_index_buffer;
FrameDrawing* g_frame_drawing;
VertexFormatChoice g_vertex_format;
ProgramChoice g_program_choice;
TextureChanges g_texture_changes;
const Texture* g_current_textures[3];
TextureRequest g_texture_requests[3];
uint8_t g_stencil_operations[8];
DrawTarget g_targets[2];
}
extern "C" void ours(Drawer* p, const void*) {
    given_picture = p->m_home_sign;
    const void* const file = start_with(*p, p->m_home_sign_texture, WHOLE);
    note("kept %d", static_cast<const void*>(p->m_home_sign_file) == file);
    p->m_home_sign_file = nullptr;
    if (WHOLE) note("mask %d %d", static_cast<const void*>(p->m_mask_file) == file, p->m_mask == p->m_home_sign_texture);
    p->m_mask_file = nullptr;
    p->m_mask = nullptr;
    delete std::exchange(g_large_items, nullptr);
    delete std::exchange(g_small_items, nullptr);
}
"""
SOURCES = ["tests/graphics/drawing_start_stand_ins.cpp", "src/game/graphics/drawing_start.cpp", "src/game/graphics/drawer.cpp", "src/game/math/matrix.cpp", "src/game/base/string_id.cpp"]
SIGN, SIGN_FILE, SIGN_TEXTURE = 0x8B00, 0x901C, 0x9020
DRAWER_SIZE = 0x9050
SIGN_NAME, SHADER_NAME, MASK_NAME = 0x0070AEA8, 0x0070AEB4, 0x0070AEA4            # the ids, which static constructors make
FILE, QUIET, NAMES = PAGE + 0x2000, PAGE + 0x3000, PAGE + 0x4000


def before(calls, case):
    """What was made before the call, and a file with the case's texture in it."""
    it = calls.object
    calls.sign, texture = calls.word(it + SIGN), calls.word(it + SIGN_TEXTURE)
    calls.write(FILE + 0x30, FILE + 0x40, 3 if texture else 5)
    calls.write(FILE + 0x44, texture)
    for one, (at, text) in enumerate(((SIGN_NAME, b"system/engine/textures/system_ui_disabled.bctex"), (SHADER_NAME, b"shader_hud"))):
        calls.uc.mem_write(NAMES + 0x80 * one, text + b"\0")
        calls.write(at, NAMES + 0x80 * one)
    calls.uc.mem_write(NAMES + 0x100, b"system/engine/postprocess/textures/tex00.bctex\0")
    calls.write(MASK_NAME, NAMES + 0x100)
    calls.write(NAMES + 0x70, NAMES + 0x80)
    calls.write(SHADER_NAME, NAMES + 0x70)                  # through one more pointer
    for one in (QUIET, FILE):                               # objects whose functions give the object back
        calls.write(one, QUIET + 0x100)
    calls.write(QUIET + 0x100, *[PAGE] * 0x20)
    for manager in (0x76F338, 0x76F334, 0x76F2D8, 0x76F358, 0x76F350):
        calls.write(manager, QUIET + 0x400)


def before_start(calls, case):
    before(calls, case)
    calls.kept = bytes(calls.uc.mem_read(calls.object, DRAWER_SIZE))
    calls.write(calls.object + 0x30, 0)                     # shader_hud, not loaded yet
    calls.write(calls.object + 0x8FF4, 0)                   # how many of the indices that ours has no use for


def load(calls):
    if calls.reg("r1") in (SIGN_NAME, MASK_NAME):           # not the texture for finding mistakes, nor the shader's file
        calls.note(f"load {calls.string(calls.reg('r1'))} {calls.reg('r2')} {calls.reg('r3')}")
    return FILE


def made(calls):
    if calls.reg("r2") != 0x38:                             # those for the effects, which ours has none of
        return 0
    calls.note(f"picture {int(calls.reg('r1') != 0)}")
    return calls.sign


def corner(calls):
    on = calls.reg("r2")
    calls.note(f"corner {calls.reg('r1')} {calls.word(on):08X} {calls.word(on + 4):08X}")


def place(calls):
    at = calls.reg("r1")
    for row in range(4):
        calls.note("row " + " ".join(f"{calls.word(at + 16 * row + 4 * i):08X}" for i in range(4)))
    calls.note(f"kept {int(calls.word(calls.object + SIGN_FILE) == FILE)}")
    calls.write(calls.object + SIGN_FILE, 0)                # each side has its own


def last_place(calls):
    """The start's last call: what the original has set in the drawer goes back to what it was."""
    place(calls)
    calls.note(f"mask {int(calls.word(calls.object + 0x900C) == FILE)} {int(calls.word(calls.object + 0x9010) == calls.word(calls.object + SIGN_TEXTURE))}")
    calls.uc.mem_write(calls.object, calls.kept)


def says(text):
    return lambda calls: calls.note(text)


SIGN_CALLS = {0x1B17B8: load, 0x17E020: made, 0x1724C8: corner, 0x1723A8: says("fill"), 0x1DD3F0: place}
QUIETLY = (None, "")
START_CALLS = {
    **SIGN_CALLS, 0x1DD3F0: last_place, 0x154228: says("quads"), 0x193B78: lambda calls: calls.note(f"shader {calls.text(calls.reg('r1'))}"),
    0x152B78: lambda calls: calls.note("viewport " + " ".join(str(calls.reg(r)) for r in ("r0", "r1", "r2", "r3"))),
    0x156930: says("large items"), 0x15688C: says("small items"), 0x155A08: lambda calls: calls.note(f"flat {calls.reg('r1')} {calls.reg('r2')}"),
    0x18F964: lambda calls: QUIET, 0x153154: lambda calls: 1,
    # The 3DS's own screens and memory, the loading screen's thread, the targets and the two pictures of the effects: ours has none.
    **{at: QUIETLY for at in (0x16CC50, 0x19E2B8, 0x1B2EBC, 0x1B3180, 0x1B28E8, 0x13C7A8, 0x13C7BC, 0x13C7D8, 0x2FE060, 0x153A88, 0x1B2638, 0x1B2644, 0x152CF4, 0x152C54, 0x1562FC)},
}


def start_test(address, whole, calls, before=before):
    noted = Calls(calls, at=address, before=before)
    return differential(address, takes=["pointer", "pointer"], returns="void", sources=SOURCES, additions=[noted], glue=GLUE.replace("WHOLE", whole))


def drawers():
    for texture in (None, Object("Texture", m_width=64)):
        yield Object("Drawer", m_home_sign=Object("ScreenPicture", m_look=3), m_home_sign_texture=texture, m_home_sign_file=None, m_mask_file=None, m_mask=None, m_camera=None)


@start_test(0x00155D84, "false", SIGN_CALLS)
def make_home_sign_00155D84(rng):
    for it in drawers():
        yield Case(it, None)


@start_test(0x0013E8CC, "true", START_CALLS, before_start)
def start_drawer_0013E8CC(rng):
    for it in drawers():
        yield Case(it, Block(struct.pack("<3I", 400, 240, 0)), uses=[Global("g_draw_defaults")])   # the screen that is asked for
