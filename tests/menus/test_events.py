"""An event handed to a widget, against the original's: which function gets it, then which handlers, in what order."""
import struct

from engine.calls import PAGE
from harness.differential import Block, Case, Object
from menus import listening
from menus.names import GLUE as NAMES_GLUE, fill, names
from menus.widgets import CONTAINER_VTABLE, container, tested, text, widget

NOTE, STOP, WIDGET_GOES, ADD = range(4)       # what a handler does
NO_CONDITION, HOLDS, HOLDS_NO_MORE = range(3)
RETURN, HANDLE, HOLDING = PAGE + 0x10, PAGE + 0x30, PAGE + 0x34
TABLE = PAGE + 0x3000
GLUE = NAMES_GLUE + listening.GLUE + """
struct Row { uint8_t kind, act, phases, condition; };
static CDisplayObject* here;
static bool only_noting;
static Link*& link_of(WidgetEvent& event) { return *reinterpret_cast<Link**>(&event.m_widget); }
struct Handler : EventHandler {
    Handler(int number, int act) : number(number), act(act) {}
    void handle(WidgetEvent& event) override {
        note("handler %d", number);
        if (only_noting) return;
        if (act == 1) event.m_stopped = true;
        if (act == 2) link_of(event)->object = nullptr;
        if (act == 3) here->add_handler(event.m_kind, std::make_unique<Handler>(number + 100, 0), nullptr, 7);
    }
    int number, act;
};
struct Condition : EventCondition {
    Condition(int number, bool holds) : number(number), holds(holds) {}
    bool still_holds() override { note("condition %d", number); return holds; }
    int number;
    bool holds;
};
static void dispatch(CDisplayObject* w, const void* event, const void* rows, uint32_t count) {
    here = w;
    only_noting = false;
    const auto* row = static_cast<const Row*>(rows);
    for (int i = int(count) - 1; i >= 0; --i)   // the newest is first
        w->add_handler(EventKind(row[i].kind), std::make_unique<Handler>(i, row[i].act),
                       row[i].condition ? std::make_unique<Condition>(i, row[i].condition == 1) : nullptr, row[i].phases);
    auto& it = *static_cast<WidgetEvent*>(const_cast<void*>(event));
    w->dispatch(it);
    note("left");
    if (it.is_over()) return;
    only_noting = true;
    w->m_handlers.run(it);
}
"""


# --- the original's table: 11 lists of kinds, each kind with a list of its handlers ---
def lay_out(calls, case):
    fill(calls)
    rows = [case.arguments[2].data[i:i + 4] for i in range(0, 4 * case.arguments[3], 4)]
    calls.next = TABLE

    def room(*words):
        at = calls.next
        calls.next += 4 * len(words)
        calls.write(at, *words)
        return at
    calls.room, calls.lists = room, {}
    allocator = room(room(*[RETURN] * 12))
    calls.handler_vtable, holding_vtable = room(RETURN, RETURN, HANDLE), room(RETURN, RETURN, HOLDING)
    buckets = room(*[0] * 11)
    for i, (kind, act, phases, condition) in enumerate(rows):
        if kind not in calls.lists:
            calls.lists[kind] = room(0, 0, 0, 0, allocator, 0)
            bucket = buckets + 4 * (kind % 11)
            calls.write(bucket, room(kind, calls.lists[kind], 0, 0, calls.word(bucket)))
        of_kind = calls.lists[kind]
        entry = room(room(calls.handler_vtable, i, act), phases, room(holding_vtable, i, condition) if condition else 0)
        node, last = room(entry, 0), calls.word(of_kind + 12)
        calls.write(last + 4 if last else of_kind + 8, node)
        calls.write(of_kind + 12, node)
        calls.write(of_kind + 4, calls.word(of_kind + 4) + 1)
    table = calls.reg("r0") + 0x88
    calls.write(table + 4, allocator)
    calls.write(table + 0x10, buckets, 11, 11)


def handle(calls):
    at, event = calls.reg("r0"), calls.reg("r1")
    number, act = calls.word(at + 4), calls.word(at + 8)
    calls.note(f"handler {number}")
    if act == STOP:
        calls.uc.mem_write(event + 0xE, b"\1")
    if act == WIDGET_GOES:
        calls.write(calls.word(event) + 8, 0)
    if act == ADD:                          # as 0x1CA378 does: in front
        of_kind = calls.lists[calls.byte(event + 4)]
        entry = calls.room(calls.room(calls.handler_vtable, number + 100, NOTE), 7, 0)
        calls.write(of_kind + 8, calls.room(entry, calls.word(of_kind + 8)))


def holds(calls):
    calls.note(f"condition {calls.word(calls.reg('r0') + 4)}")
    return int(calls.word(calls.reg("r0") + 8) == HOLDS)


def who_is_left(calls, case):
    """Goes through the event's list as a second dispatch would. Its handlers' effects are only noted as far as that takes."""
    calls.note("left")
    event = calls.there(case.arguments[1])
    link = calls.word(event)
    if calls.byte(event + 0xE) or not calls.word(link + 8):
        return
    of_kind = calls.lists.get(calls.byte(event + 4))
    node = calls.word(of_kind + 8) if of_kind else 0
    while node:
        entry, node = calls.word(node), calls.word(node + 4)
        handler, phases, condition = (calls.word(entry + 4 * i) for i in range(3))
        if condition:
            calls.note(f"condition {calls.word(condition + 4)}")
        if phases & calls.word(event + 0x10):
            calls.note(f"handler {calls.word(handler + 4)}")


def string(calls):
    """0x1912A8, for the name of a state: the allocator isn't there."""
    calls.write(calls.reg("r0"), calls.reg("r1"))
    return calls.reg("r0")


CALLS = {**listening.CALLS, 0x1912A8: string, 0x1B28E8: lambda calls: 0, HANDLE: handle, HOLDING: holds, 0x30490C: lambda calls: 0}


@tested(0x004A84C8, "dispatch(w, a, b, d);", takes=("pointer", "pointer", "pointer", "u32"), names="abd", calls=CALLS, before=lay_out, after=who_is_left,
        more_glue=GLUE, heap=False)
def widget_dispatch_004A84C8(rng):
    def case(kind, *rows, phase=2, stopped=False, gone=False):
        one = widget(rng, "One", "Listening")
        link = Object("Link", users=2, object=None if gone else one)
        event = Object("WidgetEvent", m_widget={"link_": link}, m_kind=kind, m_stopped=stopped, m_phase=phase)
        return Case(one, event, Block(b"".join(struct.pack("4B", *r) for r in rows) or b"\0"), len(rows), uses=[container(rng, "Root", [one]), link, names()])
    for kind in range(44):                  # each kind, with a handler of its own and one of a kind in the same bucket
        yield case(kind, ((kind + 11) % 44, NOTE, 7, NO_CONDITION), (kind, NOTE, 6, NO_CONDITION), phase=1 << kind % 3)
    a, b, c = ((2, NOTE, phases, NO_CONDITION) for phases in (7, 2, 4))
    ends, holding = (2, NOTE, 7, HOLDS_NO_MORE), (2, NOTE, 7, HOLDS)
    for rows in ((a, b, c), (ends, a, b), (a, ends, b), (a, b, ends), (ends, ends), (holding, a), (a, (2, STOP, 7, NO_CONDITION), b),
                 (a, (2, WIDGET_GOES, 7, NO_CONDITION), b), ((2, ADD, 7, NO_CONDITION), a)):
        for phase in (1, 2, 4) if rows == (a, b, c) else (2,):
            yield case(2, *rows, phase=phase)
    for phase in (1, 2, 4):
        yield case(3, phase=phase)
    yield case(2, a, stopped=True)
    yield case(2, a, gone=True)


def set_state(calls):
    """0x4A892C, which does nothing without states: noted for a widget, as Listening does, not where a container calls it."""
    if calls.word(calls.reg("r0")) != CONTAINER_VTABLE:
        calls.note(f"{calls.text(calls.word(calls.word(calls.reg('r0') + 0xD0)))}")
        listening.set_state(calls)
    return 0


@tested(0x004F1074, "w->set_state(*static_cast<const String*>(a), b, d);", takes=("pointer", "pointer", "u32", "u32"), names="abd",
        calls={0x4A892C: set_state}, more_glue=listening.GLUE.replace('note("set_state', 'note("%s", m_name.c_str()); note("set_state'))
def container_set_state_004F1074(rng):
    for children_too, anew in ((0, 0), (1, 0), (1, 1)):
        root = container(rng, "Root", [widget(rng, "One", "Listening"), container(rng, "Box", [widget(rng, "Two", "Listening")]), container(rng, "Empty")])
        yield Case(root, text("On"), children_too, anew)


@tested(0x0050058C, "return uint32_t(event_called(static_cast<const String*>(static_cast<const void*>(w))->c_str()));", returns="u32")
def event_called_0050058C(rng):
    for name in ("Enabled", "Disabled", "Selected", "Unselected", "ButtonPressed", "Left", "Right", "Up", "Down", "RSLeft", "RSRight", "RSUp", "RSDown",
                 "LSLeft", "LSRight", "LSUp", "LSDown", "Activated", "Cancel", "RButton", "LButton", "RTrigger", "LTrigger", "X", "Y", "TouchPressed",
                 "TouchUnpressed", "TouchOver", "TouchClick", "GetDragNDrop", "OnStartDragNDrop", "OnEndDragNDrop", "OnUpdateDragNDrop", "Start", "L3", "R3",
                 "L3Hold", "KeyTriggered", "ZoomIn", "ZoomOut", "SetDefault", "ActivateReleased", "", "selected", "Select", "NoSuchEvent"):
        yield Case(text(name))
