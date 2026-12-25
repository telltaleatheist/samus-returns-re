#!/usr/bin/env python3
"""The actor files, as ours finds and reads them (src/game/world/actor_classes.h) and as the original does (0x18451C), from a made-up
cartridge: every number, every part with what it is told and its settings, and how many use the file.

The original reads up to the file's groups; what a part loads once it is read, and the groups, are left out. Of a part whose class
isn't ported, the bytes that ours keeps are compared with those the original goes through there.

Without an argument: drawn files, and damaged ones, which only ours is given. With "real": every actor file of the player's dump. Run by
the test ledger (docs/testing.md), which sets MSR_PROGRAM."""
import os
from pathlib import Path
import random
import struct
import subprocess
import sys

ROOT = Path(__file__).resolve().parents[2]
sys.path[:0] = [str(ROOT / "tests" / "file"), str(ROOT / "tools")]
import device_requests as files  # noqa: E402
from device_requests import call, out, put, text_at, uc, word  # noqa: E402
import reflection  # noqa: E402
from unicorn import UC_HOOK_CODE  # noqa: E402

ACTORS, CLASSES, SCRATCH = 0x76F260, 0x76F230, files.SCRATCH + 0x400
SYSTEM = [reflection.INIT_TABLE + 4 * 961]   # the initializer that asks the 3DS's system
PORTED = ["CCharClassComponent", "CCharClassModelUpdaterComponent", "CCharClassAnimationComponent", "CCharClassFXComponent", "CCharClassCollisionComponent",
          "CCharClassMenuAnimationChangeComponent"]
PLAIN = ["CAudioComponent", "CInputComponent", "CGammaElectricPulse"]
BY_ANCESTOR = ["CGlowflyAnimationComponent", "CTsumuriAcidDroolCollision"]
places, records, components, without_fields, initializers = {}, {}, [], [], []


# --- the original's side -----------------------------------------------------------------------------------------------------

def classes_wanted():
    """The classes of the components and of their parts."""
    reader = reflection.Reader(reflection.Image(os.environ["MSR_CODE_BIN"]))
    reader.calls = {reflection.CLASS_REGISTRAR: []}
    reader.read_classes()
    by_name = {c["name"]: c for c in reader.classes}

    def derives(c, name):
        while c and c["name"] != name:
            c = by_name.get(c["parent"])
        return c is not None
    for c in reader.classes:
        component = derives(c, "CComponent")
        records[c["record"]] = c["name"]
        if component or not (derives(c, "CCharClassComponent") or c["name"] in ("CTypedObject", "CCharClass")):
            without_fields.append(c["record"])
        if component and by_name.get("CCharClass" + c["name"][1:], {"create": 0})["create"]:
            components.append(c["name"])
    initializers.extend((at + reader.image.word(at)) & 0xFFFFFFFF for at in range(reflection.INIT_TABLE, reflection.INIT_TABLE_END, 4)
                        if at not in SYSTEM)


def register():
    """By the game's own initializers. Of a class that is no part only the name and what it derives from matter: its fields are left out."""
    for initializer in initializers:
        call(initializer)
    for record in without_fields:
        put(record + 0xC, 0x35DF88)   # does nothing
    put(CLASSES, call(0x1A5820, files.allocate(0x58)))
    call(0x11E3E0, word(CLASSES))


def stream():
    return uc.reg_read(files.arm.UC_ARM_REG_R11)


files.CALLED[0x107824] = lambda: files.arg(0)   # the C++ library, made ready


def before_settings(*_):
    places[uc.reg_read(files.arm.UC_ARM_REG_R7)] = word(stream() + 0xC)


def after_settings(*_):
    part, at = uc.reg_read(files.arm.UC_ARM_REG_R7), stream()
    start = places[part]
    places[part] = bytes(uc.mem_read(word(at + 0x14) + start, word(at + 0xC) - start)).hex()
    uc.reg_write(files.PC, 0x1E2228)           # what the class does after reading: loading


def go_on(at):
    return lambda *_: uc.reg_write(files.PC, at)


for address, action in ((0x1E2214, before_settings), (0x1E2218, after_settings), (0x1C4D48, go_on(0x1C5338)),   # the groups;
                        (0x4492DC, go_on(0x449474)), (0x393B08, go_on(0x3953AC))):   # a model's animation, an effect
    uc.hook_add(UC_HOOK_CODE, action, begin=address, end=address)
# A lock; the scripts' memory; what a billboard's animations are made into.
for address in (0x107824, 0x18BAAC, 0x15C2D4, 0x189320, 0x14D830, 0x13662C):
    files.CALLED.setdefault(address, lambda: 0)
    uc.hook_add(UC_HOOK_CODE, files.at_call, begin=address, end=address)


def name_at(at):
    return text_at(word(word(at)))


def byte(at):
    return uc.mem_read(at, 1)[0]


def names_at(at):
    return "".join(f" {name_at(word(at) + 4 * i)}" for i in range(word(at + 4)))


def bytes_at(stream):
    return bytes(uc.mem_read(word(stream + 0x14), word(stream + 0x18))).hex() if word(stream + 0x18) else ""


def signed(value):
    return struct.unpack("<i", struct.pack("<I", value))[0]


def hexed(at, count):
    return "".join(f" {word(at + 4 * i):08x}" for i in range(count))


def show_part(part):
    kind = records[files.slot(part, 8)]
    says = f"part {name_at(part + 8)} {name_at(part + 0xC)} {word(part + 0x10):08x} {signed(word(part + 0x14))} "
    if kind not in PORTED:
        says += places[part]
    else:
        says += kind
    if kind == PORTED[1]:
        says += hexed(part + 0x30, 6)
    elif kind == PORTED[2]:
        says += names_at(part + 0x30)
    elif kind == PORTED[3]:
        rows = [word(part + 0x30) + 0xC * i for i in range(word(part + 0x34))]
        says += "".join(f" {name_at(row)},{signed(word(row + 4))},{signed(word(row + 8))}" for row in rows)
    elif kind == PORTED[4]:
        says += f" {text_at(word(part + 0x30))} {byte(part + 0x44)} {byte(part + 0x45)}{hexed(part + 0x48, 3)}"
    out.append(says)
    for i in range(word(part + 0x1C)):
        one = word(part + 0x18) + 0x44 * i
        values = word(one + 4)
        entries = [word(values) + 0xC * n for n in range(word(values + 4))]
        out.append(f"call {name_at(one)} {byte(one + 8)} {byte(one + 9)}" + "".join(f" {word(e):08x}{chr(byte(e + 8))}{word(e + 4)}" for e in entries) +
                   f" {bytes_at(values + 0x30)} {name_at(one + 0x10)} {name_at(one + 0x14)} {word(one + 0xC)} {int(word(one + 0x3C) == one)} {byte(one + 0x40)} "
                   f"{bytes_at(one + 0x18)}")


def show(name, one):
    out.append(f"actor {name} {name_at(one + 0x38)} {text_at(word(one + 0x3C))} {word(one + 0x50)} {byte(one + 0xE4)}{hexed(one + 0xE8, 9)} "
               f"{signed(word(one + 0x10C))} {signed(word(one + 0x110))} {byte(one + 0x114)} {byte(one + 0x115)} {byte(one + 0x116)} {word(one + 0x118)} "
               f"{byte(one + 0x11C)} needs{names_at(one + 0x84)} and{names_at(one + 0x9C)}")
    link = word(one + 0x10)
    while link:
        show_part(word(link))
        link = word(link + 4)


def actors():
    """Every actor file that is read, by name, the last added first."""
    table, found = word(ACTORS), {}
    node = word(table + 0x40) if table else 0
    while node:
        found.setdefault(name_at(node), word(node + 4))
        node = word(node + 0xC)
    return found


def use(name, path=""):
    if not word(ACTORS):
        put(ACTORS, call(0x184768, files.allocate(0x70)))
    files.name_of(name, SCRATCH)
    uc.mem_write(SCRATCH + 0x100, path.encode() + b"\0")
    call(0x1912A8, SCRATCH + 0x20, SCRATCH + 0x100)
    call(0x18451C, word(ACTORS), SCRATCH, SCRATCH + 0x20)
    found = actors()
    out.append(f"used {int(name in found)}")
    for known in files.names or [name]:
        if known in found:
            show(known, found[known])


files.COMMANDS["use"] = use


# --- drawn files -----------------------------------------------------------------------------------------------------------------

class Draw:
    def __init__(self, rng):
        self.rng = rng

    def text(self, longest=12):
        return bytes(self.rng.choice(b"abcXYZ_09./") for _ in range(self.rng.choice((1, 3, longest)))) + b"\0"

    def number(self, letter):
        rng = self.rng
        return {"f": lambda: struct.pack("<f", rng.choice((0.0, -0.0, -1.0, 1.0, 30.0, rng.uniform(-99, 99)))), "i": lambda: struct.pack("<i", rng.randrange(-99, 99)),
                "u": lambda: rng.randbytes(4), "b": lambda: bytes([rng.getrandbits(1)]), "s": self.text,
                "v": lambda: struct.pack("<3f", *(rng.uniform(-9, 9) for _ in range(3))), "c": lambda: self.counted(lambda: rng.randbytes(1), 6)}[letter]()

    def counted(self, make, most=3):
        count = self.rng.randrange(most + 1)
        return struct.pack("<i", count) + b"".join(make() for _ in range(count))

    def rows(self, layout):
        return b"".join(map(self.number, layout))

    def values(self):
        def one():
            letter = self.rng.choice("fsibcuv")
            return struct.pack("<I", self.rng.choice((1, 2, 3, self.rng.getrandbits(32)))) + letter.encode() + self.number(letter)
        return self.counted(one, 5)

    def settings(self):
        words = {"float": "f", "int": "i", "bool": "b", "vec3": "v", "string": "s", "vec4": ""}

        def one():
            word = self.rng.choice(("vec3", *words))
            name = self.rng.choice((b"vInitPosWorldOffset\0", b"vInitAngWorldOffset\0", b"v3SpawnPointCollisionSizeInc\0", self.text()))
            return name + word.encode() + b"\0" + self.rows(words[word])
        return self.counted(one, 4)

    def after_settings(self, component):
        if "Animation" in component and component not in ("CSceneModelAnimationComponent", "CMenuAnimationChangeComponent"):
            return self.counted(self.text)
        if component == "CFXComponent":
            return self.counted(lambda: self.text() + self.number("i") + struct.pack("<i", self.rng.randrange(9)))
        if "Collision" in component:
            return self.rows("sbb")
        if "SwarmController" in component:
            return b"".join(self.counted(self.text) for _ in range(3))
        if component == "CBillboardComponent":
            return self.text() + self.counted(lambda: self.rows("siiibiif")) + self.text() + self.counted(lambda: self.rows("sb") + self.counted(lambda: self.rows("iii")))
        if component == "CGrabComponent":
            return self.counted(lambda: self.rows("sssfbbbb" + 2 * "ffffffffbb"))
        if component == "CSceneModelAnimationComponent":
            return self.counted(lambda: self.text() + self.counted(lambda: self.rows("ss")))
        return b""

    def part(self):
        component = self.rng.choice((self.rng.choice(components), self.rng.choice(PLAIN + BY_ANCESTOR), "CModelUpdaterComponent", "CAnimationComponent", "CFXComponent",
                                     "CCollisionComponent"))
        calls = self.counted(lambda: self.rows("sbb") + self.values())
        return self.text() + component.encode() + b"\0" + self.rows("if") + calls + self.settings() + self.after_settings(component)

    def actor(self, needs):
        def names(of):
            return struct.pack("<i", len(of)) + b"".join(n.encode() + b"\0" for n in of)
        return b"MSAD\1\0\x2c\0" + self.rows("ss" + "bfffffffffbiibbb") + self.rng.choice((b"\0", b"Enemies\0", b"enemies\0")) + self.number("b") + names(needs) + \
            names([self.text(5)[:-1].decode() for _ in range(self.rng.randrange(3))]) + self.counted(self.part, 5)


FOLDERS = ["weapons", "characters", "props", "logic", "items", "spawnpoints", "events", "swarms"]


def path_of(folder, name):
    return f"actors/{folder}/{name}/charclasses/{name}.bmsad"


def a_run(rng, draw):
    every = [f"thing{i}" for i in range(14)]
    paths = {}
    for i, name in enumerate(every):
        for folder in rng.sample(FOLDERS, rng.choice((0, 1, 1, 1, 2))):
            needs = rng.sample(every[i + 1:], min(rng.choice((0, 0, 1, 2)), len(every) - i - 1))
            paths[path_of(folder, name)] = draw.actor(needs) + bytes(4)   # and no groups
    paths["elsewhere/one.bmsad"] = draw.actor([]) + bytes(4)
    yield from (("file", name, data.hex()) for name, data in paths.items())
    yield from (("name", name) for name in (*every, "one"))
    yield ("boot",)
    yield "use", "one", "elsewhere/one.bmsad"
    yield from (("use", name) for name in rng.choices(every, k=18))


def of_the_dump():
    """Each under a name of its own, so that those it needs aren't found."""
    import packs
    rom, seen = packs.RomFs(os.environ["MSR_DUMP"]), {}
    for path in rom.files:
        if path.endswith(".pkg"):
            pack = rom.read(path)
            seen.update({name: pack[start:end] for name, start, end in packs.read_pack(pack) if pack[start:start + 4] == b"MSAD"})
    every = list(seen.values())
    for first in range(0, len(every), 200):   # the original has room for 256
        yield [("file", f"actors/{i}.bmsad", data.hex()) for i, data in enumerate(every[first:first + 200])] + [("boot",)] + [
            ("use", f"actor{i}", f"actors/{i}.bmsad") for i in range(len(every[first:first + 200]))]


def damaged(rng, data):
    data = bytearray(data)
    if rng.random() < 0.5:
        return bytes(data[:rng.randrange(len(data))])
    for _ in range(rng.randrange(1, 4)):
        struct.pack_into("<I", data, rng.randrange(8, len(data) - 4), rng.choice((0xFFFFFFFF, 0x7FFFFFFF, len(data), rng.getrandbits(32))))
    return bytes(data)


def main():
    real, rng = sys.argv[1:] == ["real"], random.Random("actor_files")
    draw = Draw(rng)
    classes_wanted()
    lines, wanted_lines, spoiled = [], [], 0 if real else 300
    for run in of_the_dump() if real else (a_run(rng, draw) for _ in range(6)):
        files.new()
        for command in run:
            out.clear()
            if command[0] == "file":
                files.cartridge["rom:/" + command[1]] = "whole", bytes.fromhex(command[2])
            elif command[0] == "boot":
                files.boot()
                register()
            else:
                {"name": files.names.append, "use": use}[command[0]](*command[1:])
            lines.append(" ".join(command))
            wanted_lines += out
        lines.append("new")
    lines += [f"damaged - {damaged(rng, draw.actor([])).hex()}" for _ in range(spoiled)]
    answer = subprocess.run([os.environ["MSR_PROGRAM"]], input="\n".join(lines) + "\n", capture_output=True, text=True,
                            errors="replace")   # a damaged file's names are in the log
    if answer.returncode:
        raise SystemExit(f"our program stopped with {answer.returncode}: {answer.stderr[-500:]}")
    said = answer.stdout.splitlines()
    ours, refused = said[:len(said) - spoiled], said[len(said) - spoiled:].count("read 0")
    for i, (theirs, line) in enumerate(zip(wanted_lines, ours)):
        if theirs != line:
            at = next((n for n, (a, b) in enumerate(zip(theirs, line)) if a != b), min(len(theirs), len(line)))
            raise SystemExit(f"line {i}, from character {max(at - 40, 0)}:\n  the original: {theirs[max(at - 40, 0):][:200]}\n  ours:         {line[max(at - 40, 0):][:200]}")
    if len(ours) != len(wanted_lines):
        raise SystemExit(f"ours says {len(ours)} lines, not {len(wanted_lines)}")
    if not real and not spoiled // 2 < refused < spoiled:
        raise SystemExit(f"{refused} of {spoiled} damaged files refused")
    parts = [line.split(" ") for line in ours if line.startswith("part ")]
    unported = sum(part[5] not in PORTED for part in parts)
    print(f"{sum(line.startswith('actor ') for line in ours)} actors shown with {len(parts)} parts as the original has them; of {unported} parts the settings are kept as "
          f"the file has them" + ("" if real else f"; {refused} of {spoiled} damaged files refused"))


if __name__ == "__main__":
    main()
