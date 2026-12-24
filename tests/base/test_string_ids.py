#!/usr/bin/env python3
"""String ids (src/game/base/string_id.cpp) against the original's own functions, run in Unicorn.

    MSR_CODE_BIN=/path/to/code.bin python3 tests/base/test_string_ids.py

Needs a C++20 compiler ($CXX, else c++) and the unicorn package. Builds in a temporary folder.
"""
import binascii
import os
import random
import struct
import subprocess
import sys
import tempfile

import unicorn
from unicorn import arm_const as reg

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
IDS = 8


def name_hash(text):
    return binascii.crc32(text) ^ 0xFFFFFFFF


class Ours:
    def __init__(self, folder):
        program = os.path.join(folder, 'string_id_probe')
        subprocess.run([os.environ.get('CXX', 'c++'), '-std=c++20', '-O1', '-g', '-Wall', '-Wextra', '-Werror',
                        '-fsanitize=address,undefined', '-fno-sanitize-recover=all', '-I', os.path.join(ROOT, 'src'),
                        os.path.join(ROOT, 'src/game/base/string_id.cpp'),
                        os.path.join(ROOT, 'tests/base/string_id_probe.cpp'), '-o', program], check=True)
        self.run = subprocess.Popen([program], stdin=subprocess.PIPE, stdout=subprocess.PIPE)

    def read(self, n):
        data = self.run.stdout.read(n)
        if len(data) != n:
            sys.exit('FAIL: our program stopped (exit %s)' % self.run.wait())
        return data

    def step(self, kind, at, other=0, text=b''):
        self.run.stdin.write(kind.encode() + struct.pack('<III', at, other, len(text)) + text)
        self.run.stdin.flush()
        names = struct.unpack('<I', self.read(4))[0]
        ids = []
        for _ in range(IDS):
            released, empty, same, h, uses, size = struct.unpack('<6I', self.read(24))
            ids.append((released, empty, same, h, uses, self.read(size)))
        return names, ids


class Original:
    """The handles are words at HANDLES. Only the heap and its lock are answered here."""
    HEAP, STACK, STOP = 0x40000000, 0x60000000, 0x70000000
    POOL = 0x7049EC
    MAKE, MAKE_HASHED, EMPTY, ASSIGN, RELEASE = 0x1B2D94, 0x1B2EBC, 0x1B2FE0, 0x1D0DD4, 0x1B3180

    def __init__(self, code):
        self.uc = uc = unicorn.Uc(unicorn.UC_ARCH_ARM, unicorn.UC_MODE_ARM)
        uc.reg_write(reg.UC_ARM_REG_C1_C0_2, uc.reg_read(reg.UC_ARM_REG_C1_C0_2) | 0xF << 20)
        uc.reg_write(reg.UC_ARM_REG_FPEXC, 1 << 30)
        uc.mem_map(0x100000, 0x800000)
        uc.mem_write(0x100000, code)
        uc.mem_map(self.HEAP, 0x4000000)
        uc.mem_map(self.STACK, 0x100000)
        uc.mem_map(self.STOP, 0x1000)
        uc.mem_write(self.STOP, struct.pack('<I', 0xE12FFF1E) * 0x400)   # bx lr
        uc.hook_add(unicorn.UC_HOOK_CODE, self.answer, begin=self.STOP, end=self.STOP + 0xFFF)
        # 0x13AE20 starts the heaps, 0x18F964 the allocator, 0x151004 one of its heaps, 0x1510B4 whether text is constant
        for at, stub in ((0x13AE20, 0x10), (0x18F964, 0x20), (0x151004, 0x20), (0x1510B4, 0x30)):
            uc.mem_write(at, struct.pack('<II', 0xE51FF004, self.STOP + stub))   # ldr pc, [pc, #-4]
        self.top, self.live = self.HEAP, {}
        table = self.alloc(0x40)
        self.allocator = self.alloc(4)
        self.poke(self.allocator, table)
        self.poke(table + 0x20, self.STOP + 0x40, self.STOP + 0x50)   # +0x20 allocate, +0x24 free
        self.handles, self.temporary = self.alloc(4 * IDS), self.alloc(4)
        self.words, self.string = self.alloc(0x400), self.alloc(0x14)
        for i in range(IDS):
            self.call(self.EMPTY, self.handles + 4 * i)

    def alloc(self, size):
        at = self.top
        self.top += (size + 15) & ~15
        self.uc.mem_write(at, bytes(self.top - at))
        return at

    def poke(self, at, *values):
        self.uc.mem_write(at, struct.pack('<%dI' % len(values), *values))

    def peek(self, at):
        return struct.unpack('<I', self.uc.mem_read(at, 4))[0]

    def answer(self, uc, at, _size, _data):
        stub = at - self.STOP
        if stub == 0x20:
            uc.reg_write(reg.UC_ARM_REG_R0, self.allocator)
        elif stub == 0x30:
            uc.reg_write(reg.UC_ARM_REG_R0, 0)
        elif stub == 0x40:
            size = uc.reg_read(reg.UC_ARM_REG_R1)
            at = self.alloc(size)
            self.live[at] = size
            uc.reg_write(reg.UC_ARM_REG_R0, at)
        elif stub == 0x50:
            gone = uc.reg_read(reg.UC_ARM_REG_R1)
            uc.mem_write(gone, b'\xDD' * self.live.pop(gone))   # a second free of the same block stops the test

    def call(self, at, *args):
        for register, value in zip((reg.UC_ARM_REG_R0, reg.UC_ARM_REG_R1), args):
            self.uc.reg_write(register, value)
        self.uc.reg_write(reg.UC_ARM_REG_SP, self.STACK + 0xF0000)
        self.uc.reg_write(reg.UC_ARM_REG_LR, self.STOP)
        self.uc.emu_start(at, self.STOP, count=10_000_000)
        if self.uc.reg_read(reg.UC_ARM_REG_PC) != self.STOP:
            raise RuntimeError('0x%x did not return' % at)

    def step(self, kind, at, other=0, text=b''):
        handle = self.handles + 4 * at
        self.uc.mem_write(self.words, text + b'\0')
        if kind == 'r':
            self.call(self.RELEASE, handle)
        elif kind in 'ac':
            self.call(self.ASSIGN, handle, self.handles + 4 * other)
        else:
            if kind == 'h':
                self.poke(self.string, self.words, len(text), 0, 0, other)
                self.call(self.MAKE_HASHED, self.temporary, self.string)
            elif kind == 'e':
                self.call(self.EMPTY, self.temporary)
            else:
                self.call(self.MAKE, self.temporary, 0 if kind == 'n' else self.words)
            if self.peek(handle):
                self.call(self.ASSIGN, handle, self.temporary)
                self.call(self.RELEASE, self.temporary)
            else:   # assigning to a released id goes through null (docs/string-ids.md), so it takes this one over
                self.poke(handle, self.peek(self.temporary))
        return self.state()

    def state(self):
        pool = self.peek(self.POOL)
        entries = [self.peek(self.handles + 4 * i) for i in range(IDS)]
        ids = []
        for entry in entries:
            if not entry:
                ids.append((1, 0, entries.index(entry), 0xFFFFFFFF, 0, b''))
                continue
            words = self.peek(entry)
            text = bytes(self.uc.mem_read(words, 0x400)).split(b'\0')[0] if words else b''
            ids.append((0, int(entry == pool + 4), entries.index(entry), self.peek(entry + 0x10), self.peek(entry + 0x14),
                        text))
        return self.peek(pool + 0x44), ids


def colliding(rng):
    """Two texts with one hash."""
    seen = {}
    while True:
        text = bytes(rng.choice(b'abcdefghijklmnopqrstuvwxyz') for _ in range(8))
        other = seen.setdefault(name_hash(text), text)
        if other != text:
            return other, text


def main():
    with open(os.environ['MSR_CODE_BIN'], 'rb') as f:
        original = Original(f.read())
    rng = random.Random(35)
    first, second = colliding(rng)
    checks, failures = 0, 0
    with tempfile.TemporaryDirectory() as folder:
        ours = Ours(folder)

        def step(what, *op):
            nonlocal checks, failures
            checks += 1
            got, want = ours.step(*op), original.step(*op)
            if got != want:
                failures += 1
                if failures < 10:
                    print('FAIL: %s %r:\n  ours     %r\n  original %r' % (what, op, got, want))
            return want

        made = step('a name', 'm', 0, 0, first)[1][0]
        assert made[4] == 1 and made[5] == first
        assert step('a second text with the hash becomes the first', 'm', 1, 0, second)[1][1][5] == first
        step('one use fewer', 'r', 0)
        assert step('the last use', 'e', 1)[0] == 1
        assert step('made again, with the new text', 'm', 2, 0, second)[1][2][5] == second
        state = step('a name under the hash of nothing', 'h', 3, 0xFFFFFFFF, b'real')[1][3]
        assert state[1] == 0 and state[5] == b''
        step('null', 'n', 4)
        step('no length', 'm', 5)
        step('a string object with no length', 'h', 6, 1234)

        texts = [b'', first, second, b'a', b'A', b'system/files.toc'] + [b'n%d' % i for i in range(20)]
        for _ in range(4000):
            kind, at, other = rng.choice('mmmhhacern'), rng.randrange(IDS), rng.randrange(IDS)
            text = rng.choice(texts)
            released = [i for i in range(IDS) if not original.peek(original.handles + 4 * i)]
            if kind in 'ac' and (at in released or other in released):
                continue   # through null in the original
            if kind == 'r' and at in released:
                continue
            if kind == 'h':
                other = rng.choice((name_hash(text), name_hash(first), 0xFFFFFFFF, 7))
            step('a random step', kind, at, other, text)
        ours.run.stdin.close()
        if ours.run.wait():
            failures += 1
            print('FAIL: our program ended with %d' % ours.run.returncode)
    print('%d steps compared, %d failed' % (checks, failures))
    return bool(failures)


if __name__ == '__main__':
    sys.exit(main())
