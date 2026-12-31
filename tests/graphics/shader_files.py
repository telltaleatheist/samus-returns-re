#!/usr/bin/env python3
"""Shader files read by us (shader_files_probe.cpp) and by the original's own code in Unicorn: names, ids, places, inputs, choices.

    MSR_DUMP=/path/to/dump.3ds MSR_CODE_BIN=/path/to/code.bin MSR_PROGRAM=build/shader_files_probe python3 tests/graphics/shader_files.py

Reads made-up files and the 55 in the player's dump, then lets our program fill its list of shaders from the dump. Names what
differs by the file's number, never its content.
"""
import os
import random
import struct
import subprocess
import sys
import tempfile
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
sys.path[:0] = [str(ROOT / "tools"), str(ROOT / "tests")]

import packs  # noqa: E402
from harness.original import MEMORY, RETURN, STACK_TOP, FPSCR, Original  # noqa: E402

FILE, RESOURCE, OUT, HEAP = MEMORY + 0x10000, MEMORY + 0x40000, MEMORY + 0x42000, MEMORY + 0x100000
MAKE_POOLS = 0x00171928, 0x00171B28       # makes the 70 vertex programs, pixel settings and pairs; and where that part of it ends
COUNTS, ALLOCATOR_AT, ALLOCATOR = 0x764694, 0x704A38, MEMORY + 0x1000


class Theirs:
    def __init__(self):
        import unicorn
        from unicorn import arm_const as arm
        self.uc, self.arm = Original().uc, arm
        slots = RETURN + 0x100
        self.uc.mem_write(ALLOCATOR, struct.pack("<I", ALLOCATOR + 0x40) + bytes(60) + struct.pack("<16I", *(slots + 4 * i for i in range(16))))
        self.uc.mem_write(slots, struct.pack("<I", 0xE12FFF1E) * 16)
        self.uc.mem_write(ALLOCATOR_AT, struct.pack("<I", ALLOCATOR))
        self.uc.hook_add(unicorn.UC_HOOK_CODE, self._allocate, begin=slots + 0x20, end=slots + 0x20)
        self.top = HEAP
        self.call(MAKE_POOLS[0], end=MAKE_POOLS[1])
        self.pools, self.start = bytes(self.uc.mem_read(HEAP, self.top - HEAP)), self.top

    def _allocate(self, uc, *_):
        size = uc.reg_read(self.arm.UC_ARM_REG_R1)
        self.top = -(-self.top // 128) * 128
        uc.mem_write(self.top, bytes(size))
        uc.reg_write(self.arm.UC_ARM_REG_R0, self.top)
        self.top += size

    def call(self, address, *arguments, end=RETURN):
        uc, sp = self.uc, STACK_TOP - 0x100
        uc.mem_write(sp, struct.pack("<8I", *(value & 0xFFFFFFFF for value in (*arguments[4:], *[0] * 8)[:8])))
        for i, value in enumerate(arguments[:4]):
            uc.reg_write(getattr(self.arm, f"UC_ARM_REG_R{i}"), value & 0xFFFFFFFF)
        uc.reg_write(self.arm.UC_ARM_REG_SP, sp)
        uc.reg_write(self.arm.UC_ARM_REG_LR, RETURN)
        uc.reg_write(self.arm.UC_ARM_REG_FPSCR, FPSCR)
        uc.emu_start(address, end, count=50_000_000)
        assert uc.reg_read(self.arm.UC_ARM_REG_PC) == end
        return uc.reg_read(self.arm.UC_ARM_REG_R0)

    def words(self, at, count=1):
        return struct.unpack(f"<{count}I", self.uc.mem_read(at, count * 4))

    def number(self, at):
        kind, place, last = struct.unpack("<3B", self.uc.mem_read(at + 1, 3))
        return f" {kind}:{place}:{last}"

    def read(self, data):
        self.uc.mem_write(HEAP, self.pools)
        self.top = self.start
        self.uc.mem_write(COUNTS + 12, bytes(12))
        self.uc.mem_write(FILE, data)
        self.call(0x005503E8, RESOURCE, FILE)
        self.call(0x0054FBB4, RESOURCE)
        lines, count = [], self.words(RESOURCE + 0xFDC)[0]
        programs = self.words(RESOURCE + 0xFF4)[0]
        for which in range(-1, count):
            place = self.words(RESOURCE + 0xFF0)[0] if which < 0 else which
            shader, pixels = self.words(self.words(programs + place * 0x1C)[0], 2)
            line = f"program {which} a_file"
            for id in range(0x440):
                if (id <= 0xE6 or 0x301 <= id) and self.call(0x001D94CC, RESOURCE, 0, id, OUT, which):
                    line += f" {id}" + self.number(self.words(OUT)[0])
            line += " inputs"
            for use in range(9):
                at = shader + 0x33C + use * 8
                line += self.number(at) if self.words(at + 4)[0] else " -"
            setup, stages = self.words(pixels)[0], self.words(pixels + 0xE08)[0]
            line += f" pixels {setup} {stages}" + "".join(" %d:%d" % (s[0], s[18]) for s in (self.words(pixels + 0xC40 + i * 0x4C, 19) for i in range(stages)))
            lines.append(line)
        return lines + ["wants" + "".join(f" {self.call(0x005DEEE8, RESOURCE, wants)}" for wants in range(64))]


# --- made-up files ---
class Writer:
    def __init__(self):
        self.data = bytearray(0x24)

    def add(self, data, align=4):
        self.data += bytes(-len(self.data) % align)
        self.data += data
        return len(self.data) - len(data)

    def words(self, *words):
        return self.add(struct.pack(f"<{len(words)}I", *words))

    def text(self, text):
        return self.add(text.encode() + b"\0", 1)

    def list(self, items):
        link = 0
        for item in reversed(items):
            link = self.words(item, link)
        return link


def compiled(names):
    """A compiled program without instructions: its names, [(text, first place, last place)]."""
    texts, rows = b"", b""
    for text, first, last in names:
        rows += struct.pack("<IHH", len(texts), first, last)
        texts += text.encode() + b"\0"
    texts += bytes(-len(texts) % 4)
    head = 0x40
    entry = b"DVLE" + struct.pack("<HBBIIHHI", 0x1002, 0, 0, 0, 0, 0, 0, 0) + struct.pack("<10I", head, 0, head, 0, head, 0, head, len(names), head + len(rows), len(texts))
    assert len(entry) == head
    code = b"DVLP" + struct.pack("<9I", 0x1002, 0x28, 1, 0x2C, 1, 0x34, 0, 0, 0) + struct.pack("<3I", 0x88000000, 0, 0) + bytes(0)
    return b"DVLB" + struct.pack("<2I", 1, 12 + len(code)) + code + entry + rows + texts


def pixel_settings(rng):
    words = [rng.randrange(8)]
    for flags in (5, 5, 6):
        count = rng.choice((0, 3, 256))
        words += [rng.randrange(2) for _ in range(flags)] + [count] + [rng.getrandbits(32) for _ in range(count)]
    stages = rng.randrange(7)
    words += [0] * 5 + [stages]
    for _ in range(stages):
        words += [rng.randrange(10), rng.randrange(10), 0, 0, rng.randrange(6), 0, 0] + [rng.choice((0, 1, 3, 14, 15)) for _ in range(12)]
    return struct.pack(f"<{len(words)}I", *words)


def made_up(rng):
    out = Writer()
    numbers = [(f"n{i}" + rng.choice(("", "", "Long")), id) for i, id in enumerate(rng.sample([*range(0xE7), *range(0x3E8, 0x301 + 333)], rng.randrange(1, 20)))]
    uses = [(f"a{i}", use) for i, use in enumerate(rng.sample(range(9), rng.randrange(1, 10)))]
    if rng.random() < 0.3:                                  # one id for two names: the last one counts
        numbers.append(("twice", numbers[0][1]))
    programs = []
    for _ in range(rng.randrange(1, 4)):
        names = []
        for name, _ in numbers + uses:
            if rng.random() < 0.8:
                place = rng.randrange(0x10) if name[0] == "a" and rng.random() < 0.95 else rng.randrange(0x10, 0x88) if rng.random() < 0.95 else rng.randrange(0x88, 0x100)
                names.append((name + rng.choice(("", "", ".xyz", "x")), place, place + rng.randrange(4)))
                if rng.random() < 0.1:
                    names.append((name, rng.randrange(0x10, 0x88), 0x87))
        rng.shuffle(names)
        shader, pixels = compiled(names), pixel_settings(rng)
        programs.append(out.words(0, 0, len(shader), out.add(shader, 128), len(pixels), out.add(pixels)))
    named = lambda rows: [out.words(at, id) for at, id in [(out.text(name), id) for name, id in rows]]
    choices = [out.words(rng.randrange(64), rng.randrange(64), rng.choice(programs)) for _ in range(rng.randrange(4))]
    head = [0x4448534D, 0x30001, out.list(programs), out.list(choices), rng.choice(programs), 0, out.list(named(numbers)), 0, out.list(named(uses))]
    struct.pack_into("<9I", out.data, 0, *head)
    return bytes(out.data)


def main():
    program, dump = os.environ["MSR_PROGRAM"], os.environ["MSR_DUMP"]
    rng, rom = random.Random(51), packs.RomFs(dump)
    shipped = sorted(name for name in rom.files if name.strip("/").startswith("system/shd/"))
    files = [made_up(rng) for _ in range(200)] + [rom.read(name) for name in shipped]
    assert len(shipped) == 55
    ran = subprocess.run([program], input=b"".join(struct.pack("<I", len(f)) + f for f in files), stdout=subprocess.PIPE, check=True)
    ours = [block.strip("\n").split("\n") for block in ran.stdout.decode().split("end\n")[:-1]]
    theirs, wrong = Theirs(), 0
    assert len(ours) == len(files)
    for i, (data, mine) in enumerate(zip(files, ours)):
        original = theirs.read(data)
        if mine != original:
            wrong += 1
            a, b = next(((a, b) for a, b in zip(original, mine) if a != b), (f"{len(original)} lines", f"{len(mine)} lines"))
            print(f"file {i} of {len(files)} ({'made up' if i < 200 else 'shipped'}):", f"original {a}\nours     {b}" if i < 200 else "differs")
    cut = [data[:rng.randrange(len(data))] for data in files[:200]]         # cut short: refused or read, but nothing beside it
    subprocess.run([program], input=b"".join(struct.pack("<I", len(f)) + f for f in cut), stdout=subprocess.DEVNULL, check=True)

    with tempfile.TemporaryDirectory() as folder:
        lines = subprocess.run([program, dump, folder + "/"], stdout=subprocess.PIPE, check=True).stdout.decode().split("\n")
    names = [name.split("/")[-1] for name in shipped]
    rows = {line.split()[0]: line.split()[1:] for line in lines[:55]}
    materials = [name for name in names if name.startswith("mp_")]
    good = sorted(rows) == names and all(rows[n] == ["0", "-"] for n in names if n not in materials)
    good = good and all(rows[n][1] == n.split(".")[0] for n in materials) and sorted(int(rows[n][0]) for n in materials) == list(range(1, len(materials) + 1))
    good = good and lines[55:59] == [f"asked {len(materials) + 1} pp_mixer_ctr same", "13 15 17 18 -1 named", "missing none", f"held {len(materials) + 1}, after it 0"]   # as the original tells them, seen in what it sent
    if not good:
        print("the list of shaders isn't what the dump's folder says:", lines[55:59])
    print(f"{len(files) - wrong} of {len(files)} files as the original reads them; {len(materials)} materials")
    return 1 if wrong or not good else 0


if __name__ == "__main__":
    sys.exit(main())
