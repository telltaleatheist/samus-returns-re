"""The blackboards against the original's: sections, values, packages, and copying from one to another."""
import struct

from base.named_values import WORDS, drawn_text, hashed, id_of, stream, value
from engine.calls import Calls
from harness.differential import Array, Block, Case, Global, Name, Object, Pointers, differential
from harness.floats import SPECIAL, bits
from harness.heap import Heap
from harness.names import Names

SOURCES = ["src/game/base/list.cpp", "src/game/base/memory_stream.cpp", "src/game/base/named_values.cpp", "src/game/base/string.cpp",
           "src/game/engine/blackboard.cpp"]
USED = dict(sources=SOURCES, additions=[Names(), Heap()])
BOARD = """
#include <vector>
#include "game/engine/blackboard.h"
using namespace msr;
using namespace msr::game;
// Made here, as the header alone only points to them.
template struct msr::TableNode<uint32_t, uint32_t>;
template struct msr::TableNode<StringId, SectionPackage*>;
"""
SECTIONS = ["PLAYER", "GAME", "MAP", "ITEMS", "BOSSES", "s010", "s020", "s030", "s040", "s050", "s060", "s070"]
PACKAGES = ["common", "maps", "other"]
BUCKETS = 11


# --- what a case is made of ---
def padded(count):
    return (count + 9) // 10 * 10


def section(rng, word, count):
    """A section with its own name and `count` values."""
    entries, data = [{"id": hashed("ID"), "place": 0, "kind": ord("u")}], struct.pack("<I", hashed(word))
    for name in WORDS[:count]:
        kind = rng.choice("bfis")
        entries.append({"id": hashed(name), "place": len(data), "kind": ord(kind)})
        data += value(rng, kind)
    names = [w for w in WORDS[:count] if rng.random() < 0.7]
    room, kept = padded(len(entries)), padded(len(names))
    return Object("game::Section", package=None, changed=rng.getrandbits(1), values={
        "entries_": {"data_": Array("NamedValues::Entry", entries + [{"id": 0, "place": 0, "kind": 0}] * (room - len(entries))),
                     "count_": len(entries), "room_": room, "step_": 10, "grows_on_access_": True},
        "names_": {"data_": Array("StringId", [{"": w} for w in names + [None] * (kept - len(names))]) if kept else None, "count_": len(names),
                   "room_": kept, "step_": 10, "grows_on_access_": True},
        "values_": stream(data, rng.randrange(len(data) + 1))})


def pairs(items):
    room = padded(len(items))
    return {"values_": Pointers([v for _, v in items] + [None] * (room - len(items)), of="game::Section") if room else None,
            "keys_": Block(struct.pack(f"<{room}I", *(k for k, _ in items), *[0] * (room - len(items)))) if room else None,
            "count_": len(items), "room_": room, "step_": 10}


def table(node, items, hash_of):
    """Its members, for (key, value) added in that order."""
    buckets, nodes = [None] * BUCKETS, []
    for key, held in items:
        at = hash_of(key) % BUCKETS
        made = Object(node, key=key, value=held, next=None, previous=nodes[-1] if nodes else None, next_in_bucket=buckets[at])
        if nodes:
            nodes[-1].rows[0]["next"] = made
        buckets[at] = made
        nodes.append(made)
    return {"count_": len(nodes), "last_": nodes[-1] if nodes else None, "first_": nodes[0] if nodes else None,
            "buckets_": {"data_": Pointers(buckets, of=node), "count_": BUCKETS, "room_": BUCKETS, "step_": 10, "grows_on_access_": True}}


IDS, NAMED = "TableNode<unsigned int, unsigned int>", "TableNode<msr::StringId, msr::game::SectionPackage *>"


def board(rng, count, packages=0, default=False, locked=False, words=SECTIONS, most=3):
    """A blackboard with the first `count` sections; each package names two of all there are, and what is left goes to the last
    package if that is the default."""
    made = Object("game::Blackboard", locked_=locked, file_=text("save"), ending_=text(".bin"))
    all_of = [Object("game::SectionPackage", owner=made, name=PACKAGES[i], changed=0) for i in range(packages)]
    named = [[hashed(w) for w in SECTIONS[i * 2:i * 2 + 2]] for i in range(packages)]
    inside, sections = [[] for _ in all_of], []
    for word in words[:count]:
        it = section(rng, word, rng.randrange(most + 1))
        sections.append((hashed(word), it))
        into = next((i for i, ids in enumerate(named) if hashed(word) in ids), packages - 1 if default else None)
        if into is not None:
            if hashed(word) not in named[into]:
                named[into].append(hashed(word))
            it.rows[0]["package"] = all_of[into]
            inside[into].append((hashed(word), it))
    for package, ids, held in zip(all_of, named, inside):
        package.rows[0].update(ids=table(IDS, [(i, i) for i in ids], lambda key: key), sections=pairs(held))
    made.rows[0].update(sections_=pairs(sections), packages_=table(NAMED, list(zip(PACKAGES, all_of)), hashed),
                        default_package_=all_of[-1] if default else None)
    return made


def text(it):
    if it is None:
        return {"text_": None, "length_": 0, "hash_": 0xFFFFFFFF}
    data = it if isinstance(it, bytes) else it.encode()
    from zlib import crc32
    return {"text_": Block(data + b"\0"), "length_": len(data), "hash_": crc32(data) ^ 0xFFFFFFFF}


ID = Global("Section::s_id_name", value="ID")
SHAPES = [(0, 0, False), (1, 0, False), (3, 0, False), (10, 0, False), (3, 1, False), (5, 2, False), (4, 2, True), (10, 3, True), (11, 1, True)]


def boards(rng, times=1, **more):
    """Each kind of blackboard with a section to look for: in it, or new."""
    for count, packages, default in SHAPES:
        for _ in range(times):
            for word in dict.fromkeys((SECTIONS[0], SECTIONS[max(count - 1, 0)], SECTIONS[count])):
                yield board(rng, count, packages, default, **more), word


# --- making and destroying one ---
@differential(0x00114D0C, takes=["pointer"], returns="pointer", **USED, glue=BOARD + """
extern "C" void* ours(void* room) { return new (room) Blackboard; }""")
def make_blackboard_00114D0C(_rng):
    yield Case(Object("game::Blackboard"))


@differential(0x00114E8C, takes=["pointer"], returns="void", **USED, glue="""
#define private public
""" + BOARD + """
extern "C" void ours(Blackboard* it) {
    it->~Blackboard();
    // The original leaves 0 in these, which nothing can read of ours.
    it->default_package_ = nullptr;
    it->packages_.buckets_.count_ = it->packages_.buckets_.room_ = 0;
}""")
def destroy_blackboard_00114E8C(rng):
    for it, _ in boards(rng):
        yield Case(it)


@differential(0x001C5A30, takes=["pointer", "pointer"], returns="pointer", **USED, glue=BOARD + """
extern "C" void* ours(void* room, const Section* other) { return new (room) Section(*other); }""")
def copy_section_001C5A30(rng):
    for count in (0, 1, 3, 9, 10, 12):
        yield Case(Object("game::Section"), section(rng, "PLAYER", count))


# --- finding ---
@differential(0x001C5428, takes=["pointer", "pointer"], returns="pointer", **USED, glue=BOARD + """
extern "C" void* ours(Blackboard* it, const uint32_t* id) { return &it->section(*id); }""")
def find_section_001C5428(rng):
    for it, word in boards(rng):
        yield Case(it, id_of(word), uses=[ID])


@differential(0x00143368, takes=["pointer", "pointer"], returns="bool", **USED, glue=BOARD + """
extern "C" bool ours(Blackboard* it, const uint32_t* id) { return it->has_section(*id); }""")
def has_section_00143368(rng):
    for it, word in boards(rng):
        yield Case(it, id_of(word))


def asked(rng, times=3, **more):
    for it, word in boards(rng, times, **more):
        yield it, word, rng.choice(WORDS[:4])


@differential(0x001C53C4, takes=["pointer", "pointer", "pointer"], returns="bool", **USED, glue=BOARD + """
extern "C" bool ours(Blackboard* it, const uint32_t* id, const StringId* name) { return it->has_value(*id, *name); }""")
def has_value_001C53C4(rng):
    for it, word, name in asked(rng):
        yield Case(it, id_of(word), Name(name), uses=[ID])


@differential(0x0024B3BC, takes=["pointer", "pointer", "pointer"], returns="u8", **USED, glue=BOARD + """
extern "C" uint8_t ours(Blackboard* it, const uint32_t* id, const StringId* name) { return uint8_t(it->kind_of(*id, *name)); }""")
def kind_of_value_0024B3BC(rng):
    for it, word, name in asked(rng):
        yield Case(it, id_of(word), Name(name), uses=[ID])


@differential(0x001DB0F8, takes=["pointer", "pointer", "pointer", "pointer"], returns="bool", **USED, glue=BOARD + """
extern "C" bool ours(Blackboard* it, const uint32_t* id, const StringId* name, float* out) { return it->get(*id, *name, out); }""")
def get_float_001DB0F8(rng):
    for it, word, name in asked(rng):
        yield Case(it, id_of(word), Name(name), Block(rng.randbytes(4)), uses=[ID])


@differential(0x001C5670, takes=["pointer", "pointer", "pointer", "pointer"], returns="bool", **USED, glue=BOARD + """
extern "C" bool ours(Blackboard* it, const uint32_t* id, const StringId* name, String* out) { return it->get(*id, *name, out); }""")
def get_text_001C5670(rng):
    for it, word, name in asked(rng):
        yield Case(it, id_of(word), Name(name), Object("String", **text(rng.choice((None, "before")))), uses=[ID])


# --- setting ---
def there_already(it, word, name):
    """The bytes from where a value lies, or None."""
    held = it.rows[0]["sections_"]
    keys = struct.unpack(f"<{held['room_']}I", held["keys_"].data)[:held["count_"]] if held["room_"] else ()
    if hashed(word) not in keys:
        return None
    values = held["values_"].rows[keys.index(hashed(word))][""].rows[0]["values"]
    for entry in values["entries_"]["data_"].rows[:values["entries_"]["count_"]]:
        if entry["id"] == hashed(name):
            return values["values_"]["data_"].data[entry["place"]:]
    return None


def setting(rng, size, draw):
    """Half of the time with the value that is there."""
    for it, word, name in asked(rng, 4, locked=rng.random() < 0.05):
        was = there_already(it, word, name)
        yield it, word, name, was[:size].ljust(size, b"\0") if was and rng.random() < 0.5 else draw()


@differential(0x001DB19C, takes=["pointer", "pointer", "pointer", "pointer"], returns="void", **USED, glue=BOARD + """
extern "C" void ours(Blackboard* it, const uint32_t* id, const StringId* name, const uint8_t* value) { it->set(*id, *name, *value != 0); }""")
def set_bool_001DB19C(rng):
    for it, word, name, new in setting(rng, 1, lambda: bytes([rng.getrandbits(1)])):
        yield Case(it, id_of(word), Name(name), Block(bytes([new[0] & 1])), uses=[ID])
    yield Case(board(rng, 3, locked=True), id_of("MAP"), Name("Walk"), Block(b"\1"), uses=[ID])


@differential(0x001DB444, takes=["pointer", "pointer", "pointer", "pointer"], returns="void", **USED, glue=BOARD + """
extern "C" void ours(Blackboard* it, const uint32_t* id, const StringId* name, const int32_t* value) { it->set(*id, *name, *value); }""")
def set_int_001DB444(rng):
    for it, word, name, new in setting(rng, 4, lambda: rng.randbytes(4)):
        yield Case(it, id_of(word), Name(name), Block(new), uses=[ID])
    yield Case(board(rng, 3, locked=True), id_of("MAP"), Name("Walk"), Block(b"1234"), uses=[ID])


@differential(0x006A5A4C, takes=["pointer", "pointer", "u32", "pointer"], returns="void", **USED, glue=BOARD + """
extern "C" void ours(Blackboard* it, const uint32_t* id, uint32_t name, const int32_t* value) { it->set(*id, name, *value); }""")
def set_int_by_id_006A5A4C(rng):
    for it, word, name, new in setting(rng, 4, lambda: rng.randbytes(4)):
        yield Case(it, id_of(word), hashed(name), Block(new), uses=[ID])
    yield Case(board(rng, 3, locked=True), id_of("MAP"), hashed("Walk"), Block(b"1234"), uses=[ID])


@differential(0x001BF7F0, takes=["pointer", "pointer", "pointer", "pointer"], returns="void", **USED, glue=BOARD + """
namespace msr::test {
struct Bytes {
    uint32_t count;          // +0x00
    const uint8_t* data;     // +0x04
};
}
extern "C" void ours(Blackboard* it, const uint32_t* id, const StringId* name, const test::Bytes* bytes) { it->set(*id, *name, {bytes->data, bytes->count}); }""")
def set_bytes_001BF7F0(rng):
    for it, word, name in asked(rng):
        data = rng.randbytes(rng.choice((1, 7, 40, 300)))
        yield Case(it, id_of(word), Name(name), Object("test::Bytes", count=len(data), data=Block(data)), uses=[ID])
    yield Case(board(rng, 3, locked=True), id_of("MAP"), Name("Walk"), Object("test::Bytes", count=1, data=Block(b"1")), uses=[ID])


@differential(0x001C5710, takes=["pointer", "pointer", "pointer"], returns="void", **USED, glue=BOARD + """
extern "C" void ours(Section* it, const StringId* name, const String* text) { it->set_text(*name, *text); }""")
def set_section_text_001C5710(rng):
    for _ in range(12):
        for count in (0, 1, 4, 9, 11):
            it = board(rng, 1, 1, rng.random() < 0.5)
            held = section(rng, SECTIONS[0], count)
            held.rows[0]["package"] = it.rows[0]["packages_"]["first_"].rows[0]["value"] if rng.random() < 0.7 else None
            values = held.rows[0]["values"]
            name, new = rng.choice(WORDS[:count + 1]), drawn_text(rng).data[:-1]
            for entry in values["entries_"]["data_"].rows[:count + 1]:
                if entry["id"] == hashed(name) and entry["kind"] == ord("s") and rng.random() < 0.5:
                    new = values["values_"]["data_"].data[entry["place"]:].split(b"\0")[0]
            yield Case(held, Name(name), Object("String", **text(new)))


# A float is only set in place, here by a script's Blackboard.SetProp.
def lua_text(calls):
    number = calls.reg("r1")
    return calls.there(calls.case.arguments[number])


def lua_number(calls):
    calls.set("s0", calls.word(calls.there(calls.case.arguments[4])))


def set_prop(it, word, name, new):
    """The case for a blackboard that lies in the game object."""
    game = Object("test::Game", now=it.rows[0])
    for package in it.rows[0]["packages_"]["buckets_"]["data_"].rows:
        node = package[""]
        while node:
            node.rows[0]["value"].rows[0]["owner"] = (game, "now")
            node = node.rows[0]["next_in_bucket"]
    return Case(Block(bytes(4)), Block(word.encode() + b"\0"), Block(name.encode() + b"\0"), Block(b"f\0"), Block(new),
                uses=[ID, Global("s_game", value=game)])


@differential(0x0022ACE4, takes=["pointer", "pointer", "pointer", "pointer", "pointer"], returns="void", sources=SOURCES,
              additions=[Calls({0x001E0358: lua_text, 0x0020D4B8: lua_number}), Names(), Heap()], glue=BOARD + """
namespace msr::test {
struct Game {
    // +0x00 not kept, 1192 bytes: the rest of the game object
    Blackboard now;          // +0x4A8
};
Game* s_game;                // @ 0x0076F314
}
void calls_during(const char*) {}
extern "C" void ours(void*, const char* section, const char* name, const char*, const float* value) {
    Blackboard& now = test::s_game->now;
    const uint32_t id = name_hash(section);
    const StringId named(name);
    const char kind = now.kind_of(id, named);
    if (kind == 'n' || kind == 'f') now.set(id, named, *value);
}""")
def set_float_0022ACE4(rng):
    for it, word, name, new in setting(rng, 4, lambda: struct.pack("<I", bits(rng.choice(SPECIAL + [1.5])))):
        if rng.random() < 0.4:                      # just as near as makes no difference, and just not
            near = struct.unpack("<f", new)[0]
            new = struct.pack("<f", near + rng.choice((-1, 1)) * rng.choice((2.0 ** -24, 2.0 ** -23, 2.0 ** -22))) if abs(near) < 1e30 else new
        yield set_prop(it, word, name, new)
    for was in (0.0, 1.0, -0.5):                    # the largest difference that is none, and those beside it
        for apart in (2.0 ** -24, 2.0 ** -23, 2.0 ** -22):
            for new in (was + apart, was - apart):
                it = board(rng, 1, 1, most=0)
                values = it.rows[0]["sections_"]["values_"].rows[0][""].rows[0]["values"]
                values["values_"] = stream(values["values_"]["data_"].data + struct.pack("<f", was))
                values["entries_"]["count_"] = 2
                values["entries_"]["data_"].rows[1] = {"id": hashed("Walk"), "place": 4, "kind": ord("f")}
                yield set_prop(it, SECTIONS[0], "Walk", struct.pack("<f", new))


# --- adding, taking away, copying ---
@differential(0x001A4534, takes=["pointer", "pointer", "pointer"], returns="void", **USED, glue=BOARD + """
extern "C" void ours(Blackboard* it, const uint32_t* id, Section* section) { it->add(*id, section); }""")
def add_section_001A4534(rng):
    for it, word in boards(rng):
        yield Case(it, id_of(word), section(rng, word, 2))


@differential(0x001A47A8, takes=["pointer", "pointer"], returns="void", **USED, glue=BOARD + """
extern "C" void ours(Blackboard* it, const uint32_t* id) { it->remove(*id); }""")
def remove_section_001A47A8(rng):
    for it, word in boards(rng):
        yield Case(it, id_of(word))


@differential(0x0024B5CC, takes=["pointer", "pointer"], returns="void", **USED, glue=BOARD + """
namespace msr::test {
struct IdNode {
    uint32_t id;             // +0x00
    IdNode* next;            // +0x04
};
struct Ids {
    // +0x00 not kept, 8 bytes: the list's vtable and its count
    IdNode* first;           // +0x08
};
}
extern "C" void ours(Blackboard* it, const test::Ids* kept) {
    std::vector<uint32_t> ids;
    for (const auto* node = kept->first; node; node = node->next) ids.push_back(node->id);
    it->remove_all_but(ids);
}""")
def remove_all_but_0024B5CC(rng):
    for it, _ in boards(rng):
        first = None
        for word in rng.sample(SECTIONS, rng.randrange(5)):
            first = Object("test::IdNode", id=hashed(word), next=first)
        yield Case(it, Object("test::Ids", first=first))


@differential(0x001433CC, takes=["pointer"], returns="void", **USED, glue=BOARD + """
extern "C" void ours(Blackboard* it) { it->clear(); }""")
def clear_blackboard_001433CC(rng):
    for it, _ in boards(rng):
        yield Case(it)


@differential(0x0024B4C0, takes=["pointer", "pointer"], returns="void", **USED, glue=BOARD + """
extern "C" void ours(Blackboard* it, const Blackboard* other) { it->copy_from(other); }""")
def copy_blackboard_0024B4C0(rng):
    for it, _ in boards(rng):
        yield Case(it, board(rng, rng.randrange(12), rng.randrange(3)))
    yield Case(board(rng, 3), None)


@differential(0x001A494C, takes=["pointer", "pointer", "u32", "u32"], returns="void", **USED, glue=BOARD + """
extern "C" void ours(Blackboard* it, const Blackboard* other, uint32_t only_changed, uint32_t only_there) {
    using Take = Blackboard::Take;
    it->take_from(other, !only_changed ? Take::kAll : only_there ? Take::kChanged : Take::kChangedAndMissing);
}""")
def take_sections_001A494C(rng):
    for it, _ in boards(rng):
        for changed, there in ((0, 0), (1, 0), (1, 1)):
            words = rng.sample(SECTIONS, 6)
            yield Case(it, board(rng, rng.randrange(7), words=words), changed, there)
    yield Case(board(rng, 3), None, 0, 0)


@differential(0x0024B544, takes=["pointer"], returns="void", **USED, glue=BOARD + """
extern "C" void ours(Blackboard* it) { it->set_changed(); }""")
def set_all_changed_0024B544(rng):
    for it, _ in boards(rng):
        yield Case(it)


# --- packages ---
@differential(0x0024B2C4, takes=["pointer", "pointer", "pointer"], returns="pointer", **USED, glue=BOARD + """
namespace msr::test {
struct TextNode {
    String text;             // +0x00
    TextNode* next;          // +0x14
};
struct Texts {
    // +0x00 not kept, 8 bytes: the list's vtable and its count
    TextNode* first;         // +0x08
};
}
extern "C" void* ours(Blackboard* it, const StringId* name, const test::Texts* sections) {
    std::vector<uint32_t> ids;
    for (const auto* node = sections->first; node; node = node->next) ids.push_back(name_hash(node->text.c_str()));
    return &it->add_package(*name, ids);
}""")
def add_package_0024B2C4(rng):
    for it, _ in boards(rng):
        first = None
        for word in rng.choices(SECTIONS, k=rng.randrange(14)):
            first = Object("test::TextNode", text=text(word), next=first)
        yield Case(it, Name(rng.choice(PACKAGES)), Object("test::Texts", first=first))


@differential(0x0024B420, takes=["pointer", "pointer"], returns="void", **USED, glue=BOARD + """
extern "C" void ours(Blackboard* it, const StringId* name) { it->set_default_package(*name); }""")
def set_default_package_0024B420(rng):
    for it, _ in boards(rng):
        for name in PACKAGES:
            yield Case(it, Name(name))
