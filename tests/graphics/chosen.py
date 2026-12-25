"""The original's side of choosing a program (0x0019391C, 0x001750BC): what only the chip or the lights at the corners need is stood in for."""
import ctypes
import struct

from graphics import light_registers
from harness.additions import Addition

BACK = 0x001C9010, 0x001939A4
UPLOAD, KEEP = 0x001D8688, 0x001D2E98
VERTEX_LIGHTS, PROGRAM_OF, NUMBER_OF = 0x0019A2A4, 0x001BDC8C, 0x001BDFE8
CHOICE, MIXING, STAGES_SIZE = 0x00764694, 0x0079FA68, 0x94
LIGHTS, MATERIAL_LIGHT = 0x0079EED4, 0x0079FB7C


class Chosen(Addition):
    """program: the case's, or None. found: a block of the numbers by id (0x100 pointers), for 0x001750BC."""

    glue = r"""
#include <cstring>
#include <string>
#include "game/graphics/draw.h"
#include "game/graphics/pixel_settings.h"
#include "game/graphics/program_choice.h"
#include "game/graphics/vertex_numbers.h"
static std::string harness_calls;
static void harness_hex(const void* data, size_t size) {
    static const char digits[] = "0123456789abcdef";
    for (size_t i = 0; i < size; ++i) {
        const auto b = static_cast<const unsigned char*>(data)[i];
        harness_calls += digits[b >> 4], harness_calls += digits[b & 15];
    }
}
static void harness_hook() {
    harness_calls.clear();
    msr::game::g_light_hooks = {
        [](msr::game::Drawer&) { harness_calls += "vertex lights;"; }};
}
// What the call kept for the first time is said, and taken off again.
static void harness_unkeep(msr::game::VertexProgram* program, const msr::game::KeptPixels* before) {
    if (!program || !program->m_pixels || program->m_pixels->m_kept == before) return;
    msr::game::KeptPixels*& kept = program->m_pixels->m_kept;
    harness_calls += "keep ";
    for (const auto& s : kept->m_stages.m_stages) harness_hex(&s, 0x16);
    harness_hex(&kept->m_stages.m_buffer_start, 4);
    for (const auto& table : kept->m_tables) {
        harness_hex(&table, 4);
        for (int i = 0; table.m_on && i < 256; ++i) harness_hex(&table.m_values[i], 2), harness_hex(&table.m_steps[i], 2);
    }
    harness_calls += ";";
    if (msr::game::g_kept_mixing.m_current == kept) msr::game::g_kept_mixing.m_current = nullptr;
    delete kept;
    kept = nullptr;
}
extern "C" const char* harness_called() {
    const char* const name = msr::game::g_told.program;
    if (msr::game::g_told.changed & msr::gfx::kProgram) harness_calls += "program " + std::string(name ? name : "none") + ";";
    return harness_calls.c_str();
}
"""

    def before_ours(self, library, case):
        library.harness_clear()

    def after_ours(self, library, case):
        library.harness_called.restype = ctypes.c_char_p
        return library.harness_called().decode()

    def attach(self, original):
        import unicorn
        from unicorn import arm_const as arm
        uc = original.uc
        word = lambda at: struct.unpack("<I", uc.mem_read(at, 4))[0]
        reg = lambda n: uc.reg_read(getattr(arm, f"UC_ARM_REG_{n}"))

        def answer(at, value=None):
            def hook(uc, *_):
                result = value() if value else None
                if result is not None:
                    uc.reg_write(arm.UC_ARM_REG_R0, result)
                uc.reg_write(arm.UC_ARM_REG_PC, reg("LR"))
            uc.hook_add(unicorn.UC_HOOK_CODE, hook, begin=at, end=at)

        def number_of():
            found = word(self.found + reg("R2") * 4)
            assert reg("R1") == 0
            uc.mem_write(reg("R3"), struct.pack("<I", found))
            return int(found != 0)

        def keep():
            image = bytes(uc.mem_read(MIXING, STAGES_SIZE))
            self.kept += "keep " + "".join(image[i * 24:i * 24 + 22].hex() for i in range(6)) + image[-4:].hex()
            for table, use in enumerate((0, 1, 3)):
                at = MATERIAL_LIGHT + 0x14 + table * 0x40C
                on = bytes(uc.mem_read(at + 0x408, 1))
                self.kept += (bytes(uc.mem_read(LIGHTS + 0x194 + use * 4, 3)) + on).hex()
                if any(on):
                    words = struct.unpack("<258I", uc.mem_read(at, 0x408))
                    assert words[1] == 0x0FFF01C8 and words[-1] == 0
                    self.kept += b"".join(struct.pack("<Hh", *step) for step in light_registers.steps([words[0], *words[2:-1]])).hex()
            self.kept += ";"

        for at in BACK:
            answer(at)
        answer(UPLOAD, lambda: reg("R1"))
        answer(KEEP, keep)
        answer(VERTEX_LIGHTS, lambda: self._say("vertex lights;"))
        answer(PROGRAM_OF, lambda: self.program)
        answer(NUMBER_OF, number_of)

        def last_number(uc, *_):          # 0x001BDCCC asks 0x001D94CC itself for the last one
            found = word(self.found + reg("R2") * 4)
            uc.mem_write(reg("R3"), struct.pack("<I", found))
            uc.reg_write(arm.UC_ARM_REG_PC, reg("LR"))
        uc.hook_add(unicorn.UC_HOOK_CODE, last_number, begin=0x001D94CC, end=0x001D94CC)

        def start(uc, *_):                # how long the kept commands are, which decides whether there are any
            if self.pixels:
                uc.mem_write(self.pixels + 0xE18, struct.pack("<I", 4 if word(self.pixels + 0xE14) else 0))
        for at in (0x0019391C, 0x001750BC):
            uc.hook_add(unicorn.UC_HOOK_CODE, start, begin=at, end=at)

    def _say(self, what):
        self.calls += what

    def before_original(self, original, case):
        there = lambda thing: case.memory.pointer(thing)[0]
        self.calls, self.kept, self.program, self.found = "", "", there(case.given["program"]), there(case.given.get("found"))
        self.pixels = there(case.given["program"].rows[0]["m_pixels"]) if case.given["program"] else 0

    def after_original(self, original, case):
        return self.calls + self.kept + (f"program {case.given['tells']};" if case.given["tells"] else "")
