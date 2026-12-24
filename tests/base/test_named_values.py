"""Values kept by name, and the stream they lie in, against the original's."""
import struct
from zlib import crc32

from engine.calls import Calls
from harness.differential import Array, Block, Case, Name, Object, differential
from harness.floats import SPECIAL
from harness.heap import Heap
from harness.names import Names

STREAM = ["src/game/base/memory_stream.cpp"]
SOURCES = ["src/game/base/list.cpp", "src/game/base/named_values.cpp", "src/game/base/string.cpp", *STREAM]
STREAMS = """
#include "game/base/memory_stream.h"
using namespace msr;
"""
VALUES = """
#include "game/base/named_values.h"
using namespace msr;
"""
WORDS = ["Walk", "Run", "Idle", "Jump", "Turn", "Fall", "Stop", "Wait", "Hide", "Look", "Aim", "Fire"]


def hashed(word):
    return crc32(word.encode()) ^ 0xFFFFFFFF


# --- the stream ---
def stream(data, place=0):
    return {"place_": place, "data_": Block(data) if data is not None else None, "size_": len(data or b"")}


def streams(rng):
    yield stream(None)
    for size in (1, 4, 7, 0x100, 0x130):
        for place in sorted({0, 1, size // 2, size - 1, size}):
            yield stream(rng.randbytes(size), place)


@differential(0x001D1240, takes=["pointer", "u32", "u32"], returns="bool", sources=STREAM, additions=[Heap()], glue=STREAMS + """
extern "C" bool ours(MemoryStream* it, uint32_t place, uint32_t) { return it->move_to(place); }""")
def stream_move_001D1240(rng):
    for made in streams(rng):
        for place in (0, 1, made["size_"], max(made["size_"], 1) - 1, made["size_"] + 1, 0xFFFFFFFF):
            yield Case(Object("MemoryStream", **made), place, 0)


@differential(0x001D1378, takes=["pointer", "pointer", "u32", "u32"], returns="u32", sources=STREAM, additions=[Heap()], glue=STREAMS + """
extern "C" uint32_t ours(MemoryStream* it, const void* bytes, uint32_t size, uint32_t count) { return it->write(bytes, size * count); }""")
def stream_write_001D1378(rng):
    for made in streams(rng):
        for size, count in ((1, 1), (4, 1), (1, 9), (0x100, 1), (3, 0)):
            if made["data_"] or count:      # else both ask for a block of 0 bytes, which the harness can't compare
                yield Case(Object("MemoryStream", **made), Block(rng.randbytes(max(size * count, 1))), size, count)


@differential(0x001E4C84, takes=["pointer", "u32", "u32"], returns="u32", sources=STREAM, additions=[Heap()], glue=STREAMS + """
extern "C" uint32_t ours(MemoryStream* it, uint32_t value, uint32_t count) { return it->fill(uint8_t(value), count); }""")
def stream_fill_001E4C84(rng):
    for made in streams(rng):
        for count in (1, 4, 0xFF):
            yield Case(Object("MemoryStream", **made), rng.choice((0, 0, 7)), count)


@differential(0x00191854, takes=["pointer", "pointer", "u32", "u32"], returns="u32", sources=STREAM, additions=[Heap()], glue=STREAMS + """
extern "C" uint32_t ours(MemoryStream* it, void* out, uint32_t size, uint32_t count) { return it->read(out, size * count); }""")
def stream_read_00191854(rng):
    for made in streams(rng):
        for size, count in ((1, 1), (4, 1), (1, 9), (0x100, 1), (3, 0)):
            yield Case(Object("MemoryStream", **made), Block(rng.randbytes(max(size * count, 1))), size, count)


# The original leaves a text of 256 characters without an end; ours has one more character for it, which isn't compared.
@differential(0x001D1318, takes=["pointer", "pointer"], returns="void", sources=STREAM, additions=[Heap()], glue=STREAMS + """
#include <cstring>
extern "C" void ours(MemoryStream* it, char* out) {
    char text[MemoryStream::kText + 1];
    it->read_text(text);
    const size_t length = std::strlen(text);
    std::memcpy(out, text, length < MemoryStream::kText ? length + 1 : length);
}""")
def stream_read_text_001D1318(rng):
    for made in streams(rng):
        yield Case(Object("MemoryStream", **made), Block(bytes(0x110)))
    for length in (0, 1, 20, 0xFE, 0xFF, 0x100, 0x120):
        for tail in (b"", b"\0", b"\0more"):
            yield Case(Object("MemoryStream", **stream(b"12" + bytes(rng.randrange(1, 256) for _ in range(length)) + tail, 2)), Block(bytes(0x110)))


@differential(0x001D1414, takes=["pointer"], returns="void", sources=STREAM, additions=[Heap()], glue=STREAMS + """
extern "C" void ours(MemoryStream* it) {
    it->~MemoryStream();
    reinterpret_cast<uint8_t**>(it)[2] = nullptr;   // the original leaves 0 there, which nothing can read of ours
}""")
def stream_destroy_001D1414(rng):
    for made in streams(rng):
        yield Case(Object("MemoryStream", **made))


# --- the values ---
def value(rng, kind):
    if kind == "b":
        return bytes([rng.getrandbits(1)])
    if kind == "s":
        text = bytes(rng.randrange(0x20, 0x7F) for _ in range(rng.choice((0, 3, 30, 0xFF))))     # not 0x100: FIX (A), docs/fixes.md
        return text.ljust(0x100, b"\0")
    return rng.choice((rng.randbytes(4), struct.pack("<i", rng.randrange(-99, 99)) if kind == "i" else struct.pack("<f", rng.uniform(-9, 9))))


def values(rng, count, room=None, kinds="bfis", names=None):
    """A table with the first `count` words. Of these, those in `names` keep their name too."""
    entries, data = [], b""
    for word in WORDS[:count]:
        kind = rng.choice(kinds)
        entries.append({"id": hashed(word), "place": len(data), "kind": ord(kind)})
        data += value(rng, kind)
    names = [w for w in WORDS[:count] if rng.random() < 0.7] if names is None else names
    room = room if room is not None else (count + 9) // 10 * 10
    kept = (len(names) + 9) // 10 * 10
    blank = {"id": 0, "place": 0, "kind": 0}
    return {
        "entries_": {"data_": Array("NamedValues::Entry", entries + [blank] * (room - count)) if room else None, "count_": count, "room_": room,
                     "step_": 10, "grows_on_access_": True},
        "names_": {"data_": Array("StringId", [{"": w} for w in names + [None] * (kept - len(names))]) if kept else None, "count_": len(names),
                   "room_": kept, "step_": 10, "grows_on_access_": True},
        "values_": stream(data if count else None, rng.randrange(len(data) + 1)),
    }


def tables(rng):
    """Each table with a word to look for: in it, or new."""
    for count in (0, 1, 2, 5, 9, 10, 11):
        for _ in range(12):
            yield Object("NamedValues", **values(rng, count)), rng.choice(WORDS[:count + 1])


TABLES = dict(sources=SOURCES, additions=[Names(), Heap()])


def drawn_text(rng):
    return Block(bytes(rng.randrange(1, 256) for _ in range(rng.choice((0, 1, 30, 0xFE, 0xFF, 0x100, 0x120)))) + b"\0")


@differential(0x00218A3C, takes=["pointer", "pointer", "u32"], returns="void", **TABLES, glue=VALUES + """
extern "C" void ours(NamedValues* it, const StringId* name, uint32_t value) { it->set(*name, value != 0); }""")
def set_bool_00218A3C(rng):
    for table, word in tables(rng):
        yield Case(table, Name(word), rng.getrandbits(1))


@differential(0x001DCE6C, takes=["pointer", "pointer", "f32"], returns="void", **TABLES, glue=VALUES + """
extern "C" void ours(NamedValues* it, const StringId* name, float value) { it->set(*name, value); }""")
def set_float_001DCE6C(rng):
    for table, word in tables(rng):
        yield Case(table, Name(word), rng.choice(SPECIAL + [1.5]))


@differential(0x001F7B8C, takes=["pointer", "pointer", "pointer"], returns="void", **TABLES, glue=VALUES + """
extern "C" void ours(NamedValues* it, const StringId* name, const char* text) { it->set(*name, text); }""")
def set_text_001F7B8C(rng):
    for table, word in tables(rng):
        yield Case(table, Name(word), drawn_text(rng))


def id_of(word):
    return Block(struct.pack("<I", hashed(word)))


@differential(0x006BC7DC, takes=["pointer", "pointer", "u32"], returns="void", **TABLES, glue=VALUES + """
extern "C" void ours(NamedValues* it, const uint32_t* id, uint32_t value) { it->set(*id, value != 0); }""")
def set_bool_by_id_006BC7DC(rng):
    for table, word in tables(rng):
        yield Case(table, id_of(word), rng.getrandbits(1))


@differential(0x006BC88C, takes=["pointer", "pointer", "f32"], returns="void", **TABLES, glue=VALUES + """
extern "C" void ours(NamedValues* it, const uint32_t* id, float value) { it->set(*id, value); }""")
def set_float_by_id_006BC88C(rng):
    for table, word in tables(rng):
        yield Case(table, id_of(word), rng.choice(SPECIAL + [1.5]))


@differential(0x0057C8E8, takes=["pointer", "pointer", "pointer"], returns="void", **TABLES, glue=VALUES + """
extern "C" void ours(NamedValues* it, const uint32_t* id, const char* text) { it->set(*id, text); }""")
def set_text_by_id_0057C8E8(rng):
    for table, word in tables(rng):
        yield Case(table, id_of(word), drawn_text(rng))


# --- numbers, set where a blackboard does it: ours by what the table gives, in a section of the test's own ---
def section_given(calls):
    """0x001C5428 finds the section, or makes it."""
    return calls.there(calls.case.uses[0])


SECTION = VALUES + """
namespace msr::test {
struct Section {
    void* owner;            // +0x00
    NamedValues values;     // +0x04
    uint8_t changed;        // +0x58
};
template <class Name> void set(Section* it, const Name& name, uint32_t id, int32_t value) {
    int32_t was;
    if (it->values.get(id, &was) && was == value) return;
    it->values.set(name, value);
    it->changed = 1;
}
}
void calls_during(const char*) {}
"""
BOARD = Block(bytes(0x80))
IN_SECTION = dict(sources=SOURCES, additions=[Calls({0x001C5428: section_given}), Names(), Heap()])


def sections(rng):
    for table, word in tables(rng):
        members = table.rows[0]
        section = Object("test::Section", owner=None, values=members, changed=0)
        value = rng.randbytes(4)
        for entry in members["entries_"]["data_"].rows if members["entries_"]["data_"] else ():
            if entry["id"] == hashed(word) and rng.random() < 0.5:   # what is there already
                value = members["values_"]["data_"].data[entry["place"]:][:4].ljust(4, b"\0")
        yield section, word, value


@differential(0x001DB444, takes=["pointer", "pointer", "pointer", "pointer", "pointer"], returns="void", **IN_SECTION, glue=SECTION + """
extern "C" void ours(void*, void*, const StringId* name, const int32_t* value, test::Section* it) { test::set(it, *name, name->hash(), *value); }""")
def set_int_001DB444(rng):
    for section, word, value in sections(rng):
        yield Case(BOARD, None, Name(word), Block(value), section, uses=[section])


@differential(0x006A5A4C, takes=["pointer", "pointer", "u32", "pointer", "pointer"], returns="void", **IN_SECTION, glue=SECTION + """
extern "C" void ours(void*, void*, uint32_t id, const int32_t* value, test::Section* it) { test::set(it, id, id, *value); }""")
def set_int_by_id_006A5A4C(rng):
    for section, word, value in sections(rng):
        yield Case(BOARD, None, hashed(word), Block(value), section, uses=[section])


@differential(0x001D412C, takes=["pointer", "pointer"], returns="void", **TABLES, glue="""
#define private public
""" + VALUES + """
extern "C" void ours(NamedValues* it, const StringId* name) { it->keep(*name); }""")
def keep_name_001D412C(rng):
    for count in (0, 1, 9, 10, 11):
        for word in (WORDS[0], WORDS[max(count - 1, 0)], WORDS[count]):
            yield Case(Object("NamedValues", **values(rng, count, names=WORDS[:count])), Name(word))


@differential(0x001D988C, takes=["pointer", "pointer", "pointer"], returns="bool", **TABLES, glue=VALUES + """
extern "C" bool ours(NamedValues* it, const StringId* name, float* out) { return it->get_number(*name, out); }""")
def get_number_001D988C(rng):
    for _ in range(4):
        for table, word in tables(rng):
            yield Case(table, Name(word), Block(rng.randbytes(4)))


@differential(0x0057CA80, takes=["pointer", "u32"], returns="pointer", **TABLES, glue=VALUES + """
extern "C" void* ours(void* room, uint32_t) { return new (room) NamedValues; }""")
def make_values_0057CA80(_rng):
    yield Case(Object("NamedValues"), 0x3D)


@differential(0x00194DDC, takes=["pointer"], returns="void", **TABLES, glue=VALUES + """
extern "C" void ours(NamedValues* it) {
    it->~NamedValues();
    // The original leaves 0 in these, which nothing can read of ours.
    for (uint32_t* list : {reinterpret_cast<uint32_t*>(it), reinterpret_cast<uint32_t*>(reinterpret_cast<char*>(it) + sizeof(List<StringId>))})
        list[2] = list[3] = 0;
    reinterpret_cast<uint8_t**>(reinterpret_cast<char*>(it) + 2 * sizeof(List<StringId>))[2] = nullptr;
}""")
def destroy_values_00194DDC(rng):
    for table, _ in tables(rng):
        yield Case(table)


# --- handing one over to a widget: its functions for each kind, by the vtable of one of the game's ---
WIDGET = 0x006E4FF0


def told(name, kind):
    def call(calls):
        at = calls.reg("r2")
        shown = {"b": lambda: f"{calls.byte(at):08X}", "s": lambda: calls.string(at)}.get(kind, lambda: f"{calls.word(at):08X}")()
        calls.note(f"{name} {calls.reg('r1'):08X} {shown}")
        return calls.given("set")
    return call


WIDGETS = Calls({0x004A6008: told("bool", "b"), 0x004A6480: told("int", "i"), 0x004A6EE0: told("float", "f"), 0x004F0854: told("text", "s")})


@differential(0x0013A868, takes=["pointer", "pointer"], returns="bool", sources=SOURCES, additions=[WIDGETS, Names(), Heap()], glue=VALUES + """
namespace msr::test {
struct Place {
    NamedValues* values;                 // +0x00
    const NamedValues::Entry* entry;     // +0x04
};
struct Widget {
    bool set_property(uint32_t id, bool value) { note("bool %08X %08X", id, shown(value)); return given("set") != 0; }
    bool set_property(uint32_t id, int32_t value) { note("int %08X %08X", id, shown(value)); return given("set") != 0; }
    bool set_property(uint32_t id, float value) { note("float %08X %08X", id, shown(value)); return given("set") != 0; }
    bool set_property(uint32_t id, const String& value) { note("text %08X %s", id, shown(value)); return given("set") != 0; }
};
}
void calls_during(const char*) {}
extern "C" bool ours(void*, test::Place* place) {
    test::Widget widget;
    return place->values->hand_over(*place->entry, widget);
}""")
def hand_over_0013A868(rng):
    for count in (1, 3, 10):
        for _ in range(40):
            table = values(rng, count, kinds="bfis" if rng.random() < 0.9 else "uc")
            entry = rng.choice(table["entries_"]["data_"].rows[:count])
            yield Case(Block(struct.pack("<I", WIDGET)), Object("test::Place", values=Object("NamedValues", **table), entry=Object("NamedValues::Entry", **entry)),
                       answers={"set": [rng.getrandbits(1)]})
