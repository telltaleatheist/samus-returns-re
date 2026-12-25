"""A picture that a menu puts in a pass, made and let go, against the original's."""
import math
import struct

from engine.calls import PAGE, Calls
from graphics.layers import GLUE as LAYERS, SOURCES, Unkept, camera, drawn, layer_with, scene_pass, thing
from harness.differential import Block, Case, Name, Object, Pointers, differential
from harness.memory import ALLOCATOR
from harness.names import Names

FILE, FUNCTIONS, MANAGER, RESOURCES = PAGE + 0x2000, PAGE + 0x2100, PAGE + 0x2200, 0x76F2D8
GLUE = LAYERS + """
#include "game/graphics/picture_object.h"
#include "game/graphics/screen_picture.h"
using msr::StringId;
void note_load(const char* name, int group, int kind) { note("load %s %d %d", name, group, kind); }
void note_use(const char* what) { note("%s", what); }
void start_resources(const Texture* texture, bool there);   // picture_object_stand_ins.cpp
void take_parts(PictureObject& held);
void give_file(PictureInPass& object);
namespace msr::game {
TextureStates g_textures;
IndexBufferChoice g_index_buffer;
VertexFormatChoice g_vertex_format;
ProgramChoice g_program_choice;
TextureChanges g_texture_changes;
const Texture* g_current_textures[3];
TextureRequest g_texture_requests[3];
ScreenPicture* make_picture(const Texture*) { note("picture"); return new ScreenPicture{}; }
void place_picture(ScreenPicture*, const Matrix& place) { for (const auto& row : place.rows) note("placed %08X %08X %08X %08X", shown(row[0]), shown(row[1]), shown(row[2]), shown(row[3])); }
void fill_picture(ScreenPicture* picture) { if (picture) note("filled"); }
void set_picture_corner(ScreenPicture*, int which, const float (&at)[2]) { note("corner %d %08X %08X", which, shown(at[0]), shown(at[1])); }
void set_picture_blending(ScreenPicture*, int32_t equation, int32_t source, int32_t target) { note("blending %d %d %d", equation, source, target); }
void free_picture(ScreenPicture* picture) { if (picture) note("free picture"); }
}
"""


def load(calls):
    calls.note(f"load {calls.string(calls.word(calls.reg('r1')))} {calls.reg('r2')} {calls.reg('r3')}")
    return FILE


def picture(calls):
    calls.note("picture")
    calls.write(calls.reg("r0") + 0x54, 0)
    return calls.reg("r0")


def put(calls):
    """All is made by now: the files and the picture that the object has are this side's own."""
    held = calls.reg("r1")
    item = calls.word(held + 0xE8)
    if calls.word(held) == FILE:
        calls.note("file")
    if calls.word(item + 0x58) == FILE:
        calls.note("item's file")
    calls.note("texture" if calls.word(calls.word(item + 0x44) + 0x54) else "no texture")
    calls.write(item + 0x44, 0)
    calls.write(held, 0)
    calls.write(item + 0x58, 0)
    return calls.RUN


def says(text):
    return lambda calls: calls.note(text)


def words(calls, at, count):
    return " ".join(f"{calls.word(at + 4 * i):08X}" for i in range(count))


def placed(calls):
    for row in range(4):
        calls.note("placed " + words(calls, calls.reg("r1") + 16 * row, 4))


SETTERS = {0x1DD3F0: placed, 0x1723A8: says("filled"), 0x1724C8: lambda calls: calls.note(f"corner {calls.reg('r1')} {words(calls, calls.reg('r2'), 2)}"),
           0x1E66DC: lambda calls: calls.note(f"blending {calls.reg('r1')} {calls.reg('r2')} {calls.reg('r3')}")}
CALLED = {**SETTERS, 0x1B17B8: load, 0x172544: picture, 0x19B1B4: put, 0x18FA6C: says("give back"), 0x194634: says("free picture"), 0x1B7B5C: (None, "")}


def begins(calls, case):
    texture = case.given.get("texture")
    calls.write(FILE, FUNCTIONS, *[0] * 11, FILE + 0x40, 3 if texture else 5)
    calls.write(FILE + 0x44, calls.there(texture) if texture else 0, 0, 0, 64, 32)
    calls.write(FUNCTIONS, *[PAGE] * 0x20)                        # functions that give the file back
    calls.write(RESOURCES, 1)
    calls.write(0x76F338, MANAGER)                                # the table of the pictures, and that of what goes in passes
    calls.write(MANAGER, 0, ALLOCATOR, ALLOCATOR, 0, MANAGER + 0x80, MANAGER + 0x80, 1, 1, *[0] * 8)
    calls.write(MANAGER + 0x80, 0)
    calls.write(MANAGER + 0x90, 0, ALLOCATOR, 0, 0, MANAGER + 0x110, 1, 1, *[0] * 5)
    calls.write(MANAGER + 0x110, 0)
    calls.write(0x76FFF8, 1, 7)                                   # a static of 0x57F670 is made already
    if item := case.given.get("item"):
        calls.write(calls.there(item) + 0x58, FILE if case.arguments[1] else 0)
    if drawing := case.given.get("drawing"):
        calls.write(calls.there(drawing) + 0x210, MANAGER + 0x90)


class Begun(Calls):
    def before_original(self, original, case):
        self.case, self.notes, self._asked, self._ready = case, [], {}, False


def tested(address, call, takes, parameters, unkept=0):
    return differential(address, takes=takes, returns="void", additions=[Begun(CALLED, at=address, before=begins), Names(), Unkept(unkept)],
                        sources=[*SOURCES, "src/game/graphics/picture_object.cpp", "src/game/graphics/object_place.cpp", "src/game/math/matrix.cpp", "tests/graphics/picture_object_stand_ins.cpp"],
                        glue=f'{GLUE}extern "C" void ours({parameters}) {{ {call} }}')


@tested(0x00449964, """start_resources(*texture, true);
    *made = make_picture_object(*name, pass);
    take_parts(**made);""", ["pointer", "pointer", "pointer", "u32"], "const Texture** texture, const StringId* name, PictureObject** made, int32_t pass", unkept=0)
def make_picture_object_00449964(rng):
    """With its texture, with a file that is none, and without a name. A name that isn't there: the original goes on with null."""
    for name, texture, number in (("a.bctex", 1, 1), ("a.bctex", 0, 1), ("", 0, 1), ("a.bctex", 1, 0), ("a.bctex", 1, 7)):
        texture = Object("Texture", m_width=64) if texture else None
        case = drawn([scene_pass(), scene_pass(layer_with([thing(1)]), m_camera=camera())])
        yield Case(Pointers([texture]), Name(name), Pointers([None], of="PictureObject"), number, uses=case.uses, drawing=case.arguments[0], texture=texture)


@tested(0x00199AA0, "start_resources(nullptr, true); if (has_file) give_file(*object); object->PictureInPass::stop();", ["pointer", "u32"],
        "PictureInPass* object, uint32_t has_file", unkept=-2)   # the file of ours
def picture_stops_00199AA0(rng):
    for there, has_file in ((0, 0), (1, 1)):
        item = Object("DrawnPicture", m_kind=0x80, m_part=1, m_drawn=Object("ScreenPicture") if there else None, m_file=None)
        yield Case(Object("PictureInPass", m_item=item), has_file, item=item)


# --- where it is, and what of its texture it shows ---
def in_pass(place=(0.0, 0.0, 0.0), angles=(0.0, 0.0, 0.0), known=7, **members):
    rows = [1.0, 0.0, 0.0, place[0], 0.0, 1.0, 0.0, place[1], 0.0, 0.0, 1.0, place[2], 0.0, 0.0, 0.0, 1.0]
    item = Object("DrawnPicture", m_kind=0x80, m_part=1, m_drawn=Object("ScreenPicture"), m_file=None, m_blending=0)
    kept = dict(m_matrix=dict(rows=rows), m_angles=dict(zip("xyz", angles)), m_scale=dict(x=1.0, y=1.0, z=1.0), m_known=known)
    return Object("PictureInPass", **{**dict(m_item=item, m_place=kept, m_moved=0, m_refilled=0, m_on=1), **members})


def vector(*numbers):
    return Block(struct.pack(f"<{len(numbers)}f", *numbers))


def by_a_little():
    """By less than what counts, by about as much and by more, for each of the three; and what is no number."""
    for which in range(3):
        for by in (0.0009, 0.001, -0.001, 0.0011, -0.0011, 5.0, math.nan, math.inf):
            yield [0.5 + by if i == which else 0.5 for i in range(3)]


@tested(0x0057F458, "object->set_place(*place);", ["pointer", "pointer"], "PictureInPass* object, const msr::Vector3* place")
def picture_place_0057F458(rng):
    for place in by_a_little():
        yield Case(in_pass((0.5, 0.5, 0.5)), vector(*place))


@tested(0x0057F2F4, "object->set_angles(*angles);", ["pointer", "pointer"], "PictureInPass* object, const msr::Vector3* angles")
def picture_angles_0057F2F4(rng):
    for angles in by_a_little():
        yield Case(in_pass(angles=(0.5, 0.5, 0.5)), vector(*angles))


@tested(0x0057F608, "object->set_size(*size);", ["pointer", "pointer"], "PictureInPass* object, const msr::Vector2* size")
def picture_size_0057F608(rng):
    for size in ((0.25, 0.75), (0.0, -1.5), (math.nan, 1.0)):
        yield Case(in_pass(), vector(*size))


@tested(0x0057F51C, "object->PictureInPass::step(0);", ["pointer"], "PictureInPass* object")
def picture_step_0057F51C(rng):
    size = dict(rows=[0.25, 0.0, 0.0, 0.0, 0.0, 0.5, 0.0, 0.0, 0.0, 0.0, 1.0, 0.0, 0.0, 0.0, 0.0, 1.0])
    for on, moved, refilled in ((0, 1, 1), (1, 0, 0), (1, 1, 0), (1, 0, 1), (1, 1, 1)):
        yield Case(in_pass((0.5, -0.25, 3.0), m_on=on, m_moved=moved, m_refilled=refilled, m_size=size))
    for angle in (0.0, 0.5, -2.0, 7.0):
        yield Case(in_pass((0.5, -0.25, 3.0), (0.0, 0.0, angle), 3, m_moved=1, m_size=size))


@tested(0x00586E40, "item->show_part(*from, *size);", ["pointer"] * 3, "DrawnPicture* item, const msr::Vector2* from, const msr::Vector2* size")
def picture_part_00586E40(rng):
    for from_, size in (((0.25, 0.5), (0.125, 0.3)), ((-0.0, -0.0), (0.0, -0.0)), ((1.0, 0.7), (-1.0, 0.1)), ((math.nan, 0.1), (0.1, math.inf))):
        yield Case(in_pass().rows[0]["m_item"], vector(*from_), vector(*size))


@tested(0x001D56A8, "item->set_blending(blending);", ["pointer", "u32"], "DrawnPicture* item, int32_t blending")
def picture_blending_001D56A8(rng):
    for blending in (0, 1, 2):
        yield Case(in_pass().rows[0]["m_item"], blending)
