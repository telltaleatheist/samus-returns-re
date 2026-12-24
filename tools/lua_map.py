#!/usr/bin/env python3
"""Check docs/lua-map.tsv, the map of the game's Lua 5.1 functions, against code.bin.

  tools/lua_map.py [--code code.bin] tables
      The constant tables in the program against the ones in the stock source.
  tools/lua_map.py [--code code.bin] check
      Every mapped function: its extent, its calls and its strings against the stock function of that name.
  tools/lua_map.py [--code code.bin] calls ADDRESS
      What one mapped function calls and which strings it uses, by name.

code.bin is the decompressed program from the player's own dump, loaded at 0x100000: --code or MSR_CODE_BIN.
The stock source is an unpacked lua-5.1.4 folder: --lua or MSR_LUA_SRC. `check` compiles it with clang to read
its call graph. Exit status 1 if anything differs.
"""
import argparse, bisect, os, re, struct, subprocess, sys

BASE, TEXT_END = 0x100000, 0x6C4848
MAP = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'docs', 'lua-map.tsv')

# where the program keeps the stock tables
OPMODES, PRIORITY, LOG2 = 0x6CB420, 0x6CB446, 0x6C8778
NAMES = {  # address: (file, start of the array in the source)
    0x6C895C: ('ltm.c', 'luaT_typenames[]'),
    0x6C8988: ('ltm.c', 'luaT_eventname[]'),
    0x6C8608: ('llex.c', 'luaX_tokens []'),
    0x6C8238: ('lbaselib.c', 'const opts[]'),
    0x6C81F0: ('lbaselib.c', 'statnames[]'),
}
LIBS = {
    0x6C8128: ('lbaselib.c', 'base_funcs[]'),
    0x6C8200: ('lbaselib.c', 'co_funcs[]'),
    0x6C8688: ('lmathlib.c', 'mathlib[]'),
    0x6C8878: ('lstrlib.c', 'strlib[]'),
    0x6C890C: ('ltablib.c', 'tab_funcs[]'),
}


class Code:
    def __init__(self, path):
        self.b = open(path, 'rb').read()

    def u32(self, a):
        return struct.unpack_from('<I', self.b, a - BASE)[0]

    def cstr(self, a):
        if not BASE <= a < BASE + len(self.b):
            return None
        s = self.b[a - BASE:a - BASE + 200].split(b'\0')[0]
        return s.decode() if s and all(9 <= c < 14 or c == 27 or 32 <= c < 127 for c in s) else None


class Row:
    def __init__(self, line):
        f = line.rstrip('\n').split('\t')
        self.addr, self.size, self.name, self.file, self.status = int(f[0], 16), int(f[1]), *f[2:5]
        self.note = f[7]


def read_map():
    with open(MAP) as f:
        return [Row(l) for l in f if l.strip() and l[0] != '#' and not l.startswith('address')]


def scan(code, addr, size):
    """Branch targets outside the function and the strings it points at."""
    out, strings, end = set(), set(), addr + size
    pool = set()
    for p in range(addr, end, 4):
        if p in pool:
            continue
        w = code.u32(p)
        if w >> 28 == 0xF and (w >> 25) & 7 != 5:
            continue
        if (w >> 25) & 7 == 5:  # B, BL, BLX
            off = (w & 0xFFFFFF) << 2
            off -= (off & 0x2000000) << 1
            t = p + 8 + off + ((w >> 23) & 2 if w >> 28 == 0xF else 0)
            if not addr <= t < end and BASE <= t < TEXT_END:
                out.add(t)
        elif w & 0x0F7F0000 == 0x051F0000:  # LDR from the literal pool
            q = p + 8 + ((w & 0xFFF) if w & 0x800000 else -(w & 0xFFF))
            if BASE <= q < TEXT_END:
                pool.add(q)
                v = code.u32(q)
                s = code.cstr(v)
                if s:
                    strings.add(s)
        elif w & 0x0FFF0000 in (0x028F0000, 0x024F0000):  # ADD/SUB from pc
            r = (w >> 7) & 30
            imm = w & 0xFF
            imm = ((imm >> r) | (imm << (32 - r))) & 0xFFFFFFFF
            s = code.cstr(p + 8 + imm if w & 0x800000 else p + 8 - imm)
            if s:
                strings.add(s)
    if code.u32(end - 4) == 0xE1A00000:  # the linker's mov r0, r0 in place of a tail call to the next function
        out.add(end)
    return out, strings


def stock_graph(src, cc='clang'):
    """name: (calls, strings, file) for every function in the stock source, from clang's IR."""
    g = {}
    for f in sorted(os.listdir(src)):
        if not re.fullmatch(r'l\w+\.c', f) or f in ('lua.c', 'luac.c'):
            continue
        ir = subprocess.run([cc, '-w', '-S', '-emit-llvm', '-O0', '-D_FORTIFY_SOURCE=0', '-o', '-', '-I' + src,
                             os.path.join(src, f)], check=True, capture_output=True, text=True).stdout
        text = {}
        for n, s in re.findall(r'^@([\w.]+) = .*? c"(.*?)\\00"', ir, re.M):
            text[n] = re.sub(r'\\(\\|[0-9A-F]{2})', lambda m: '\\' if m[1] == '\\' else chr(int(m[1], 16)), s)
        for m in re.finditer(r'^define .*?@(\w+)\((.*?)^\}', ir, re.M | re.S):
            calls = {c for c in re.findall(r'\bcall [^\n]*?@"?(?:\\01_)?([\w.]+)"?\(', m[2])}
            refs = {c for c in re.findall(r'@([\w.]+)', m[2])}
            g[m[1]] = (calls, {text[r] for r in refs if r in text}, f, refs)
    return g


def check(code, src):
    rows = read_map()
    lua = [r for r in rows if r.file not in ('crt', 'engine')]
    name = {r.addr: r.name for r in rows}
    mapped = {r.name for r in lua}
    bad = 0

    def say(r, text):
        nonlocal bad
        bad += 1
        print('%06X %-20s %s' % (r.addr, r.name, text))

    starts = sorted((r.addr, r) for r in rows if r.file != 'crt')
    for (a, r), (b, q) in zip(starts, starts[1:]):
        if a + r.size > b:
            say(r, 'runs into %s' % q.name)
    called = {}
    for r in lua:
        called[r.name] = scan(code, r.addr, r.size)
    heads = [a for a, _ in starts]
    for r in lua:  # no branch lands inside another mapped function
        for t in called[r.name][0]:
            i = bisect.bisect_right(heads, t) - 1
            q = starts[i][1]
            if q.addr < t < q.addr + q.size:
                say(r, 'branches into the middle of %s' % q.name)

    g = stock_graph(src)
    # macros and C library names the ARM build spells differently
    libc = {r.name for r in rows if r.file == 'crt'}

    def reach(n, seen):
        for c in g.get(n, ((),))[0]:
            if c not in seen:
                seen.add(c)
                reach(c, seen)
        return seen

    def strings(n, seen):
        """Strings of a function and of the callees that have no copy of their own in the program."""
        seen.add(n)
        s = set(g[n][1])
        for c in g[n][0]:
            if c in g and c not in mapped and c not in seen:
                s |= strings(c, seen)
        return s

    compared = 0
    for r in lua:
        if r.name not in g:
            say(r, 'no stock function of that name')
            continue
        compared += 1
        targets, have = called[r.name]
        known = r.note  # a difference the note names is an explained one
        full = reach(r.name, set())
        for t in sorted(targets):
            n = name.get(t)
            if n is None:
                if '%06X' % t not in known:
                    say(r, 'calls %06X, not in the map' % t)
            elif n not in libc and n not in full and n not in known:
                say(r, 'calls %s, which the stock function never reaches' % n)
        got = {name.get(t) for t in targets}
        for c in sorted(g[r.name][0]):
            if c in mapped and c != r.name and c not in got and c not in known:
                inner = {x for x in reach(c, set()) if x in mapped and x != r.name}
                if not (inner & got) and inner:
                    say(r, 'does not call %s' % c)
        want = {s for s in strings(r.name, set()) if len(s) > 3}
        for s in sorted(want - have):
            if s not in known and repr(s) not in known:
                say(r, 'stock string not found: %r' % s)
        every = {s for n in full | {r.name} if n in g for s in g[n][1]}
        for s in sorted(x for x in have - every if len(x) > 3):
            if s not in known:
                say(r, 'string the stock function does not have: %r' % s)
    absent = sorted(n for n in g if n not in mapped and g[n][2] in {r.file for r in lua})
    print('%d functions compared with stock, %d differences' % (compared, bad))
    print('stock functions with no copy of their own (inlined or left out): %d' % len(absent))
    return bad


def tables(code, src):
    bad = 0
    name = {r.addr: r.name for r in read_map()}

    def report(what, ok):
        nonlocal bad
        bad += not ok
        print('%-40s %s' % (what, 'same' if ok else 'DIFFERENT'))

    def text(f, start, end='};'):
        t = open(os.path.join(src, f)).read()
        t = t[t.index(start):]
        return t[:t.index(end)]

    def octets(a, n):
        return list(code.b[a - BASE:a - BASE + n])

    enum = dict(OpArgN=0, OpArgU=1, OpArgR=2, OpArgK=3, iABC=0, iABx=1, iAsBx=2)
    t = open(os.path.join(src, 'lopcodes.c')).read()
    v = [int(t1) << 7 | int(a) << 6 | enum[b] << 4 | enum[c] << 2 | enum[m]
         for t1, a, b, c, m in re.findall(r'opmode\((\d), (\d), (\w+), (\w+), (\w+)\)', t)]
    report('luaP_opmodes, %d opcodes' % len(v), v == octets(OPMODES, len(v)))
    v = [int(x) for p in re.findall(r'\{(\d+), (\d+)\}', text('lparser.c', 'priority[] = {')) for x in p]
    report('operator priorities, %d bytes' % len(v), v == octets(PRIORITY, len(v)))
    v = [int(x) for x in re.findall(r'\d+', text('lobject.c', 'log_2[256] = {').split('{')[1])]
    report('log_2, %d bytes' % len(v), v == octets(LOG2, len(v)))
    for a, (f, start) in NAMES.items():
        v = re.findall(r'"([^"]*)"', text(f, start))
        report('%s in %s, %d names' % (start.split('[')[0].split()[-1], f, len(v)),
               v == [code.cstr(code.u32(a + 4 * i)) for i in range(len(v))])
    for a, (f, start) in LIBS.items():
        v = re.findall(r'\{"(\w+)",\s*(\w+)\}', text(f, start))
        b = []
        while code.u32(a):
            b.append((code.cstr(code.u32(a)), name.get(code.u32(a + 4))))
            a += 8
        report('%s in %s, %d functions' % (start[:-2], f, len(v)), sorted(v) == sorted(b))
    return bad


def main():
    p = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    p.add_argument('--code', default=os.environ.get('MSR_CODE_BIN'))
    p.add_argument('--lua', default=os.environ.get('MSR_LUA_SRC'))
    p.add_argument('command', choices=('tables', 'check', 'calls'))
    p.add_argument('address', nargs='?')
    a = p.parse_args()
    if not a.code:
        p.error('give the path to code.bin with --code or MSR_CODE_BIN')
    code = Code(a.code)
    if a.command == 'calls':
        rows = {r.addr: r for r in read_map()}
        r = rows[int(a.address, 16)]
        t, s = scan(code, r.addr, r.size)
        print(r.name, r.file, r.status)
        for x in sorted(t):
            print('  %06X %s' % (x, rows[x].name if x in rows else '?'))
        for x in sorted(s):
            print('  %r' % x)
        return 0
    if not a.lua:
        p.error('give the lua-5.1.4 folder with --lua or MSR_LUA_SRC')
    src = os.path.join(a.lua, 'src') if os.path.isdir(os.path.join(a.lua, 'src')) else a.lua
    return 1 if (tables if a.command == 'tables' else check)(code, src) else 0


if __name__ == '__main__':
    sys.exit(main())
