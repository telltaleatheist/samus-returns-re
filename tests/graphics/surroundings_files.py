#!/usr/bin/env python3
"""A level's surroundings (.bmsev), as ours reads them (src/game/graphics/surroundings_file.h) and as the original does (0x1872EC). What
is in the list afterwards is written out and compared.

Without an argument: made-up files, some read into a list that has presets already, and damaged ones, which only ours is given.
With "real": every such file of the player's dump, once. Run by the test ledger (docs/testing.md), which sets MSR_PROGRAM."""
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
from unicorn import UC_HOOK_CODE  # noqa: E402
from unicorn import arm_const as arm  # noqa: E402

R = [getattr(arm, f"UC_ARM_REG_R{i}") for i in range(4)]
ALLOCATOR, VTABLE, LIST, PATH, FILE, NAMES, HEAP = (MEMORY + at for at in (0, 0x100, 0x200, 0x300, 0x1000, 0x80000, 0x100000))
TAKE, GIVE_BACK = RETURN + 0x100, RETURN + 0x104
NAME_POOL, NAME = 0x7049EC, 0x20   # the empty name is 4 bytes into the pool; a name counts its uses at +0x14
# Each block's place and words, its rows' place and the speeds in each row.
BLOCKS = ((0x00, 7, 0x1C, 2), (0x34, 5, 0x48, 1), (0x60, 5, 0x74, 1), (0x8C, 7, 0xA8, 2), (0xC0, 16, 0x100, 2), (0x118, 8, 0x138, 2), (0x150, 4, 0x160, 1))
top, size, names = HEAP, 0, [b""]


def arg(i):
    return uc.reg_read(R[i])


def put(at, *words):
    uc.mem_write(at, struct.pack(f"<{len(words)}I", *words))


def words(at, count):
    return struct.unpack(f"<{count}I", uc.mem_read(at, 4 * count))


def allocate(count):
    global top
    at, top = top, top + (count + 15 & ~15)
    uc.mem_write(at, b"\xA5" * count)
    return at


def name():
    """A name from text: a place of its own, which only we know the text of."""
    names.append(bytes(uc.mem_read(arg(1), 0x100)).split(b"\0")[0])
    put(arg(0), NAMES + NAME * (len(names) - 1))
    return arg(0)


def copy_name():
    put(arg(0), *words(arg(1), 1))
    return arg(0)


CALLED = {TAKE: lambda: allocate(arg(1)), GIVE_BACK: lambda: 0, 0x18F964: lambda: ALLOCATOR,
          0x1B2D94: name, 0x1D0DD4: copy_name, 0x1B2FE0: lambda: put(arg(0), NAMES) or arg(0), 0x1B3180: lambda: arg(0),
          0x1912A8: lambda: arg(0), 0x190668: lambda: arg(0), 0x1906A8: lambda: arg(0), 0x1B28E8: lambda: arg(0),   # the path's strings
          0x191690: lambda: put(arg(0) + 0x14, FILE, size) or 1}                                          # opens the file


def at_call(_uc, address, _size, _data):
    uc.reg_write(R[0], CALLED[address]())
    uc.reg_write(arm.UC_ARM_REG_PC, uc.reg_read(arm.UC_ARM_REG_LR))


for hooked in CALLED:
    uc.hook_add(UC_HOOK_CODE, at_call, begin=hooked, end=hooked)
put(ALLOCATOR, VTABLE)
put(NAME_POOL, NAMES - 4)
put(VTABLE + 0x20, TAKE, GIVE_BACK)


def original(new, data):
    global top, size
    if new:
        top = HEAP
        put(LIST, 0, 0, 0, 10, 1, ALLOCATOR)
    size = len(data)
    uc.mem_write(FILE, data)
    for register, value in zip(R, (0, PATH, LIST)):
        uc.reg_write(register, value)
    uc.reg_write(arm.UC_ARM_REG_SP, STACK_TOP - 64)
    uc.reg_write(arm.UC_ARM_REG_LR, RETURN)
    uc.reg_write(arm.UC_ARM_REG_FPSCR, FPSCR)
    uc.emu_start(0x1872EC, RETURN, count=50_000_000)
    if uc.reg_read(arm.UC_ARM_REG_PC) != RETURN:
        raise SystemExit("the original didn't come to an end")
    said, (first, count) = [], words(LIST, 2)
    text = lambda name: names[(name - NAMES) // NAME].decode("latin-1")
    for at in range(first, first + 0x17C * count, 0x17C):
        said.append(f"preset {text(words(at + 0x178, 1)[0])}")
        for place, length, rows, speeds in BLOCKS:
            said.append("".join(f" {w:x}" for w in words(at + place, length)))
            row, rows = words(at + rows, 2)
            for i in range(rows):
                which, *those = words(row + 4 * (1 + speeds) * i, 1 + speeds)
                said.append(f"from {text(which)}" + "".join(f" {w:x}" for w in those))
    return "".join(line + "\n" for line in said)


def made_up(rng, most=4, longest=30):
    text = lambda: bytes(rng.choice(b"abcXYZ_09") for _ in range(rng.choice((0, 1, longest, rng.randrange(longest))))) + b"\0"
    presets = rng.randrange(most + 1)
    data = [b"MSEV", rng.randbytes(4), struct.pack("<I", presets)]
    for _ in range(presets):
        data.append(text())
        for _, length, _, speeds in BLOCKS:
            rows = rng.choice((0, 0, 1, 2, 11, -1))
            data += [rng.randbytes(4 * length), struct.pack("<i", rows)] + [text() + rng.randbytes(4 * speeds) for _ in range(rows)]
    return b"".join(data)


def of_the_dump():
    import packs
    rom, seen = packs.RomFs(os.environ["MSR_DUMP"]), set()
    for path in rom.files:
        if path.endswith(".pkg"):
            pack = rom.read(path)
            for number, start, end in packs.read_pack(pack):
                if pack[start:start + 4] == b"MSEV" and number not in seen:
                    seen.add(number)
                    yield pack[start:end]


def main():
    ours = subprocess.Popen([os.environ["MSR_PROGRAM"]], stdin=subprocess.PIPE, stdout=subprocess.PIPE)

    def ask(new, data):
        ours.stdin.write(struct.pack("<2I", new, len(data)) + data)
        ours.stdin.flush()
        length = ours.stdout.read(4)
        if len(length) != 4:
            raise SystemExit(f"our program stopped with {ours.wait()}")
        return ours.stdout.read(struct.unpack("<I", length)[0]).decode("latin-1")

    def compare(what, new, data):
        wanted, got = original(new, data), ask(new, data)
        if got != wanted:
            pair = next(((w, g) for w, g in zip(wanted.split("\n"), got.split("\n")) if w != g), ("another length", ""))
            raise SystemExit(f"{what}:\n  the original: {pair[0]:.300}\n  ours:         {pair[1]:.300}")
        return wanted.count("preset ")

    if sys.argv[1:] == ["real"]:
        counts = [compare(f"file {i}", 1, data) for i, data in enumerate(of_the_dump())]
        if not counts:
            raise SystemExit("no such file in the dump")
        print(f"{len(counts)} files with {sum(counts)} presets read as the original does")
        return
    rng = random.Random("surroundings_files")
    for i in range(60):
        compare(f"made-up file {i}", int(i % 3 == 0), made_up(rng, longest=255 if i % 10 == 0 else 30))
    whole = made_up(rng)
    while len(whole) < 400:
        whole = made_up(rng)
    # Ends too early, too many of either, a name with no end.
    huge = [whole[:8] + struct.pack("<I", count) + whole[12:] for count in (1000, 0x7FFFFFFF, 0xFFFFFFFF)]
    endless = whole[:8] + struct.pack("<I", 1) + b"a" * 0x100 + bytes(0x200)
    for data in [whole[:end] for end in (0, 4, 8, 11, *range(12, len(whole), 7), len(whole) - 1)] + huge + [endless]:
        if (said := ask(0, data)) != "damaged\n":
            raise SystemExit(f"a damaged file of {len(data)} bytes gives {said:.300}")
    print("60 made-up files read as the original does, damaged ones refused")


if __name__ == "__main__":
    main()
