"""One call into the original: a function of the player's code.bin run in Unicorn's ARM emulator, on memory a test gives.

This file is the original's side of every differential test: a change to what it does (comments don't count) makes all of
them due again. Keep in it only what a call needs; what one test wants goes in that test.

code.bin comes from MSR_CODE_BIN and must be the USA release's, version 0. Unicorn is started at the first call, not when
the object is made.
"""
import hashlib
import importlib.metadata
import os
from pathlib import Path
import struct

SHA1 = "5ec9eb9b2c37b8a0ddfe89d80d0894a5bfdaa890"

# The segments as the 3DS maps them (the extended header's code set info).
TEXT, RODATA, DATA, BSS, BSS_SIZE = 0x100000, 0x6C5000, 0x700000, 0x771000, 0x5DE10
PAGE = 0x1000

RETURN = 0x07000000               # the return address given to the function: reaching it ends the call
MEMORY = 0x08000000               # the test's own memory (memory.py)
MEMORY_SIZE = 0x1000000
STACK_TOP, STACK_SIZE = 0x10000000, 0x20000   # the main thread's size, from the extended header
STACK_FILL = 0xCD

# The mode the game's threads run in: flush to zero, default NaN, round to nearest (set at 0x00142210).
FPSCR = 0x03000000
INSTRUCTIONS = 50_000_000         # a call that runs longer is taken for an endless loop, at the same place every time


class CodeBin:
    """The player's code.bin, read at first use."""

    def __init__(self):
        self._bytes = None

    def bytes(self):
        if self._bytes is None:
            path = os.environ.get("MSR_CODE_BIN")
            if not path:
                raise RuntimeError("MSR_CODE_BIN isn't set: it names your code.bin (docs/testing.md)")
            data = Path(path).read_bytes()
            if hashlib.sha1(data).hexdigest() != SHA1:
                raise RuntimeError("the file MSR_CODE_BIN names isn't the USA release's code.bin, version 0")
            self._bytes = data
        return self._bytes

    def string(self, address):
        """The C string the original holds at `address`, its terminator included."""
        data, at = self.bytes(), address - TEXT
        return data[at:data.index(b"\0", at) + 1]


code_bin = CodeBin()


def version():
    """What the answers of this side depend on besides this file."""
    return f"code.bin {SHA1}, unicorn {importlib.metadata.version('unicorn')}"


class Original:
    def __init__(self):
        self._uc = None
        self._written = []        # writes to the game's own data: (address, size)

    @property
    def uc(self):
        """Unicorn, started with the game's memory at the first use. An addition puts its hooks on here."""
        if self._uc is None:
            self._start()
        return self._uc

    def _start(self):
        import unicorn
        from unicorn import arm_const as arm
        uc = unicorn.Uc(unicorn.UC_ARCH_ARM, unicorn.UC_MODE_ARM)
        uc.ctl_set_cpu_model(arm.UC_CPU_ARM_11MPCORE)
        image = code_bin.bytes()
        for start, end, rights in ((TEXT, RODATA, unicorn.UC_PROT_READ | unicorn.UC_PROT_EXEC),
                                   (RODATA, DATA, unicorn.UC_PROT_READ),
                                   (DATA, -(-(BSS + BSS_SIZE) // PAGE) * PAGE, unicorn.UC_PROT_READ | unicorn.UC_PROT_WRITE)):
            uc.mem_map(start, end - start, rights)
        uc.mem_write(TEXT, image)
        uc.mem_map(RETURN, PAGE, unicorn.UC_PROT_READ | unicorn.UC_PROT_EXEC)
        uc.mem_map(MEMORY, MEMORY_SIZE, unicorn.UC_PROT_READ | unicorn.UC_PROT_WRITE)
        uc.mem_map(STACK_TOP - STACK_SIZE, STACK_SIZE, unicorn.UC_PROT_READ | unicorn.UC_PROT_WRITE)
        uc.reg_write(arm.UC_ARM_REG_C1_C0_2, 0xF << 20)   # the floating-point unit: allowed, then on
        uc.reg_write(arm.UC_ARM_REG_FPEXC, 1 << 30)
        uc.hook_add(unicorn.UC_HOOK_MEM_WRITE, lambda _uc, _kind, address, size, _value, _data: self._written.append((address, size)),
                    begin=DATA, end=BSS + BSS_SIZE)
        self._uc = uc

    def call(self, address, integers, floats, memory):
        """Calls the function at `address` (odd for a Thumb one) as the 3DS's calls go: integers and pointers in r0 to r3
        and then on the stack, floats, as their bits, in s0 to s15. memory: {address: bytes}, put in place first. Returns
        r0 and r1, s0 to s3, and the same memory afterwards. A write to the game's data outside `memory` is an error."""
        import unicorn
        from unicorn import arm_const as arm
        uc = self.uc
        if len(floats) > 16:
            raise RuntimeError("more than 16 floats go on the stack, which this harness doesn't do")
        kept = {at: bytes(uc.mem_read(at, len(data))) for at, data in memory.items() if DATA <= at < BSS + BSS_SIZE}
        for at, data in memory.items():
            uc.mem_write(at, data)
        uc.mem_write(STACK_TOP - STACK_SIZE, bytes([STACK_FILL]) * STACK_SIZE)
        registers, stack = integers[:4], integers[4:]
        sp = STACK_TOP - (len(stack) * 4 + 7 & ~7)
        uc.mem_write(sp, struct.pack(f"<{len(stack)}I", *stack))
        for i in range(13):
            uc.reg_write(getattr(arm, f"UC_ARM_REG_R{i}"), registers[i] if i < len(registers) else 0xDEAD0000 + i)
        for i in range(32):
            uc.reg_write(getattr(arm, f"UC_ARM_REG_S{i}"), floats[i] if i < len(floats) else 0xDEAD0100 + i)
        uc.reg_write(arm.UC_ARM_REG_SP, sp)
        uc.reg_write(arm.UC_ARM_REG_LR, RETURN)
        uc.reg_write(arm.UC_ARM_REG_FPSCR, FPSCR)
        self._written.clear()
        try:
            uc.emu_start(address, RETURN, count=INSTRUCTIONS)
        except unicorn.UcError as error:
            raise RuntimeError(f"the original stopped at 0x{uc.reg_read(arm.UC_ARM_REG_PC):08X}: {error}") from None
        if uc.reg_read(arm.UC_ARM_REG_PC) != RETURN:
            raise RuntimeError(f"the original didn't return: it was at 0x{uc.reg_read(arm.UC_ARM_REG_PC):08X} after {INSTRUCTIONS} instructions")
        for at, size in self._written:
            if not any(start <= at and at + size <= start + len(data) for start, data in memory.items()):
                raise RuntimeError(f"the original wrote {size} bytes of the game's own data at 0x{at:08X}, which the case doesn't list (uses=[Global(...)])")
        after = {at: bytes(uc.mem_read(at, len(data))) for at, data in memory.items()}
        for at, data in kept.items():
            uc.mem_write(at, data)
        words = [uc.reg_read(getattr(arm, f"UC_ARM_REG_{name}")) for name in ("R0", "R1")]
        return words, [uc.reg_read(getattr(arm, f"UC_ARM_REG_S{i}")) for i in range(4)], after
