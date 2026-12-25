"""A picture that a menu puts in a pass, made and let go, against the original's."""
from engine.calls import PAGE, Calls
from graphics.layers import GLUE as LAYERS, SOURCES, Unkept, camera, drawn, layer_with, scene_pass, thing
from harness.differential import Case, Name, Object, Pointers, differential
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


CALLED = {0x1B17B8: load, 0x172544: picture, 0x19B1B4: put, 0x18FA6C: says("give back"), 0x194634: says("free picture"), 0x1B7B5C: (None, "")}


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
                        sources=[*SOURCES, "src/game/graphics/picture_object.cpp", "tests/graphics/picture_object_stand_ins.cpp"],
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
