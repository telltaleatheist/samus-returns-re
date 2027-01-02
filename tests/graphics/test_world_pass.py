"""The world's pass (src/game/graphics/world_entries.cpp, world_drawer.cpp): the keys of its models' nodes, their order, and what is drawn after
what, against the original's."""
from engine.calls import PAGE, Calls
from graphics.drawing_calls import rows, vector
from graphics.layers import pointers
from harness.differential import Array, Case, Global, Object, differential
from harness.floats import draw
from harness.heap import Heap

GRAPHICS = "src/game/graphics/"
SOURCES = ["tests/graphics/world_stand_ins.cpp", "tests/graphics/covers_given.cpp", GRAPHICS + "world_entries.cpp", GRAPHICS + "beside_view.cpp", GRAPHICS + "color_mixing.cpp", GRAPHICS + "object_place.cpp", "src/game/base/string_id.cpp", "src/game/math/angles.cpp", "src/game/math/matrix.cpp", "src/game/math/vector3.cpp", "src/crt/float_math.cpp", "src/game/base/list.cpp"]
# What the pass calls, but for the nodes' draws: ours of each, and the original's in WORLD.
STEPS = """
#include <cstring>
#include "game/graphics/draw_state.h"
#include "game/graphics/flat_pass.h"
#include "game/graphics/mesh_drawing.h"
#include "game/graphics/texture_units.h"
#include "platform/gfx/draw_settings.h"
#include "../tests/graphics/world_given.h"
void calls_during(const char*) {}
void tell(const char* form, int a, int b) { note(form, a, b); }
namespace msr::game {
Drawer* g_drawer;
DrawDefaults g_draw_defaults;
// What the headers name and nothing reaches:
DrawRequest g_draw_request;
DrawState g_draw_state;
DrawTarget g_targets[2];
ViewportRequest g_viewports[50];
uint8_t g_stencil_operations[8];
TextureStates g_textures;
TextureRequest g_texture_requests[3];
const Texture* g_current_textures[3];
TextureChanges g_texture_changes;
void begin_view(Drawer&, const PassView& view) { note("begin %u", view.m_width); }
void clear_screen(Drawer& d) { note("clear %08X", d.m_clear_color); }
void set_flat(Drawer& d, bool on, bool always) { note("flat %d %d, flags %u", on, always, d.m_drawn_flags); }
void end_view(Drawer&) { note("end"); }
void draw_depth_alone(Drawer&, bool on) { note("depth alone %d", on); }
void set_camera(Drawer&, const CameraView&) { note("camera"); }
gfx::DrawSettings g_told;
void choose_lights(Drawer&, const List<DrawnLight*>&, gfx::DrawSettings&) { note("lights"); }
void drop_kept_textures() { note("drop textures"); }
void drop_kept_state() { note("drop state"); }
}
using namespace msr;
using namespace msr::game;
"""


def begin_view(calls):
    for at in (0x4844, 0x5048, 0x584C, 0x6050, 0x6E64, 0x77C8, 0x89CC):   # its lists
        calls.write(calls.reg("r0") + at, 0)
    calls.note(f"begin {calls.word(calls.reg('r1') + 8)}")


def note_clear(calls):
    calls.note(f"clear {calls.word(calls.reg('r0') + 0xC):08X}")


def note_flat(calls):
    calls.note(f"flat {calls.reg('r1')} {calls.reg('r2')}, flags {calls.word(calls.reg('r0') + 0x89E0)}")


def note_draw(calls):
    entry = calls.reg("r0")
    at = calls.word(entry + 4)
    calls.note(f"draw {calls.word(at + 0x14)} {(calls.word(entry + 0xC) - calls.word(at + 0x2C)) // 0x14}")


def note_pictures(twice):
    def note(calls):
        node = calls.word(calls.reg("r1" if twice else "r0") + 4)
        calls.note(f"pictures {calls.word(calls.word(node + 4) + 0xA4)}, twice {int(twice)}")
    return note


def note_particles(calls):
    calls.note(f"particles {calls.word(calls.word(calls.reg('r0') + 0x10) + 0xA4)}")


def note_cover(calls):
    calls.note(f"cover {calls.word(calls.word(calls.word(calls.reg('r0') + 4) + 4) + 0xA4)}")


def note_corners(calls):
    calls.note(f"corners {calls.word(calls.reg('r0') + 0x80):X}, to {calls.word(calls.reg('r1')):08X}")


def says(text):
    return lambda calls: calls.note(text)


def no_other_items(calls, _case):
    """Without lights, which test_lights.py chooses."""
    calls.write(calls.reg("r0") + 0x08, 0)
    calls.write(0x00765FCC, calls.word(0x007049EC) + 4)   # a text that it makes only to let it go: empty


NOTHING = (None, "")
WORLD = {0x58D224: begin_view, 0x1536BC: note_clear, 0x155A08: note_flat, 0x58CFD0: says("end"), 0x58A758: says("camera"), 0x1934F8: says("drop textures"), 0x192D74: says("drop state"),
         0x58D8A4: note_draw, 0x58D740: note_pictures(False), 0x58BDC0: note_pictures(True), 0x58DB8C: note_particles, 0x58DA7C: note_cover, 0x589BA8: lambda calls: calls.note(f"depth alone {int(calls.reg('r1') == 6)}"), 0x576BA8: note_corners, 0x58D354: says("lights"), 0x58AC30: NOTHING, 0x589F44: NOTHING}   # things of other kinds



# --- the key ---
@differential(0x005DF898, takes=["pointer", "u32", "u32", "pointer", "pointer", "pointer", "pointer"], returns="u32", sources=SOURCES, additions=[Calls({})], glue=STEPS + """
namespace msr { struct WayGiven { uint32_t m_way; }; }   // +0x04
extern "C" uint32_t ours(const WayGiven* way, uint32_t flags, uint32_t order, const MaterialGiven* m, const void*, const Vector3* at, const Vector3* eye) {
    return order_key(KeyWay(way->m_way), flags, order, m->m_group, uint8_t(m->m_shader->m_number), uint16_t(m->m_number), *at, *eye);
}""")
def order_key_005DF898(rng):
    def case(way, flags, at, eye):
        material = Object("MaterialGiven", m_shader=Object("ShaderNumber", m_number=rng.choice((1, 41, 255, 256, 300))), m_group=rng.choice((0, 0, 1, 63, 64, 0xFFFFFFFF)), m_number=rng.choice((3, 0xFFFF, 0x12345)))
        return Case(Object("WayGiven", m_way=way), flags, rng.choice((0, 1, 2, 3, 0x1FF)), material, None, Object("Vector3", **at), Object("Vector3", **eye))
    for way in range(6):
        for flags in (0, 1, 2, 3, 4, 8, 0xE, 0xF):
            yield case(way, flags, vector(rng), vector(rng))
    for way in (1, 2):
        for far in (0, 899.99, 900, 1000, 1001, 5000, 99900, 1e6, 9.9e7, 1e8, 1e12, 1e25):
            yield case(way, 0xE, dict(x=float(far), y=0.0, z=0.0), dict(x=0.0, y=0.0, z=0.0))
        for _ in range(60):
            size = 10 ** rng.uniform(0, 8)
            yield case(way, 1, {k: v * size for k, v in vector(rng).items()}, {k: v * size for k, v in vector(rng).items()})
            yield case(way, 1, {k: draw(rng) for k in "xyz"}, vector(rng))


# --- the order of equal keys ---
@differential(0x0058C440, takes=["pointer", "u32", "u32"], returns="void", sources=SOURCES, additions=[Calls({})], glue=STEPS + """
namespace msr {
struct Keyed { uint32_t m_key; };   // +0x14
struct SortGiven { Keyed* m_order[64]; };   // +0x5850
}
extern "C" void ours(SortGiven* p, uint32_t first, uint32_t last) {
    Keyed* was[64];
    std::memcpy(was, p->m_order, sizeof was);
    WorldEntries& entries = g_world_entries;
    for (int i = 0; i < 64; ++i) {
        entries.m_order[i] = &entries.m_all[i];
        entries.m_all[i].m_key = was[i] ? was[i]->m_key : 0;
    }
    entries.sort(int32_t(first), int32_t(last));
    for (int i = 0; i < 64; ++i) p->m_order[i] = was[entries.m_order[i] - entries.m_all];
}""")
def sort_entries_0058C440(rng):
    def case(keys, first=0, last=None, short=5):
        those = [Object("Keyed", m_key=k) for k in keys]
        return Case(Object("SortGiven", m_order=[*those, *[None] * (64 - len(those))]), first, (len(keys) - 1 if last is None else last) & 0xFFFFFFFF, uses=[Global("g_draw_defaults", m_short_run=short)])
    yield case([], 0, -1)
    for count in (1, 2, 4, 5, 6, 7, 13, 30, 64):
        for kinds in (1, 2, 3, 1000):
            for _ in range(3):
                yield case([rng.randrange(kinds) for _ in range(count)])
        yield case(sorted(rng.randrange(9) for _ in range(count)))
        yield case(sorted((rng.randrange(9) for _ in range(count)), reverse=True))
    yield case([0x7FFFFFFF, 0x80000000, 0xFFFFFFFF, 0, 0x80000000, 1, 0xFFFFFFFF])
    yield case([rng.randrange(3) for _ in range(20)], 4, 15)
    yield case([rng.randrange(3) for _ in range(20)], short=12)


# --- a pass ---
# The original has its arguments in the drawer of the pass.
ORIGINAL_PASS = """
namespace msr {
struct PassGiven {
    // +0x04 not kept, 24 bytes: the lights
    List<DrawnItem*> m_models;       // +0x1C
    List<DrawnItem*> m_depth_first;  // +0x34
    Drawer* m_drawer;                // +0x4C
    const CameraView* m_camera;      // +0x50
};
}
"""


def model(rng, number, count, flags=(1, 1, 2, 4, 8, 3, 0x10, 0)):
    materials = [Object("MaterialGiven", m_shader=Object("ShaderNumber", m_number=rng.randrange(1, 4)), m_group=rng.choice((0, 0, 0, 1, 5)), m_flags=rng.choice(flags), m_number=i) for i in range(3)]
    mesh = lambda: Object("MeshGiven", m_middle=vector(rng) if rng.random() < 0.5 else {k: v * 20000 for k, v in vector(rng).items()}, m_radius=1.0)
    nodes = [dict(m_mesh=mesh(), m_material=rng.choice(materials), m_id=None, m0C=rng.choice((0, 0, 0, 1)), m10=int(rng.random() < 0.9), m11=int(rng.random() < 0.9)) for _ in range(count)]
    place = dict(rows=rows(rng)["rows"][:12] + [0.0, 0.0, 0.0, 1.0])   # with another last row, all would be about as near
    return Object("ModelGiven", m_number=number, m_count=count, m_nodes=Array("NodeGiven", nodes), m_place=place)


def item(thing, kind=2, part=1):
    return Object("DrawnItem", m_kind=kind, m_part=part, m_holder=Object("ItemHolder", m_drawn=thing))


def small_pictures(rng, number):
    material = Object("MaterialGiven", m_shader=Object("ShaderNumber", m_number=5), m_group=rng.choice((0, 0, 3)), m_flags=rng.choice((8, 8, 2, 1, 3)), m_number=number)
    node = dict(m_mesh=Object("MeshGiven", m_middle=vector(rng), m_radius=1.0), m_material=material, m_id=None, m0C=rng.choice((1, 1, 0)), m10=int(rng.random() < 0.9), m11=1)
    return Object("DrawnItem", m_kind=0x800, m_part=1, m_holder=Object("PicturesNumbers", m_node=node, m_count=rng.choice((0, 2, 40)), m_twice=rng.getrandbits(1)))


def effect(rng, number):
    nodes = []
    for i in range(rng.randrange(1, 4)):
        material = Object("MaterialGiven", m_shader=Object("ShaderNumber", m_number=6), m_group=rng.choice((0, 0, 3)), m_flags=rng.choice((8, 2, 1)), m_number=number + i)
        full = lambda: Object("ShaderNumber", m_number=0) if rng.random() < 0.9 else None      # anything
        mesh = Object("MeshGiven", m_vertices=full(), m_parts=Object("PartGiven", m_indices=full()), m_middle=vector(rng), m_radius=1.0)
        nodes.append(Object("NodeGiven", m_mesh=mesh, m_material=material, m_id=None, m0C=rng.choice((1, 0, 0)), m10=int(rng.random() < 0.9), m11=1))
    its = Object("EffectGiven", m_count=len(nodes), m_nodes=pointers(nodes, len(nodes))["data_"], m_flags=rng.choice((8, 10, 2, 9, 1)), m_alive=int(rng.random() < 0.9), m_seen=int(rng.random() < 0.9))
    return Object("DrawnItem", m_kind=0x20, m_part=rng.choice((0x400, 0x400, 0x400, 1)), m_holder=Object("EffectItemGiven", m_drawn=its, mA8=int(rng.random() < 0.2)))


def cover(rng, number, depth_write=0, part=0x2000, counts=(0, 1, 3)):
    parts = [rng.choice((0.0, 0.0, 0.001, 0.0011, -1.0, 1.0)) for _ in range(4)]
    material = Object("MaterialGiven", m_color=Object("ColorGiven", m_parts=parts), m_flags=rng.choice((1, 1, 2, 3, 0x10)), m_number=number, m_depth_write=depth_write)
    return Object("DrawnItem", m_kind=0x20, m_part=part, m_holder=Object("CoverGiven", m_material=material, m_count=rng.choice(counts)))


@differential(0x0058F59C, takes=["pointer", "pointer"], returns="void", sources=SOURCES, additions=[Calls(WORLD, at=0x0058F59C, before=no_other_items)],
              glue=STEPS + '#include "game/base/list.h"\n' + ORIGINAL_PASS + """
extern "C" void ours(PassGiven* p, const PassView* view) { draw_given(*p->m_drawer, *p->m_camera, *view, p->m_models.begin(), p->m_models.size(), &p->m_depth_first); }""")
def draw_world_0058F59C(rng):
    def case(items, depth_first=()):
        camera = Object("CameraView", m_ahead=vector(rng), m_matrices=Object("CameraMatrices", m_eye=vector(rng)))
        given = Object("PassGiven", m_models=pointers(items, 16), m_depth_first=pointers(depth_first, 12), m_drawer=Object("Drawer", m_camera=camera, m_material=None, m_drawn_flags=0xF, m_clear_color=7), m_camera=camera)
        return Case(given, Object("PassView", m_width=400, m_height=240), uses=[Global("g_draw_defaults", m_same_materials=7)])
    yield case([])
    yield case([item(model(rng, 1, 3, (1,)))])
    yield case([item(model(rng, 1, 3, (2,)))])
    yield case([item(model(rng, 1, 40))])
    yield case([item(model(rng, 1, 500))])
    for _ in range(60):
        yield case([item(model(rng, i, rng.randrange(8)), part=rng.choice((1, 1, 1, 0x8000, 0))) for i in range(rng.randrange(1, 10))])
    for _ in range(60):                                        # among small pictures, which are all as far away as the world's middle
        yield case([small_pictures(rng, 100 + i) if rng.random() < 0.5 else item(model(rng, i, rng.randrange(4), (2, 8, 1, 3))) for i in range(rng.randrange(1, 13))])
    for _ in range(80):                                        # and effects among them
        yield case([rng.choice((lambda: effect(rng, 200 + 10 * i), lambda: small_pictures(rng, 100 + i), lambda: item(model(rng, i, rng.randrange(4), (2, 8, 1, 3)))))()
                    for i in range(rng.randrange(1, 13))])
    for _ in range(60):                                        # and materials over models
        yield case([cover(rng, 300 + i) if rng.random() < 0.4 else rng.choice((lambda: effect(rng, 200 + 10 * i), lambda: item(model(rng, i, rng.randrange(4), (2, 8, 1, 3)))))()
                    for i in range(rng.randrange(1, 13))])
    for count in range(80):                                    # those that write depth, before all
        yield case([cover(rng, 300 + i) if rng.random() < 0.2 else item(model(rng, i, rng.randrange(4), (2, 8, 1, 3))) for i in range(rng.randrange(0, 9))],
                   [cover(rng, 400 + i, 1, rng.choice((0x2000, 0x2000, 0x2000, 0))) for i in range(count % 7 + 1)])


# --- and what stands in many places ---
POOL = PAGE + 0x8000 - 0x155CC4   # so that what is seen of the pool is on the test's page


def with_places(calls, case):
    no_other_items(calls, case)
    calls.write(0x76F358, POOL)
    calls.write(POOL + 0x155CC4, calls.reg("r2"))
    calls.write(POOL + 0x155D20, calls.reg("r3"))


def note_mesh(calls):
    drawer = calls.reg("r0")
    calls.note(f"mesh {calls.word(calls.reg('r1') + 0x38):08X} at {calls.word(calls.word(drawer + 0x8BB0) + 0xC):08X}")


def note_place(calls):
    calls.again = calls.word(calls.reg("r2") + 0xC)


def note_again(calls):
    """Its two draws are one line."""
    if calls.again is not None:
        calls.note(f"again at {calls.again:08X}, twice")
    calls.again = None


PLACES = {**{address: call for address, call in WORLD.items() if address != 0x58AC30}, 0x193AB8: says("fog 1"), 0x58B8DC: lambda calls: calls.note(f"material {calls.word(calls.reg('r1') + 0xA4)}"),
          0x58A9F8: note_mesh, 0x19395C: note_place, 0x54B044: note_again, 0x549F24: NOTHING, 0x54B43C: NOTHING, 0x54CBD8: NOTHING}


@differential(0x0058F59C, takes=["pointer", "pointer", "pointer", "u32"], returns="void", sources=SOURCES, additions=[Calls(PLACES, at=0x0058F59C, before=with_places)],
              glue=STEPS + '#include "game/base/list.h"\n' + ORIGINAL_PASS + """
extern "C" void ours(PassGiven* p, const PassView* view, const SeenGiven* const* seen, uint32_t count) {
    draw_given(*p->m_drawer, *p->m_camera, *view, p->m_models.begin(), p->m_models.size(), nullptr, seen, count);
}""")
def draw_repeated_0058F59C(rng):
    for count in (0, 1, 5, 40, 298, 299, 300, *[310] * 8, *(rng.randrange(60) for _ in range(30))):
        owners = [Object("OwnerGiven", m_drawn=model(rng, 20 + i, rng.randrange(1, 4))) for i in range(rng.randrange(1, 6))]
        which = sorted(rng.randrange(len(owners)) for _ in range(count))
        seen = [Object("SeenGiven", m_owner=owners[i], m_place=dict(rows=rows(rng)["rows"])) for i in which]
        camera = Object("CameraView", m_matrices=Object("CameraMatrices", m_eye=vector(rng)))
        drawer = Object("Drawer", m_camera=camera, m_material=None, m_drawn_flags=0xF, m_clear_color=7, m_fog=rng.getrandbits(1), m_sets_materials=int(rng.random() < 0.8),
                        m_shader=Object("ShaderNumber", m_number=1) if rng.random() < 0.8 else None, m_shift=dict(x=0.0, y=0.0, z=0.0), m_eye=-1)
        given = Object("PassGiven", m_depth_first=pointers([], 1), m_models=pointers([item(model(rng, i, rng.randrange(1, 6))) for i in range(rng.randrange(4))], 16), m_drawer=drawer, m_camera=camera)
        yield Case(given, Object("PassView", m_width=400, m_height=240), pointers(seen, 400)["data_"], count, uses=[Global("g_draw_defaults", m_same_materials=7)])


# --- its frame ---
DRAWER_GLUE = STEPS + """
#include <algorithm>
#include "game/graphics/world_drawer.h"
namespace msr::game {
void set_clear_color(Drawer& d, const float (&c)[3]) {
    const auto byte_of = [](float x) { return uint32_t(x * 255.0f); };
    d.m_clear_color = byte_of(c[0]) << 24 | byte_of(c[1]) << 16 | byte_of(c[2]) << 8 | 0xFF;
}
void choose_screen(uint32_t screen) { note("screen %u", screen); }
PictureEffects g_picture_effects;
bool PictureEffects::draw_bloom(Drawer& d, const Vector3& color, const Vector3& factor) { note("bloom %08X %08X, fog %d", shown(color.y), shown(factor.z), d.m_fog); return true; }
bool PictureEffects::draw_phase_drift(Drawer& d) { note("drift, fog %d", d.m_fog); return true; }
void FlatItemDrawer::draw(const PassLook&, const CameraView*, DrawnItem* const*, uint32_t) {}
void draw_world(Drawer& d, const CameraView& camera, const PassView& view, const List<DrawnLight*>& lights, const List<DrawnItem*>& depth_first, DrawnItem* const* items, uint32_t count) {
    note("world %u %u, fog %d, clear %08X, items %u, lights %u", view.m_width, view.m_height, d.m_fog, d.m_clear_color, count, lights.size());
    for (uint32_t i = 0; i < count; ++i) note("item %u %u", items[i]->m_kind, items[i]->m_part);
    for (const DrawnItem* const each : depth_first) note("first %u %u", each->m_kind, each->m_part);
}
}
extern "C" void ours(WorldItemDrawer* p, const CameraView* camera, DrawnItem* const* items, uint32_t count, float r, float g, float b, float depth, const PassView* view, uint32_t color,
                     uint32_t clears_depth) {
    DrawnItem* all[16];
    std::copy_n(items, count, all);
    for (uint32_t i = 0; i < count; ++i)
        if (items[i]->m_kind == kEffectItem && items[i]->m_part == 0x2000) all[i] = cover_of(*items[i], i);
    p->WorldItemDrawer::draw({{r, g, b}, depth, view, color != 0, clears_depth != 0}, camera, all, count);
    for (auto* const list : {&p->m_drawn, &p->m_depth_first})   // the case's again
        for (DrawnItem*& each : *list) each = items[std::find(all, all + count, each) - all];
}"""


def a_picture(calls):
    for to in ("r1", "r2"):
        calls.write(calls.reg(to), calls.word(calls.sent + 0x4C))   # any memory will do
    return 1


def note_world(calls):
    this, view = calls.reg("r0"), calls.reg("r1")
    drawer, at, count = calls.word(this + 0x4C), calls.word(this + 0x1C), calls.word(this + 0x20)
    calls.note(f"world {calls.word(view + 8)} {calls.word(view + 12)}, fog {calls.byte(drawer + 0xCEBE)}, clear {calls.word(drawer + 0xC):08X}, items {count}, lights {calls.word(this + 8)}")
    for i in range(count):
        first = calls.word(calls.word(at + i * 4))
        calls.note(f"item {first & 0xFFFF} {first >> 16}")
    for i in range(calls.word(this + 0x38)):
        first = calls.word(calls.word(calls.word(this + 0x34) + i * 4))
        calls.note(f"first {first & 0xFFFF} {first >> 16}")


def note_bloom(calls):
    this = calls.reg("r0")
    calls.note(f"bloom {calls.word(this + 0xAC0):08X} {calls.word(this + 0xAD0):08X}, fog {calls.byte(calls.word(this + 0x4C) + 0xCEBE)}")
    return 0


def note_drift(calls):
    calls.note(f"drift, fog {calls.byte(calls.word(calls.reg('r0') + 0x4C) + 0xCEBE)}")
    return 0


def no_other_effects(calls, case):
    no_other_items(calls, case)
    calls.sent = calls.reg("r0")
    calls.uc.mem_write(calls.word(calls.sent + 0x4C) + 0xCEB6, b"\0")   # else all is dark blue


FRAME = {0x549DA8: lambda calls: calls.note(f"screen {calls.reg('r0')}"), 0x549F04: NOTHING, 0x58D160: lambda calls: 1, 0x58A758: says("camera"), 0x1536BC: note_clear, 0x58F59C: note_world,
         0x58C5D0: a_picture, 0x58ABEC: NOTHING, 0x54A008: NOTHING, 0x58A65C: NOTHING, 0x58B0B4: NOTHING, 0x58D1B8: NOTHING, 0x58FEF8: note_bloom, 0x590140: note_drift}   # the picture between, and the effects


@differential(0x00590608, takes=["pointer", "pointer", "pointer", "u32", "f32", "f32", "f32", "f32", "pointer", "u32", "u32"], returns="void",
              sources=["tests/graphics/covers_given.cpp", "src/game/base/string_id.cpp", GRAPHICS + "world_drawer.cpp", GRAPHICS + "color_mixing.cpp", "src/game/base/list.cpp"], additions=[Calls(FRAME, at=0x00590608, before=no_other_effects), Heap()], glue=DRAWER_GLUE)
def world_drawer_draws_00590608(rng):
    unit = lambda: rng.choice((0.0, 0.5, 1.0, rng.random()))
    for i in range(80):
        count = 0 if i % 20 == 0 else rng.randrange(1, 9)
        things = [item(None, rng.choice((2, 2, 2, 0x20, 0x800, 0x800, 8, 0x10, 0x10, 0x80, 0x100)), rng.choice((1, 0, 0x8000))) for _ in range(max(count, 1))]
        things = [cover(rng, n, rng.getrandbits(1), rng.choice((0x2000, 0x2000, 0x400)), (0,)) if rng.random() < 0.3 else each for n, each in enumerate(things)]
        drawer = Object("Drawer", m_camera=None, m_picture_colors=[1.0, 0.0, 0.0, 0.0, rng.choice((1.0, 0.3)), 1.0, 0.0, 0.0, 0.0, 1.0], m_clear_stencil=5, m_fog=0)
        this = Object("WorldItemDrawer", m_drawn=pointers([], 12), m_depth_first=pointers([], 12), m_lights=pointers([], 12), m_drawer=drawer, m_camera=None, m_picture_view=dict(m_x=0, m_y=0, m_width=400, m_height=240, m_nearest=0.0, m_farthest=1.0),
                      m_fog_color=[unit() for _ in range(4)], m_fog_start=rng.random(), m_fog_end=rng.random(), m_fog_reach=rng.choice((1.0, 0.0, 0.1, 0.05, 10.0, 11.0, -2.0, rng.uniform(0, 12))),
                      m_screen=rng.choice((0, 1, 2)), m_draws_always=rng.getrandbits(1), m_fog=rng.getrandbits(1),
                      m_bloom_color=vector(rng), m_color_factor=vector(rng), m_effects_on=int(rng.random() < 0.7), m_bloom_on=int(rng.random() < 0.7), m_phase_drift_on=rng.getrandbits(1))
        camera = Object("CameraView", m_matrices=Object("CameraMatrices"))
        yield Case(this, camera, pointers(things, 12)["data_"], count, unit(), unit(), unit(), unit(), Object("PassView", m_width=320, m_height=240), rng.getrandbits(1), rng.getrandbits(1),
                   uses=[Global("g_drawer", value=drawer), Global("g_draw_defaults", m_off=int(rng.random() < 0.3))])
