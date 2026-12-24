"""Formats, their attributes and index buffers: the original takes them from pools it made at the start, ours from new."""
import ctypes
import struct

from harness.additions import Addition
from harness.heap import Heap, FREE, STAND_IN
from harness.memory import Global
from graphics.commands import COMMANDS_END
from graphics.inputs import SCRATCH, scratch, without_scratch

FORMATS, ATTRIBUTES, INDICES = 0x007ADDE8, 0x007B1DE8, 0x007A0C18
FORMAT_CHOICE, INDEX_CHOICE = 0x00764730, 0x007645C8
HELD, BLOCK, OTHER = 0x28000000, 0x28001000, 0x28002000        # what the pool gives, what the allocator gives, and another
WORDS = 20


def without_counts(after, *places):
    """How many of a pool are taken, which ours doesn't have, taken out of what the original left."""
    out = {at: bytearray(data) for at, data in after.items()}
    for place in places:
        for at, data in out.items():
            if at <= place < at + len(data):
                data[place - at:place - at + 4] = bytes(4)
    return {at: bytes(data) for at, data in out.items()}


class Made(Addition):
    """What a new one holds: Made(entry, pool, where the count is, [(offset, size) of what is compared]). The data by its bytes."""

    glue = r"""
#include "game/graphics/vertex_format.h"
#include <vector>
static std::vector<uint32_t> harness_values;
static const void* harness_data;
extern "C" uint32_t harness_value(uint32_t i) { return i < harness_values.size() ? harness_values[i] : 0xDEAD; }
extern "C" const void* harness_made_data() { return harness_data; }
"""

    def __init__(self, entry, pool, count_at, members):
        self.entry, self.pool, self.count_at, self.members = entry, pool, count_at, members

    def after_ours(self, library, case):
        library.harness_made_data.restype = ctypes.c_void_p
        library.harness_value.restype = ctypes.c_uint32
        at = library.harness_made_data()
        _, size, data, flags = case.arguments
        given = data is not None and at == case.memory.pointer(data)[1]
        seen = ctypes.string_at(at, size) if at and data else None
        return [library.harness_value(ctypes.c_uint32(i)) for i in range(len(self.members))], "none" if not at else "given" if given else "own", seen

    def attach(self, original):
        import unicorn
        from unicorn import arm_const as arm
        uc = self.uc = original.uc
        uc.mem_map(HELD, 0x4000)
        uc.mem_map(STAND_IN, 0x1000)
        words = [STAND_IN + 0x100] + [0] * 63 + [STAND_IN + 0x200 + 4 * i for i in range(64)] + [0xE12FFF1E] * 64
        uc.mem_write(STAND_IN, struct.pack(f"<{len(words)}I", *words))
        uc.mem_write(0x00704A38, struct.pack("<I", STAND_IN))
        uc.hook_add(unicorn.UC_HOOK_CODE, lambda uc, *_: uc.reg_write(arm.UC_ARM_REG_R0, BLOCK), begin=STAND_IN + 0x220, end=STAND_IN + 0x220)
        uc.hook_add(unicorn.UC_HOOK_CODE, self._place, begin=self.entry, end=self.entry)

    def _place(self, uc, *_):
        uc.mem_write(HELD, bytes(WORDS * 4))
        uc.mem_write(self.pool, struct.pack("<I", HELD))
        uc.mem_write(self.count_at, bytes(4))

    def read_original(self, original, case, value, after):
        return value, without_counts(after, self.count_at, case.memory.pointer(case.arguments[0])[0])

    def after_original(self, original, case):
        out, size, data, flags = case.arguments
        held = bytes(self.uc.mem_read(HELD, WORDS * 4))
        at = struct.unpack_from("<I", held)[0]
        given = data is not None and at == case.memory.pointer(data)[0]
        values = [int.from_bytes(held[place:place + n], "little") for place, n in self.members]
        return values, "none" if not at else "given" if given else "own", bytes(self.uc.mem_read(at, size)) if at and data else None


class Returned(Heap):
    """All of a freed one goes: ours leaves no block, the original puts each part back in its pool and frees the rest."""

    glue = Heap.glue + "#include <cstdint>\n" + SCRATCH + """
namespace msr {
extern uint32_t g_formats[3];      // @ 0x007ADDE8
uint32_t g_formats[3];
extern uint32_t g_attributes[10];  // @ 0x007B1DE8
uint32_t g_attributes[10];
extern uint32_t g_indices[3];      // @ 0x007A0C18
uint32_t g_indices[3];
}
"""

    def __init__(self, entry, pool, count_at, place_at):
        super().__init__()
        self.entry, self.pool, self.count_at, self.place_at = entry, pool, count_at, place_at

    def after_ours(self, library, case):
        return self._ours["blocks that nothing leads to"]

    def attach(self, original):
        import unicorn
        super().attach(original)
        original.uc.mem_map(HELD, 0x4000)
        original.uc.hook_add(unicorn.UC_HOOK_CODE, self._place, begin=self.entry, end=self.entry)

    def before_original(self, original, case):
        super().before_original(original, case)
        there = lambda thing: case.memory.pointer(thing)[0]
        self.thing = there(case.arguments[0])
        self.parts = [there(part) for part in case.given["parts"]]
        self.wanted = [there(block) for block in case.given["frees"]] + [BLOCK] * case.given.get("kept", 0)
        self.gone, self.kept = [], case.given.get("kept", 0)

    def _place(self, uc, *_):
        put = lambda at, *words: uc.mem_write(at, struct.pack(f"<{len(words)}I", *words))
        put(self.pool, OTHER, self.thing or OTHER, OTHER + 0x100)
        put(self.count_at, 3)
        put(COMMANDS_END, HELD + 0x3000)
        if self.thing:
            put(self.thing + self.place_at, 1)
        if self.pool == FORMATS:
            put(ATTRIBUTES, *self.parts, OTHER + 0x200)
            put(FORMAT_CHOICE + 0x10, len(self.parts) + 1)
            for i, part in enumerate(self.parts):
                put(part + 0x14, i)
            if self.thing:
                put(self.thing + 0x40, BLOCK if self.kept else 0, 0)

    def _answer(self, uc, at, *rest):
        from unicorn import arm_const as arm
        if (at - STAND_IN - 0x200) // 4 == FREE:
            self.gone.append(uc.reg_read(arm.UC_ARM_REG_R1))
        else:
            super()._answer(uc, at, *rest)

    def read_original(self, original, case, value, after):
        word = lambda at: next(struct.unpack_from("<I", data, at - start)[0] for start, data in after.items() if start <= at < start + len(data))
        self.left = 0
        if self.thing:
            back = word(self.count_at) == 2 and word(self.pool + 8) == self.thing
            if self.pool == FORMATS:
                first = word(FORMAT_CHOICE + 0x10)
                back = back and first == 1 and {word(ATTRIBUTES + 4 * (1 + i)) for i in range(len(self.parts))} == set(self.parts)
            self.left = int(not back) + int(sorted(self.gone) != sorted(self.wanted))
        # The object itself is the pool's again: nothing of it counts.
        out = {at: case.memory.start.get(at, data) if at >= 0x08000000 else data for at, data in after.items()}
        out |= {FORMATS: bytes(12), ATTRIBUTES: bytes(40), INDICES: bytes(12)}
        return value, without_counts(without_scratch(out), self.count_at, FORMAT_CHOICE + 0x10)

    def after_original(self, original, case):
        return self.left


def pools():
    return [Global("g_formats"), Global("g_attributes"), Global("g_indices"), *scratch()]
