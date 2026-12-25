"""A widget's functions called by name, against the original's: what they do, what they give back and how many values."""
import struct

from base.named_values import stream
from engine.calls import PAGE
from harness.differential import Case, Object
from menus import listening
from menus.names import GLUE as NAMES_GLUE, fill, hashed, names
from menus.made_effects import MAKERS
from menus.widgets import AT_ONCE, container, tested, tree, widget

GLUE = '#include "game/base/memory_stream.h"\n#include "game/menus/effects.h"\n' + NAMES_GLUE + listening.GLUE + """
namespace msr::game {
struct PackedArguments {
    char m_letters[16];      // +0x00
    MemoryStream m_values;   // +0x10
};
}
static uint32_t call(CDisplayObject* w, uint32_t name, const void* packed, const void* object) {
    CallArguments arguments;
    static char texts[4][MemoryStream::kText + 1];
    if (packed) {
        auto& it = *static_cast<PackedArguments*>(const_cast<void*>(packed));
        it.m_values.move_to(0);
        for (int i = 0; it.m_letters[i]; ++i) {
            bool yes;
            float number;
            uint32_t none;
            switch (it.m_letters[i]) {
                case 'b': it.m_values.read(&yes, 1); arguments.values.emplace_back(yes); break;
                case 'f': it.m_values.read(&number, 4); arguments.values.emplace_back(number); break;
                case 's': it.m_values.read_text(texts[i]); arguments.values.emplace_back(static_cast<const char*>(texts[i])); break;
                default:
                    it.m_values.read(&none, 4);
                    arguments.values.emplace_back(object ? static_cast<CDisplayObject*>(static_cast<const Link*>(object)->object) : nullptr);
            }
        }
    }
    const CallAnswer answer = w->call(name, packed ? &arguments : nullptr);
    if (name == "SetEventHandler"_name) {   // which events its handler gets
        Link link{1, w};
        alignas(WidgetEvent) unsigned char room[sizeof(WidgetEvent)] = {};
        auto& event = *reinterpret_cast<WidgetEvent*>(room);
        *reinterpret_cast<Link**>(&event.m_widget) = &link;
        for (int kind = 0; kind <= int(EventKind::kNone); ++kind)
            for (uint64_t phase : {1, 2, 4}) {
                event.m_kind = EventKind(kind);
                event.m_phase = EventPhase(phase);
                w->m_handlers.run(event);
            }
    }
    if (const auto* it = std::get_if<bool>(&answer)) note("gives b %d", *it);
    if (const auto* it = std::get_if<int32_t>(&answer)) note("gives i %d", int(*it));
    if (const auto* it = std::get_if<CDisplayObject*>(&answer)) note("gives a widget %s", (*it)->m_name.c_str());
    if (const auto* it = std::get_if<Box>(&answer))
        note("gives x0 %08X y0 %08X x1 %08X y1 %08X", shown(it->m_smallest.x), shown(it->m_smallest.y), shown(it->m_largest.x), shown(it->m_largest.y));
    return std::holds_alternative<NoAnswer>(answer) ? 0 : 1;
}
"""


# --- the original's side ---
POINTER = PAGE + 0x3000


def gives(calls):
    """0x227890: the Lua state, a letter, the value."""
    calls.expect("Lua state", calls.reg("r0"), 0x1234)
    letter, value = calls.text(calls.reg("r1")), calls.reg("r2")
    if letter == "t":
        entries, count, data = calls.word(value), calls.word(value + 4), calls.word(value + 0x30 + 0x14)
        by_name = {calls.word(entries + 12 * i): calls.word(data + calls.word(entries + 12 * i + 4)) for i in range(count)}
        calls.note("gives " + " ".join(f"{n} {by_name.pop(hashed(n)):08X}" for n in ("x0", "y0", "x1", "y1")))
        calls.expect("other values", len(by_name), 0)
    else:
        calls.note(f"gives {letter} {value}")
    return 1


def gives_widget(calls):
    calls.expect("Lua state", calls.reg("r0"), 0x1234)
    calls.note(f"gives a widget {calls.text(calls.word(calls.word(calls.reg('r1') + 0xD0)))}")
    return 1


def script_handler(calls):
    calls.note(f"script_handler {calls.string(calls.reg('r2'))}")
    return calls.reg("r0")


def add_handler(calls):
    calls.expect("condition", calls.reg("r3"), 0)
    kind, phases = calls.byte(calls.reg("r1")), calls.word(calls.reg("sp"))
    for phase in (1, 2, 4):
        if phases & phase:
            calls.note(f"handler {kind} {phase}")


CALLS = {**listening.CALLS, **AT_ONCE["calls"], 0x227890: gives, 0x22EA44: gives_widget, 0x316968: script_handler, 0x4F3C74: lambda calls: calls.reg("r0"),
         0x1CA378: add_handler}


def begins(calls, case):
    fill(calls)
    calls.write(POINTER, calls.there(case.arguments[4]) if case.arguments[4] else 0)


def read_values(calls):
    """0x1D0E40: the values, their letters, where each goes. For an object it gives where the script's own pointer to it is."""
    if calls.text(calls.reg("r1")) != "o":
        return calls.RUN
    calls.write(calls.reg("r2"), POINTER)
    return 4


CALLS[0x1D0E40] = read_values


def pack(values):
    letters, data = "", b""
    for v in values:
        letter = "b" if isinstance(v, bool) else "s" if isinstance(v, str) else "o" if v is None else "f"
        letters += letter
        data += {"b": lambda: bytes([v]), "s": lambda: v.encode() + b"\0", "o": lambda: bytes(4), "f": lambda: struct.pack("<f", v)}[letter]()
    return Object("PackedArguments", m_letters=list(letters.encode().ljust(16, b"\0")), m_values=stream(data or None, len(data)))   # at the end, where reading leaves it


def number(rng):
    return rng.choice([0.0, 0.5, 1.0, -0.25, rng.uniform(-1, 1)])


def yes(rng):
    return rng.random() < 0.5


# what each takes: right values, a row of them for each case
OWN = {"ForceRedrawNoUpdate": lambda rng: [], "ForceRedraw": lambda rng: [], "ApplyAutosize": lambda rng: [], "GetAABB": lambda rng: [],
       "CalculateGlobalAABB": lambda rng: [], "NoSuchCall": lambda rng: [],
       "SetColor": lambda rng: [number(rng) for _ in range(4)], "setcolor": lambda rng: [number(rng) for _ in range(4)],
       "SetState": lambda rng: ["On", yes(rng)], "SetEnabled": lambda rng: [yes(rng)], "ResetCurrentState": lambda rng: [yes(rng)],
       "CleanSortKeyOverride": lambda rng: [yes(rng)], "SetSortKeyOverride": lambda rng: [rng.choice([2.5, -1.5, 7.49, 3e9, -3e9]), yes(rng)],
       "InterpolatePosTo": lambda rng: [number(rng) for _ in range(3)], "ScrollUp": lambda rng: [number(rng), number(rng)],
       "InterpolateAngTo": lambda rng: [number(rng), number(rng)], "Shake": lambda rng: [rng.choice(["s", ""]), number(rng), number(rng)],
       "SetEventHandler": lambda rng: [rng.choice(["Selected", "ActivateReleased", "", "NoSuchEvent"]), "Menu.OnIt"]}
OF_CONTAINERS = {"DestroyChildrenWithoutPreffix": lambda rng: [rng.choice(["One", "T", "", "X"])], "DestroyChildren": lambda rng: [],
                 "GetNumChildren": lambda rng: [], "LogChildren": lambda rng: [], "FindChild": lambda rng: [rng.choice(["One", "Leaf", "", "Box.One"])],
                 "FindDescendant": lambda rng: [rng.choice(["One", "Leaf", "", "Box.One"])], "SetEnabled": lambda rng: [yes(rng)], "NoSuchCall": lambda rng: []}


def given(rng, right):
    """Three times the right values, then ones of other types, then too many for the original to pass on."""
    return [*(pack(right(rng)) for _ in range(3)), pack([True, 1.0, "a"]), None]


def call_test(address):
    return tested(address, "return call(w, a, b, d);", takes=("pointer", "u32", "pointer", "u32", "pointer"), names="abed", returns="u32", calls=CALLS,
                  delete=AT_ONCE["delete"], before=begins, more_glue=GLUE)


@call_test(0x004A7010)
def call_on_a_widget_004A7010(rng):
    for name, right in OWN.items():
        for arguments in given(rng, right):
            one = widget(rng, "One", "Listening")
            made = rng.sample(MAKERS, rng.randrange(3))
            one.rows[0].update(m_effect_count=len(made), m_effects=[*(m(rng, one) for m in made), *[None] * (3 - len(made))])
            yield Case(one, hashed(name), arguments, 0x1234, None, uses=[container(rng, "Root", [one]), names()])
    for left, top, right, bottom in ((-1, -1, 1, 1), (0, 0, 1, 1), (-1, -1, 0, 0), (0.1, -1, 1, 1), (-1, 0.1, 1, 1), (-1, -1, -0.1, 1), (-1, -1, 1, -0.1)):
        one = widget(rng, "One", "Listening", m_out_of_date=False)     # the point the original looks at is at 0.25, 0.5
        one.rows[0]["m_worked_out"].update(m_across=0, m_down=0, m_angle=0.0, m_position=[0.5, 0.75], m_size=[0.5, 0.25], m_scale=[1.0, 2.0])
        yield Case(one, hashed("IsCenterInAABB"), pack([0.25 + left, 0.5 + top, 0.25 + right, 0.5 + bottom]), 0x1234, None, uses=[names()])


@call_test(0x004F0854)
def call_on_a_container_004F0854(rng):
    for name, right in OF_CONTAINERS.items():
        for arguments in given(rng, right):
            all_ = tree(rng)
            yield Case(all_[rng.choice(["Root", "Box"])], hashed(name), arguments, 0x1234, None, uses=[all_["Root"], names()])
    for to, name, what in (("Root", "New", "there"), ("Empty", "New", "there"), ("Box", "One", "there"), ("Box", "New", "gone"), ("Box", "New", "none"),
                           ("Box", "New", "too many")):
        all_ = tree(rng)
        child = widget(rng, name)
        link = None if what == "none" else Object("Link", users=1, object=None if what == "gone" else child)
        yield Case(all_[to], hashed("AddChild"), None if what == "too many" else pack([None]), 0x1234, link, uses=[all_["Root"], child, names()])
