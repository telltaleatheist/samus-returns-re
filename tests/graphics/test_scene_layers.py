"""What a layer holds, and how a pass gets and loses one, against the original's."""
import itertools

from graphics.layers import HELD_MARKS, camera, drawn, layer_with, objects_of, scene_pass, tested, thing
from harness.differential import Block, Case, Global, Object, Pointers


def switches():
    return [dict(m_on=on, m_shown=seen, m_steps=steps) for on, seen, steps in itertools.product((0, 1), repeat=3)]


@tested(0x00583300, "return p->add(*object)", ["pointer", "pointer"], ", TestObject* object", returns="bool")
def flat_objects_add_00583300(rng):
    for how in switches():
        yield Case(objects_of([thing(1), thing(2, m_steps=0)]), thing(3, **how))


@tested(0x00583384, "return p->remove(*object)", ["pointer", "pointer"], ", TestObject* object", returns="bool")
def flat_objects_remove_00583384(rng):
    for which in range(4):
        things = [thing(i, **switches()[7 - i]) for i in range(4)]
        yield Case(objects_of(things), things[which])
    yield Case(objects_of([thing(1)]), thing(2))
    yield Case(objects_of([thing(1)]), thing(2, m_index=0, m_layer=layer_with([])))


for address, name in ((0x00583144, "show"), (0x005831D0, "hide"), (0x0058310C, "start_steps"), (0x00583184, "stop_steps")):
    def cases(rng):
        for which in range(3):
            things = [thing(i) for i in range(3)]
            yield Case(objects_of(things), things[which])
        yield Case(objects_of([thing(1)]), thing(2))
    cases.__name__ = f"flat_objects_{name}_{address:08X}"
    tested(address, f"p->{name}(*object)", ["pointer", "pointer"], ", TestObject* object")(cases)


@tested(0x0058325C, "p->step(delta)", ["pointer", "f32"], ", float delta")
def flat_objects_step_0058325C(rng):
    for changed, count in itertools.product((0, 1), (0, 1, 3, 12)):
        yield Case(objects_of([thing(i, m_order=rng.randrange(-3, 4), m_steps=i % 3 != 1) for i in range(count)], changed), 0.5)


@tested(0x00583234, "return p->all(count)", ["pointer", "pointer"], ", uint32_t* count", returns="pointer")
def flat_objects_all_00583234(rng):
    yield Case(objects_of([thing(1), thing(2, m_shown=0), thing(3)]), Block(bytes(4)))


@tested(0x00583734, "put_in_order(p, last, objects)", ["u32", "u32", "pointer"], ", int32_t last, PassObject** objects", type="int32_t")
def put_in_order_00583734(rng):
    for count, orders in itertools.product((1, 2, 5, 6, 7, 20, 60), (1, 1000)):   # five and fewer apart go another way
        yield Case(0, count - 1, Pointers([thing(i, m_order=rng.randrange(-orders, orders)) for i in range(count)]))
    yield Case(2, 9, Pointers([thing(i, m_order=i) for i in range(12)]))


# The world's, which has no order.
def of_world(things):
    return layer_with(things, kind="WorldObjects").rows[0]["m_objects"]


for address, name in ((0x00583618, "add"), (0x0058369C, "remove"), (0x005834A4, "show"), (0x00583528, "hide"), (0x0058346C, "start_steps"), (0x005834DC, "stop_steps")):
    def cases(rng, name=name):
        for how, which in itertools.product(switches(), range(3)):
            things = [thing(i) for i in range(2)] + [thing(2, **how)]
            yield Case(of_world(things[:2]), things[2]) if name == "add" else Case(of_world(things), things[which])
        if name != "add":
            yield Case(of_world([thing(1)]), thing(2))
    cases.__name__ = f"world_objects_{name}_{address:08X}"
    gives = dict(returns="bool") if name in ("add", "remove") else {}
    tested(address, f"{'return ' if gives else ''}p->{name}(*object)", ["pointer", "pointer"], ", TestObject* object", type="WorldObjects", **gives)(cases)


@tested(0x005835A0, "p->step(delta)", ["pointer", "f32"], ", float delta", type="WorldObjects")
def world_objects_step_005835A0(rng):
    for count in (0, 1, 3, 12):
        yield Case(of_world([thing(i, m_steps=i % 3 != 1) for i in range(count)]), 0.5)


@tested(0x00583578, "return p->all(count)", ["pointer", "pointer"], ", uint32_t* count", type="WorldObjects", returns="pointer")
def world_objects_all_00583578(rng):
    yield Case(of_world([thing(1), thing(2, m_shown=0), thing(3)]), Block(bytes(4)))


# --- a thing and its layer ---
@tested(0x0057F2B0, "p->set_order(order)", ["pointer", "u32"], ", int32_t order", type="TestObject")
def pass_object_order_0057F2B0(rng):
    for order in (5, -2):
        yield Case(thing(9, m_order=5), order & 0xFFFFFFFF)
        things = [thing(9, m_order=5)]
        layer_with(things)
        yield Case(things[0], order & 0xFFFFFFFF)


@tested(0x0057E948, "p->PassObject::enter(*layer)", ["pointer", "pointer"], ", SceneLayer* layer", type="TestObject")
def pass_object_enters_0057E948(rng):
    for how in switches():
        yield Case(thing(9, **how), layer_with([thing(1)]))


@tested(0x00154FF0, "p->PassObject::set_on(on)", ["pointer", "u32"], ", bool on", type="TestObject")
def pass_object_set_on_00154FF0(rng):
    for on, how in itertools.product((0, 1), switches()):
        it = thing(9, **how)
        layer_with([thing(1), it])
        yield Case(it, on)
    yield Case(thing(9), 0)


@tested(0x00198FF8, "return p->add(object)", ["pointer", "pointer"], ", TestObject* object", type="SceneLayer", returns="bool")
def layer_add_00198FF8(rng):
    yield Case(layer_with([thing(1)]), thing(2))
    yield Case(layer_with([thing(1)]), None)


@tested(0x00199050, "return p->remove(object)", ["pointer", "pointer"], ", TestObject* object", type="SceneLayer", returns="bool")
def layer_remove_00199050(rng):
    things = [thing(1), thing(2)]
    yield Case(layer_with(things), things[0])
    yield Case(layer_with([thing(1)]), None)


# --- a pass and its layer ---
@tested(0x00173764, "p->set_camera(camera)", ["pointer", "pointer"], ", SceneCamera* camera", type="ScenePass")
def pass_set_camera_00173764(rng):
    for there, on in itertools.product((0, 1), (0, 1)):
        yield Case(scene_pass(layer_with([thing(1)]) if there else None), camera(m_on=on))
        yield Case(scene_pass(layer_with([], m_camera=camera()) if there else None, m_camera=camera()), None)


@tested(0x0019592C, "p->set_layer(layer)", ["pointer", "pointer"], ", SceneLayer* layer", type="ScenePass")
def pass_set_layer_0019592C(rng):
    def case(old, new, first, second):
        kept = [thing(1), thing(2, m_on=0)]
        extra = [thing(5) if first else None, thing(6) if second else None]
        layer = layer_with([thing(7), *kept, *(e for e in extra if e)], m_camera=camera()) if old else None
        return Case(scene_pass(layer, kept, m_first_object=extra[0], m_second_object=extra[1], m_camera=camera()), layer_with([thing(8)]) if new else None)
    for old, new in itertools.product((0, 1), (0, 1)):
        yield case(old, new, old, new)
    yield case(1, 1, 1, 1)
    same = layer_with([thing(1)])
    yield Case(scene_pass(same), same)


@tested(0x00173608, "p->m_layer->m_groups = nullptr; p->delete_layer(); *layer = p->m_layer", ["pointer", "pointer"], ", SceneLayer** layer", type="ScenePass")
def pass_delete_layer_00173608(rng):
    """As the original is called: the layer has given the pass's things back."""
    for count in (0, 3):
        layer = layer_with([thing(i, m_on=i % 2) for i in range(count)], m_first_items=0, m_second_items=0)
        yield Case(scene_pass(layer), Pointers([layer]), layers=[layer])


@tested(0x001D4F3C, 'p->leave_out(out); note("large items %d", g_large_items->m_on)', ["pointer", "u32"], ", uint32_t out", type="SceneLayer")
def layer_leave_out_001D4F3C(rng):
    for kind, out, count in itertools.product(("FlatObjects", "WorldObjects"), (0, 1), (0, 1, 4)):
        yield Case(layer_with([thing(i, m_shown=i % 2, m_left_out=i // 2) for i in range(count)], kind=kind), out, pool=True)


@tested(0x001D4380, 'p->leave_out(out); if (p->m_layer) note("large items %d", g_large_items->m_on)', ["pointer", "u32"], ", uint32_t out", type="ScenePass")
def pass_leave_out_001D4380(rng):
    for out, has_layer, has_first in itertools.product((0, 1), repeat=3):
        things = [thing(i) for i in range(3)]
        yield Case(scene_pass(layer_with(things, kind="WorldObjects") if has_layer else None, m_first_object=things[1] if has_first else None), out, pool=True)


# --- by the pass's number ---
def of_drawing(address, call, takes=(), parameters="", **more):
    return tested(address, call, ["pointer", *takes], parameters, type="FrameDrawing", **more)


@of_drawing(0x00175A28, "for (ScenePass* each : p->m_scene->m_passes) if (each->m_layer) each->m_layer->m_groups = nullptr; empty_pass(pass)", ["u32"], ", int32_t pass")
def empty_pass_00175A28(rng):
    for number in (0, 1, 2):
        kept = thing(1)
        layer = layer_with([kept, thing(2)], m_first_items=0, m_second_items=0)
        yield drawn([scene_pass(), scene_pass(layer, [kept])], number, layers=[layer])


@of_drawing(0x00175B10, "fill_pass(pass)", ["u32", "u32", "u32", "u32", "u32"], ", uint32_t, uint32_t, uint32_t, int32_t pass, uint32_t", unkept=4)
def fill_pass_00175B10(rng):
    yield drawn([scene_pass(), scene_pass(None, [thing(1), thing(2, m_shown=0)], m_camera=camera())], 0, 0, 0, 1, 1)


def held(id, marks=HELD_MARKS, **members):
    made = Object("TestHeld", m_marks=marks)
    made.rows[0]["m_self"] = made
    made.rows[0]["m_object"] = dict(thing(id, **members).rows[0])
    return made


@of_drawing(0x0019B1B4, "return put_in_pass(object->m_marks, object->m_object, pass)", ["pointer", "u32"], ", TestHeld* object, int32_t pass", returns="bool")
def put_in_pass_0019B1B4(rng):
    for marks, number in ((HELD_MARKS | 0xF000, 1), (HELD_MARKS | 0xF000, 0), (HELD_MARKS | 0x1000, 1), (HELD_MARKS & ~1 | 0xF000, 1), (HELD_MARKS | 0xF000, 2)):
        yield drawn([scene_pass(), scene_pass(layer_with([thing(1)]))], held(5, marks), number)


@of_drawing(0x0019B120, "delete_held(object, pass)", ["pointer", "u32"], ", TestHeld* object, int32_t pass")
def delete_held_0019B120(rng):
    for marks, number in ((HELD_MARKS | 0x1000, 1), (HELD_MARKS | 0xF000, 1), (HELD_MARKS & ~1 | 0x1000, 1), (HELD_MARKS | 0x1000, 7)):
        yield drawn([scene_pass(), scene_pass(layer_with([thing(1)]), [thing(2)])], held(5, marks), number)
    yield drawn([scene_pass()], None, 0)


def held_camera():
    return Object("CameraObject", m_marks=0x03091001, m_object=dict(camera().rows[0]))


@of_drawing(0x0015548C, "show_through(object, pass)", ["pointer", "u32"], ", CameraObject* object, int32_t pass")
def show_through_0015548C(rng):
    for object, number in itertools.product((0, 1), (0, 1, 2)):
        yield drawn([scene_pass(), scene_pass(layer_with([]), m_camera=camera())], held_camera() if object else None, number)


@of_drawing(0x00158FFC, "return sees_through(object, pass)", ["pointer", "u32"], ", CameraObject* object, int32_t pass", returns="bool")
def sees_through_00158FFC(rng):
    it = held_camera()
    passes = [scene_pass(m_camera=camera()), scene_pass(m_camera=(it, "m_object"))]
    for object, number in itertools.product((it, None), (0, 1, 2)):
        yield drawn(passes, object, number)


@tested(0x00150770, "make_camera(*p)", type="MenuStage", unkept=2)
def make_camera_00150770(rng):
    """In place of none, and of one that isn't the stage's own."""
    for old, number in itertools.product((0, 1), (0, 1, 2)):
        made = drawn([scene_pass(), scene_pass(layer_with([thing(1)]))])
        stage = Object("MenuStage", m_camera=held_camera() if old else None, m_number=number, m_owns_camera=0, m_name="Down")
        yield Case(stage, uses=[*made.uses, Global("g_drawer", value=Object("Drawer", m_slanted_view=1.0))], manager=made.arguments[0])
