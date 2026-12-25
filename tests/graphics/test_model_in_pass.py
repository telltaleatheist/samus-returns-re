"""A thing in a pass that shows a model (src/game/graphics/model_in_pass.cpp): where it and its sphere are, its step and its switches, against the
original's. scene_models.py gives it a model and moves that."""
import itertools

from engine.calls import PAGE, Calls
from graphics.layers import GLUE as LAYERS, SOURCES, flat
from harness.differential import Case, Object, differential
from harness.floats import draw
from harness.names import Names

DRAWER = PAGE + 0x4000
GLUE = LAYERS + """
#include "../tests/graphics/placed_model.h"
void tell(const char* what) { note("%s", what); }
"""
CALLED = {0x1D3B78: lambda calls: calls.note("settled"), 0x1E924C: (None, "")}   # and a point in it


def begins(calls, case):
    """Without an animation, and with the drawer's flags off."""
    calls.write(0x76F348, DRAWER)
    calls.write(DRAWER + 0xCEB8, 0)
    item = calls.there(case.given["item"])
    calls.write(item + 0xAC, 0)
    calls.write(item + 0x2B4, 0)
    calls.uc.mem_write(item + 0x2C1, b"\0")


def tested(address, call, takes=(), parameters=""):
    return differential(address, takes=["pointer", *takes], returns="void", additions=[Calls(CALLED, at=address, before=begins), Names()],
                        sources=[*SOURCES, "src/game/graphics/model_in_pass.cpp", "src/game/math/interpolate.cpp", "tests/graphics/model_in_pass_stand_ins.cpp"],
                        glue=f'{GLUE}extern "C" void ours(ModelInPass* p{parameters}) {{ msr::OursInstead instead(*p->m_item); {call}; }}')


def vector(rng, size=500):
    return {axis: rng.uniform(-size, size) for axis in "xyz"}


def matrix(place, scale=(1.0, 1.0, 1.0)):
    return dict(rows=[scale[0], 0.0, 0.0, place["x"], 0.0, scale[1], 0.0, place["y"], 0.0, 0.0, scale[2], place["z"], 0.0, 0.0, 0.0, 1.0])


def standing(place, angles=(0.0, 0.0, 0.0), scale=(1.0, 1.0, 1.0), known=7):
    return dict(m_matrix=matrix(place, scale), m_angles=dict(zip("xyz", angles)), m_scale=dict(zip("xyz", scale)), m_known=known)


def sphere(center, radius):
    return dict(m_radius=radius, m_center=center, m14=[0.0, radius, 0.0, radius], m_whole_radius=int(radius * 10000), m_whole_center=[int(center[a] * 10) for a in "xyz"], m_has_none=int(radius == 0), m_hid_by=3)


def model(rng):
    return Object("PlacedModel", m_place=matrix(vector(rng)))


def in_pass(rng, there=None, place=None, item=None, **members):
    """A thing and its item, which begin at the same place."""
    place = place or standing(vector(rng))
    center = dict(zip("xyz", place["m_matrix"]["rows"][3:12:4]))
    made = Object("DrawnModel", **{**dict(m_kind=2, m_part=1, m_drawn=there, m_file=None, m_motion=None, m_settled=rng.randrange(2), m_holds_still=0, m_change_count=0, m_in_pool=0, m_with_scene=rng.randrange(2), m_shown=1, m_place=place, m_bounds=sphere(center, 25.0)), **(item or {})})
    given = dict(m_item=made, m_layer=None, m_place=place, m_bounds=sphere(center, 40.0), m_moved=0, m_on=1, m_steps=1, m_shown=1, m_seen=1, m_can_be_unseen=1, m_unseen=0)
    return Object("ModelInPass", **{**given, **members}), made


# --- where it stands ---
def others(rng):
    """Places, turns and scales to begin with, as they are and with a matrix that isn't made yet."""
    for i in range(24):
        yield standing(vector(rng), (0.0, 0.0, 0.0), (1.0, 1.0, 1.0))
        yield standing(vector(rng), [rng.uniform(-3, 3) for _ in range(3)], [rng.uniform(0.2, 4) for _ in range(3)], known=3)


def near(rng, by):
    return [n + rng.choice((0.0, 0.0005, -0.0005, 0.002, rng.uniform(-3, 3))) for n in by]


def moving(rng, old):
    for place in others(rng):
        there = model(rng)
        thing, item = in_pass(rng, there, place)
        given = near(rng, old(place))
        yield Case(thing, Object("Vector3", **dict(zip("xyz", given))), model=there, item=item)


@tested(0x001B67C0, "p->set_place(*to)", ["pointer"], ", const msr::Vector3* to")
def model_is_placed_001B67C0(rng):
    yield from moving(rng, lambda place: place["m_matrix"]["rows"][3:12:4])


@tested(0x001B6690, "p->set_angles(*to)", ["pointer"], ", const msr::Vector3* to")
def model_is_turned_001B6690(rng):
    yield from moving(rng, lambda place: place["m_angles"].values())


@tested(0x0057E4C4, "p->set_scale(*to)", ["pointer"], ", const msr::Vector3* to")
def model_is_scaled_0057E4C4(rng):
    yield from moving(rng, lambda place: place["m_scale"].values())


@tested(0x0057E3D8, "p->step(0.03f)")
def model_steps_0057E3D8(rng):
    for i, (place, was) in enumerate(zip(others(rng), others(rng))):
        there = model(rng)
        thing, item = in_pass(rng, there, place, item=dict(m_place=was if i % 4 else place, m_shown=int(i % 6 != 0)), m_moved=int(i % 5 != 0), m_on=int(i % 7 != 0))
        yield Case(thing, model=there, item=item)


# --- its switches ---
def switched(rng):
    for with_layer, on, steps, shown, other, to in itertools.product((0, 1), repeat=6):
        thing, item = in_pass(rng, m_on=on, m_steps=steps, m_shown=shown, m_can_be_unseen=other, m_seen=other, m_index=-1, m_shown_index=-1, m_step_index=-1, m_order=0)
        if with_layer:
            layer = Object("SceneLayer", m_camera=None, m_pass=None)
            layer.rows[0]["m_objects"] = flat([thing], layer)
        yield Case(thing, to, item=item)


for address, name, call in ((0x00154F18, "model_is_on", "set_on"), (0x00154F9C, "model_is_shown", "set_shown"), (0x0057E388, "model_may_step", "set_steps"),
                            (0x0057E228, "model_is_seen", "make_ready"), (0x001B6664, "model_can_be_unseen", "set_can_be_unseen")):
    def cases(rng):
        yield from switched(rng)
    cases.__name__ = f"{name}_{address:08X}"
    globals()[cases.__name__] = tested(address, f"p->ModelInPass::{call}(to)", ["u32"], ", bool to")(cases)


@tested(0x001D6284, "p->set_sphere(*given)", ["pointer"], ", const Bounds* given")
def model_takes_a_sphere_001D6284(rng):
    for radius in (0.0, -0.0, 1.5, 300.25, -1.0, 1e-6):
        thing, item = in_pass(rng)
        yield Case(thing, Object("Bounds", **sphere(vector(rng), radius)), item=item)


@differential(0x001D6368, takes=["pointer", "pointer"], returns="void", sources=["src/game/graphics/bounds.cpp"],
              glue='#include "game/graphics/bounds.h"\nextern "C" void ours(msr::game::PointBox* p, const msr::Vector3* point) { p->take(*point); }')
def box_takes_001D6368(rng):
    for i in range(60):
        ends = [(1.0, -1.0) if i % 4 == 0 else sorted((rng.uniform(-9, 9), rng.uniform(-9, 9))) for _ in "xyz"]
        point = [draw(rng) if i % 3 == 0 else rng.uniform(-12, 12) for _ in "xyz"]
        yield Case(Object("PointBox", **{axis: dict(least=low, most=high) for axis, (low, high) in zip("xyz", ends)}), Object("Vector3", **dict(zip("xyz", point))))
