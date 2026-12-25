#!/usr/bin/env python3
"""Colliders (.bmscd, .bmscc and characters' own files), as ours reads them (src/game/collision/collider.h) and as the original does (0x17DDB8).
What it holds afterwards is written out and compared.

Without an argument: made-up files with every kind of shape, and damaged ones, which only ours is given. With "real": every such file of the player's
dump, once. Run by the test ledger (docs/testing.md), which sets MSR_PROGRAM."""
import os
from pathlib import Path
import random
import struct
import subprocess
import sys

ROOT = Path(__file__).resolve().parents[2]
sys.path[:0] = [str(ROOT / "tests/world"), str(ROOT / "tests"), str(ROOT / "tools")]
import sub_areas as guest  # noqa: E402, the original with its names, files and memory replaced
from sub_areas import rows, said, uc, word, words  # noqa: E402

LOADER, LIST = guest.MANAGER, guest.MANAGER + 0x40
SCENARIO = 0x5CE0
LAYERS = (b"GENERIC", b"AI", b"CAMERA_RED", b"PLAYER_COLLISIONS", b"CHARACTER_PLAYER", b"HITTABLE_PLAYER", b"CHARACTER_ENEMY", b"HITTABLE_ENEMY",
          b"DAMAGE", b"CHARACTER_FROZEN", b"HITTABLE_PROP", b"GRAPPLE_HELPER", b"HITTABLE_ENEMY_NO_AUTOAIM", b"BREAKABLE_TILE_BLOCKER", b"LISTENER",
          b"ROTATING")
# A shape's table, and how many words it has after its place.
KINDS = {0x6E7530: (1, 4), 0x6E74E0: (2, 3), 0x6E74B8: (4, 4), 0x6E7508: (8, 4), 0x6E7610: (0x10, 0), 0x6E7558: (0x20, 0), 0x6E7490: (0x40, 10)}
for new in (0x19E928, 0x19E958):
    guest.CALLED[new] = lambda: guest.allocate(guest.arg(0))
    uc.hook_add(guest.UC_HOOK_CODE, guest.at_call, begin=new, end=new)
SHAPES = (b"SEGMENT2D", b"CIRCLE", b"AABOX2D", b"CAPSULE2D", b"POLYCOLLECTION2D", b"COMPOUND2D", b"OBOX2D", b"nothing")


def bits(*values):
    return "".join(f" {value:x}" for value in values)


def byte(at):
    return uc.mem_read(at, 1)[0]


def shape(at):
    if not at:
        return ["no shape"]
    kind, more = KINDS[word(at)]
    lines = ["shape" + bits(kind, *words(at + 4, 16 + more))]
    if kind == 0x20 and word(at + 0x44):
        raise SystemExit("a compound shape has shapes")
    if kind == 0x10:
        lines.append("polygons" + bits(*words(at + 0x5C, 4), byte(at + 0x6C), byte(at + 0x70), byte(at + 0x8C)))
        for polygon in rows(at + 0x44, 0x30):
            corners = [each for corner in rows(polygon, 0xC) for each in words(corner, 3)]
            lines.append("polygon" + bits(word(polygon + 0x18), byte(polygon + 0x1C), byte(polygon + 0x1D), *words(polygon + 0x20, 4), *corners))
        lines.append("nodes" + bits(*(each for node in rows(at + 0x74, 0x14) for each in words(node, 5))))
    return lines


def original(data, camera):
    guest.begin()
    guest.put(LOADER, 0, 0, 0, SCENARIO)
    guest.put(LIST, 0, 0, 0, 10, 0x0F01, guest.ALLOCATOR)
    guest.put(0x76F2C0, 0)   # the pool of colliders, made anew
    guest.put(0x76ADB4, 0)   # the word "ALL", which is made once: begin() took its memory back
    guest.load(data)
    guest.call(0x17DDB8, LOADER, guest.ARGUMENTS, LIST, camera)
    lines = []
    for row in rows(LIST, 0x1C):
        collider = word(row + 0x18)
        layers = word(row + 0x14) & 0xFFFF
        if words(row + 0xC, 2) != (word(row + 0xC) & ~0xFF | 1, 0) or word(collider + 8) != SCENARIO or word(collider + 0x24) != word(word(collider + 0x28) + 0x10):
            raise SystemExit("what ours leaves out isn't as docs/collision.md says")
        lines.append("row " + "|".join((said(row), said(row + 4), said(row + 8), said(collider + 0x28))) + bits(
            layers, *words(collider + 0x34, 16), *words(collider + 0x78, 4), word(collider + 0x88) & 0xFFFF, *(byte(collider + at) for at in (0x8A, 0x8C, 0x8D, 0x8E))))
        lines += shape(word(collider + 0x74))
    return "".join(line + "\n" for line in lines)


def made_up(rng, kinds):
    def number():
        if rng.random() < 0.03:
            return struct.pack("<I", rng.choice((0x7FC00000, 0x7F800001, 0xFF800000, 0x80000000, 0x00000005, 0x7F7FFFFF)))
        return struct.pack("<f", rng.choice((0, 1, 45, -90, 100, rng.uniform(-30000, 30000), rng.uniform(-1, 1))))

    numbers = lambda count: b"".join(number() for _ in range(count))
    count_of = lambda *choices: (count := rng.choice(choices), struct.pack("<I", count))
    text = lambda: rng.choice((b"", b"damage", b"Untagged", b"shape_%d" % rng.randrange(99))) + b"\0"

    def polygons():
        many, data = count_of(0, 1, 2, 11)
        for _ in range(many):
            corners, head = count_of(0, 1, 4, 5, 23)
            data += head + number() + bytes([rng.randrange(2)]) + b"".join(numbers(2) + struct.pack("<I", rng.randrange(4)) for _ in range(corners)) + numbers(4)
        data += numbers(4) + bytes([nodes := rng.randrange(2)])
        if nodes:
            many, head = count_of(0, 1, 12)
            data += head + b"".join(struct.pack("<i", rng.randrange(-5, 3000)) + numbers(4) for _ in range(many))
        return data

    def one(kind):
        names = rng.choice((b"", b"NONE", b"ALL", b"|", b"damage|DAMAGE|", b"||".join(rng.sample(LAYERS, 3)), b"|".join(rng.sample(LAYERS, rng.randrange(1, 7)))))
        if rng.random() < 0.4:
            names = rng.choice(LAYERS)
        after = {b"SEGMENT2D": lambda: numbers(4), b"CIRCLE": lambda: numbers(4), b"AABOX2D": lambda: numbers(5), b"CAPSULE2D": lambda: numbers(5),
                 b"OBOX2D": lambda: numbers(6), b"COMPOUND2D": lambda: numbers(3) + bytes(4), b"POLYCOLLECTION2D": lambda: numbers(3) + polygons(),
                 b"nothing": lambda: b""}[kind]()
        return text() + text() + text() + names + b"\0" + bytes([rng.randrange(2)]) + kind + b"\0" + after

    first = rng.randrange(len(kinds) + 1)
    layers = [kinds[:first], kinds[first:], []][:3]
    return b"MSCD" + rng.randbytes(4) + struct.pack("<I", 3) + b"".join(
        b"layer_%d\0" % i + struct.pack("<I", len(layer)) + b"".join(map(one, layer)) for i, layer in enumerate(layers))


def of_the_dump():
    import packs
    rom, seen = packs.RomFs(os.environ["MSR_DUMP"]), set()
    for path in sorted(rom.files):
        if path.endswith(".pkg"):
            pack = rom.read(path)
            for _, start, end in packs.read_pack(pack):
                if pack[start:start + 4] == b"MSCD" and (data := pack[start:end]) not in seen:
                    seen.add(data)
                    yield data


def main():
    ours = subprocess.Popen([os.environ["MSR_PROGRAM"]], stdin=subprocess.PIPE, stdout=subprocess.PIPE)

    def ask(data, camera):
        ours.stdin.write(struct.pack("<II", camera, len(data)) + data)
        ours.stdin.flush()
        length = ours.stdout.read(4)
        if len(length) != 4:
            raise SystemExit(f"our program stopped with {ours.wait()}")
        return ours.stdout.read(struct.unpack("<I", length)[0]).decode("latin-1")

    def compare(what, data, camera):
        wanted, got = original(data, camera), ask(data, camera)
        if got != wanted:
            pair = next(((w, g) for w, g in zip(wanted.split("\n"), got.split("\n")) if w != g), ("another length", ""))
            # What the player's files say is not printed.
            raise SystemExit(f"{what}: " + ("differs" if what.startswith("file") else f"\n  the original: {pair[0]:.400}\n  ours:         {pair[1]:.400}"))
        return wanted

    if sys.argv[1:] == ["real"]:
        files = colliders = corners = 0
        for data in of_the_dump():
            text = compare(f"file {files}", data, files & 1)
            files += 1
            colliders += text.count("row ")
            corners += sum((line.count(" ") - 7) // 3 for line in text.split("\n") if line.startswith("polygon "))
        if not files:
            raise SystemExit("no such file in the dump")
        print(f"{files} files read as the original does: {colliders} colliders, whose polygons have {corners} corners")
        return
    rng = random.Random("colliders")
    for i in range(24):
        kinds = list(SHAPES) * 2 if i else []
        rng.shuffle(kinds)
        compare(f"made-up file {i}", made_up(rng, kinds), i & 1)
    # Ends too early, too many, a name with no end, a compound shape with shapes.
    whole = made_up(rng, list(SHAPES))
    huge = [whole[:8] + struct.pack("<I", count) + whole[12:] for count in (1000, 0x7FFFFFFF, 0xFFFFFFFF)]
    head = b"MSCD" + bytes(4) + struct.pack("<I", 1) + b"layer\0"
    row = struct.pack("<I", 1) + b"a\0b\0c\0NONE\0\1"
    polygons = head + row + b"POLYCOLLECTION2D\0" + bytes(12)
    huge += [head + struct.pack("<I", 0xFFFFFFFF), polygons + b"\xFF" * 4 + bytes(64), polygons + b"\1\0\0\0" + b"\xFF" * 4 + bytes(64)]
    huge += [head[:12] + b"a" * 0x100 + bytes(0x200), head + row + b"COMPOUND2D\0" + bytes(12) + struct.pack("<I", 1) + b"CIRCLE\0" + bytes(64)]
    for data in [whole[:end] for end in (0, 4, 8, 11, *range(12, len(whole), 7), len(whole) - 1)] + huge:
        if (answer := ask(data, 0)) != "damaged\n":
            raise SystemExit(f"a damaged file of {len(data)} bytes gives {answer:.300}")
    print("24 made-up files read as the original does, damaged ones refused")


if __name__ == "__main__":
    main()
