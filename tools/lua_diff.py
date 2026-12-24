#!/usr/bin/env python3
"""Run Lua scripts in the game's own Lua and in stock 5.1.4, and compare the output.

  tools/lua_diff.py run  FILE.lua...    what the scripts print, and how they end
  tools/lua_diff.py dump FILE.lua...    the bytecode the two compilers make

The game's Lua is the original machine code from code.bin (MSR_CODE_BIN or --code), run in Unicorn. Stock is the
lua-5.1.4 source (MSR_LUA_SRC or --lua), built here with clang and set up as docs/lua.md says the game's is.
Table and function addresses and the sign of a NaN are left out of the comparison. Exit status 1 if anything differs.
--coverage FILE adds the addresses that ran to a pickled set of (address, size) blocks.
Needs the unicorn package.
"""
import argparse, os, pickle, re, struct, subprocess, sys, tempfile
from unicorn import UC_ARCH_ARM, UC_HOOK_BLOCK, UC_HOOK_CODE, UC_MODE_ARM, Uc, UcError
from unicorn.arm_const import *

BASE = 0x100000
NEWSTATE, OPENLIBS, GETS = 0x12E1C8, 0x1142F4, 0x17F510
PRINT_HOOK, SETLOCALE = 0x75AAC8, 0x306158 | 1  # setlocale is Thumb
HEAP, HEAP_SIZE, STACK, STUB = 0x10000000, 0x4000000, 0x20000000, 0x30000000
ALLOC, PRINT, WRITER = STUB + 4, STUB + 8, STUB + 12
REGS = UC_ARM_REG_R0, UC_ARM_REG_R1, UC_ARM_REG_R2, UC_ARM_REG_R3
TIMEOUT = 100  # seconds for one script

CONFIG = [  # luaconf.h, stock text and the game's
    ('#define LUA_NUMBER_DOUBLE\n#define LUA_NUMBER\tdouble', '#define LUA_NUMBER\tfloat'),
    ('"%.14g"', '"%.7g"'),
    ('strtod((s), (p))', '((float)strtod((s), (p)))'),
    ('floor((a)/(b))*(b)', 'floorf((a)/(b))*(b)'),
    ('(pow(a,b))', '(powf(a,b))'),
    ('#define LUAL_BUFFERSIZE\t\tBUFSIZ', '#define LUAL_BUFFERSIZE\t\t512'),
    # 32-bit integers, as on the 3DS
    ('#define LUA_INTEGER\tptrdiff_t', '#define LUA_INTEGER\tint'),
    ('#define LUA_INTFRMLEN\t\t"l"\n#define LUA_INTFRM_T\t\tlong', '#define LUA_INTFRMLEN\t\t""\n#define LUA_INTFRM_T\t\tint'),
]
DRIVER = r'''
#include <stdio.h>
#include <string.h>
#include "lua.h"
#include "lauxlib.h"
#include "lualib.h"
static int put(lua_State *L, const void *p, size_t n, void *f) { return fwrite(p, 1, n, f) != n; }
int main(int argc, char **argv) {
  static char b[1 << 21], name[300];
  static const luaL_Reg libs[] = {{"", luaopen_base}, {"table", luaopen_table}, {"string", luaopen_string},
                                  {"math", luaopen_math}, {0, 0}};
  FILE *f = fopen(argv[2], "rb");
  size_t n = fread(b, 1, sizeof b, f);
  const char *q = strrchr(argv[2], '/');
  lua_State *L = luaL_newstate();
  int s;
  snprintf(name, sizeof name, "@%s", q ? q + 1 : argv[2]);
  for (const luaL_Reg *r = libs; r->func; r++) {
    lua_pushcfunction(L, r->func);
    lua_pushstring(L, r->name);
    lua_call(L, 1, 0);
  }
  s = luaL_loadbuffer(L, b, n, name);
  if (!s && argv[1][0] == 'd') return lua_dump(L, put, stdout);
  if (!s) s = lua_pcall(L, 0, 0, 0);
  if (s) printf("status %d: %s\n", s, lua_tostring(L, -1));
  lua_close(L);
  return 0;
}
'''


def build_stock(src, out):
    text = open(os.path.join(src, 'luaconf.h')).read()
    for a, b in CONFIG:
        if a not in text:
            raise SystemExit('luaconf.h is not the one from lua-5.1.4: %r not found' % a)
        text = text.replace(a, b)
    for f in os.listdir(src):
        if f.endswith(('.c', '.h')) and f not in ('lua.c', 'luac.c', 'print.c'):
            with open(os.path.join(out, f), 'wb') as o:
                o.write(open(os.path.join(src, f), 'rb').read())
    open(os.path.join(out, 'luaconf.h'), 'w').write(text)
    open(os.path.join(out, 'driver.c'), 'w').write(DRIVER)
    c = [os.path.join(out, f) for f in sorted(os.listdir(out)) if f.endswith('.c')]
    exe = os.path.join(out, 'stock')
    subprocess.run(['clang', '-w', '-O1', '-ffp-contract=off', '-I' + out, '-o', exe] + c + ['-lm'], check=True)
    return exe


class Game:
    """One Lua state in the original code, with the allocator, the print hook and the dump writer on our side."""

    def __init__(self, code, functions, coverage=None):
        self.f = functions
        u = self.u = Uc(UC_ARCH_ARM, UC_MODE_ARM, UC_CPU_ARM_1176)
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


def tree(b):
    """A chunk without its header, so that the size of size_t doesn't matter."""
    if b[:4] != b'\x1bLua':
        return b
    pos, wide = 12, b[8]

    def take(n):
        nonlocal pos
        pos += n
        return b[pos - n:pos]

    def integer():
        return struct.unpack('<i', take(4))[0]

    def string():
        return take(int.from_bytes(take(wide), 'little'))

    def function():
        f = [string(), take(12), take(4 * integer())]
        for _ in range(integer()):
            t = take(1)[0]
            f.append((t, {0: lambda: b'', 1: lambda: take(1), 3: lambda: take(4), 4: string}[t]()))
        f.append([function() for _ in range(integer())])
        f.append(take(4 * integer()))
        f.append([(string(), take(8)) for _ in range(integer())])
        f.append([string() for _ in range(integer())])
        return f

    r = function()
    assert pos == len(b)
    return r


def plain(t):
    return re.sub(rb'(table|function|userdata|thread): (0x)?[0-9a-f]+', rb'\1: address', t).replace(b'-nan', b'nan')


def main():
    p = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    p.add_argument('--code', default=os.environ.get('MSR_CODE_BIN'))
    p.add_argument('--lua', default=os.environ.get('MSR_LUA_SRC'))
    p.add_argument('--coverage')
    p.add_argument('mode', choices=('run', 'dump'))
    p.add_argument('files', nargs='+')
    a = p.parse_args()
    if not a.code or not a.lua:
        p.error('give --code (or MSR_CODE_BIN) and --lua (or MSR_LUA_SRC)')
    src = os.path.join(a.lua, 'src') if os.path.isdir(os.path.join(a.lua, 'src')) else a.lua
    code = open(a.code, 'rb').read()
    with open(os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'docs', 'lua-map.tsv')) as f:
        functions = {c[2]: int(c[0], 16) for c in (l.split('\t') for l in f) if c[0] != 'address'}
    coverage = set() if a.coverage else None
    if a.coverage and os.path.exists(a.coverage):
        coverage = pickle.load(open(a.coverage, 'rb'))
    bad = 0
    with tempfile.TemporaryDirectory() as tmp:
        stock = build_stock(src, tmp)
        for path in a.files:
            text, name = open(path, 'rb').read(), b'@' + os.path.basename(path).encode()
            want = subprocess.run([stock, a.mode, path], capture_output=True, timeout=TIMEOUT).stdout
            try:
                got = Game(code, functions, coverage).go(a.mode, text, name)
            except (UcError, RuntimeError) as e:
                got = b'stopped: ' + str(e).encode()
            if a.mode == 'dump':
                same = tree(want) == tree(got)
            else:
                want, got = plain(want).split(b'\n'), plain(got).split(b'\n')
                same = want == got
            bad += not same
            print('%-9s %s' % ('same' if same else 'DIFFERENT', path), flush=True)
            if not same and a.mode == 'run':
                pairs = [(i, x, y) for i, (x, y) in enumerate(zip(want, got), 1) if x != y]
                for i, x, y in pairs[:12]:
                    print('  line %d\n    stock %s\n    game  %s' % (i, x.decode('latin1')[:150], y.decode('latin1')[:150]))
                if len(want) != len(got):
                    print('  stock printed %d lines, the game %d' % (len(want), len(got)))
    if a.coverage:
        pickle.dump(coverage, open(a.coverage, 'wb'))
    print('%d of %d different' % (bad, len(a.files)))
    return 1 if bad else 0


if __name__ == '__main__':
    sys.exit(main())
