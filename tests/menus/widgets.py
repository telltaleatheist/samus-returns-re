"""What the tests of the widgets share: trees of made-up widgets, and what stands for the functions that aren't ported
(src/game/menus/menu_calls.h), which note what they were asked on both sides."""
import zlib

from engine.calls import Calls
from harness.differential import Block, Object, differential
from harness.heap import Heap
from harness.names import Names

SOURCES = ["src/game/menus/placement.cpp", "src/game/menus/display_object.cpp", "src/game/menus/display_container.cpp",
           "src/game/math/vector2.cpp", "src/game/math/interpolate.cpp", "src/game/reflection/class.cpp", "src/game/base/string.cpp", "src/crt/c_string.cpp"]
CONTAINER_VTABLE, CONTAINER_RECORD, MANAGER = 0x6E5548, 0x79C498, 0x76F32C


def named(calls, register="r1"):
    """The name of the widget in a register."""
    return calls.text(calls.word(calls.word(calls.reg(register) + 0xD0))) or "(none)"


def asked(what):
    def answer(calls):
        calls.note(f"{what} {named(calls)}")
    return answer


def redraw_later(calls):
    calls.note(f"redraw_later {named(calls)}")
    calls.uc.mem_write(calls.reg("r1") + 0xEF, b"\1")


def made_event(calls):
    """0x18E2B8: the event, the widget, its kind."""
    calls.expect("event's values", calls.reg("r3"), 0)
    calls.write(calls.reg("r0"), calls.reg("r1"), calls.byte(calls.reg("r2")))
    return calls.reg("r0")


def sent_event(calls):
    event = calls.reg("r1")
    calls.note(f"send_event {calls.text(calls.word(calls.word(calls.word(event) + 0xD0))) or '(none)'} {calls.word(event + 4)}")


def shape(calls):
    calls.expect("third argument", calls.reg("r2"), 0)
    at = calls.reg("r1")
    calls.note(f"holds_point {calls.word(at):08X} {calls.word(at + 4):08X}")
    return calls.given("holds_point")


def same(calls):
    return calls.reg("r0")


def is_a(calls):
    """0x1EB828, whose class records are only filled at start-up."""
    calls.expect("class", calls.reg("r1"), CONTAINER_RECORD)
    return int(calls.word(calls.reg("r0")) == CONTAINER_VTABLE)


def sorts(calls):
    calls.note("sort_widgets")


NOT_PORTED = {0x1C9F88: redraw_later, 0x1C9F7C: sorts, 0x1C9DDC: asked("add_to_focus_list"), 0x169CF0: asked("take_from_focus_list"),
              0x44A53C: asked("focus_number_changed"), 0x18C774: asked("delete_widget"), 0x18E2B8: made_event, 0x18C52C: sent_event,
              0x18E3D4: same, 0x6BE234: shape, 0x1EB828: is_a, 0x1500B4: same, 0x4A8E94: same}
OURS = """
#include "crt/arm_float.h"
#include "game/menus/display_container.h"
#include "game/menus/menu_calls.h"
#include "game/reflection/declare.h"
namespace msr::game {
// vtable 0x07600800
struct TestEffect : Effect {
    ~TestEffect() override;
    const StringId& name() const override;
    void step(float seconds) override;
    bool is_over() const override;
    uint32_t m_number;   // +0x04
};
struct TouchShape {
    uint32_t m_any;      // +0x00
};
struct PlaceInList {
    WidgetNode* m_node;  // +0x00
};
}
"""
SUPPORT = """
using namespace msr;
using namespace msr::game;
void calls_during(const char*) {}
namespace msr {
std::span<CClass* const> all_classes() { return {}; }
namespace game {
static const char* named(const CDisplayObject& w) { return *w.m_name.c_str() ? w.m_name.c_str() : "(none)"; }
TestEffect::~TestEffect() { note("effect ends %u", m_number); }
const StringId& TestEffect::name() const { std::abort(); }
void TestEffect::step(float seconds) { note("effect steps %u %08X", m_number, shown(seconds)); }
bool TestEffect::is_over() const { std::abort(); }
void redraw_later(CDisplayObject& w) { note("redraw_later %s", named(w)); w.m_is_on_redraw_list = true; }
void sort_widgets() { note("sort_widgets"); }
void add_to_focus_list(CDisplayObject& w) { note("add_to_focus_list %s", named(w)); }
void take_from_focus_list(CDisplayObject& w) { note("take_from_focus_list %s", named(w)); }
void focus_number_changed(CDisplayObject& w) { note("focus_number_changed %s", named(w)); }
void send_event(CDisplayObject& w, EventKind kind) { note("send_event %s %d", named(w), int(kind)); }
bool holds_point(const TouchShape&, const Vector2& at) { note("holds_point %08X %08X", shown(at.x), shown(at.y)); return given("holds_point"); }
DELETE_WIDGET
}
}
"""
DELETE_IS_NOTED = 'void delete_widget(CDisplayObject& w) { note("delete_widget %s", named(w)); }'
DELETE_AT_ONCE = """void delete_widget(CDisplayObject& w) {
    note("delete_widget %s", named(w));
    if (w.m_parent) w.m_parent->remove(w);
}"""


def tested(address, call, *, takes=("pointer",), returns="void", calls=None, delete=DELETE_IS_NOTED, before=None, more_sources=(),
           more_glue="", names="abdef"):
    """A test of a widget's function: `call` is C++ with the widget as `w`, a container as `c`, and its further arguments by `names`."""
    types = {"f32": "float", "u32": "uint32_t", "pointer": "const void*"}
    parameters = "".join(f", {types[t]} {n}" for t, n in zip(takes[1:], names))
    gives = {"pointer": "const void*", "bool": "bool", "u32": "uint32_t", "f32x2": "Vector2"}.get(returns, returns)

    def begin(calls, case):
        calls.write(MANAGER, 0x1234)
        if before:
            before(calls, case)
    noted = Calls({**NOT_PORTED, **(calls or {})}, at=address, before=begin)
    return differential(address, takes=list(takes), returns=returns, sources=[*SOURCES, *more_sources], additions=[noted, Names(), Heap()],
                        glue=OURS + SUPPORT.replace("DELETE_WIDGET", delete) + more_glue + f"""
extern "C" {gives} ours(CDisplayObject* w{parameters}) {{
    [[maybe_unused]] auto* const c = static_cast<CDisplayObjectContainer*>(w);
    {call}
}}
""")


# --- widgets ---
def placement(rng, **members):
    """Values as menus have them, with whole and round numbers often."""
    def number(spread=1.0):
        return rng.choice([0.0, 0.5, 1.0, -0.25, rng.uniform(-spread, spread), rng.uniform(-spread, spread)])
    return {**dict(m_across=rng.randrange(4), m_down=rng.randrange(4), m_position=[number(), number()],
                   m_angle=rng.choice([0.0, 0.0, number(7.0)]), m_size=[number(), number()], m_scale=[number(2.0), number(2.0)],
                   m_depth=number(), m_color=[abs(number()) for _ in range(4)], m_stage=rng.choice([1, 2, 0x7FFFFFFF, 0x7FFFFFFF]),
                   m_enabled=rng.random() < 0.8, m_visible=rng.random() < 0.8, m_in_tree=rng.random() < 0.8), **members}


def widget(rng, name="", kind="CDisplayObject", **members):
    """One without a parent or children unless they are given."""
    own = placement(rng)
    given = dict(m_worked_out=placement(rng), m_own=own, m_effect_count=0, m_parent=None, m_states=None, m_name=name,
                 m_focus_number=rng.randrange(4), m_order_in_tree=0, m_order=5, m_changes=rng.choice([0, 1, 2, 4, 0x10, 0x20, 0x40, 0xFFFFFFFF]),
                 m_touch_shape=None, mE8=0, m_focusable=rng.random() < 0.5, m_can_be_dragged=rng.random() < 0.3,
                 m_out_of_date=rng.random() < 0.5, m_needs_redraw=rng.random() < 0.5, m_autosize=rng.random() < 0.5,
                 m_order_is_new=rng.random() < 0.5, m_is_on_redraw_list=rng.random() < 0.3, mF0=0)
    for key, value in members.items():
        if isinstance(value, dict) and isinstance(given.get(key), dict):
            given[key] = {**given[key], **value}
        else:
            given[key] = value
    if kind == "CDisplayObjectContainer":
        given.setdefault("m_takes_touches_outside", rng.random() < 0.3)
        given.setdefault("m_children", dict(m_count=0, m_first=None, m_last=None))
    return Object(kind, **given)


def container(rng, name="", children=(), **members):
    """One that holds the widgets given, which get it as their parent. Its nodes are single blocks: some may be freed."""
    nodes = [Object("WidgetNode") for _ in children]
    for node, child, after in zip(nodes, children, [*nodes[1:], None]):
        node.rows[0].update(m_widget=child, m_next=after)
    made = widget(rng, name, "CDisplayObjectContainer",
                  m_children=dict(m_count=len(nodes), m_first=nodes[0] if nodes else None, m_last=nodes[-1] if nodes else None), **members)
    for child in children:
        child.rows[0]["m_parent"] = made
    made.nodes = nodes
    return made


def tree(rng, **members):
    """A root with a child, a container of two, and an empty container; the root and the four below it by name."""
    all_ = {"One": widget(rng, "One"), "Two": widget(rng, "Two"), "Leaf": widget(rng, "Leaf"), "Empty": container(rng, "Empty")}
    all_["Box"] = container(rng, "Box", [all_["One"], all_["Two"]])
    all_["Root"] = container(rng, "Root", [all_["Leaf"], all_["Box"], all_["Empty"]], **members)
    return all_


def text(value):
    data = value.encode()
    return Object("String", text_=Block(data + b"\0"), length_=len(data), hash_=zlib.crc32(data) ^ 0xFFFFFFFF)


def pair(x, y):
    return Object("Vector2", x=x, y=y)
