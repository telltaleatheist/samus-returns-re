"""The draws themselves: the original's command that starts one, beside what ours hands the renderer.

Case(..., last=(block, count, wide)): the draw that both sides kept from before."""
import ctypes
import struct

from harness.additions import Addition
from graphics.commands import COMMANDS, COMMANDS_END, SIZE, TO_PHYSICAL, read

LAST_WORDS, FORMAT, INDEX_BUFFER = 0x007C2678, 0x00764730, 0x007645C8
INDICES, COUNT, STARTS = 0x227, 0x228, 0x22F


class Draws(Addition):
    glue = """
#include <vector>
#include "game/graphics/draw.h"
namespace msr {
extern uint32_t g_commands_end;     // @ 0x0076CA5C
uint32_t g_commands_end;
extern uint32_t g_last_words[18];   // @ 0x007C2678
uint32_t g_last_words[18];
struct Watcher : gfx::Renderer {
    std::vector<uint64_t> seen;
    void draw(const gfx::DrawSettings&, const gfx::Draw& d) override {
        seen.insert(seen.end(), {reinterpret_cast<uintptr_t>(d.indices), d.count, d.wide});
    }
};
}
static msr::Watcher harness_watcher;
extern "C" void harness_last(const void* indices, uint32_t count, uint32_t wide) {
    msr::game::g_last_draw = {indices, count, wide != 0};
    msr::game::g_renderer = &harness_watcher;
    harness_watcher.seen.clear();
}
extern "C" uint32_t harness_draws() { return static_cast<uint32_t>(harness_watcher.seen.size()); }
extern "C" uint64_t harness_draw(uint32_t i) { return harness_watcher.seen[i]; }
"""

    def before_ours(self, library, case):
        (block,), count, wide = case.given["last"]
        library.harness_last(ctypes.c_void_p(case.memory.pointer(block)[1]), ctypes.c_uint32(count), ctypes.c_uint32(wide))

    def after_ours(self, library, case):
        library.harness_draw.restype = ctypes.c_uint64
        seen = [library.harness_draw(ctypes.c_uint32(i)) for i in range(library.harness_draws())]
        return [(case.memory.there(at), count, wide) for at, count, wide in zip(*[iter(seen)] * 3)]

    def attach(self, original):
        import unicorn
        from unicorn import arm_const as arm
        uc = original.uc
        uc.mem_map(COMMANDS, SIZE)
        uc.hook_add(unicorn.UC_HOOK_CODE, lambda uc, *_: self._place(uc), begin=0x0054B044, end=0x0054B044)
        uc.hook_add(unicorn.UC_HOOK_CODE, lambda uc, *_: uc.reg_write(arm.UC_ARM_REG_PC, uc.reg_read(arm.UC_ARM_REG_LR)), begin=TO_PHYSICAL, end=TO_PHYSICAL)

    def before_original(self, original, case):
        (block,), count, wide = case.given["last"]
        self.last = case.memory.pointer(block)[0] | wide << 31, count

    def _place(self, uc):
        word = lambda at: struct.unpack("<I", uc.mem_read(at, 4))[0]
        put = lambda at, *words: uc.mem_write(at, struct.pack(f"<{len(words)}I", *words))
        put(COMMANDS_END, COMMANDS)
        indices, last = word(INDEX_BUFFER + 4), word(FORMAT + 0x18)
        if indices:
            put(indices + 8, word(indices))      # its address for the chip
        if last:
            put(FORMAT + 0x18, last + 8)         # the original points past the first two members
        put(LAST_WORDS, self.last[0], INDICES | 0xF0000, self.last[1], COUNT | 0xF0000, 1, STARTS | 0xF0000, *[0] * 12)

    def read_original(self, original, case, value, after):
        end = struct.unpack("<I", after[COMMANDS_END])[0]
        registers = read(struct.unpack(f"<{(end - COMMANDS) // 4}I", original.uc.mem_read(COMMANDS, end - COMMANDS)))[0]
        self.seen = [(registers[INDICES][1] & 0x7FFFFFFF, registers[COUNT][1], registers[INDICES][1] >> 31)] if STARTS in registers else []
        choice = bytearray(after[FORMAT])
        last = struct.unpack_from("<I", choice, 0x18)[0]
        struct.pack_into("<I", choice, 0x18, last - 8 if last else 0)
        return value, {**after, COMMANDS_END: bytes(4), LAST_WORDS: bytes(72), FORMAT: bytes(choice)}

    def after_original(self, original, case):
        return self.seen
