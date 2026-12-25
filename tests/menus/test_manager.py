"""What the menus' manager does once a step, against the original's: the bindings, the order, the widgets drawn anew and the ones
to be deleted."""
import struct

from base.named_values import stream
from engine.calls import PAGE
from harness.differential import Array, Block, Case, Global, Name, Object, Pointers, differential
from harness.heap import Heap
from harness.names import Names
from menus.managers import STAGE_SOURCES, Noted
from menus.names import GLUE as NAMES_GLUE, fill, hashed, names
from menus.widgets import CONTAINER_RECORD, Fresh, MANAGER, NOT_PORTED, container, text, widget

WIDGET_VTABLE, WIDGET_STEP = PAGE + 0xA00, PAGE + 0x30
EFFECT_VTABLE, EFFECT_IS_OVER, EFFECT_ENDS = PAGE + 0x800, PAGE + 0x40, PAGE + 0x90
SOURCE_VTABLE, TARGET_VTABLE, SOURCE_ENDS, SOURCE_READS, TARGET_ENDS, TARGET_WRITES = PAGE + 0x900, PAGE + 0x940, *(PAGE + n for n in (0x50, 0x60, 0x70, 0x80))
GAME, DEVICES, SAVES, NO_PAD = PAGE + 0x4000, PAGE + 0x5000, PAGE + 0x5100, 0
UNFOCUSED, VALUES, ANY_CLASS, ANY_CREATE = PAGE + 0xA0, PAGE + 0x5200, PAGE + 0x5300, PAGE + 0xB0
SORTS = 0x15B46C, 0x15B37C
BASE_VTABLE, SLOTS = 0x6E513C, 65
REDRAW_LATER, DELETE_WIDGET, RELEASE = 0x1C9F88, 0x18C774, 0x30490C
NOTHING, REDRAWS, DELETES = range(3)


def widget_steps(calls):
    """Notes the step, then once does what the widget is there for."""
    at = calls.reg("r0")
    calls.note(f"step {calls.text(calls.word(calls.word(at + 0xD0)))} {calls.reg('s0'):08X}")
    does, other, again = (calls.word(at + n) for n in (0xF4, 0xF8, 0xFC))
    calls.uc.mem_write(at + 0xEC, bytes([again > 0]))
    calls.write(at + 0xF4, 0)
    if again:
        calls.write(at + 0xFC, again - 1)
    if does:
        calls.set("r0", calls.object)
        calls.set("r1", other)
        calls.set("pc", REDRAW_LATER if does == REDRAWS else DELETE_WIDGET)
        return calls.RUN


def effect_is_over(calls):
    calls.note(f"is_over {calls.word(calls.reg('r0') + 4)}")
    return calls.word(calls.reg("r0") + 4) & 1


def remainder(calls):
    """0x1ED788, which by 0 also notes an error for the C library: outside the case, and nobody reads it."""
    if calls.reg("s1") & 0x7FFFFFFF:
        return calls.RUN
    calls.set("s0", 0x7FC00000)


def deleted_are_let_go(calls):
    """0x13A710: the original leaves the pointers it has let go of in the list's room, ours clears them. Nobody reads them."""
    room = calls.reg("r5")
    if calls.word(room + 4):
        calls.write(calls.word(room), *[0] * calls.word(room + 4))
    return calls.RUN


def effect_ends(calls):
    calls.set("pc", RELEASE)
    return calls.RUN


def ends(what):
    def answer(calls):
        calls.note(f"{what} ends")
        calls.set("pc", RELEASE)
        return calls.RUN
    return answer


def unfocused(calls):
    calls.note(f"on_unselected {calls.text(calls.word(calls.word(calls.reg('r0') + 0xD0)))} {calls.byte(calls.reg('r1') + 4)}")


def is_backwards(calls):
    """0x1D1378, which writes the event's one value."""
    calls.note(f"backwards {calls.byte(calls.reg('r1'))}")


def finds_class(calls):
    return ANY_CLASS if calls.text(calls.word(calls.reg("r1"))) == "Any" else 0


def reads(calls):
    calls.note("source reads")
    return calls.given("read")


def writes(calls):
    calls.note(f"target writes {calls.word(calls.reg('r1')):08X}")


def takes_input(calls):
    calls.note(f"take_menu_input {calls.reg('s0'):08X}")
    calls.write(calls.reg("r0") + 0xE3C, calls.given("stick"), calls.given("stick"))
    calls.write(calls.reg("r0") + 0xE50, calls.given("stick"), calls.given("stick"))


def saves(calls):
    calls.note("save_is_going_on")
    return calls.given("save")


def nothing(calls):
    pass


PORTED = REDRAW_LATER, 0x1C9F7C, DELETE_WIDGET, 0x1C9DDC, 0x169CF0, 0x44A53C
CALLS = {**{a: f for a, f in NOT_PORTED.items() if a not in PORTED},
         WIDGET_STEP: widget_steps, EFFECT_IS_OVER: effect_is_over, EFFECT_ENDS: effect_ends, 0x1ED788: remainder, 0x13A710: deleted_are_let_go,
         UNFOCUSED: unfocused, 0x16B53C: lambda calls: VALUES, 0x1DB920: nothing, 0x1D1240: nothing, 0x1D1378: is_backwards, 0x1D412C: nothing,
         0x1E15D8: finds_class, ANY_CREATE: lambda calls: calls.word(calls.object + 0x1C),
         SOURCE_ENDS: ends("source"), TARGET_ENDS: ends("target"), SOURCE_READS: reads, TARGET_WRITES: writes, 0x1381B0: takes_input, 0x1348F0: saves}
GLUE = """
#include <span>
#include "game/base/sort.h"
#include "game/menus/binding.h"
#include "game/menus/display_container.h"
#include "game/menus/menu_calls.h"
#include "game/menus/menu_manager.h"
#include "game/menus/widget_requests.h"
#include "game/reflection/declare.h"
using namespace msr;
using namespace msr::game;
void calls_during(const char*) {}
extern "C" void widget_has_no_handlers(CDisplayObject* w) { new (&w->m_handlers) EventHandlers; }
void noted_listen(InputListener*) { std::abort(); }
void noted_load(const char*, const char*, bool) { std::abort(); }
void set_game(uint32_t speed, bool mode_asked_for);
namespace msr {
std::span<CClass* const> all_classes() { return {}; }
namespace game {
// vtable 0x07600A00
struct TestWidget : CDisplayObject {
    static constexpr uint32_t k3dsSize = 0x100;
    void step(float seconds) override;
    void on_unselected(const WidgetEvent& event) override;
    uint32_t m_does;            // +0xF4
    CDisplayObject* m_other;    // +0xF8
    uint32_t m_again;           // +0xFC
};
// vtable 0x07600800
struct TestEffect : Effect {
    static constexpr uint32_t k3dsSize = 8;
    ~TestEffect() override {}
    const StringId& name() const override { std::abort(); }
    void step(float) override {}
    bool is_over() const override;
    uint32_t m_number;          // +0x04
};
// vtable 0x07600900
struct TestSource : BindingSource {
    ~TestSource() override;
    void set_up(Binding&) override {}
    bool read() override;
};
// vtable 0x07600940
struct TestTarget : BindingTarget {
    ~TestTarget() override;
    void set_up(Binding&) override {}
    void write(const BoundValue& value) override;
};
struct TouchShape {
    uint32_t m_any;             // +0x00
};
static const char* named(const CDisplayObject& w) { return *w.m_name.c_str() ? w.m_name.c_str() : "(none)"; }
void TestWidget::step(float seconds) {
    note("step %s %08X", m_name.c_str(), shown(seconds));
    const uint32_t does = m_does;
    m_needs_redraw = m_again > 0;
    m_does = 0;
    if (m_again) --m_again;
    if (does == 1) redraw_later(*m_other);
    if (does == 2) delete_widget(*m_other);
}
void TestWidget::on_unselected(const WidgetEvent& event) { note("on_unselected %s %d", m_name.c_str(), int(event.m_kind)); }
bool TestEffect::is_over() const { note("is_over %u", m_number); return m_number & 1; }
TestSource::~TestSource() { note("source ends"); }
bool TestSource::read() { note("source reads"); return given("read"); }
TestTarget::~TestTarget() { note("target ends"); }
void TestTarget::write(const BoundValue& value) { note("target writes %08X", value.m_first); }
void take_menu_input(float seconds) {
    note("take_menu_input %08X", shown(seconds));
    const auto next = [] { return std::bit_cast<float>(given("stick")); };
    float x = next(), y = next();
    g_menus->m_stick = {x, y};
    x = next(), y = next();
    g_menus->m_second_stick = {x, y};
}
bool save_is_going_on() { note("save_is_going_on"); return given("save"); }
const TouchShape* touch_shape(uint32_t) { std::abort(); }
std::unique_ptr<EventHandler> script_handler(const char*) { std::abort(); }
Vector2 lower_screen() { std::abort(); }
void send_focused(CDisplayObject& w, bool backwards) { note("backwards %d", backwards); send_event(w, EventKind::kSelected); }
void send_event(CDisplayObject& w, EventKind kind) { note("send_event %s %d", named(w), int(kind)); }
bool holds_point(const TouchShape&, const Vector2&) { std::abort(); }
void pass_size(int32_t, int32_t&, int32_t&) { std::abort(); }
void empty_pass(int32_t) { std::abort(); }
void fill_pass(int32_t) { std::abort(); }
void make_camera(MenuStage&) { std::abort(); }
void show_through(const SceneCamera*, int32_t) { std::abort(); }
bool sees_through(const SceneCamera*, int32_t) { std::abort(); }
void delete_camera(const SceneCamera*, int32_t) { std::abort(); }
static int32_t place(const CDisplayObject* w) { return w->m_order == INT32_MAX ? w->m_order_in_tree : w->m_order; }
[[maybe_unused]] static bool before(const CDisplayObject* a, const CDisplayObject* b) { return place(a) > place(b); }
}
}
"""


def tested(address, call, takes=("pointer",), returns="void", manager="static_cast<MenuManager*>(first)"):
    """`call` is C++ with the first argument as `first`, the manager as m, and the others as a, b and c."""
    types = {"pointer": "void*", "u32": "uint32_t", "f32": "float"}
    parameters = ", ".join(f"{types[t]} {n}" for t, n in zip(takes, ("first", "a", "b", "c")))

    def begin(calls, case):
        calls.write(MANAGER, calls.object)
        fill(calls)
        calls.write(WIDGET_VTABLE, *(calls.word(BASE_VTABLE + 4 * i) for i in range(SLOTS)))
        calls.write(WIDGET_VTABLE + 0x28, WIDGET_STEP)
        calls.write(WIDGET_VTABLE + 0x7C, UNFOCUSED)
        calls.write(VALUES, 0, 0)
        calls.write(0x76F230, ANY_CLASS)
        calls.write(ANY_CLASS, 0, 0, ANY_CREATE)
        calls.write(CONTAINER_RECORD + 4, 0x79C40C)      # a container is a widget: filled at start-up
        calls.write(EFFECT_VTABLE, EFFECT_ENDS, EFFECT_ENDS, 0, 0, EFFECT_IS_OVER)
        calls.write(SOURCE_VTABLE, SOURCE_ENDS, SOURCE_ENDS, 0, SOURCE_READS)
        calls.write(TARGET_VTABLE, TARGET_ENDS, TARGET_ENDS, 0, TARGET_WRITES)
        calls.write(0x76F314, GAME)
        calls.write(GAME + 0x374, calls.given("speed"))
        calls.write(GAME + 0x2FC, GAME + 0x800 if calls.given("mode") else 0)
        calls.write(GAME + 0x800, 0x41)
        calls.write(0x76F300, DEVICES)
        calls.write(DEVICES, NO_PAD)
        calls.write(0x76F258, SAVES)
        if address in SORTS:                         # which take the end, not how many
            calls.set("r1", calls.reg("r0") + 4 * calls.reg("r1"))
    return differential(address, takes=list(takes), returns=returns, sources=STAGE_SOURCES,
                        additions=[Noted(CALLS, at=address, before=begin), Names(), Heap(), Fresh()], glue=GLUE + NAMES_GLUE + f"""
extern "C" {returns if returns != "pointer" else "const void*"} ours({parameters}) {{
    [[maybe_unused]] MenuManager* const m = {manager};
    set_game(given("speed"), given("mode"));
    {call}
}}
""")


# --- cases ---
def listed(items, room=None, kind=None):
    room = len(items) if room is None else room
    padded = [*items, *[None] * (room - len(items))]
    data = Array(kind, [{"link_": i} for i in padded]) if kind else Pointers(padded)
    return dict(data_=data if room else None, count_=len(items), room_=room, step_=10, grows_on_access_=1)


def bindings(made):
    nodes = [Object("BindingNode", m_binding=b) for b in made]
    for node, after in zip(nodes, [*nodes[1:], None]):
        node.rows[0]["m_next"] = after
    return dict(m_count=len(nodes), m_first=nodes[0] if nodes else None, m_last=nodes[-1] if nodes else None)


def focus_list(widgets):
    nodes = [Object("FocusNode", m_widget=w) for w in widgets]
    for before, node, after in zip([None, *nodes], nodes, [*nodes[1:], None]):
        node.rows[0].update(m_before=before, m_next=after)
    return dict(m_count=len(nodes), m_first=nodes[0] if nodes else None, m_last=nodes[-1] if nodes else None)


def held(widget):
    """A pointer to it that knows when it goes. The other hold on the link is the widget's own."""
    if not widget:
        return dict(link_=None)
    if not widget.rows[0]["link_"]:
        widget.rows[0]["link_"] = Object("Link", users=1, object=widget)
    widget.rows[0]["link_"].rows[0]["users"] += 1
    return dict(link_=widget.rows[0]["link_"])


def manager(redrawing=(), to_redraw=(), rooms=(0, 0), **members):
    """One with those widgets on its two lists, which has them noted."""
    for w in (*redrawing, *to_redraw):
        w.rows[0]["m_is_on_redraw_list"] = 1
    return Object("MenuManager", **{**dict(
        m_root=None, m_redrawing=listed(redrawing, len(redrawing) + rooms[0]), m_to_redraw=listed(to_redraw, len(to_redraw) + rooms[1]),
        m_to_delete=listed([], 0, "ObjectRef"), m_order_is_old=0, m_is_redrawing=0, m_bindings=bindings([]), m_focus=held(None), m_focus_root=held(None), m_touched=held(None),
        m_focus_list=focus_list([])), **members})


def case(made, *arguments, **given):
    return Case(made, *arguments, uses=[Global("g_menus", value=made)], **{"manager": made, **given})


def order(rng, spread):
    """An order number and one from the tree; few different ones, so that many widgets have the same."""
    return dict(m_order=rng.choice([0x7FFFFFFF, rng.randrange(-spread, spread)]), m_order_in_tree=rng.randrange(-spread, spread))


def actor(rng, name, spread=3, does=NOTHING, other=None, **members):
    effects = rng.choice([0, 0, 1, 2])
    return widget(rng, name, "TestWidget", **{**dict(
        **order(rng, spread), m_does=does, m_other=other, m_again=0, m_out_of_date=0, m_is_on_redraw_list=0, link_=None, m_parent=None,
        m_effect_count=effects, m_effects=[Object("TestEffect", m_number=rng.randrange(8)) if i < effects else None for i in range(3)]), **members})


# --- the sort ---
def sorts(address, call, counts, more=lambda rng, count: ()):
    takes = ("pointer", "u32", "u32") if more(None, 1) else ("pointer", "u32")

    def cases(rng):
        for i in range(30):
            count, spread = rng.randrange(*counts), rng.choice([1, 2, 4, 40])
            made = [widget(rng, "", **order(rng, spread), link_=None) for _ in range(count)]
            if i % 6 == 0:
                made.sort(key=lambda w: w.rows[0]["m_order"], reverse=i % 12 == 0)
            places = Pointers(made)
            yield Case(places, count, *more(rng, count), manager=places)
    cases.__name__ = f"widgets_sorted_{address:08X}"
    tested(address, f"auto** const w = static_cast<CDisplayObject**>(first); sorting::{call};", takes, manager="nullptr")(cases)


# With a depth so small that it turns to the heap, and with one that is enough.
sorts(0x0015B46C, "divide(w, w + a, int32_t(b), before)", (1, 64), lambda rng, count: (rng.choice([0, 1, 2, count]) if rng else 0,))
sorts(0x0015B37C, "insert_each(w, w + a, before)", (1, 24))


@tested(0x0013A11C, "m->redraw(a);", ("pointer", "f32"))
def menu_manager_redraw_0013A11C(rng):
    for i in range(24):
        spread = rng.choice([1, 2, 5, 100])
        count = rng.choice([0, 1, 5, 20, 40]) if i % 4 else rng.randrange(17, 60)
        waiting = [actor(rng, f"W{n}", spread) for n in range(count)]
        late = [actor(rng, f"L{n}", spread) for n in range(rng.randrange(4))]
        targets = [actor(rng, f"T{n}", spread) for n in range(rng.randrange(4))]
        doers = [*waiting]
        for other in late[:len(doers)]:
            doers.pop(rng.randrange(len(doers))).rows[0].update(m_does=REDRAWS, m_other=other)
        on_list = rng.sample(targets, rng.randrange(len(targets) + 1))
        for other in targets[:len(doers)]:
            doers.pop(rng.randrange(len(doers))).rows[0].update(m_does=DELETES, m_other=other)
        for w in rng.sample(waiting, len(waiting) // 4):
            w.rows[0]["m_again"] = 1
        everyone = [*waiting, *on_list]
        rng.shuffle(everyone)
        cut = rng.randrange(len(everyone) + 1)
        yield case(manager(everyone[:cut], everyone[cut:], (rng.randrange(3), rng.randrange(3))), rng.uniform(0, 1))


@tested(0x0014F300, "m->take_off_redraw_list(*static_cast<CDisplayObject*>(a));", ("pointer", "pointer"))
def menu_manager_take_off_redraw_list_0014F300(rng):
    for i in range(10):
        made = [actor(rng, f"W{n}") for n in range(rng.randrange(1, 8))]
        cut = rng.randrange(len(made) + 1)
        asked = rng.choice([*made, actor(rng, "None")])
        first, second = made[:cut], made[cut:]
        if i % 5 == 0:
            first, second = [*first, asked], [*second, asked]
        yield case(manager(first, second), asked)


def deletion(rng, busy):
    """A container of widgets that are partly on the list. While the manager is busy, the container is on it too if a child is:
    deleted at once, it would wait forever for the child to go (0x4F0814)."""
    children = [actor(rng, n, m_is_on_redraw_list=0) for n in rng.sample(["Leave", "LeaveToo", "Go", "GoToo", "Other"], rng.randrange(1, 6))]
    box = container(rng, "Box", children, link_=None, m_effect_count=0, m_is_on_redraw_list=0)
    on_list = [w for w in (*children, box) if rng.random() < 0.6]
    if busy and on_list and box not in on_list:
        on_list.append(box)
    cut = rng.randrange(len(on_list) + 1)
    return box, children, manager(on_list[:cut], on_list[cut:], m_is_redrawing=busy)


@tested(0x0018C774, "delete_widget(*static_cast<CDisplayObject*>(a));", ("pointer", "pointer"))
def menu_delete_widget_0018C774(rng):
    for i in range(16):
        box, children, made = deletion(rng, i & 1)
        yield case(made, rng.choice(children) if i & 2 else box)


@tested(0x004F0EDC, "static_cast<CDisplayObjectContainer*>(first)->delete_children_but(*static_cast<const String*>(a));", ("pointer", "pointer"), manager="g_menus")
def menu_delete_children_but_004F0EDC(rng):
    for i in range(24):
        box, children, made = deletion(rng, i % 3 > 0)
        beginning = text(rng.choice(["Leave", "Leave", "Go", "", "Nothing"]))
        yield Case(box, beginning, uses=[Global("g_menus", value=made)], manager=made)


@tested(0x001C9F88, "redraw_later(*static_cast<CDisplayObject*>(a));", ("pointer", "pointer"))
def menu_redraw_later_001C9F88(rng):
    for i in range(12):
        there = [actor(rng, f"W{n}") for n in range(i % 4)]
        yield case(manager((), there, (0, i % 3)), actor(rng, "New"))


@tested(0x001C9F7C, "sort_widgets();")
def menu_sort_widgets_001C9F7C(rng):
    for was in (0, 1):
        yield case(manager(m_order_is_old=was))


@tested(0x00449AE0, "m->drop_input();")
def menu_manager_drop_input_00449AE0(rng):
    yield case(manager(m_drops_input=0, m_input=dict(m_count=7)))


@tested(0x0044A2FC, "return m->pauses_game();", returns="bool")
def menu_manager_pauses_game_0044A2FC(rng):
    for i in range(4):
        yield case(manager(m_pauses_game=i & 1, m_pauses_game_too=i >> 1))


@tested(0x0019E0E4, "return static_cast<CDisplayObject*>(first)->has_effect_going();", returns="bool")
def widget_has_effect_going_0019E0E4(rng):
    for i in range(8):
        made = actor(rng, "W", m_effect_count=i % 4, m_effects=[Object("TestEffect", m_number=rng.randrange(8)) if n < i % 4 else None for n in range(3)])
        yield Case(made, manager=made)


# --- the step ---
@tested(0x00126DE4, "m->step(a);", ("pointer", "f32"))
def menu_manager_step_00126DE4(rng):
    for i in range(24):
        root = container(rng, "Root", [widget(rng, "One"), container(rng, "Box", [widget(rng, "Two"), widget(rng, "Three")])])
        made = manager([actor(rng, f"W{n}") for n in range(rng.randrange(3))], [actor(rng, f"V{n}") for n in range(rng.randrange(3))],
                       m_root=root, m_order_is_old=rng.randrange(2), m_drops_input=rng.random() < 0.2, m_hears_nothing=rng.random() < 0.3,
                       m_pauses_game=rng.random() < 0.3, m_pauses_game_too=rng.random() < 0.3, m_input=dict(m_count=rng.randrange(9)),
                       m_bindings=bindings([binding(rng, f"B{n}") for n in range(rng.randrange(3))]),
                       m_focus_list=focus_list([focusable(rng, "F", m_worked_out=dict(m_in_tree=1))] if i & 1 else []),
                       **{m: [rng.uniform(-1, 1), rng.uniform(-1, 1)] for m in ("m_stick_before", "m_stick", "m_second_stick_before", "m_second_stick")})
        speed = rng.choice([0x3F800000, 0x3F000000, 0x3E99999A, 0, 0xBF800000, 0x7FC00000])
        yield case(made, rng.uniform(0, 0.1), answers={
            "speed": [speed], "mode": [int(rng.random() < 0.2)], "save": [int(rng.random() < 0.2)], "read": [rng.randrange(2)],
            "stick": [rng.choice([0, 0x3F800000, 0xBF000000, 0x3DCCCCCD]) for _ in range(4)]})


# --- the bindings ---
def binding(rng, name, **members):
    period = rng.choice([0.0, 0.05, 0.5, -1.0, rng.uniform(0, 0.2), float("nan")])
    return Object("Binding", **{**dict(
        m_name=text(name).rows[0], m_on=rng.random() < 0.8, m_source=Object("TestSource", m_value=dict(m_first=rng.randrange(1 << 31))),
        m_target=Object("TestTarget"), m_period=period, m_waited=rng.choice([0.0, rng.uniform(0, 0.5)])), **members})


@tested(0x0013AD90, "return static_cast<Binding*>(first)->step(a);", ("pointer", "f32"), returns="bool")
def menu_binding_step_0013AD90(rng):
    for _ in range(24):
        made = binding(rng, "B")
        yield Case(made, rng.choice([0.0, 0.05, 1 / 30, rng.uniform(0, 2)]), manager=made, answers={"read": [rng.randrange(2)]})


@tested(0x00506A00, "return static_cast<Binding*>(first)->hand_on();", returns="bool")
def menu_binding_hand_on_00506A00(rng):
    for read in (0, 1):
        made = binding(rng, "B")
        yield Case(made, manager=made, answers={"read": [read]})


def list_test(address, call, takes=("pointer", "pointer")):
    def cases(rng):
        for i in range(10):
            names = [rng.choice(["A", "B", "C"]) for _ in range(i % 5)] if i != 4 else ["B", "A", "C", "A"]
            made = manager(m_bindings=bindings([binding(rng, n) for n in names]))
            name = [text(rng.choice(["A", "B", "C", "D"]) if i != 4 else "A")] if len(takes) > 1 else []
            yield case(made, *name, answers={"read": [rng.randrange(2)]})
    cases.__name__ = f"menu_bindings_{call.split('(')[0]}_{address:08X}"
    tested(address, f"m->m_bindings.{call};", takes)(cases)


list_test(0x0044B3C8, "hand_on(*static_cast<const String*>(a))")
list_test(0x0044C2C0, "remove(*static_cast<const String*>(a))")
list_test(0x0044A1AC, "clear()", ("pointer",))


# --- the focus ---
def focusable(rng, name, **members):
    return actor(rng, name, m_focus_number=rng.choice([-1, 0, 1, 1, 2]), m_focusable=rng.random() < 0.8, **members)


def focus(rng, i):
    """Some widgets, those in a box first, most of them on the list; one may have the focus, and one or the box may bound it."""
    inside, outside = ([focusable(rng, f"{kind}{n}") for n in range(count)] for kind, count in (("In", i % 3), ("Out", rng.randrange(1, 4))))
    for w in (*inside, *outside):
        w.rows[0]["m_worked_out"].update(m_in_tree=rng.random() < 0.9, m_enabled=rng.random() < 0.9)
    box = container(rng, "Box", [container(rng, "Inner", inside, link_=None)], link_=None, m_out_of_date=0)
    all_ = [*inside, *outside]
    listed_ = sorted(rng.sample(all_, rng.randrange(len(all_) + 1)), key=lambda w: w.rows[0]["m_focus_number"] % 100)
    focused = rng.choice([None, *listed_])
    made = manager(m_focus=held(focused), m_focus_root=held(rng.choice([None, None, box, box, rng.choice(all_)])), m_focus_list=focus_list(listed_),
                   m_touched=held(rng.choice([None, *all_])), m_is_touching=rng.randrange(2), m29C=1)
    return made, all_, box


def focus_test(address, name, call, takes=(), returns="void", more=()):
    def cases(rng):
        for i in range(24):
            made, all_, box = focus(rng, i)
            if not takes and i % 6 == 0:
                for w in all_:
                    w.rows[0]["m_focus_number"] = 0
            on = rng.choice([*all_, *([None, box] if "may_be_none" in more else [])])
            yield case(made, *[on][:len(takes)], *[rng.randrange(2)][:len(takes) - 1])
    cases.__name__ = f"menu_{name}_{address:08X}"
    tested(address, call, ("pointer", *takes), returns)(cases)


focus_test(0x001C9DDC, "add_to_focus_list", "add_to_focus_list(*static_cast<CDisplayObject*>(a));", ("pointer",))
focus_test(0x00169CF0, "take_from_focus_list", "take_from_focus_list(*static_cast<CDisplayObject*>(a));", ("pointer",))
focus_test(0x0044A53C, "focus_number_changed", "focus_number_changed(*static_cast<CDisplayObject*>(a));", ("pointer",))
focus_test(0x00169C70, "can_have_focus", "return m->can_have_focus(static_cast<CDisplayObject*>(a));", ("pointer",), "bool", ("may_be_none",))
focus_test(0x00169A98, "set_focus", "m->set_focus(static_cast<CDisplayObject*>(a), b);", ("pointer", "u32"), more=("may_be_none",))
focus_test(0x0014F4E4, "focus_next", "m->focus_next();")
focus_test(0x00449D70, "set_focus_root", "m->set_focus_root(static_cast<CDisplayObject*>(a));", ("pointer",), more=("may_be_none",))
focus_test(0x00169EDC, "set_touched", "m->set_touched(static_cast<CDisplayObject*>(a), b);", ("pointer", "u32"), more=("may_be_none",))


# --- a widget made by its class's name ---
@tested(0x0044B290, "return m->make_widget(*static_cast<const StringId*>(a), *static_cast<const String*>(b), static_cast<NamedValues*>(c));",
        ("pointer", "pointer", "pointer", "pointer"), returns="pointer")
def menu_make_widget_0044B290(rng):
    for i in range(16):
        new = container(rng, "Old", link_=None, m_focusable=0, m_out_of_date=0, m_is_on_redraw_list=int(i % 8 == 7), mF0=i & 1, m_needs_redraw=i >> 1 & 1,
                        m_effect_count=1, m_effects=[Object("TestEffect", m_number=rng.randrange(8)), None, None])
        angle = Object("NamedValues", entries_=dict(data_=Array("NamedValues::Entry", [dict(id=hashed("Angle"), place=0, kind=ord("f"))]), count_=1, room_=1),
                       names_=dict(data_=None, count_=0, room_=0), values_=stream(struct.pack("<f", rng.uniform(1, 3))))
        made = manager(m_root=new)
        yield Case(made, Name("New"), text("Any" if i else "Other"), angle if i & 4 else None, uses=[Global("g_menus", value=made), names()], manager=made)
