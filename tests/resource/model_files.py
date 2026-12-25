#!/usr/bin/env python3
"""A model's file and an animation's, as ours reads them (src/game/resource/model_file.h) and as the original does (0x54EA68,
0x55095C), which turns their offsets into addresses. What each then finds is written out and compared.

Without an argument: drawn files, and damaged ones, which only ours is given. With "real": every model and animation of the
player's dump, once. Run by the test ledger (docs/testing.md), which sets MSR_PROGRAM."""
import os
from pathlib import Path
import random
import struct
import subprocess
import sys

ROOT = Path(__file__).resolve().parents[2]
sys.path[:0] = [str(ROOT / "tests"), str(ROOT / "tools")]
from harness.original import FPSCR, MEMORY, RETURN, STACK_TOP, Original  # noqa: E402

uc = Original().uc
from unicorn import arm_const as arm  # noqa: E402

THING, FILE = MEMORY, MEMORY + 0x100


def word(at):
    return struct.unpack("<I", uc.mem_read(at, 4))[0]


def words(at, count):
    return struct.unpack(f"<{count}I", uc.mem_read(at, 4 * count)) if count else ()


def text(at):
    if not at:
        return ""
    read = b""
    while b"\0" not in read:
        read += bytes(uc.mem_read(at + len(read), 16))
    return read.split(b"\0")[0].decode("latin-1")


def call(function, *arguments):
    for i, value in enumerate(arguments):
        uc.reg_write(getattr(arm, f"UC_ARM_REG_R{i}"), value)
    uc.reg_write(arm.UC_ARM_REG_SP, STACK_TOP - 64)
    uc.reg_write(arm.UC_ARM_REG_LR, RETURN)
    uc.reg_write(arm.UC_ARM_REG_FPSCR, FPSCR)
    uc.emu_start(function, RETURN, count=200_000_000)


# The three constants for a track that isn't there: the end of the initializer at 0x6342F0.
uc.mem_write(STACK_TOP - 64, struct.pack("<2I", 0, RETURN))
call(0x63431C)


def hexed(values):
    return " ".join(f"{v:x}" for v in values)


def things(entry):
    while entry:
        yield word(entry)
        entry = word(entry + 4)


def model():
    """What the original's structures hold, once 0x54EA68 has been through them."""
    head = words(FILE, 12)
    lists = {at: list(things(head[at // 4])) for at in (0x08, 0x0C, 0x10, 0x14, 0x18, 0x1C, 0x20, 0x2C)}

    def which(at, thing):
        return lists[at].index(thing) if thing else -1
    out = []
    for v in lists[0x08]:
        w = words(v, 6)
        out.append(f"vertices {hexed(w[1:4])} at {w[4] - FILE:x}" + "".join(f" [{hexed(words(v + 0x18 + 16 * i, 3))}]" for i in range(w[5])))
    for i in lists[0x0C]:
        w = words(i, 5)
        out.append(f"indices {hexed(w[1:4])} at {w[4] - FILE:x}")
    for m in lists[0x10]:
        out.append(f"mesh {hexed(words(m, 19))} vertices {which(0x08, word(m + 0x4C))} shift {hexed(words(m + 0x58, 3))}")
        for part in things(word(m + 0x54)):
            w = words(part, 4)
            out.append(f"part {which(0x0C, w[0])} {w[1]:x} joints {hexed(words(w[3], w[2]))}")
    for m in lists[0x14]:
        out.append(f"material {text(word(m))},{text(word(m + 4))},{text(word(m + 0x100))} {hexed(words(m + 8, 35))} {hexed(words(m + 0xAC, 21))} {word(m + 0x104):x}")
        for i in range(3):
            name, place = words(m + 0x94 + 8 * i, 2)
            out.append(f"texture {text(name)} {hexed(words(place + 4, 14)) if place else '-'}")
    for n in lists[0x18]:
        w = words(n, 5)
        out.append(f"node {which(0x10, w[0])} {which(0x14, w[1])} {which(0x1C, w[2])} {hexed(w[3:])}")
    out += [f"id {text(word(i))} {word(i + 4):x}" for i in lists[0x1C]]
    out += [f"transform {hexed(words(t, 9))}" for t in lists[0x20]]
    for j in things(word(head[9])) if head[9] else ():
        w = words(j, 4)
        out.append(f"joint {which(0x20, w[0])} {text(w[1])},{text(w[2])} {w[3]:x}")
    for a in lists[0x2C]:
        w = words(a, 9)
        out.append(f"moves {which(0x14, w[0])} {text(w[1])} {hexed(w[2:6])}")
        for place, count in ((6, 2), (7, 1), (8, 2)) if w[2] == 0 else ((6, 4),) if w[2] == 1 else ():
            for curve in words(w[place], count) if w[place] else (0,) * count:
                c = words(curve, 6) if curve else None
                out.append(f"curve {hexed(c[:5])} at {c[5] - FILE if c[5] else 0:x}" if c else "curve -")
    return out


def animation():
    head = words(FILE, 5)
    out = [f"animation {head[2]:x} {head[3]:x}"]
    for i in range(head[4]):
        at = FILE + 0x14 + 0x28 * i
        out.append(f"joint {word(at):x}")
        for track in words(at + 4, 9):
            count, m02 = struct.unpack("<2H", uc.mem_read(track, 4))
            out.append(f"track {count} {m02} {hexed(words(track + 4, 4 * count)) if count else f'{word(track + 8):x}'}")
    return out


def original(data):
    uc.mem_write(FILE, data + bytes(64))
    uc.mem_write(THING, struct.pack("<4I", 0, FILE, 0, 0))
    call(0x54EA68 if data[:4] == b"MMDL" else 0x55095C, THING, 0, FILE)
    return "\n".join(model() if data[:4] == b"MMDL" else animation()) + "\nmade 1\n"


# --- drawn files -----------------------------------------------------------------------------------------------------------------

class Builder:
    """Lays a file out from its innermost things to its header, with gaps now and then."""

    def __init__(self, rng, head):
        self.rng, self.data = rng, bytearray(head)

    def put(self, data):
        self.data += bytes(self.rng.choice((0, 0, 4, 12)) + -len(self.data) % 4)
        at = len(self.data)
        self.data += data
        return at

    def words(self, *values):
        return self.put(struct.pack(f"<{len(values)}I", *values))

    def text(self, longest=12):
        return self.put(bytes(self.rng.choice(b"abcXYZ_09") for _ in range(self.rng.randrange(longest))) + b"\0") if self.rng.random() < 0.9 else 0

    def list(self, things):
        entry = 0
        for thing in reversed(things):
            entry = self.words(thing, entry)
        return entry

    def any(self, count):
        return struct.unpack(f"<{count}I", self.rng.randbytes(4 * count))


def drawn_model(rng, shaders=None, textures=None, jointed=False):
    """With names for shaders and textures, one whose vertices, places and angles are such as can be used; `jointed`: whose joints and meshes are, too."""
    b = Builder(rng, bytes(0x30))

    def some(most, make):
        return [make() for _ in range(rng.randrange(1, most + 1))]

    def vertices():
        count, attributes, at = rng.randrange(1, 9), [], 0
        for use in rng.sample(range(9), rng.randrange(1, 6)):
            numbers = rng.randrange(1, 5)
            attributes += [use, at, numbers << 16 | 3, rng.randrange(9)]
            at += 4 * numbers * count
        return b.words(0, rng.choice((0, 0, 1)), at, count, b.put(rng.randbytes(at)), len(attributes) // 4, *attributes)

    def indices():
        count = rng.randrange(1, 20)
        return b.words(0, rng.choice((0x10002, 0x20002, 0x30002)), 0, count, b.put(rng.randbytes(2 * count)))

    def material():
        def texture():
            name = b.put(rng.choice(textures).encode() + b"\0") if textures and rng.random() < 0.8 else b.text() if not textures else 0
            return name, b.words(0, *b.any(14)) if name and rng.random() < 0.9 else 0
        return b.words(b.text(), b.put(rng.choice(shaders).encode() + b"\0") if shaders else b.text(), *b.any(35), *(v for _ in range(3) for v in texture()), *b.any(21), b.text(), *b.any(4))

    def curves(count, most=0.8):
        def curve():
            keys = rng.randrange(4)
            return b.words(keys, 16, *b.any(3), b.put(rng.randbytes(16 * keys)) if keys else 0) if rng.random() < most else 0
        return b.words(*(curve() for _ in range(count))) if rng.random() < 0.8 else 0

    def transform():
        nine = struct.unpack("<9I", struct.pack("<9f", *(rng.uniform(-9, 9) for _ in range(9)))) if shaders else b.any(9)
        if jointed and rng.random() < 0.2:   # flat: no way back from there
            nine = (*nine[:7], 0, nine[8])
        return b.words(*nine, *(16 * [0]))

    lists = {0x08: some(3, vertices), 0x0C: some(4, indices), 0x14: some(3, material), 0x1C: some(3, lambda: b.words(b.text(), rng.randrange(2))),
             0x20: some(5, transform)}

    bends = [rng.random() < 0.6 for _ in range(rng.randrange(1, 7))] if jointed else []

    def part():
        joints, each = b.any(rng.randrange(6)), rng.randrange(3)
        if jointed:
            for_it = [i for i, bent in enumerate(bends) if bent or each != 2]
            each = each if for_it else 0
            joints = [rng.choice(for_it or [0]) for _ in range(rng.randrange(1, 6) if each else 1)]
            return b.words(rng.choice(lists[0x0C]), each, len(joints), b.words(*joints))
        return b.words(rng.choice(lists[0x0C]), rng.randrange(3), len(joints), b.words(*joints) if joints else 0)

    def moves():
        kind = rng.choice((0, 0, 1, 2))
        how = (rng.randrange(4), *struct.unpack("<I", struct.pack("<f", length := rng.randrange(4, 40)))) if jointed else b.any(2)

        def playable(count, most=0.8):
            """What can be played: keys that come one after the other, some two at once, not all from 0 to the end."""
            def curve():
                frames = sorted(rng.choice((0.0, -3.5, float(length), length + 2.5, rng.uniform(0, length), float(rng.randrange(length)))) for _ in range(rng.choice((0, 1, 2, 3, 6))))
                keys = b"".join(struct.pack("<4f", frame, rng.uniform(-0.3, 0.3), rng.uniform(-0.3, 0.3), rng.uniform(-0.5, 1.5)) for frame in frames)
                return b.words(len(frames), 16, 2, 0, *struct.unpack("<I", struct.pack("<f", rng.uniform(0, 1))), b.put(keys) if keys else 0) if rng.random() < most else 0
            return b.words(*(curve() for _ in range(count))) if rng.random() < max(most, 0.8) else 0
        draw = playable if jointed else curves
        places = [draw(2), draw(1, 1 if jointed else 0.8), draw(2)] if kind == 0 else [draw(4), 0, 0] if kind == 1 else [0, 0, 0]
        which = [rng.randrange(-3, 4) & 0xFFFFFFFF] if jointed else b.any(1)
        return b.words(rng.choice(lists[0x14]), b.text(), kind, *how, *which, *places)

    def mesh():
        parts = some(3, part)
        before, after = b.any(19), b.any(3)
        if jointed:
            before = [*(rng.uniform(-3, 3) for _ in range(12)), 0.0, 0.0, 0.0, 1.0, *(rng.uniform(0, 500) for _ in range(3))]
            before = struct.unpack("<19I", struct.pack("<19f", *before))
            after = struct.unpack("<3I", struct.pack("<3f", *(rng.choice((0.0, 0.0009, -0.0011, rng.uniform(-90, 90))) for _ in range(3))))
        return b.words(*before, rng.choice(lists[0x08]), len(parts), b.list(parts), *after)
    lists[0x10] = some(3, mesh)
    lists[0x18] = some(4, lambda: b.words(rng.choice(lists[0x10]), rng.choice(lists[0x14]), rng.choice((0, *lists[0x1C])), *b.any(2)))
    lists[0x2C] = some(3, moves) if rng.random() < 0.8 else []
    joints = [b.words(rng.choice(lists[0x20]), b.text(), b.text(), rng.randrange(2), 0) for _ in range(rng.randrange(5))]
    if jointed:   # under an earlier one, or none, or now and then one that comes later or isn't there
        joints = [b.words(rng.choice(lists[0x20]), b.put(b"joint%d\0" % i), b.put(b"joint%d\0" % rng.choice((*range(i), *range(i), i + 1))) if rng.random() < 0.8 else 0, bent, 0)
                  for i, bent in enumerate(bends)]
    skeleton = b.words(b.list(joints), 0) if joints else 0
    b.data[:0x30] = struct.pack("<4s11I", b"MMDL", 0x270001, *(b.list(lists[at]) for at in (0x08, 0x0C, 0x10, 0x14, 0x18, 0x1C, 0x20)), skeleton, 0,
                                b.list(lists[0x2C]))
    return bytes(b.data)


def drawn_animation(rng):
    joints = rng.randrange(6)
    b = Builder(rng, bytes(0x14 + 0x28 * joints))

    def track():
        keys = rng.choice((0, 0, 0, 1, 2, 5))
        return b.put(struct.pack("<2H", keys, 2) + rng.randbytes(16 * keys or 8)) if rng.random() < 0.7 else 0
    entries = b"".join(struct.pack("<10I", *b.any(1), *(track() for _ in range(9))) for _ in range(joints))
    b.data[:0x14 + len(entries)] = struct.pack("<4s4I", b"MANM", 0x60001, rng.randrange(3), *b.any(1), joints) + entries
    return bytes(b.data)


def damaged(rng, data):
    data = bytearray(data)
    if rng.random() < 0.5:
        return bytes(data[:rng.randrange(4, len(data))])
    for _ in range(rng.randrange(1, 4)):
        at = 4 * rng.randrange(1, len(data) // 4)
        struct.pack_into("<I", data, at, rng.choice((4, at, len(data) - 1, len(data), rng.randrange(1 << 32), 0xFFFFFFFC)))
    return bytes(data)


def of_the_dump():
    import packs
    rom, seen = packs.RomFs(os.environ["MSR_DUMP"]), set()
    for path in rom.files:
        if path.endswith(".pkg"):
            pack = rom.read(path)
            for name, start, end in packs.read_pack(pack):
                if name not in seen and pack[start:start + 4] in (b"MMDL", b"MANM"):
                    seen.add(name)
                    yield pack[start:end]


def main():
    ours = subprocess.Popen([os.environ["MSR_PROGRAM"]], stdin=subprocess.PIPE, stdout=subprocess.PIPE)

    def ask(data):
        ours.stdin.write(struct.pack("<I", len(data)) + data)
        ours.stdin.flush()
        size = ours.stdout.read(4)
        if len(size) != 4:
            raise SystemExit(f"our program stopped with {ours.wait()}")
        return ours.stdout.read(struct.unpack("<I", size)[0]).decode("latin-1")

    def compare(what, data):
        wanted, got = original(data), ask(data)
        original_said[0] = wanted
        if got != wanted:
            pair = next(((w, g) for w, g in zip(wanted.split("\n"), got.split("\n")) if w != g), ("more lines", "fewer") if len(wanted) > len(got) else ("fewer", "more lines"))
            raise SystemExit(f"{what}:\n  the original: {pair[0]:.300}\n  ours:         {pair[1]:.300}")

    rng, counts = random.Random("model_files"), {b"MMDL": 0, b"MANM": 0}
    real, shaders, original_said = sys.argv[1:] == ["real"], set(), [""]
    for data in of_the_dump() if real else [draw(rng) for draw in (drawn_model, drawn_animation) for _ in range(40)]:
        compare(f"{data[:4].decode()} number {counts[data[:4]]}", data)
        shaders |= {line.split(",")[1] for line in original_said[0].split("\n") if line.startswith("material ")}
        counts[data[:4]] += 1
    if real:
        import packs
        there = {name.strip("/") for name in packs.RomFs(os.environ["MSR_DUMP"]).files}
        missing = [name for name in shaders if f"system/shd/{name}_ctr.bshdat" not in there]
        print(f"{len(shaders)} shaders named, {len(missing)} of them missing")
    refused = 0
    for _ in range(0 if real else 300):
        refused += ask(damaged(rng, rng.choice((drawn_model, drawn_animation))(rng))) == "damaged\n"
    if not real and not 100 < refused < 300:
        raise SystemExit(f"{refused} of 300 damaged files refused")
    print(f"{counts[b'MMDL']} models and {counts[b'MANM']} animations read as the original does, and made" + (f"; {refused} of 300 spoiled ones refused, the rest read" if not real else ""))


if __name__ == "__main__":
    main()
