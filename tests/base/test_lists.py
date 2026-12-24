"""The engine's list against copies of the original's, for the kinds of element that differ: plain numbers, pointers, names,
strings, and small classes that hold some of these."""
import functools
from zlib import crc32

from harness.differential import Array, Block, Case, Global, Object, Pointers, differential
from harness.heap import Heap
from harness.names import Names

STRINGS = ["src/game/base/string.cpp", "src/game/base/string_id.cpp"]
SOURCES = ["src/game/base/list.cpp"]
TYPES = """
#include "game/base/list.h"
#include "game/base/string.h"
#include "game/base/string_id.h"
namespace msr::test {
struct Thing { uint32_t value; };                            // +0x00
// What 0x1EDF40 holds: a number and a byte, both 0 in an empty one.
struct Marked {
    uint32_t value = 0;                                      // +0x00
    uint8_t mark = 0;                                        // +0x04
    // +0x05 not kept, 3 bytes: padding, which only the original's copies of whole words carry along
};
struct Key {
    uint32_t id;                                             // +0x00
    uint32_t place;                                          // +0x04
    uint8_t kind;                                            // +0x08
};
struct Three { uint32_t v[3]; };                             // +0x00
struct Named { StringId name; };                             // +0x00
struct Numbered {
    uint32_t id;                                             // +0x00
    StringId name;                                           // +0x04
};
struct Flagged {
    uint32_t id;                                             // +0x00
    uint8_t flag;                                            // +0x04
    StringId name;                                           // +0x08
};
struct Text { String text; };                                // +0x00
struct Watched {
    uint32_t other;                                          // +0x18
    List<uint32_t> list;                                     // +0x1C
};
struct Threes { List<Three> list; };                         // +0x08
struct Loaded { List<Numbered> list; };                      // +0x08
struct Registry { uint32_t count; };                         // +0x18
Registry* s_registry;                                        // @ 0x0076F338
}
using namespace msr;
using namespace msr::test;
"""
# The original leaves 0 in a dead list's count and room, which nothing can read of ours.
GONE = """
void gone(void* list) { static_cast<uint32_t*>(list)[2] = static_cast<uint32_t*>(list)[3] = 0; }"""
NUMBERS, TEXTS = [Heap()], [Names(), Heap()]
WORDS = ("Walk", "", "Run", "Idle", "Walk", "Jump", "Turn")


def lists(type, elements, steps=(0, 1, 4, 10)):
    """Lists of every shape: (makes the list, its count, its room, its step, whether it grows on access). elements(room, count) is its block."""
    def make(count, room, step, grows):
        return Object(f"List<{type}>", data_=elements(room, count) if room else None, count_=count, room_=room, step_=step, grows_on_access_=grows)
    for room in (0, 1, 2, 4, 5, 10):
        for count in sorted({0, room // 2, max(room - 1, 0), room}):
            for step in steps:
                for grows in (False, True):
                    yield functools.partial(make, count, room, step, grows), count, room, step, grows


def words(rng):
    return lambda room, count: Block(b"".join(rng.randrange(1 << 32).to_bytes(4, "little") for _ in range(room)))


def rows(type, make):
    """The room past the count holds nothing a list made: names are released there, as when their last element went."""
    return lambda room, count: Array(type, [make(i, i < count) for i in range(room)])


def named(i, live):
    return {"name": WORDS[i % len(WORDS)] if live else None}


def flagged(i, live):
    return {"id": 100 + i, "flag": i, **named(i, live)}


def text(i, live):
    word = f"text {i}".encode()
    if not live or i == 1:
        return {"text": {"text_": None, "length_": 0, "hash_": 0xFFFFFFFF}}
    return {"text": {"text_": Block(word + b"\0"), "length_": len(word), "hash_": crc32(word) ^ 0xFFFFFFFF}}


def can_append(count, room, step):
    return count < room or step


# --- adding one ---
@differential(0x006B2DBC, takes=["pointer", "pointer"], returns="void", sources=SOURCES, additions=NUMBERS, glue=TYPES + """
extern "C" void ours(List<uint32_t>* list, const uint32_t* value) { list->append(*value); }""")
def appends_a_number_006B2DBC(rng):
    for make, count, room, step, _ in lists("unsigned int", words(rng)):
        if can_append(count, room, step):
            yield Case(make(), Block(rng.randbytes(4)))


@differential(0x006B2DBC, takes=["pointer", "pointer"], returns="void", sources=SOURCES, additions=NUMBERS, glue=TYPES + """
extern "C" void ours(List<Thing*>* list, Thing* const* value) { list->append(*value); }""")
def appends_a_pointer_006B2DBC(rng):
    things = [Object("Thing", value=i) for i in range(3)]
    for make, count, room, step, _ in lists("msr::test::Thing *", lambda room, count: Pointers([[*things, None][i % 4] for i in range(room)])):
        if can_append(count, room, step):
            yield Case(make(), Pointers([rng.choice([*things, None])]))


@differential(0x001DB920, takes=["pointer", "pointer"], returns="void", sources=SOURCES, additions=NUMBERS, glue=TYPES + """
extern "C" void ours(List<Key>* list, const Key* value) { list->append(*value); }""")
def appends_a_key_001DB920(rng):
    def key(i, live):
        return {"id": rng.randrange(1 << 32), "place": i, "kind": 98 + i}
    for make, count, room, step, _ in lists("msr::test::Key", rows("test::Key", key)):
        if can_append(count, room, step):
            yield Case(make(), Object("test::Key", **key(20, True)))


@differential(0x002140E0, takes=["pointer", "pointer"], returns="void", sources=SOURCES, additions=TEXTS, glue=TYPES + """
extern "C" void ours(List<Flagged>* list, const Flagged* value) { list->append(*value); }""")
def appends_a_class_with_a_name_002140E0(rng):
    for make, count, room, step, _ in lists("msr::test::Flagged", rows("Flagged", flagged)):
        if can_append(count, room, step):
            yield Case(make(), Object("Flagged", id=7, flag=1, name=rng.choice(["Walk", "New", ""])))


# --- making room ---
def rooms(count, room):
    return {0, count, room, room + 1, room + 7}


@differential(0x0015A8E4, takes=["pointer", "u32"], returns="void", sources=SOURCES, additions=NUMBERS, glue=TYPES + """
extern "C" void ours(List<uint32_t>* list, uint32_t room) { list->reserve(room); }""")
def reserves_numbers_0015A8E4(rng):
    for make, count, room, _, _ in lists("unsigned int", words(rng), steps=(4,)):
        for wanted in rooms(count, room):
            yield Case(make(), wanted)


@differential(0x001DBD18, takes=["pointer", "u32"], returns="void", sources=SOURCES, additions=TEXTS, glue=TYPES + """
extern "C" void ours(List<Named>* list, uint32_t room) { list->reserve(room); }""")
def reserves_names_001DBD18(rng):
    for make, count, room, _, _ in lists("msr::test::Named", rows("Named", named), steps=(4,)):
        for wanted in rooms(count, room):
            yield Case(make(), wanted)


@differential(0x001C2580, takes=["pointer", "u32"], returns="void", sources=SOURCES + STRINGS, additions=NUMBERS, glue=TYPES + """
extern "C" void ours(List<Text>* list, uint32_t room) { list->reserve(room); }""")
def reserves_strings_001C2580(rng):
    for make, count, room, _, _ in lists("msr::test::Text", rows("Text", text), steps=(4,)):
        for wanted in rooms(count, room):
            yield Case(make(), wanted)


# --- setting how many there are ---
@differential(0x001EDE38, takes=["pointer", "u32"], returns="void", sources=SOURCES, additions=NUMBERS, glue=TYPES + """
extern "C" void ours(List<Marked>* list, uint32_t count) { list->resize(count); }""")
def resizes_numbers_001EDE38(rng):
    for make, count, room, _, _ in lists("msr::test::Marked", rows("Marked", lambda i, live: {"value": rng.randrange(1 << 32), "mark": i}), steps=(4,)):
        for wanted in rooms(count, room):
            yield Case(make(), wanted)


@differential(0x001C2860, takes=["pointer", "u32"], returns="void", sources=SOURCES, additions=TEXTS, glue=TYPES + """
extern "C" void ours(List<Named>* list, uint32_t count) { list->resize(count); }""")
def resizes_names_001C2860(rng):
    for make, count, room, _, _ in lists("msr::test::Named", rows("Named", named), steps=(4,)):
        for wanted in rooms(count, room):
            yield Case(make(), wanted)


# --- reading one, which may make the list longer ---
def places(make, count, room, step, grows):
    """Indices a list answers for: any when it grows, else up to its room (past that, FIX (A) in docs/fixes.md)."""
    for index in {0, max(count - 1, 0), count, count + 1, room, room + 1, room + 2 * step + 3}:
        if grows or index < room:
            yield Case(make(), index)


@differential(0x001EDF40, takes=["pointer", "u32"], returns="pointer", sources=SOURCES, additions=NUMBERS, glue=TYPES + """
extern "C" void* ours(List<Marked>* list, uint32_t index) { return &(*list)[index]; }""")
def reads_a_number_001EDF40(rng):
    for shape in lists("msr::test::Marked", rows("Marked", lambda i, live: {"value": rng.randrange(1 << 32), "mark": i})):
        yield from places(*shape)


@differential(0x001EDF40, takes=["pointer", "u32"], returns="void", sources=SOURCES, additions=NUMBERS, glue=TYPES + """
extern "C" void ours(List<Marked>* list, uint32_t index) { (*list)[index]; }""")
def reads_place_minus_1_001EDF40(rng):
    """What it leaves of the list. The answer isn't compared: the original's is a place before the block (FIX (A), docs/fixes.md)."""
    for make, *_ in lists("msr::test::Marked", rows("Marked", lambda i, live: {"value": rng.randrange(1 << 32), "mark": i})):
        yield Case(make(), 0xFFFFFFFF)


@differential(0x001DBB64, takes=["pointer", "u32"], returns="pointer", sources=SOURCES, additions=NUMBERS, glue=TYPES + """
extern "C" void* ours(List<Thing*>* list, uint32_t index) { return &(*list)[index]; }""")
def reads_a_pointer_001DBB64(rng):
    things = [Object("Thing", value=i) for i in range(3)]
    for shape in lists("msr::test::Thing *", lambda room, count: Pointers([[*things, None][i % 4] for i in range(room)])):
        yield from places(*shape)


# --- copying a whole list ---
def pairs(type, elements):
    """A list to copy into, and one to copy from."""
    others = [o for o in lists(type, elements, steps=(0, 4)) if o[2] in (0, 2, 5)]
    for i, (make, *_) in enumerate(lists(type, elements, steps=(0, 10))):
        yield make(), others[i % len(others)][0]()
    both = others[-1][0]()
    yield both, both


@differential(0x001DBDE4, takes=["pointer", "pointer"], returns="pointer", sources=SOURCES, additions=TEXTS, glue=TYPES + """
extern "C" void* ours(void* room, const List<Named>* other) { return new (room) List<Named>(*other); }""")
def copies_names_001DBDE4(rng):
    for _, other in list(pairs("msr::test::Named", rows("Named", named)))[:-1]:
        yield Case(Object("List<msr::test::Named>"), other)


@differential(0x001C28C8, takes=["pointer", "pointer"], returns="pointer", sources=SOURCES, additions=TEXTS, glue=TYPES + """
extern "C" void* ours(List<Named>* list, const List<Named>* other) { return &(*list = *other); }""")
def assigns_names_001C28C8(rng):
    for pair in pairs("msr::test::Named", rows("Named", named)):
        yield Case(*pair)


@differential(0x006B13A4, takes=["pointer", "pointer"], returns="pointer", sources=SOURCES + STRINGS, additions=NUMBERS, glue=TYPES + """
extern "C" void* ours(List<Text>* list, const List<Text>* other) { return &(*list = *other); }""")
def assigns_strings_006B13A4(rng):
    for pair in pairs("msr::test::Text", rows("Text", text)):
        yield Case(*pair)


# --- destroying one ---
@differential(0x006B3710, takes=["pointer"], returns="pointer", sources=SOURCES, additions=NUMBERS, glue=TYPES + GONE + """
extern "C" void* ours(List<uint32_t>* list) { list->~List(); gone(list); return list; }""")
def destroys_numbers_006B3710(rng):
    for make, *_ in lists("unsigned int", words(rng), steps=(4,)):
        yield Case(make())


@differential(0x001C262C, takes=["pointer"], returns="pointer", sources=SOURCES + STRINGS, additions=NUMBERS, glue=TYPES + GONE + """
extern "C" void* ours(List<Text>* list) { list->~List(); gone(list); return list; }""")
def destroys_strings_001C262C(rng):
    for make, *_ in lists("msr::test::Text", rows("Text", text), steps=(4,)):
        yield Case(make())


# --- taking one out: functions of the game that hold this code inline ---
def inside(type, elements):
    for make, count, room, step, grows in lists(type, elements, steps=(4,)):
        yield make().rows[0], count


@differential(0x00195DE4, takes=["pointer", "u32"], returns="void", sources=SOURCES, additions=NUMBERS, glue=TYPES + """
extern "C" void ours(Watched* it, uint32_t value) { it->list.remove(value); }""")
def removes_a_number_00195DE4(rng):
    def few(room, count):          # with some twice: only the first goes
        return Block(b"".join((i % 4).to_bytes(4, "little") for i in range(room)))
    for value in range(5):
        for list, count in inside("unsigned int", few):
            yield Case(Object("Watched", other=0, list=list), value)


@differential(0x001B6534, takes=["pointer", "pointer"], returns="void", sources=SOURCES, additions=NUMBERS, glue=TYPES + """
extern "C" void ours(Threes* it, const Three* like) {
    uint32_t i = 0;
    while (i < it->list.size() && !(it->list[i].v[2] == like->v[2] && it->list[i].v[0] == like->v[0])) ++i;
    it->list.remove_at(i);
}""")
def removes_three_numbers_001B6534(rng):
    for value in range(4):
        for list, count in inside("msr::test::Three", rows("Three", lambda i, live: {"v": [i % 3, 50 + i, 7]})):
            yield Case(Object("Threes", list=list), Object("Three", v=[value, 0, 7]))


# The registry it asks about the element first is empty here.
@differential(0x005DF78C, takes=["pointer", "u32"], returns="void", sources=SOURCES, additions=TEXTS, glue=TYPES + """
extern "C" void ours(Loaded* it, uint32_t index) { it->list.remove_at(index); }""")
def removes_a_class_with_a_name_005DF78C(rng):
    registry = Global("s_registry", value=Object("Registry", count=0))
    for list, count in inside("msr::test::Numbered", rows("Numbered", lambda i, live: {"id": 100 + i, **named(i, live)})):
        for index in {0, 1, count // 2, max(count - 1, 0), count, count + 3}:
            yield Case(Object("Loaded", list=list), index, uses=[registry])
