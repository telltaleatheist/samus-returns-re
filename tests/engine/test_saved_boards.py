"""A blackboard's sections as the bytes of a file, against the original's: written, and read. Both ways the bytes are held against the ones that
`in_a_file` makes, so what one side writes the other reads. Damaged files are saved_boards_test's."""
import struct

from base.named_values import WORDS, hashed, stream
from engine.boards import SECTIONS, board
from harness.additions import Addition
from harness.differential import Array, Block, Case, Global, Object, differential
from harness.heap import Heap
from harness.names import Names

SOURCES = ["src/game/base/list.cpp", "src/game/base/memory_stream.cpp", "src/game/base/named_values.cpp", "src/game/base/string.cpp",
           "src/game/engine/blackboard.cpp"]
ID = Global("Section::s_id_name", value="ID")
ODD = ["", "a name with spaces", "ÄÖ/\\:*?", "x" * 200]
SIZES = {"b": 1, "f": 4, "i": 4, "u": 4, "v": 12}


class EmptyId(Addition):
    """What the original compares a section's id with, which its static constructors set (0x5F3638)."""

    def before_original(self, original, case):
        original.uc.mem_write(0x00759804, b"\xFF" * 4)


USED = dict(sources=SOURCES, additions=[Names(), Heap(), EmptyId()])


def drawn(rng, word, count, longest=0xFF):
    """A section's values: as they lie in memory, and in a file."""
    entries, data = [(hashed("ID"), "u", 0)], struct.pack("<I", hashed(word))
    file = struct.pack("<Ic", hashed("ID"), b"u") + data
    names = [hashed(w) for w in WORDS + ODD]
    names += [rng.getrandbits(32) for _ in range(max(count - len(names), 0))]
    for name in rng.sample(names, count):
        kind = rng.choice("bfiuvsc")
        if kind == "s":
            text = bytes(rng.randrange(1, 256) for _ in range(rng.choice((0, 1, 30, longest - 1, longest))))
            kept, written = text.ljust(0x100, b"\0"), text + b"\0"
        elif kind == "c":
            held = rng.randbytes(rng.choice((0, 1, 9, 700)))
            kept = written = struct.pack("<I", len(held)) + held
        else:
            kept = written = rng.randbytes(SIZES[kind])
        entries.append((name, kind, len(data)))
        data += kept
        file += struct.pack("<Ic", name, kind.encode()) + written
    return entries, data, struct.pack("<I", len(entries)) + file


def fill(rng, section, word, count):
    """Gives a section of boards.py values of every kind. Returns it as a file has it."""
    entries, data, file = drawn(rng, word, count, 0x7F)          # a longer one runs over the original's own stack: FIX (A), docs/fixes.md
    rows = [{"id": name, "place": place, "kind": ord(kind)} for name, kind, place in entries]
    room = (len(rows) + 9) // 10 * 10
    values = section.rows[0]["values"]
    values["entries_"] = {"data_": Array("NamedValues::Entry", rows + [{"id": 0, "place": 0, "kind": 0}] * (room - len(rows))), "count_": len(rows), "room_": room,
                          "step_": 10, "grows_on_access_": True}
    values["values_"] = stream(data, rng.randrange(len(data) + 1))
    return file


def pairs_of(held):
    return [] if held["values_"] is None else [row[""] for row in held["values_"].rows[:held["count_"]]]


def counts(rng):
    return rng.choice((0, 1, 3, 12, 40))


FILES = """
#include <cstdlib>
#include "game/data/file_reader.h"
#include "game/engine/blackboard.h"
using namespace msr;
using namespace msr::game;
// Made here, as the header alone only points to them.
template struct msr::TableNode<uint32_t, uint32_t>;
template struct msr::TableNode<StringId, SectionPackage*>;
namespace msr::test {
struct Boards { Blackboard* board; };                       // +0x00
struct Files {                                              // 0x002F769C goes from file to file by it
    static constexpr uint32_t k3dsSize = 0x10;
    void* request;                                          // +0x00
    uint32_t index;                                         // +0x04
    Boards* board;                                          // +0x08
    TableNode<StringId, SectionPackage*>* package;          // +0x0C
};
}
using namespace msr::test;
"""


@differential(0x0024B964, takes=["pointer", "pointer", "pointer", "u32"], returns="void", **USED, glue=FILES + """
// The original knows nothing of the last two: the bytes it has to come to.
extern "C" void ours(Files* at, MemoryStream* to, const uint8_t* file, uint32_t size) {
    at->board->board->write(at->package ? at->package->value : nullptr, *to);
    if (to->place() != size || std::memcmp(to->data(), file, size)) std::abort();
}""")
def write_board_0024B964(rng):
    for count, packages, default in ((0, 0, False), (1, 0, False), (3, 0, False), (12, 0, False), (0, 1, True), (3, 1, False), (5, 2, True), (12, 3, True)):
        for _ in range(4):
            it = board(rng, count, packages, default)
            row = it.rows[0]
            node = row["packages_"]["first_"]
            for _ in range(rng.randrange(packages) if packages else 0):
                node = node.rows[0]["next"]
            written = {id(s): fill(rng, s, word, counts(rng)) for s, word in zip(pairs_of(row["sections_"]), SECTIONS)}
            if node:
                node.rows[0]["value"].rows[0]["changed"] = rng.getrandbits(1)
            mine = pairs_of(node.rows[0]["value"].rows[0]["sections"] if node else row["sections_"])
            file = struct.pack("<I", len(mine)) + b"".join(written[id(s)] for s in mine)
            before = rng.choice((None, rng.randbytes(50)) if len(file) < 1500 else (bytes(len(file) - 4), bytes(max(0x8000, len(file)))))   # it grows by a block a write
            to = stream(before, rng.randrange(len(before) + 1) if before else 0)
            yield Case(Object("Files", request=None, index=0, board=Object("Boards", board=it), package=node), Object("MemoryStream", **to), Block(file), len(file))


@differential(0x0024C0F4, takes=["pointer", "pointer"], returns="u32", **USED, glue=FILES + """
extern "C" uint32_t ours(Blackboard* it, MemoryStream* file) {
    data::FileReader from({file->data(), file->size()});
    const bool good = it->read(from);
    file->move_to(static_cast<uint32_t>(from.at()));
    return good;
}""")
def read_board_0024C0F4(rng):
    for count, packages, default in ((0, 0, False), (3, 0, False), (3, 1, False), (5, 2, True), (0, 3, True)):
        for sections in (0, 1, 2, 12):
            for _ in range(3):
                file = struct.pack("<I", sections)
                for word in rng.sample(SECTIONS, sections):
                    known = rng.randrange(8)
                    if known == 0:      # by its name, or by none
                        rest = drawn(rng, word, 3)[2][4 + 9:]
                        file += struct.pack("<IIc", 4, hashed("ID"), b"s") + rng.choice((word, word, "")).encode() + b"\0" + rest
                    elif known == 1:
                        file += struct.pack("<I", 3) + drawn(rng, word, 3)[2][4 + 9:]
                    else:
                        file += drawn(rng, word, counts(rng))[2]
                yield Case(board(rng, count, packages, default), Object("MemoryStream", **stream(file)), uses=[ID])
