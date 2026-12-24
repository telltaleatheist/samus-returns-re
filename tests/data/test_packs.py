#!/usr/bin/env python3
"""The file container readers (src/game/data/pack_files.cpp, tools/packs.py) against the original's own code.

    MSR_DUMP="/path/to/your dump.3ds" MSR_CODE_BIN=/path/to/code.bin python3 tests/data/test_packs.py

The original's parsers and lookups run in Unicorn on the packs, files.toc and pack sets of the player's dump, and on
made-up files. Without MSR_DUMP or MSR_CODE_BIN only the made-up files are read, by our two readers. Needs a C++20
compiler ($CXX, else c++), and the unicorn package for the original's side. Builds in a temporary folder.
"""
import os
import random
import struct
import subprocess
import sys
import tempfile

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
sys.path.insert(0, os.path.join(ROOT, 'tools'))
import packs as tool  # noqa: E402

failures = []
checks = 0


def check(what, got, want):
    global checks
    checks += 1
    if got != want:
        failures.append(what)
        print('FAIL: %s: %.200r, not %.200r' % (what, got, want))


class Ours:
    def __init__(self, folder):
        program = os.path.join(folder, 'packs_probe')
        subprocess.run([os.environ.get('CXX', 'c++'), '-std=c++20', '-O1', '-g', '-Wall', '-Wextra', '-Werror',
                        '-fsanitize=address,undefined', '-fno-sanitize-recover=all', '-I', os.path.join(ROOT, 'src'),
                        os.path.join(ROOT, 'src/game/base/string_id.cpp'), os.path.join(ROOT, 'src/game/data/pack_files.cpp'),
                        os.path.join(ROOT, 'tests/data/packs_probe.cpp'), '-o', program], check=True)
        self.run = subprocess.Popen([program], stdin=subprocess.PIPE, stdout=subprocess.PIPE)

    def words(self, n):
        data = self.run.stdout.read(4 * n)
        if len(data) != 4 * n:
            sys.exit('FAIL: our reader stopped (exit %s)' % self.run.wait())
        return struct.unpack('<%dI' % n, data)

    def send(self, kind, data, count):
        self.run.stdin.write(kind + struct.pack('<I', len(data)) + data + struct.pack('<I', count))

    def pack(self, data, hashes):
        self.send(b'p', data, len(hashes))
        self.run.stdin.write(struct.pack('<%dI' % len(hashes), *hashes))
        self.run.stdin.flush()
        ok, _ = self.words(2)
        return bool(ok), [self.words(3) for _ in hashes]

    def toc(self, data, hashes):
        self.send(b't', data, len(hashes))
        self.run.stdin.write(struct.pack('<%dI' % len(hashes), *hashes))
        self.run.stdin.flush()
        ok, _ = self.words(2)
        return bool(ok), [self.words(2) for _ in hashes]

    def texts(self, kind, data, names):
        self.send(kind, data, len(names))
        for name in names:
            self.run.stdin.write(struct.pack('<I', len(name)) + name)
        self.run.stdin.flush()
        return bool(self.words(2)[0])

    def hashes(self, names):
        self.texts(b'h', b'', names)
        return [self.words(1)[0] for _ in names]

    def sets(self, data, keys):
        ok = self.texts(b's', data, keys)
        answers = []
        for _ in keys:
            found, count = self.words(2)
            packs = []
            for _ in range(count):
                packs.append(self.run.stdout.read(self.words(1)[0]))
            answers.append(packs if found else None)
        return ok, answers


class NoMemory(Exception):
    """The original asked for more than the console's 128 MB."""


class Original:
    """The game's code in Unicorn, with its allocator and its interned names (a hash and a text) answered here."""
    FILE, HEAP, STACK, STOP = 0x20000000, 0x40000000, 0x60000000, 0x70000000
    EMPTY_POOL = 0x7049EC

    def __init__(self, code):
        import unicorn
        from unicorn import arm_const as reg
        self.reg = reg
        self.uc = uc = unicorn.Uc(unicorn.UC_ARCH_ARM, unicorn.UC_MODE_ARM)
        uc.reg_write(reg.UC_ARM_REG_C1_C0_2, uc.reg_read(reg.UC_ARM_REG_C1_C0_2) | 0xF << 20)
        uc.reg_write(reg.UC_ARM_REG_FPEXC, 1 << 30)
        uc.mem_map(0x100000, 0x800000)
        uc.mem_write(0x100000, code)
        uc.mem_map(self.FILE, 0x4000000)
        uc.mem_map(self.HEAP, 0x4000000)
        uc.mem_map(self.STACK, 0x100000)
        uc.mem_map(self.STOP, 0x1000)
        uc.mem_write(self.STOP, struct.pack('<I', 0xE12FFF1E) * 0x400)   # bx lr
        self.names = {}
        uc.hook_add(unicorn.UC_HOOK_CODE, self.answer, begin=self.STOP, end=self.STOP + 0xFFF)
        # 0x18F964 the allocator, 0x1B2D94 a name from text, 0x1B3180 and 0x1B2FE0 a name dropped and made empty
        for at, stub in ((0x18F964, 0x10), (0x1B2D94, 0x20), (0x1B3180, 0x30), (0x1B2FE0, 0x30)):
            uc.mem_write(at, struct.pack('<II', 0xE51FF004, self.STOP + stub))   # ldr pc, [pc, #-4]
        self.reset()

    def reset(self):
        self.top = self.HEAP
        self.names = {}
        table = self.alloc(0x40)
        self.allocator = self.alloc(4)
        self.poke(self.allocator, table)
        self.poke(table + 0x20, self.STOP + 0x40, self.STOP + 0x30)   # +0x20 allocate, +0x24 free
        self.poke(self.EMPTY_POOL, self.alloc(0x20))
        files = self.alloc(0x40)
        self.file = self.alloc(4)
        self.poke(self.file, files)
        self.poke(files + 0x14, self.STOP + 0x50, self.STOP + 0x60)   # +0x14 the bytes, +0x18 the size

    def alloc(self, size):
        at = self.top
        self.top += (size + 15) & ~15
        self.uc.mem_write(at, bytes(self.top - at))
        return at

    def poke(self, at, *values):
        self.uc.mem_write(at, struct.pack('<%dI' % len(values), *values))

    def peek(self, at, n=1):
        values = struct.unpack('<%dI' % n, self.uc.mem_read(at, 4 * n))
        return values[0] if n == 1 else values

    def text(self, at):
        return bytes(self.uc.mem_read(at, 512)).split(b'\0')[0]

    def answer(self, uc, at, _size, _data):
        r = self.reg
        stub = at - self.STOP
        if stub == 0x10:
            uc.reg_write(r.UC_ARM_REG_R0, self.allocator)
        elif stub == 0x20:
            self.poke(uc.reg_read(r.UC_ARM_REG_R0), self.name(self.text(uc.reg_read(r.UC_ARM_REG_R1))))
        elif stub == 0x40:
            if uc.reg_read(r.UC_ARM_REG_R1) > 128 << 20:
                raise NoMemory
            uc.reg_write(r.UC_ARM_REG_R0, self.alloc(uc.reg_read(r.UC_ARM_REG_R1)))
        elif stub == 0x50:
            uc.reg_write(r.UC_ARM_REG_R0, self.FILE)
        elif stub == 0x60:
            uc.reg_write(r.UC_ARM_REG_R0, self.size)

    def name(self, text):
        h = tool.name_hash(text.decode('latin-1'))
        if h not in self.names:
            words = self.alloc(len(text) + 1)
            self.uc.mem_write(words, text)
            self.names[h] = entry = self.alloc(0x20)
            self.poke(entry, words, 0, 0, 0, h, 1)
        return self.names[h]

    def call(self, at, *args):
        r = self.reg
        for register, value in zip((r.UC_ARM_REG_R0, r.UC_ARM_REG_R1, r.UC_ARM_REG_R2, r.UC_ARM_REG_R3), args):
            self.uc.reg_write(register, value)
        self.uc.reg_write(r.UC_ARM_REG_SP, self.STACK + 0xF0000)
        self.uc.reg_write(r.UC_ARM_REG_LR, self.STOP)
        self.uc.emu_start(at, self.STOP, count=200_000_000)
        if self.uc.reg_read(r.UC_ARM_REG_PC) != self.STOP:
            raise RuntimeError('0x%x did not return' % at)
        return self.uc.reg_read(r.UC_ARM_REG_R0)

    def load(self, data):
        self.reset()
        self.size = len(data)
        self.uc.mem_write(self.FILE, data)

    def hash(self, text):
        self.load(text)
        return self.call(0x1D0248, self.FILE, len(text), 0xFFFFFFFF)

    def pack(self, data, hashes):
        self.load(data)
        table, key = self.alloc(0x80), self.alloc(4)
        self.call(0x190B90, table)
        ok = self.call(0x1906C0, table, self.file) & 0xFF
        answers = []
        for h in hashes:
            self.poke(key, h)
            at = self.call(0x521758, table, key)
            answers.append((1, *self.peek(at, 2)) if at else (0, 0, 0))
        return bool(ok), answers

    def toc(self, data, hashes):
        self.load(data)
        table, key = self.alloc(0x80), self.alloc(4)
        self.call(0x13B568, table)
        ok = self.call(0x13B154, table, self.file) & 0xFF
        answers = []
        for h in hashes:
            self.poke(key, h)
            at = self.call(0x51DEEC, table, key)
            answers.append((1, self.peek(at)) if at else (0, 0))
        return bool(ok), answers

    def sets(self, data, keys):
        self.load(data)
        table = self.alloc(0x100)
        self.call(0x151820, table)
        self.uc.mem_write(self.STACK, bytes(0x100000))   # its name buffer starts as whatever the stack held
        ok = self.call(0x13B9EC, table, self.file) & 0xFF
        answers = []
        for text in keys:
            key, found = self.alloc(4), self.alloc(0x20)
            self.poke(key, self.name(text))
            self.poke(found + 0x10, self.allocator)
            if not self.call(0x16CF00, table, key, found):
                answers.append(None)
                continue
            packs, node = [], self.peek(found + 8)
            while node:
                packs.append(self.text(self.peek(self.peek(node))))
                node = self.peek(node + 4)
            answers.append(packs)
        return bool(ok), answers


def tool_pack(data, hashes):
    try:
        table = {h: (1, start, end - start) for h, start, end in tool.read_pack(data)}
    except tool.BadFile:
        return False, [(0, 0, 0)] * len(hashes)
    return True, [table.get(h, (0, 0, 0)) for h in hashes]


def tool_toc(data, hashes):
    try:
        table = tool.read_toc(data)
    except tool.BadFile:
        return False, [(0, 0)] * len(hashes)
    return True, [(1, table[h]) if h in table else (0, 0) for h in hashes]


def tool_sets(data, keys):
    ok, sets = tool.read_sets(data)
    answers = [sets.get(k.decode()) for k in keys]
    return ok, [None if a is None else [p.encode() for p in a] for a in answers]


def text(s):
    return struct.pack('<I', len(s) + 1) + s + b'\0'


def make_sets(sets):
    return b'MPSI' + struct.pack('<II', 0x20001, len(sets)) + b''.join(
        text(key) + struct.pack('<I', len(packs)) + b''.join(map(text, packs)) for key, packs in sets)


def make_pack(entries, size, count=None):
    data = struct.pack('<III', 0, 0, len(entries) if count is None else count)
    return (data + b''.join(struct.pack('<III', *e) for e in entries)).ljust(size, b'\x5A')


def compare(kind, what, data, keys, ours, original, strict=True):
    """strict: the original refuses the same files. Where ours is stricter, only our two readers are compared."""
    mine = getattr(ours, kind)(data, keys)
    check(what + ', our reader and the tool', mine, globals()['tool_' + kind](data, keys))
    if original and strict:
        check(what + ', our reader and the original', mine, getattr(original, kind)(data, keys))
    return mine


def made_up(ours, original):
    rng = random.Random(29)
    names = [b'', b'a', b'A', b'a/b.c', b'a\\b.c', bytes(range(1, 128)), b'\xc3\xa9t\xc3\xa9']
    names += [bytes(rng.randrange(1, 128) for _ in range(n)) for n in range(1, 40)]
    got = ours.hashes(names)
    check('hashes, our reader and the tool', got, [tool.name_hash(n.decode('utf-8')) for n in names])
    if original:
        # A byte from 0x80 up makes the original read outside its table (docs/packs.md, "The hash").
        plain = [(n, h) for n, h in zip(names, got) if n.isascii()]
        check('hashes, our reader and the original', [h for _, h in plain], [original.hash(n) for n, _ in plain])

    e = [(7, 0x60, 0x70), (9, 0x70, 0x70), (0xFFFFFFFF, 0x64, 0x80), (7 + 3 * 7, 0x6C, 0x7C)]
    keys = [7, 9, 0xFFFFFFFF, 28, 0, 8]
    compare('pack', 'a small pack', make_pack(e, 0x80), keys, ours, original)
    compare('pack', 'an empty pack', make_pack([], 12), keys, ours, original)
    twice = compare('pack', 'a hash twice', make_pack(e + [(7, 0x78, 0x80)], 0x80), keys, ours, original)
    check('the last of two equal hashes', twice[1][0], (1, 0x78, 8))
    whole = make_pack(e, 12 + 12 * len(e))
    for cut in range(12, len(whole)):
        compare('pack', 'a pack cut at %d' % cut, whole[:cut], keys, ours, original)
    for cut in range(12):
        compare('pack', 'a pack cut at %d' % cut, whole[:cut], keys, ours, original)
    for what, bad, count in (('end before start', (7, 0x70, 0x60), None), ('end past the file', (7, 0x60, 0x81), None),
                             ('start past the file', (7, 0xFFFFFFF0, 0xFFFFFFFF), None),
                             ('count too large', (7, 0x60, 0x70), 0xFFFFFFFF), ('count wraps', (7, 0x60, 0x70), 0x15555556)):
        check(what, compare('pack', what, make_pack([bad], 0x80, count), keys, ours, original, strict=False)[0], False)

    pairs = struct.pack('<9I', 4, 7, 100, 9, 0, 0xFFFFFFFF, 5, 7, 200)
    keys = [7, 9, 0xFFFFFFFF, 1]
    check('the last of two equal hashes in files.toc',
          compare('toc', 'a small files.toc', pairs, keys, ours, original)[1][0], (1, 200))
    compare('toc', 'a files.toc with a high count', struct.pack('<I', 9) + pairs[4:], keys, ours, original)
    check('a files.toc with a low count', compare('toc', 'a files.toc with a low count', struct.pack('<I', 1) + pairs[4:],
                                                  keys, ours, original, strict=False)[0], False)
    for cut in range(len(pairs)):
        compare('toc', 'files.toc cut at %d' % cut, pairs[:cut], keys, ours, original)

    sets = [(b'one', [b'x.pkg', b'y.pkg']), (b'none', []), (b'two', [b'y.pkg', b'z.pkg', b'x.pkg']), (b'one', [b'z.pkg'])]
    keys = [b'one', b'two', b'none', b'nothing', b'ONE']
    good = make_sets(sets)
    check('the last of two equal keys', compare('sets', 'small sets', good, keys, ours, original)[1][0], [b'z.pkg'])
    compare('sets', 'sets with another magic', b'XXXX' + good[4:], keys, ours, original)
    compare('sets', 'a name of 263 bytes', make_sets([(b'k' * 262, [b'p' * 262])]), [b'k' * 262], ours, original)
    check('a name of 264 bytes', compare('sets', 'a name of 264 bytes', make_sets([(b'k' * 263, [])]), keys, ours, original,
                                         strict=False)[0], False)
    parts = sorted({name[:n] for key, packs in sets for name in [key] + packs for n in range(len(name) + 1)})
    kept, no_memory = [], []
    for cut in range(len(good)):
        try:
            kept.append(compare('sets', 'sets cut at %d' % cut, good[:cut], keys + parts, ours, original))
        except NoMemory:   # it takes the text after a cut name for a count, and makes room for that many packs
            no_memory.append(cut)
    if original:
        check('the cuts the original has no memory for', no_memory, [52])
    check('the last cut keeps the sets before it', kept[-1][1][1:3], [[b'y.pkg', b'z.pkg', b'x.pkg'], []])
    for _ in range(3000):
        kind, base = rng.choice((('pack', make_pack(e, 0x80)), ('toc', pairs), ('sets', good)))
        data = bytearray(base)
        for _ in range(rng.randrange(1, 4)):
            data[rng.randrange(len(data))] = rng.choice((0, 1, 0x7F, 0x80, 0xFF, rng.randrange(256)))
        # Bytes that are not text are compared by the pack and toc cases alone.
        if kind == 'sets' and any(b >= 0x80 for b in data):
            ours.sets(bytes(data), keys)
        else:
            compare(kind, 'a damaged ' + kind, bytes(data), keys if kind == 'sets' else [7, 9, 28, 1], ours, None)


def real(ours, original, rom):
    everything = set()
    contents = {}
    for path in tool.packs_of(rom):
        contents[path] = rom.read(path)
        everything.update(h for h, _, _ in tool.read_pack(contents[path]))
    toc = rom.read(tool.TOC)
    everything.update(tool.read_toc(toc))
    everything = sorted(everything)
    rng = random.Random(29)
    for i, (path, data) in enumerate(contents.items()):
        own = [h for h, _, _ in tool.read_pack(data)]
        mine = compare('pack', 'pack %d' % i, data, own + rng.sample(everything, 50), ours, original)
        check('pack %d is sound' % i, mine[0], True)
    compare('toc', 'files.toc', toc, everything + [h ^ 1 for h in everything[::50]], ours, original)
    names = [p.encode() for p in rom.files]
    for path in (tool.SETS, tool.SETS_AUTO):
        data = rom.read(path)
        sets = tool.read_sets(data)[1]
        names += [p.encode() for packs in sets.values() for p in packs]
        check('the sets are sound', compare('sets', 'the pack sets', data, [k.encode() for k in sets] + [b'none'], ours,
                                            original)[0], True)
    names = sorted(set(names))
    got = ours.hashes(names)
    check('real names, our reader and the tool', got, [tool.name_hash(n.decode()) for n in names])
    if original:
        check('real names, our reader and the original', got, [original.hash(n) for n in names])
    print('%d packs, %d different hashes, %d names' % (len(contents), len(everything), len(names)))


def main():
    code, dump = os.environ.get('MSR_CODE_BIN'), os.environ.get('MSR_DUMP')
    original = None
    if code:
        with open(code, 'rb') as f:
            original = Original(f.read())
    with tempfile.TemporaryDirectory() as folder:
        ours = Ours(folder)
        made_up(ours, original)
        if dump:
            real(ours, original, tool.RomFs(dump))
        ours.run.stdin.close()
        check('our reader ends well', ours.run.wait(), 0)
    print('%d checks, %d failed%s%s' % (checks, len(failures), '' if original else '; the original was not run (MSR_CODE_BIN)',
                                        '' if dump else '; no real files were read (MSR_DUMP)'))
    return bool(failures)


if __name__ == '__main__':
    sys.exit(main())
