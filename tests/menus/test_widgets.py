"""The widget and the container against the original's: values, the tree, the order of what they ask the manager."""
import binascii
import zlib

from engine.calls import PAGE
from harness.differential import Block, Case, Name, Object
from menus.widgets import DELETE_AT_ONCE, container, named, pair, tested, tree, widget

CONTAINER = "CDisplayObjectContainer"
RELEASE = 0x30490C
TIMES = 60


def widgets(address, call, *arguments, kind=None, times=TIMES, members=None, name="", of=("Root", "Box", "One"), **more):
    """A test on widgets of a random tree: each argument is a function that draws one."""
    def cases(rng):
        for i in range(times):
            all_ = tree(rng)
            chosen = all_[rng.choice(of)]
            if members:
                chosen.rows[0].update(members(rng))
            yield Case(chosen, *(draw(rng) for draw in arguments), uses=[all_["Root"]], answers={"holds_point": [rng.randrange(2)]})
    cases.__name__ = f"widget_{name or call.split('(')[0].split('>')[-1].split(':')[-1]}_{address:08X}"
    takes = ["pointer"] + [("f32" if d is seconds else "u32" if d in (yes, number) else "pointer") for d in arguments]
    return tested(address, call, takes=takes, **more)(cases)


def yes(rng):
    return rng.randrange(2)


def number(rng):
    return rng.choice([0, 1, 2, 3, -1])


def seconds(rng):
    return rng.uniform(0, 0.1)


def numbers(rng):
    return pair(*(rng.choice([0.0, 0.5, 1.0, rng.uniform(-1, 2)]) for _ in range(2)))


# --- made and started ---
def new(address, kind):
    def cases(rng):
        yield Case(Object(kind))
    cases.__name__ = f"widget_new_{kind}_{address:08X}"
    tested(address, f"return new (w) {kind};", returns="pointer")(cases)


new(0x001AFE48, "CDisplayObject")
widgets(0x004A6DE0, "w->start();", of=("Leaf", "One"))


def unlink(calls):
    """0x18C774: what it does at once, up to where the widget is deleted."""
    calls.note(f"delete_widget {named(calls)}")
    at = calls.reg("r1")
    calls.set("r0", calls.word(at + 0xC8))
    calls.set("pc", 0x18E118)
    return calls.RUN


AT_ONCE = dict(calls={0x18C774: unlink}, delete=DELETE_AT_ONCE)
widgets(0x004F07EC, "w->start();", of=("Root", "Box", "Empty"), name="start_container", **AT_ONCE)
widgets(0x004F0220, "w->on_take_apart();", of=("Root", "Box", "Empty"), **AT_ONCE)
widgets(0x004F0814, "c->delete_children();", of=("Root", "Box", "Empty"), **AT_ONCE)
widgets(0x004F044C, "c->on_start();", of=("Root", "Box", "Empty"), **AT_ONCE)

# --- effects, the step, the end ---
VTABLE, END, STEP = PAGE + 0x800, PAGE + 0x10, PAGE + 0x20


def effect_vtable(calls, _case):
    calls.write(VTABLE, END, END, END, STEP)


def effect_ends(calls):
    calls.note(f"effect ends {calls.word(calls.reg('r0') + 4)}")
    calls.set("pc", RELEASE)
    return calls.RUN


def effect_steps(calls):
    calls.note(f"effect steps {calls.word(calls.reg('r0') + 4)} {calls.reg('s0'):08X}")


EFFECTS = dict(calls={END: effect_ends, STEP: effect_steps}, before=effect_vtable)


def effects(rng):
    n = rng.randrange(4)
    return dict(m_effect_count=n, m_effects=[Object("TestEffect", m_number=i) if i < n else None for i in range(3)])


widgets(0x004A8408, "w->step(a);", seconds, members=effects, of=("Leaf", "One", "Two", "Box", "Root"), times=150, **EFFECTS)
widgets(0x0014FFCC, "w->take_apart();", members=effects, times=100, **{**EFFECTS, "delete": DELETE_AT_ONCE,
        "calls": {**EFFECTS["calls"], 0x18C774: unlink}})


def ended(address, kind):
    def cases(rng):
        for i in range(8):
            children = [widget(rng, n) for n in ("One", "Two")[:i % 3]]
            yield Case(container(rng, "Box", children, link_=None) if kind == CONTAINER else widget(rng, "One", link_=None))
    cases.__name__ = f"widget_end_{kind}_{address:08X}"
    tested(address, "delete w;")(cases)


ended(0x004A8A6C, "CDisplayObject")
ended(0x004F11B0, CONTAINER)

# --- the virtual functions, on one and down the tree ---
for one, down, call, draws in (
        (0x004A83E4, 0x004F1010, "w->redraw();", ()), (0x004A60BC, 0x004F0100, "w->order_is_known();", ()),
        (0x004A8040, 0x004F0D2C, "w->set_order(int32_t(a), b);", (number, yes)), (0x004A6D18, 0x004F0234, "w->stage_changed();", ()),
        (None, 0x004F0E9C, "w->v3C(nullptr);", ())):
    name = call.split("(")[0][3:]
    if one:
        widgets(one, call, *draws, of=("Leaf", "One"), name=name)
    widgets(down, call, *draws, of=("Root", "Box", "Empty"), name=f"{name}_container")
widgets(0x004A8064, "w->redrawn();")


def ordered(address, of, name):
    widgets(address, "w->take_place_in_order(*static_cast<int32_t*>(const_cast<void*>(a)));",
            lambda rng: Block(rng.randrange(100).to_bytes(4, "little")), of=of, name=name)


ordered(0x004A8210, ("Leaf", "One"), "take_place_in_order")
ordered(0x004F0E5C, ("Root", "Box", "Empty"), "take_place_in_order_container")


def event(rng):
    return Object("WidgetEvent", m_kind=0, m_phase=rng.choice([1, 2, 2, 2, 4]))


for one, down, call in ((0x004A89E0, 0x004F1150, "on_entered"), (0x004A5580, 0x004F0098, "on_left")):
    asks = f"w->{call}(*static_cast<const WidgetEvent*>(a));"
    widgets(one, asks, event, of=("Leaf", "One"), name=call)
    widgets(down, asks, event, of=("Root", "Box", "Empty"), name=f"{call}_container")

# --- its values ---
widgets(0x001AF714, "w->set_enabled(a);", yes, times=200)
widgets(0x001AF868, "w->set_visible(a);", yes)
widgets(0x001AF8C8, "w->set_autosize(a);", yes)
widgets(0x001AF9FC, "w->set_focusable(a);", yes, times=120)
for address, call in ((0x004A609C, "set_stage"), (0x004A6070, "set_focus_number")):
    widgets(address, f"w->{call}(int32_t(a));", number)
VECTOR = "*static_cast<const Vector2*>(a)"


def same_or_not(member):
    """A pair that is often what the widget has already."""
    def cases(rng):
        for _ in range(100):
            all_ = tree(rng)
            chosen = all_[rng.choice(("Root", "Box", "One"))]
            own = chosen.rows[0]["m_own"]
            now = list(own[member])
            if rng.random() < 0.6:
                now[rng.randrange(2)] += rng.choice([0.25, 1e-7])
            more = (rng.choice([own["m_across"], 1]), rng.choice([own["m_down"], 2])) if member == "m_position" else ()
            yield Case(chosen, pair(*now), *more, uses=[all_["Root"]])
    return cases


for address, call, member in ((0x001AF928, "set_position", "m_position"), (0x001AFBE4, "set_size", "m_size"), (0x001AFC74, "set_scale", "m_scale")):
    cases = same_or_not(member)
    cases.__name__ = f"widget_{call}_{address:08X}"
    place = member == "m_position"
    tested(address, f"w->{call}({VECTOR}{', Edge(b), Edge(d)' if place else ''});", takes=("pointer", "pointer", *["u32"] * 2 * place))(cases)


@tested(0x001CA2E8, "w->set_color(*static_cast<const Color*>(a));", takes=("pointer", "pointer"))
def widget_set_color_001CA2E8(rng):
    for i in range(100):
        all_ = tree(rng)
        color = list(all_["One"].rows[0]["m_own"]["m_color"])
        if i % 5:
            color[i % 4] += rng.choice([0.0009, -0.0009, 0.0011, -0.0011, 0.5])
        yield Case(all_["One"], Object("Color", r=color[0], g=color[1], b=color[2], a=color[3]), uses=[all_["Root"]])


widgets(0x001E3734, "w->changed(a);", number)
widgets(0x0018CDE0, "return &w->on_stage();", returns="pointer", times=200)
widgets(0x0018CE00, f"return w->inside({VECTOR});", numbers, returns="f32x2")
widgets(0x004A7FE4, f"return w->size_inside({VECTOR});", numbers, returns="f32x2")
widgets(0x004A8074, f"return w->size_inside_parent({VECTOR});", numbers, returns="f32x2")


# --- what lies under a touch ---
def on_top(rng, shaped):
    """A tree whose widgets mostly lie around the touch."""
    all_ = tree(rng)
    for w in all_.values():
        w.rows[0]["m_own"].update(m_position=[rng.uniform(-0.1, 0.3), rng.uniform(-0.1, 0.3)], m_size=[rng.uniform(0.3, 1), rng.uniform(0.3, 1)],
                                  m_scale=[1.0, rng.choice([1.0, 1.5])], m_stage=rng.choice([1, 0x7FFFFFFF]), m_enabled=rng.random() < 0.9,
                                  m_angle=rng.choice([0.0, 0.3]))
        w.rows[0].update(m_out_of_date=1, m_changes=0xFFFFFFFF)
        if shaped and rng.random() < 0.5:
            w.rows[0]["m_touch_shape"] = SHAPE
    all_["Root"].rows[0]["m_own"]["m_stage"] = 1
    return all_


SHAPE = Object("TouchShape", m_any=0)


def touched(address, call, of, name, takes, returns, arguments):
    def cases(rng):
        for i in range(200):
            all_ = on_top(rng, i % 3 == 0)
            answers = {"holds_point": [rng.randrange(2) for _ in range(8)]}
            yield Case(all_[rng.choice(of)], *arguments(rng), uses=[all_["Root"]], answers=answers)
    cases.__name__ = f"widget_{name}_{address:08X}"
    tested(address, call, takes=takes, returns=returns)(cases)


def around(rng):
    return pair(rng.uniform(0, 1.2), rng.uniform(0, 1.2))


touched(0x004A637C, f"return w->holds({VECTOR});", ("Leaf", "One", "Box"), "holds", ("pointer", "pointer"), "bool", lambda rng: [around(rng)])
WIDGET_AT = "return w->widget_at(int32_t(a), *static_cast<const Vector2*>(b), d, e, f);"
for address, of, name in ((0x004A8194, ("Leaf", "One"), "widget_at"), (0x004F0D7C, ("Root", "Box", "Empty"), "widget_at_container")):
    touched(address, WIDGET_AT, of, name, ("pointer", "u32", "pointer", "u32", "u32", "u32"), "pointer",
            lambda rng: [rng.choice([1, 1, 1, 2]), around(rng), rng.randrange(2), rng.randrange(2), 0])


# --- the tree ---
@tested(0x001AFD04, "w->set_parent(static_cast<CDisplayObjectContainer*>(const_cast<void*>(a)));", takes=("pointer", "pointer"))
def widget_set_parent_001AFD04(rng):
    for _ in range(200):
        all_ = tree(rng)
        lone = widget(rng, "Lone")
        yield Case(rng.choice([all_["One"], all_["Two"], all_["Leaf"], all_["Box"], lone]),
                   rng.choice([all_["Root"], all_["Empty"], None]), uses=[all_["Root"], lone])


def added(address, call, name, before=False):
    def cases(rng):
        for _ in range(120):
            all_ = tree(rng)
            to = all_[rng.choice(("Root", "Box", "Empty"))]
            child = rng.choice([widget(rng, rng.choice(["Lone", "Two", "Leaf", ""])), all_["One"], all_["Leaf"]])
            if rng.random() < 0.2:
                all_["Two"].rows[0]["m_name"] = all_["Leaf"].rows[0]["m_name"] = ""
            place = [rng.choice([*to.nodes, *to.nodes, *all_["Root"].nodes, None])] if before else []
            # the original is given where the place is kept
            yield Case(to, child, *([Object("PlaceInList", m_node=place[0])] if before else []), uses=[all_["Root"]])
    cases.__name__ = f"container_{name}_{address:08X}"
    argument = "*static_cast<CDisplayObject*>(const_cast<void*>(a))"
    tested(address, f"return c->{call}({argument}{', static_cast<const PlaceInList*>(b)->m_node' if before else ''});",
           takes=("pointer", "pointer", *["pointer"] * before), returns="bool")(cases)


added(0x001B11F4, "add", "add")
added(0x0018E1D0, "add_first", "add_first")
added(0x004F02A0, "add_before", "add_before", True)


@tested(0x0018E118, "c->remove(*static_cast<CDisplayObject*>(const_cast<void*>(a)));", takes=("pointer", "pointer"))
def container_remove_0018E118(rng):
    for i in range(60):
        children = [widget(rng, n) for n in ("One", "Two", "Three", "Four")[:i % 5]]
        lone = widget(rng, "Lone")
        yield Case(container(rng, "Box", children), rng.choice([*children, *children, lone]), uses=[lone])


NAMES = ["One", "Two", "Leaf", "Box", "", "Nobody"]


@tested(0x004F1108, "return c->child(*static_cast<const StringId*>(a));", takes=("pointer", "pointer"), returns="pointer")
def container_child_004F1108(rng):
    for _ in range(60):
        all_ = tree(rng)
        yield Case(all_[rng.choice(("Root", "Box", "Empty"))], Name(rng.choice(NAMES)), uses=[all_["Root"]])


@tested(0x004F10C8, "return c->child(a);", takes=("pointer", "u32"), returns="pointer")
def container_child_by_hash_004F10C8(rng):
    for _ in range(60):
        all_ = tree(rng)
        yield Case(all_[rng.choice(("Root", "Box", "Empty"))], binascii.crc32(rng.choice(NAMES).encode()) ^ 0xFFFFFFFF, uses=[all_["Root"]])


def text(value):
    data = value.encode()
    return Object("String", text_=Block(data + b"\0"), length_=len(data), hash_=zlib.crc32(data) ^ 0xFFFFFFFF)


@tested(0x004F0458, "return c->find(*static_cast<const String*>(a));", takes=("pointer", "pointer"), returns="pointer")
def container_find_004F0458(rng):
    for path in ("Leaf", "Box", "Box.One", "Box.Two", "Box.Two.", "Box..Two", ".", ".Two", "Box.One.Two", "Box.Leaf", "Empty.One", "One", "",
                 "Leaf.One", "Nobody.One", "box.One", "Box.", "Box.On", "Boxes.One"):
        yield Case(tree(rng)["Root"], text(path))
    all_ = tree(rng)
    all_["Leaf"].rows[0]["m_name"] = ""
    yield Case(all_["Root"], text("."))
    yield Case(all_["Root"], text(".One"))


def deleted_but(name, **more):
    def cases(rng):
        for beginning in ("One", "O", "", "Two", "T", "Nobody", "Onehundred"):
            for names in (("One", "Two"), ("Only", "Two", "One"), ("Two", "One", "Only"), ("", "Tone", "Three", "Two"), ()):
                yield Case(container(rng, "Box", [widget(rng, n) for n in names]), text(beginning))
    cases.__name__ = f"container_delete_children_but_{name}_004F0EDC"
    tested(0x004F0EDC, "c->delete_children_but(*static_cast<const String*>(a));", takes=("pointer", "pointer"), **more)(cases)


deleted_but("at_once", **AT_ONCE)
deleted_but("put_off")
