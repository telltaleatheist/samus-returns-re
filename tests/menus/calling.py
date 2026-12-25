"""What the tests of calls by name share: values as a script passes them, and what comes back."""
import struct

from base.named_values import stream
from engine.calls import PAGE
from harness.differential import Object
from menus.names import hashed
from menus.widgets import AT_ONCE

GLUE = '#include "game/base/memory_stream.h"\n#include "game/menus/effects.h"\n' + """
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
    if (const auto* it = std::get_if<Vector2>(&answer)) note("gives x %08X y %08X", shown(it->x), shown(it->y));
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
        calls.note("gives " + " ".join(f"{n} {by_name.pop(hashed(n)):08X}" for n in (("x", "y") if count == 2 else ("x0", "y0", "x1", "y1"))))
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


CALLS = {**AT_ONCE["calls"], 0x227890: gives, 0x22EA44: gives_widget, 0x316968: script_handler, 0x4F3C74: lambda calls: calls.reg("r0"),
         0x1CA378: add_handler}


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
