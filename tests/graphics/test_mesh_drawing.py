"""A model's meshes in their materials (src/game/graphics/mesh_drawing.cpp): every setting and draw in order with what it is given,
and what is left in memory, against the original's. The setters themselves have tests of their own."""
import struct

from engine.calls import Calls
from graphics.drawing_calls import HEADERS, STEPS, matrix, mix_color, rows, said, vector
from harness.differential import Array, Block, Case, Global, Object, differential

GIVEN = """
#include "../tests/graphics/mesh_given.h"
#include "../tests/graphics/pictures_given.h"
#include "game/graphics/lights.h"
#include "game/graphics/shader_list.h"
void tell(const char* form, int a, int b, int c) { note(form, a, b, c); }
namespace msr {
struct ShaderListStandIn {
    uint32_t m_unused;               // +0x00
};
extern ShaderListStandIn* g_shaders; // @ 0x0076F334
ShaderListStandIn* g_shaders;
}
namespace msr::game {
ShaderList* g_shader_list;
Lights g_lights;
MaterialLight g_material_light;
float g_falloff_values[2][256];
void set_material_light(MaterialLightColor which, const uint8_t (&c)[3]) { note("light color %d %d %d %d", which, c[0], c[1], c[2]); }
bool choose_shader(Drawer&, Shader*&, Shader* shader, gfx::DrawSettings&) { note("shader %d", shader ? shader->m_number : -1); return given("shader") != 0; }
void set_light_strength(Drawer&, float strength, bool always, gfx::DrawSettings&) { note("strength %08X %d", shown(strength), always); }
void set_joint_use(Drawer& d, uint8_t use, bool, gfx::DrawSettings&) { if (d.m_joint_use != use) note("joint use %d", d.m_joint_use = use); }
void set_switch(const ProgramNumber& number, bool on) { note("switch %d %d", number.m_place, on); }
void set_rows(const ProgramNumber& number, int count, const float (*rows)[4], gfx::DrawSettings&) {
    note("rows %d %d", number.m_place, count);
    for (int i = 0; i < count; ++i) note("%08X %08X %08X %08X", shown(rows[i][0]), shown(rows[i][1]), shown(rows[i][2]), shown(rows[i][3]));
}
void draw_item(Drawer&, bool told) { note("draw_item %d", told); }
void set_fog(bool on) { note("fog %d", on); }
void set_texture_on(int unit, bool on) { note("on %d %d", unit, on); }
void set_texture_wrap_t(int unit, int a) { note("wrap_t %d %d", unit, a); }
void set_texture_wrap_s(int unit, int a) { note("wrap_s %d %d", unit, a); }
void set_blend(bool on) { note("blend %d", on); }
void set_alpha_test(bool on) { note("alpha_test %d", on); }
void set_alpha_compare(int a) { note("alpha_compare %d", a); }
void set_alpha_reference(float a) { note("alpha_reference %08X", shown(a)); }
void set_depth_test(bool on) { note("depth_test %d", on); }
void set_depth_write(bool on) { note("depth_write %d", on); }
void set_depth_compare(int a) { note("depth_compare %d", a); }
void set_stencil(bool on) { note("stencil %d", on); }
void set_stencil_operations(int a, int b, int c, int d) { note("stencil_operations %d %d %d %d", a, b, c, d); }
void set_stencil_compare(int a, int b, int c) { note("stencil_compare %d %d %d", a, b, c); }
void set_cull(int a) { note("cull %d", a); }
}
using namespace msr;
using namespace msr::game;
"""

def shader(calls):
    at = calls.reg("r1")
    calls.note(f"shader {calls.word(at + 0x28) if at else -1}")
    return calls.given("shader")


def keep(what):
    def step(calls):
        calls.note(what)
        calls.write(calls.reg("r0") + 4, 1)
    return step


def set_rows(calls):
    count, at = calls.reg("r2"), calls.reg("r3")
    calls.note(f"rows {calls.byte(calls.reg('r1') + 2)} {count}")
    for row in range(count):
        calls.note(" ".join(f"{calls.word(at + row * 16 + i * 4):08X}" for i in range(4)))


def joint_use(calls):
    """A row of its own, where ours calls set_joint_use."""
    calls.note(f"joint use {calls.byte(calls.there(calls.case.given['drawer']) + 0xCF10)}")


def switch(calls):
    calls.note(f"switch {calls.byte(calls.reg('r1') + 2)} {int(calls.reg('r2') != 0)}")


def light_color(which):
    return lambda calls: calls.note("light color %d %d %d %d" % (which, *(calls.reg(f"r{i}") & 0xFF for i in range(3))))


def each_unit(what, *addresses):
    return {at: said(f"{what} {unit} %d", "r0") for unit, at in enumerate(addresses)}


NODES = {
    0x1750BC: shader, 0x1BDC8C: lambda calls: 0, 0x54BACC: keep("keep_textures"), 0x54BB48: said("use_textures"), 0x54BB9C: keep("keep_state"), 0x54BC18: said("use_state"),
    0x193AB8: lambda calls: calls.note(f"fog {int(calls.reg('r0') != 0)}"), 0x19A560: said("strength %08X %d", "s0", "r1"),
    0x19AC0C: said("places %d", "r1+12"), 0x19A7A8: said("moves %d", "r1+12"), 0x171C8C: mix_color, 0x19395C: matrix,
    0x1B4CF0: switch, 0x1B4DB8: set_rows, 0x1B4D24: joint_use, 0x1B49C4: said("vertices %d", "r0+4"), 0x1B4830: said("indices %d", "r0+12"), 0x5899DC: said("draw_item %d", "r1"),
    **{at: light_color(which) for which, at in enumerate((0x54C130, 0x54C178, 0x54C208, 0x54C250, 0x54C1C0))},
    **each_unit("on", 0x171370, 0x1713A4, 0x1713D8), **each_unit("minify", 0x171534, 0x54AA6C, 0x54AB18), **each_unit("magnify", 0x1714DC, 0x54AA14, 0x54AAC0),
    **each_unit("wrap_t", 0x17140C, 0x54A874, 0x54A944), **each_unit("wrap_s", 0x171474, 0x54A8DC, 0x54A9AC),
    **{at: said(f"texture {unit} %d", "r0+16:2") for unit, at in enumerate((0x54A51C, 0x54A5DC, 0x54A69C))},
    0x170884: said("blend %d", "r0"), 0x1707C8: said("blend_equation %d", "r0"), 0x1709C0: said("blend_factors %d %d", "r0", "r1"), 0x170960: said("alpha_test %d", "r0"),
    0x549E6C: said("alpha_compare %d", "r0"), 0x549E0C: said("alpha_reference %08X", "s0"), 0x170990: said("depth_test %d", "r0"), 0x170B1C: said("depth_write %d", "r0"),
    0x170B90: said("depth_compare %d", "r0"), 0x549B20: said("stencil %d", "r0"), 0x549A24: said("stencil_operations %d %d %d %d", "r0", "r1", "r2", "r3"),
    0x549B9C: said("stencil_compare %d %d %d", "r0", "r1", "r2"), 0x1708F0: said("cull %d", "r0"),
}
MATRIX = ["src/game/math/matrix.cpp"]
SOURCES = ["tests/graphics/mesh_stand_ins.cpp", "src/game/graphics/mesh_drawing.cpp", "src/game/graphics/material.cpp", "src/game/math/interpolate.cpp", "src/game/base/string_id.cpp", *MATRIX]


def nodes_test(address, call, takes):
    return differential(address, takes=takes, returns="void", sources=SOURCES, additions=[Calls(NODES)], glue=HEADERS + STEPS + GIVEN + call)


# --- what is drawn ---
def material(rng, number):
    flag = lambda: rng.getrandbits(1)
    color = lambda: [rng.uniform(0, 1) for _ in range(4)]
    source = Object("FromGiven", light38=color() + color(), mix=color() + color() + color())
    moving = lambda member: Block(struct.pack("<4f", *color())) if rng.random() < 0.3 else (source, member)
    texture = lambda: Object("TextureGiven", m_texture=Object("Texture", m_width=rng.randrange(1, 1025)) if rng.random() < 0.8 else None, m_wrap_t=rng.randrange(4), m_wrap_s=rng.randrange(4))
    kept = rng.random() < 0.4
    return Object("MaterialGiven", m_from=source, m_shader=Object("Shader", m_number=number) if rng.random() < 0.9 else None, m_cull=number, m_light38=[moving(f"light38[{i}]") for i in range(2)],
                  m_mix=[moving(f"mix[{i}]") for i in range(3)], m_bytes=[rng.randrange(256) for _ in range(27)], m_textures=[texture() if rng.random() < 0.7 else None for _ in range(3)],
                  m_alpha_compare=rng.randrange(8), m_depth_compare=rng.choice((4, 4, 5, 2)), m_light_strength=rng.uniform(-10, 0), m_flags=rng.choice((1, 1, 2, 8, 0x10, 0)), m_blend=rng.choice((0, 0, 1, 3)),
                  m_blending=Object("ThreeNumbers", m_numbers=[rng.randrange(5) for _ in range(3)]), m_stencil=[rng.randrange(8) for _ in range(6)], m_kept_state=int(kept),
                  m_kept_textures=int(kept or rng.random() < 0.1), m_switches=[flag() for _ in range(7)])


def mesh(rng):
    parts = []
    for _ in range(rng.randrange(1, 4)):
        count = rng.randrange(1, 4)
        parts.append(dict(m_rows=Array("RowsGiven", [dict(rows=[rng.uniform(-3, 3) for _ in range(12)]) for _ in range(count)]), m_count=count,
                          m_indices=Object("IndexBuffer", m_count=rng.randrange(99)), m_joints_each=rng.randrange(3)))
    return Object("MeshGiven", m_vertices=Object("VertexFormat", m_count=rng.randrange(1, 99)), m_count=len(parts), m_parts=Array("PartGiven", parts))


def node(rng, meshes, materials):
    mostly = lambda: int(rng.random() < 0.95)
    return dict(m_mesh=rng.choice(meshes) if mostly() else None, m_material=rng.choice(materials) if mostly() else None,
                m_id=Object("MeshIdGiven", m_shown=mostly()) if rng.random() < 0.5 else None, m10=mostly(), m11=mostly())


def painter(rng, materials):
    names = ("m_world", "m_joints", "m_with_normals", "m_with_lights", "m_with_sky", "m_with_depth_color", "m_lit_by_corner", "m_light_count")
    numbers = {name: Object("ProgramNumber", m_place=i) if rng.random() < 0.85 else None for i, name in enumerate(names)}
    numbers["m_joint_use"] = Object("ProgramNumber", m_place=90)
    numbers.update({f"m_with_joints[{i}]": None for i in range(3)})       # set_joint_use tells these, and has its own test
    return Object("Drawer", m_numbers=numbers, m_drawn_flags=rng.choice((0xF, 0xF, 0xE, 1)), m_object_place=None, m_corner_lights=rng.randrange(3), m_material=rng.choice((None, *materials)),
                  m_shift=vector(rng), m_draws_nodes=int(rng.random() < 0.95), m_drew_node=0, m_sets_materials=int(rng.random() < 0.9), m_fog=rng.getrandbits(1), m_joint_use=rng.randrange(3))


def around(rng, drawer):
    program = Object("VertexProgram", m_pixels=Object("PixelSettings", m_lit=rng.getrandbits(1), m_takes_color=rng.getrandbits(1)))
    return [Global("g_drawer", value=drawer), Global("g_draw_defaults", m_same_materials=7), Global("g_program_choice", m_current=program), Global("g_shaders", value=Object("ShaderListStandIn"))]


@nodes_test(0x0058D8A4, 'extern "C" void ours(const ItemGiven* item) { draw_given_object(item); }', ["pointer"])
def draw_object_0058D8A4(rng):
    for i in range(300):
        materials, meshes = [material(rng, n) for n in range(2)], [mesh(rng) for _ in range(2)]
        nodes = Array("NodeGiven", [node(rng, meshes, materials) for _ in range(rng.randrange(1, 5))])
        one = Object("NodeGiven", **node(rng, meshes, materials)) if i % 3 == 0 else None
        it = Object("ObjectGiven", m_count=len(nodes.rows) if i % 20 else 0, m_nodes=nodes, m_place=rows(rng))
        drawer = painter(rng, materials)
        yield Case(Object("ItemGiven", m_object=it, m_node=one), uses=around(rng, drawer), drawer=drawer,
                   answers={"shader": [rng.getrandbits(1) for _ in range(5)]})


@nodes_test(0x0058A35C, 'extern "C" void ours(Drawer* d, const NodeGiven* n, uint32_t only_mesh, uint32_t without_fog) { draw_given_node(*d, *n, only_mesh != 0, without_fog != 0); }',
            ["pointer", "pointer", "u32", "u32"])
def draw_node_0058A35C(rng):
    for i in range(120):
        materials = [material(rng, n) for n in range(2)]
        drawer = painter(rng, materials)
        drawer.rows[0]["m_object_place"] = Object("Matrix", **rows(rng))
        yield Case(drawer, Object("NodeGiven", **node(rng, [mesh(rng)], materials)), int(i % 4 == 0), i % 2, uses=around(rng, drawer), drawer=drawer, answers={"shader": [rng.getrandbits(1)]})


def begin_model(calls):
    cover, index = calls.reg("r0"), calls.reg("r1")
    calls.note(f"begin {index}")
    return calls.word(calls.word(cover + 8) + index * 8) if calls.given("there") else 0


COVER = {**NODES, 0x5DF660: begin_model, 0x5DF78C: said("end %d", "r1")}


@differential(0x0058DA7C, takes=["pointer"], returns="void", sources=SOURCES, additions=[Calls(COVER)],
              glue=HEADERS + STEPS + GIVEN + 'extern "C" void ours(const CoverEntryGiven* entry) { draw_given_cover(entry, [] { return given("there") != 0; }); }')
def draw_cover_0058DA7C(rng):
    for i in range(200):
        materials = [material(rng, n) for n in range(3)]
        models = []
        for _ in range(rng.randrange(1, 4)):
            nodes = Array("NodeGiven", [node(rng, [mesh(rng) for _ in range(2)], materials) for _ in range(rng.randrange(1, 4))])
            models.append(dict(m_object=Object("ObjectGiven", m_count=len(nodes.rows), m_nodes=nodes, m_place=rows(rng))))
        drawer = painter(rng, materials)
        cover = Object("CoverGiven", m_material=rng.choice(materials), m_covered=Array("CoveredGiven", models), m_count=len(models) if i % 20 else 0)
        yield Case(Object("CoverEntryGiven", m_cover=cover), uses=around(rng, drawer), drawer=drawer,
                   answers={"shader": [rng.getrandbits(1) for _ in range(2)], "there": [int(rng.random() < 0.8) for _ in range(4)]})


# --- small pictures ---
def pictures(rng, count, twice):
    for _ in range(count):
        materials = [material(rng, n) for n in range(2)]
        for one in materials:
            one.rows[0]["m_switches"][5] = 1                      # the fog falls on it
        drawer = painter(rng, materials)
        its = node(rng, [mesh(rng)], materials)
        its["m_mesh"] = its["m_mesh"] or mesh(rng)
        entry = Object("PicturesGiven", m_node=Object("NodeGiven", **its))
        uses = [*around(rng, drawer), Global("g_no_place", rows=[float(i % 5 == 0) for i in range(16)])]
        yield Case(*([drawer] if twice else []), entry, uses=uses, drawer=drawer, answers={"shader": [rng.getrandbits(1)]})


@nodes_test(0x0058D740, 'extern "C" void ours(const PicturesGiven* p) { draw_given_billboards(*g_drawer, p, false); }', ["pointer"])
def draw_billboards_0058D740(rng):
    yield from pictures(rng, 120, False)


@nodes_test(0x0058BDC0, 'extern "C" void ours(Drawer* d, const PicturesGiven* p) { draw_given_billboards(*d, p, true); }', ["pointer", "pointer"])
def draw_billboards_twice_0058BDC0(rng):
    yield from pictures(rng, 120, True)


# --- an effect's particles ---
@nodes_test(0x0058DB8C, 'extern "C" void ours(const ParticlesGiven* p) { draw_given_particles(*g_drawer, p); }', ["pointer"])
def draw_particles_0058DB8C(rng):
    for i in range(120):
        materials = [material(rng, n) for n in range(2)]
        drawer = painter(rng, materials)
        entry = Object("ParticlesGiven", m_effect=Object("ObjectGiven", m_count=0), m_node=Object("NodeGiven", **node(rng, [mesh(rng)], materials)))
        yield Case(entry, uses=[*around(rng, drawer), Global("g_no_place", rows=[float(n % 5 == 0) for n in range(16)])], drawer=drawer, answers={"shader": [rng.getrandbits(1)]})


# --- the camera ---
@differential(0x00190C90, takes=["pointer"] * 4, returns="void", sources=MATRIX, glue="""
#include "game/math/matrix.h"
extern "C" void ours(msr::Matrix* out, const msr::Vector3* eye, const msr::Vector3* target, const msr::Vector3* up) { *out = msr::look_at(*eye, *target, *up); }
""")
def look_at_00190C90(rng):
    for i in range(200):
        yield Case(Object("Matrix"), *(Object("Vector3", **vector(rng, i % 4 != 0)) for _ in range(3)))
    same = vector(rng)
    yield Case(Object("Matrix"), Object("Vector3", **same), Object("Vector3", **same), Object("Vector3", x=0.0, y=1.0, z=0.0))


LIBRARY = """
#include "game/graphics/mesh_drawing.h"
namespace msr {
extern uint32_t g_library_matrices[121];   // @ 0x007A09D4, what the 3DS's library works in and keeps
uint32_t g_library_matrices[121];
extern uint32_t g_library_kept[3];         // @ 0x0076456C, the same
uint32_t g_library_kept[3];
}
extern "C" void ours(Drawer* d, const CameraView* c) { set_camera(*d, *c); }
"""


def library(calls, case):
    """The library's own numbers for the two eyes: any will do while 3D is off."""
    calls.write(0x7CB6AC + 0xC, 0x3F800000)
    calls.write(0x7A09D4 + 0x48, 0x3F800000)


def no_slider(calls):
    calls.set("s0", 0)


def without_library(after):
    return {at: bytes(len(data)) if at in (0x007A09D4, 0x0076456C) else data for at, data in after.items()}


class Camera(Calls):
    def read_original(self, original, case, value, after):
        return value, without_library(after)


@differential(0x0058A758, takes=["pointer", "pointer"], returns="void", sources=SOURCES,
              additions=[Camera({0x21B630: no_slider}, at=0x0058A758, before=library)], glue=HEADERS + STEPS + GIVEN + LIBRARY)
def set_camera_0058A758(rng):
    for i in range(150):
        near, far = rng.uniform(0.1, 50), rng.uniform(60, 50000)
        made = [0.0] * 16
        made[0], made[5], made[10], made[11], made[14] = rng.uniform(0.3, 4), rng.uniform(0.3, 4), far / (near - far), -1.0, near * far / (near - far)
        in_rows = i % 3 == 0
        if in_rows:
            made[11], made[14] = made[14], made[11]
        if i % 5 == 0:
            made[2 if in_rows else 8], made[6 if in_rows else 9] = rng.uniform(-1, 1), rng.uniform(-1, 1)
        matrices = Object("CameraMatrices", m_view=rows(rng), m_projection=dict(rows=made), m_in_rows=int(in_rows))
        camera = Object("CameraView", m_eye=vector(rng), m_target=vector(rng), m_up=vector(rng), m_matrices=matrices)
        drawer = Object("Drawer", m_camera=camera if i % 10 == 9 else None, m_about_camera=i % 2)
        yield Case(drawer, camera, uses=[Global("g_library_matrices"), Global("g_library_kept")])
