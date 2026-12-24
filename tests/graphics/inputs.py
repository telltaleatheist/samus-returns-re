"""What each input of a vertex program reads: the original keeps commands with the format (+0x40), ours keeps plain inputs. Both
are read into {input: what it gets}. The commands' meaning is the chip's, as libctru's gpu/registers.h (zlib) names them."""
import ctypes
import json
import struct

from harness.additions import Addition
from harness.memory import Global
from graphics.commands import COMMANDS, COMMANDS_END, SIZE, f24
from graphics.physical import AsTheyAre

FORMAT_CHOICE, WORKING, STATE = 0x00764730, 0x007C1DE8, 0x007C1EE8
ALLOCATOR_AT, ALLOCATOR, BLOCKS = 0x00704A38, COMMANDS + 0x8000, COMMANDS + 0x9000


# What the original's calls for the chip write besides, which means nothing to ours.
SCRATCH = r"""
namespace msr {
extern uint32_t g_commands_end;          // @ 0x0076CA5C
uint32_t g_commands_end;
extern uint32_t g_input_commands[64];    // @ 0x007C1DE8
uint32_t g_input_commands[64];
extern uint32_t g_input_state[484];      // @ 0x007C1EE8
uint32_t g_input_state[484];
}
"""


def scratch():
    return [Global("g_commands_end"), Global("g_input_commands"), Global("g_input_state")]


def without_scratch(after):
    return {**after, COMMANDS_END: bytes(4), WORKING: bytes(256), STATE: bytes(1936)}


def inputs_of(words, total):
    """{input: (numbers, kind, address, step, bytes left) or ("constant", three words)}. total: where an address's data ends."""
    registers, constants, at = {}, {}, 0
    while at < len(words):
        header = words[at + 1]
        more = header >> 20 & 0x7FF
        values = [words[at], *words[at + 2:at + 2 + more]]
        at += 2 + more + (more & 1)
        first = header & 0xFFFF
        if first == 0x232:
            constants[values[0]] = values[1:4]
        else:
            registers |= {first + (i if header >> 31 else 0): v for i, v in enumerate(values)}
    nibble = lambda low, i: registers[low + i // 8] >> i % 8 * 4 & 15
    to_input = lambda i: nibble(0x2BB, i)
    out = {to_input(i): ("constant", *v) for i, v in constants.items()}
    for buffer in range(12):
        base = 0x203 + buffer * 3
        if registers.get(base + 2, 0) >> 28 == 0:
            continue
        address, offset, step = registers[0x200] * 8 + registers[base] & 0xFFFFFFFF, 0, registers[base + 2] >> 16 & 0xFFF
        for i in range(registers[base + 2] >> 28):
            what = nibble(base + 1, i)
            assert what < 12, "padding"
            numbers = nibble(0x201, what)
            size = (1, 1, 2, 4)[numbers & 3]
            offset = -(-offset // size) * size
            if what <= registers[0x242] & 15:
                out[to_input(what)] = ((numbers >> 2) + 1, numbers & 3, address + offset, step, total(address + offset))
            offset += size * ((numbers >> 2) + 1)
    return sorted((k, list(v)) for k, v in out.items())


class Inputs(Addition):
    """The format is the case's `format`; its kept inputs are compared here and taken off both sides."""

    glue = r"""
#include <bit>
#include <string>
#include "game/graphics/draw.h"
#include "game/graphics/vertex_numbers.h"
""" + SCRATCH + r"""static std::string harness_inputs;
static void harness_keep(msr::game::VertexFormat* format) {
    harness_inputs = "[";
    if (format->m_kept) {
        for (int i = 0; i < 12; ++i) {
            const msr::gfx::VertexInput& in = format->m_kept->inputs[i];
            if (!in.count) continue;
            auto add = [](uint64_t v) { harness_inputs += "," + std::to_string(v); };
            harness_inputs += (harness_inputs.size() > 1 ? ",[" : "[") + std::to_string(i);
            add(in.count), add(in.type), add(reinterpret_cast<uintptr_t>(in.data)), add(in.stride), add(in.bytes);
            for (float v : in.constant) add(std::bit_cast<uint32_t>(v));
            harness_inputs += "]";
        }
        delete format->m_kept;
        format->m_kept = nullptr;
    }
    harness_inputs += "]";
}
extern "C" const char* harness_seen() { return harness_inputs.c_str(); }
"""

    def after_ours(self, library, case):
        library.harness_seen.restype = ctypes.c_char_p
        out = []
        for place, count, kind, data, stride, size, *constant in json.loads(library.harness_seen()):
            if data:
                out.append((place, [count, kind, case.memory.there(data), stride, size]))
            else:
                x, y, z, w = map(f24, constant)
                out.append((place, ["constant", w << 8 | z >> 16, (z & 0xFFFF) << 16 | y >> 8, (y & 0xFF) << 24 | x]))
        return out

    def attach(self, original):
        import unicorn
        from unicorn import arm_const as arm
        uc = original.uc
        uc.mem_map(COMMANDS, SIZE)
        AsTheyAre().attach(original)
        slots = ALLOCATOR + 0x100
        uc.mem_write(ALLOCATOR, struct.pack("<I", ALLOCATOR + 0x40) + bytes(60) + struct.pack("<16I", *(slots + 4 * i for i in range(16))))
        uc.mem_write(slots, struct.pack("<I", 0xE12FFF1E) * 16)
        uc.mem_write(ALLOCATOR_AT, struct.pack("<I", ALLOCATOR))
        uc.hook_add(unicorn.UC_HOOK_CODE, lambda uc, *_: uc.reg_write(arm.UC_ARM_REG_R0, BLOCKS), begin=slots + 0x20, end=slots + 0x20)
        uc.hook_add(unicorn.UC_HOOK_CODE, lambda uc, *_: uc.mem_write(COMMANDS_END, struct.pack("<I", COMMANDS)), begin=0x001B49C4, end=0x001B49C4)

    def read_original(self, original, case, value, after):
        there = case.memory._of[case.given["format"]].there
        region = next(at for at, data in after.items() if at <= there < at + len(data))
        image, place = bytearray(after[region]), there - region + 0x40
        kept, size = struct.unpack_from("<2I", image, place)
        self.seen = []
        if kept:
            words = struct.unpack(f"<{size}I", original.uc.mem_read(kept, size * 4))
            self.seen = inputs_of(words, lambda at: case.given["ends"](at, case.memory))
        struct.pack_into("<2I", image, place, 0, 0)
        return value, without_scratch({**after, region: bytes(image)})

    def after_original(self, original, case):
        return self.seen


class Moved(Inputs):
    """For 0x0019366C: the original first makes the format's inputs (0x001B49C4), then the data goes from one block to another."""

    def attach(self, original):
        import unicorn
        super().attach(original)
        original.uc.hook_add(unicorn.UC_HOOK_CODE, lambda uc, *_: self._move(uc), begin=0x0019366C, end=0x0019366C)

    def before_original(self, original, case):
        from unicorn import arm_const as arm
        uc, memory = original.uc, case.memory
        at = lambda thing: memory.pointer(thing)[0]
        self.format, self.shift = at(case.given["format"]), at(case.arguments[2]) - at(case.arguments[1])
        before = {a: bytes(uc.mem_read(a, len(b))) for a, b in memory.start.items()}
        for a, b in memory.start.items():
            uc.mem_write(a, b)
        for register, value in ((arm.UC_ARM_REG_R0, self.format), (arm.UC_ARM_REG_SP, 0x0FFFFF00), (arm.UC_ARM_REG_LR, 0x07000000), (arm.UC_ARM_REG_FPSCR, 0x03000000)):
            uc.reg_write(register, value)
        uc.emu_start(0x001B49C4, 0x07000000, count=1_000_000)
        self.kept = bytes(uc.mem_read(self.format + 0x3C, 12))
        for a, b in before.items():
            uc.mem_write(a, b)

    def _move(self, uc):
        word = lambda at: struct.unpack("<I", uc.mem_read(at, 4))[0]
        moved = lambda at: uc.mem_write(at, struct.pack("<I", word(at) + self.shift))
        uc.mem_write(self.format + 0x3C, self.kept)
        moved(self.format)
        for use in range(9):
            if word(self.format + 0x18 + use * 4):
                moved(word(self.format + 0x18 + use * 4) + 4)
