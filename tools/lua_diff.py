#!/usr/bin/env python3
"""Run Lua scripts in the game's own Lua and in ours, and compare the output.

  tools/lua_diff.py run  FILE.lua...    what the scripts print, and how they end
  tools/lua_diff.py dump FILE.lua...    the bytecode the two compilers make

The game's Lua is the original machine code from code.bin (MSR_CODE_BIN or --code), run in Unicorn. Ours is the
lua_probe program (MSR_PROGRAM or --probe, else build/lua_probe). Both run in the float mode the game sets.
Table and function addresses are left out of the comparison. Exit status 1 if anything differs.
--coverage FILE adds the addresses that ran to a pickled set of (address, size) blocks.
Needs the unicorn package. tests/lua uses this file for the tests in the ledger (docs/testing.md).
"""
import argparse, os, pickle, re, struct, subprocess, sys
from unicorn import UC_ARCH_ARM, UC_HOOK_BLOCK, UC_HOOK_CODE, UC_MODE_ARM, Uc, UcError
from unicorn.arm_const import *

BASE = 0x100000
NEWSTATE, OPENLIBS, GETS = 0x12E1C8, 0x1142F4, 0x17F510
PRINT_HOOK, SETLOCALE = 0x75AAC8, 0x306158 | 1  # setlocale and the generator are Thumb
SEED_START, SEED, RANDOM = 0x10102C | 1, 0x101000 | 1, 0x103580 | 1
FPSCR = 0x03000000  # flush to zero, default NaN (0x142210)
HEAP, HEAP_SIZE, STACK, STUB = 0x10000000, 0x4000000, 0x20000000, 0x30000000
ALLOC, PRINT, WRITER = STUB + 4, STUB + 8, STUB + 12
REGS = UC_ARM_REG_R0, UC_ARM_REG_R1, UC_ARM_REG_R2, UC_ARM_REG_R3
TIMEOUT = 280  # seconds for one script


class Game:
    """One Lua state in the original code, with the allocator, the print hook and the dump writer on our side."""

    def __init__(self, code, functions, coverage=None):
        self.f = functions
        u = self.u = Uc(UC_ARCH_ARM, UC_MODE_ARM, UC_CPU_ARM_11MPCORE)
        u.mem_map(BASE, 0x700000)
        u.mem_write(BASE, code)
        u.mem_map(HEAP, HEAP_SIZE)
        u.mem_map(STACK, 0x100000)
        u.mem_map(STUB, 0x1000)
        u.reg_write(UC_ARM_REG_C1_C0_2, u.reg_read(UC_ARM_REG_C1_C0_2) | 0xF << 20)
        u.reg_write(UC_ARM_REG_FPEXC, 1 << 30)
        u.mem_write(STUB, struct.pack('<I', 0xE12FFF1E) * 64)  # bx lr
        u.hook_add(UC_HOOK_CODE, self.stub, begin=STUB, end=STUB + 0x100)
        if coverage is not None:
            u.hook_add(UC_HOOK_BLOCK, lambda u, a, n, _: coverage.add((a, n)), begin=BASE, end=0x6C4848)
        self.free, self.size, self.top, self.out = {}, {}, HEAP, []
        self.call(SETLOCALE, 0x1F, self.put(b'C'))
        self.call(SEED_START)
        self.L = self.call(NEWSTATE, ALLOC, 0)
        u.mem_write(PRINT_HOOK, struct.pack('<I', PRINT))
        self.call(OPENLIBS, self.L)

    def cstr(self, a):
        s = b''
        while b'\0' not in s:
            s += bytes(self.u.mem_read(a + len(s), 64))
        return s.split(b'\0')[0]

    def put(self, b):
        p = self.alloc(len(b) + 1)
        self.u.mem_write(p, b + b'\0')
        return p

    def alloc(self, n):
        n = max(8, (n + 7) & ~7)
        if self.free.get(n):
            p = self.free[n].pop()
        else:
            p = self.top
            if p + n > HEAP + HEAP_SIZE:
                return 0
            self.top += n
        self.size[p] = n
        return p

    def release(self, p):
        self.free.setdefault(self.size.pop(p), []).append(p)

    def stub(self, u, address, *_):
        r = [u.reg_read(x) for x in REGS]
        if address == ALLOC:
            _, p, old, new = r
            q = self.alloc(new) if new else 0
            if p and q:
                u.mem_write(q, bytes(u.mem_read(p, min(old, new))))
            if p and (q or not new):
                self.release(p)
            u.reg_write(UC_ARM_REG_R0, q)
        elif address == PRINT:
            self.out.append(self.cstr(r[0]))
        elif address == WRITER:
            self.out.append(bytes(u.mem_read(r[1], r[2])) if r[2] else b'')
            u.reg_write(UC_ARM_REG_R0, 0)

    def call(self, f, *args):
        for x, v in zip(REGS, args):
            self.u.reg_write(x, v & 0xFFFFFFFF)
        self.u.reg_write(UC_ARM_REG_SP, STACK + 0xFF000)
        self.u.reg_write(UC_ARM_REG_LR, STUB)
        self.u.reg_write(UC_ARM_REG_FPSCR, FPSCR)
        self.u.emu_start(f, STUB, timeout=TIMEOUT * 1000000)
        pc = self.u.reg_read(UC_ARM_REG_PC)
        if pc != STUB:
            raise RuntimeError('out of time at %06X' % pc)
        return self.u.reg_read(UC_ARM_REG_R0)

    def go(self, mode, text, name):
        data = self.put(struct.pack('<II', self.put(text), len(text)))
        status = self.call(self.f['lua_load'], self.L, GETS, data, self.put(name))
        if not status and mode == 'dump':
            self.call(self.f['lua_dump'], self.L, WRITER, 0)
            return b''.join(self.out)
        status = status or self.call(self.f['lua_pcall'], self.L, 0, 0, 0)
        if status:
            p = self.call(self.f['lua_tolstring'], self.L, -1, 0)
            self.out.append(b'status %d: %s\n' % (status, self.cstr(p) if p else b'(null)'))
        self.call(self.f['lua_close'], self.L)
        return b''.join(self.out)


def plain(t):
    return re.sub(rb'(table|function|userdata|thread): (0x)?[0-9a-f]+', rb'\1: address', t)


def functions():
    with open(os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'docs', 'lua-map.tsv')) as f:
        return {c[2]: int(c[0], 16) for c in (l.split('\t') for l in f) if c[0] != 'address'}


def compare(probe, code, mode, path, coverage=None, leave_out=None):
    """[(line, ours, the game's)] where the two differ, and how many lines (or bytes of bytecode) there were. Lines that
    match the pattern leave_out don't count."""
    with open(path, 'rb') as f:
        text, name = f.read(), b'@' + os.path.basename(path).encode()
    ours = subprocess.run([probe, mode, path], capture_output=True, timeout=TIMEOUT).stdout
    try:
        game = Game(code, functions(), coverage).go(mode, text, name)
    except (UcError, RuntimeError) as e:
        game = b'stopped: ' + str(e).encode()
    if mode == 'dump':
        return ([] if ours == game else [(0, b'%d bytes' % len(ours), b'%d other bytes' % len(game))]), len(game)
    ours, game = plain(ours).split(b'\n'), plain(game).split(b'\n')
    if leave_out:
        ours, game = ([x for x in side if not re.search(leave_out, x)] for side in (ours, game))
    pairs = [(i, x, y) for i, (x, y) in enumerate(zip(ours, game), 1) if x != y]
    if len(ours) != len(game):
        pairs.append((min(len(ours), len(game)) + 1, b'%d lines' % len(ours), b'%d lines' % len(game)))
    return pairs, len(game)


def main():
    p = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    root = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..')
    p.add_argument('--code', default=os.environ.get('MSR_CODE_BIN'))
    p.add_argument('--probe', default=os.environ.get('MSR_PROGRAM', os.path.join(root, 'build', 'lua_probe')))
    p.add_argument('--coverage')
    p.add_argument('mode', choices=('run', 'dump'))
    p.add_argument('files', nargs='+')
    a = p.parse_args()
    if not a.code:
        p.error('give --code (or MSR_CODE_BIN)')
    code = open(a.code, 'rb').read()
    coverage = set() if a.coverage else None
    if a.coverage and os.path.exists(a.coverage):
        coverage = pickle.load(open(a.coverage, 'rb'))
    bad = 0
    for path in a.files:
        pairs, _ = compare(a.probe, code, a.mode, path, coverage)
        bad += bool(pairs)
        print('%-9s %s' % ('DIFFERENT' if pairs else 'same', path), flush=True)
        for i, x, y in pairs[:12]:
            print('  line %d\n    ours %s\n    game %s' % (i, x.decode('latin1')[:150], y.decode('latin1')[:150]))
    if a.coverage:
        pickle.dump(coverage, open(a.coverage, 'wb'))
    print('%d of %d different' % (bad, len(a.files)))
    return 1 if bad else 0


if __name__ == '__main__':
    sys.exit(main())
