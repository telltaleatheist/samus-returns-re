"""Find every function in code.bin: where it starts, how big it is, and what it calls and reads.

Used by tools/inventory.py; docs/inventory.md explains the method and how it was checked. `find(image, starts)` takes
the starts already known for certain (the entry point, initializers, the class registrations' functions, vtable
slots) and follows the code from there. Nothing is run.

Needs capstone 5 (pip install capstone), only to tell instructions from data where no known code leads.
"""
import bisect
import struct

from reflection import BASE, TEXT_END, branch_target

CODE, LITERAL, TEXT, PADDING = 1, 2, 3, 4  # what a byte of the text segment is; 0: nothing known reads or runs it
ARM_NOPS = (0xE1A00000, 0xE320F000)
CALL, TAIL = 'call', 'tail'
WEAK = ('pointer', 'literal')


class Function:
    __slots__ = ('address', 'thumb', 'why', 'size', 'code', 'data', 'padding', 'unread', 'calls', 'reads', 'texts',
                 'falls_into', 'end', 'seen', 'pool', 'jumps')

    def __init__(self, address, thumb, why):
        self.address, self.thumb, self.why = address, thumb, why
        self.calls = []       # (site, target, CALL or TAIL)
        self.reads = set()    # the words it loads from its literal pools
        self.texts = set()    # addresses inside the text segment that it takes (strings, tables)
        self.falls_into = 0   # the next function, when the code runs on into it


def signed(value, bits):
    return value - ((value >> (bits - 1)) << bits)


def ends_flow(w):
    """An unconditional ARM instruction that never goes on to the next word."""
    if w >> 28 != 14:
        return False
    return ((w >> 24) & 15 == 10 or w & 0x0FFFFFF0 == 0x012FFF10             # b, bx
            or w & 0x0E108000 == 0x08108000                                   # ldm {.., pc}
            or w & 0x0C10F000 == 0x0410F000                                   # ldr pc
            or w & 0x0DE0F000 == 0x01A0F000                                   # mov pc
            or w & 0x0FE0F010 == 0x0080F000)                                  # add pc, ..


class Finder:
    def __init__(self, image, starts):
        import capstone
        self.arm = capstone.Cs(capstone.CS_ARCH_ARM, capstone.CS_MODE_ARM)
        self.image, self.data = image, image.data
        self.starts = {}  # address -> (thumb, why)
        self.functions = {}
        self.banned = set()
        self.rejected = []  # (address, why it was a candidate): inside another function's code
        for address, why in starts:
            self.add(address & ~1, address & 1, why)

    def add(self, address, thumb, why):
        if BASE <= address < TEXT_END and (thumb or address & 3 == 0) and address not in self.starts \
                and address not in self.banned:
            self.starts[address] = (bool(thumb), why)
            return True
        return False

    def half(self, address):
        return struct.unpack_from('<H', self.data, address - BASE)[0]

    def string_at(self, address):
        """Length with its terminator of the printable string at an address in the text, or 0."""
        end = self.data.find(b'\0', address - BASE)
        raw = self.data[address - BASE:end]
        return len(raw) + 1 if all(9 <= c < 127 for c in raw) and raw else 0

    # One function's code, from its start

    def walk_arm(self, f):
        word, starts, seen, todo = self.image.word, self.starts, set(), [f.address]
        next_start = self.next_start(f.address)
        while todo:
            p = todo.pop()
            while BASE <= p < TEXT_END and p not in seen:
                if p != f.address and p in starts:
                    f.falls_into = p
                    break
                if p in f.pool:
                    break
                w = word(p)
                seen.add(p)
                condition, op, on = w >> 28, (w >> 24) & 15, True
                if condition == 15:
                    if (w >> 25) & 7 == 5:  # blx
                        f.calls.append((p, (branch_target(p, w) + (op & 1) * 2) | 1, CALL))
                elif op == 11:
                    f.calls.append((p, branch_target(p, w), CALL))
                elif op == 10:
                    target = branch_target(p, w)
                    if target in starts and target != f.address or not f.address <= target < next_start:
                        f.calls.append((p, target, TAIL))
                    else:
                        todo.append(target)
                        f.jumps.add(target)
                    on = condition != 14
                elif self.reads_pool(f, p, w):
                    on = not (w & 0x0E00F000 == 0x0400F000 and condition == 14)
                elif w & 0x0E4F0000 == 0x020F0000 and (w >> 21) & 15 in (2, 4) and w & 0xF000 != 0xF000:  # adr
                    turn, value = (w >> 7) & 30, w & 255
                    value = (value >> turn | value << (32 - turn)) & 0xFFFFFFFF if turn else value
                    target = p + 8 + (value if w & 0x00800000 else -value)
                    if BASE <= target < TEXT_END:
                        f.texts.add(target)
                elif w & 0x0FFFF010 == 0x008FF000:  # add pc, pc, r, lsl #2: a table of branches follows the next word
                    for q in range(p + 4, p + 8 + 4 * self.bound(p), 4):
                        if q == p + 4 or word(q) >> 24 == 0xEA:
                            todo.append(q)
                    on = condition != 14
                elif w & 0x0F7FF010 == 0x070FF000 or w & 0x0F7FF010 == 0x071FF000 or w & 0x0FFFF010 == 0x079FF000:
                    for q in range(p + 8, p + 8 + 4 * self.bound(p), 4):  # ldr pc, [pc, r, lsl #2]: addresses follow
                        f.pool.add(q)
                        if self.image.is_code(word(q)):
                            todo.append(word(q))
                    on = condition != 14
                elif condition == 14 and ends_flow(w):
                    on = False
                if not on:
                    break
                p += 4
        f.end = max(seen, default=f.address - 4) + 4
        return seen

    def bound(self, p):
        """Entries of the jump table used at p, from the compare before it."""
        for back in range(1, 9):
            w = self.image.word(p - 4 * back)
            if w & 0x0FF00000 == 0x03500000 and not w & 0xF00:
                return (w & 255) + (self.image.word(p) >> 28 != 3)  # lo: below the count; ls: up to it
        return 0

    def reads_pool(self, f, p, w):
        """Note a pc-relative load, ldr, vldr, ldrd, ldrh, ldrsb or ldrsh. True if w is one."""
        if w & 0x0F3F0000 == 0x051F0000 or w & 0x0F7F0000 == 0x051F0000:
            offset, count = w & 0xFFF, 1
        elif w & 0x0F3F0E00 == 0x0D1F0A00:
            offset, count = (w & 255) * 4, 2 if w & 0x100 else 1
        elif w & 0x0E5F0090 == 0x005F0090 or w & 0x0E5F00F0 == 0x004F00D0:
            offset, count = (w >> 4) & 0xF0 | w & 15, 2 if w & 0xF0 == 0xD0 else 1
        else:
            return False
        address = (p + 8 + (offset if w & 0x00800000 else -offset)) & ~3
        if BASE <= address < TEXT_END:
            f.pool.update(range(address, address + 4 * count, 4))
            f.reads.add(self.image.word(address))
        return True

    def walk_thumb(self, f):
        starts, seen, todo = self.starts, set(), [f.address]
        next_start = self.next_start(f.address)
        while todo:
            p = todo.pop()
            while BASE <= p < TEXT_END and p not in seen:
                if p != f.address and p in starts:
                    f.falls_into = p
                    break
                if p & ~3 in f.pool:
                    break
                h, size = self.half(p), 2
                seen.add(p)
                if h >> 11 == 0x1E:  # bl or blx, two halves
                    low, size = self.half(p + 2), 4
                    seen.add(p + 2)
                    target = p + 4 + 2 * signed((h & 0x7FF) << 11 | low & 0x7FF, 22)
                    f.calls.append((p, target | 1 if low & 0x1000 else target & ~3, CALL))
                elif h >> 12 == 13 and (h >> 8) & 15 < 14:
                    todo.append(p + 4 + 2 * signed(h & 255, 8))
                elif h >> 11 == 0x1C:
                    target = p + 4 + 2 * signed(h & 0x7FF, 11)
                    if target in starts and target != f.address or not f.address <= target < next_start:
                        f.calls.append((p, target | 1, TAIL))
                    else:
                        todo.append(target)
                    break
                elif h >> 8 == 0xBD or h & 0xFF00 == 0x4700 and not h & 0x80 or h & 0xFF87 == 0x4687:
                    break
                elif h >> 11 in (9, 0x14):
                    address = (p + 4 & ~3) + (h & 255) * 4
                    if h >> 11 == 9:
                        f.pool.add(address)
                        f.reads.add(self.image.word(address))
                    else:
                        f.texts.add(address)
                p += size
        f.end = max(seen, default=f.address - 2) + 2
        return seen

    def next_start(self, address):
        i = bisect.bisect_right(self.order, address)
        return self.order[i] if i < len(self.order) else TEXT_END

    # All of them

    def walk(self, addresses):
        """Walk these starts again with what is known now."""
        for a in addresses:
            thumb, why = self.starts[a]
            f = self.functions[a] = Function(a, thumb, why)
            f.pool, f.jumps = set(), set()
            f.seen = (self.walk_thumb if thumb else self.walk_arm)(f)

    def walk_new(self):
        """Walk the new starts, and the function before each: it now ends sooner."""
        self.order = sorted(self.starts)
        redo = set()
        for i, a in enumerate(self.order):
            if a not in self.functions:
                redo.update(self.order[max(i - 1, 0):i + 1])
        self.walk(redo)
        return redo

    def map_bytes(self):
        kinds = self.kinds = bytearray(TEXT_END - BASE)
        for f in self.functions.values():
            for q in f.pool:
                if q < TEXT_END:
                    kinds[q - BASE:q - BASE + 4] = b'\2\2\2\2'
        for f in self.functions.values():
            n = 2 if f.thumb else 4
            mark = b'\1' * n
            for p in f.seen:
                kinds[p - BASE:p - BASE + n] = mark
        for f in self.functions.values():
            for q in f.texts:
                n = self.string_at(q) or 4
                for i in range(q - BASE, min((q - BASE + n + 3) & ~3, len(kinds))):
                    if not kinds[i]:
                        kinds[i] = TEXT

    def follow(self):
        """Add what the known functions call, until nothing is new."""
        while True:
            new = False
            for a in self.walk_new():
                f = self.functions[a]
                for _, target, kind in f.calls:
                    if kind == CALL:
                        new |= self.add(target & ~1, target & 1, kind)
                for target in f.jumps:  # a jump to a function that the code before does not run into
                    if self.saves_return(target) and ends_flow(self.image.word(target - 4)):
                        new |= self.add(target, False, TAIL)
            if not new:
                break
        self.map_bytes()

    def try_tails(self):
        """A jump out of a function goes to a start, unless the function it lands in runs through there itself."""
        new = False
        for f in list(self.functions.values()):
            for _, target, kind in f.calls:
                a = target & ~1
                if kind == TAIL and a not in self.starts and BASE <= a < TEXT_END:
                    g = self.functions[self.order[bisect.bisect_right(self.order, a) - 1]]
                    if self.saves_return(a) and not f.thumb or a not in g.seen:
                        new |= self.add(a, f.thumb, TAIL)
        return new

    def drop_false(self):
        """Drop the starts taken from a mere pointer-like word that an earlier function runs or jumps across."""
        false = set()
        for f in self.functions.values():
            n = f.falls_into
            if n and self.starts[n][1] in WEAK and not f.thumb and self.image.word(n - 4) not in ARM_NOPS \
                    and self.image.word(n - 4) >> 24 not in (0xEB, 0xFA, 0xFB):  # a call that may never return
                false.add(n)
            for _, target, kind in f.calls:
                if kind == TAIL and target & ~1 not in self.starts and target > f.address:
                    i, j = bisect.bisect_right(self.order, f.address), bisect.bisect_right(self.order, target)
                    if j - i <= 3:
                        false.update(a for a in self.order[i:j] if self.starts[a][1] in WEAK and
                                     not (self.saves_return(a) and self.closed(a)))
        if not false:
            return False
        self.banned |= false
        for a in [a for a in self.starts if a in false or self.starts[a][1] in (TAIL, 'gap')]:
            before = self.order[bisect.bisect_left(self.order, a) - 1]
            for b in (a, before):
                self.functions.pop(b, None)
            del self.starts[a]
        return True

    def closed(self, address):
        """Whether the word before is the end of a function: a jump away, padding or data."""
        w = self.image.word(address - 4)
        return ends_flow(w) or w in ARM_NOPS or self.kinds[address - 4 - BASE] != CODE

    def saves_return(self, address):
        return self.image.word(address) & 0xFFFF4000 == 0xE92D4000

    def plausible(self, address):
        """Whether ARM code could start here."""
        w = self.image.word(address)
        return w >> 28 == 14 and w not in ARM_NOPS and any(True for _ in self.arm.disasm_lite(
            self.data[address - BASE:address - BASE + 4], address))

    def pointers(self):
        """Words naming a place in the text that could be code: from the data segments, then from literal pools."""
        for a in range(0x6C5000, self.image.end - 3, 4):
            yield self.image.word(a), 'pointer'
        for f in self.functions.values():
            for v in f.reads:
                yield v, 'literal'

    def try_pointers(self):
        new = 0
        for v, why in list(self.pointers()):
            a = v & ~1
            if not BASE + 0x100 < a < TEXT_END or a in self.starts or v & 2 and not v & 1:
                continue
            kind = self.kinds[a - BASE]
            if v & 1:
                if kind == 0 and (self.half(a) >> 8 == 0xB5 or self.half(a) == 0x4770):
                    new += self.add(a, 1, why)
            elif kind == 0 and self.plausible(a + 4 * (self.image.word(a) in ARM_NOPS)) and self.string_at(a) < 5:
                new += self.add(a, 0, why)
            elif kind == CODE and (self.saves_return(a) and ends_flow(self.image.word(a - 4)) or
                                   self.image.word(a - 4) in ARM_NOPS):  # the linker's nop for a jump to the next
                new += self.add(a, 0, why)
            elif kind == CODE and self.plausible(a):
                self.rejected.append((a, why))
        return new

    def try_gaps(self):
        """Take the first word of every stretch nothing reaches as a function, if it can be one."""
        new, i, kinds = 0, 0, self.kinds
        while i < len(kinds):
            if kinds[i]:
                i += 4 if i % 4 == 0 else 2
                continue
            j = i
            while j < len(kinds) and not kinds[j]:
                j += 2
            a = BASE + i + (-i % 4)
            while a < BASE + j and self.image.word(a) in ARM_NOPS + (0,):
                a += 4
            if a < BASE + j:
                if self.plausible(a):
                    new += self.add(a, 0, 'gap')
                elif self.half(BASE + i) >> 8 == 0xB5:
                    new += self.add(BASE + i, 1, 'gap')
            i = j
        return new

    def measure(self):
        """Sizes to the next start, and what the bytes are."""
        for n, a in enumerate(self.order):
            f = self.functions[a]
            end = self.order[n + 1] if n + 1 < len(self.order) else TEXT_END
            f.size = end - a
            kinds = self.kinds[a - BASE:end - BASE]
            p = end
            while p - 4 >= max(f.end, a) and not kinds[p - 4 - a] and self.image.word(p - 4) in ARM_NOPS + (0,):
                p -= 4
            f.padding = end - p
            f.code, f.data = kinds.count(CODE), kinds.count(LITERAL) + kinds.count(TEXT)
            f.unread = f.size - f.code - f.data - f.padding


def find(image, starts):
    finder = Finder(image, starts)
    finder.follow()
    while True:
        if finder.try_pointers() or finder.try_tails() or finder.try_gaps() or finder.drop_false():
            finder.follow()
        else:
            break
    finder.measure()
    return finder
