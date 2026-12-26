#!/usr/bin/env python3
"""An effect's file and what is made of it at play: ours (src/game/resource/particle_file.h, src/game/graphics/particle_system.h) and the
original (0x550EEC, which turns the file's offsets into addresses, then 0x5781B0 and 0x5773C4). The sets, their rules, the materials that are
drawn, the emitters and the parameters are written out and compared, the effect being somewhere and turned somehow.

Without an argument: drawn files, and damaged ones, which only ours is given. With "real": every effect of the player's dump, once. Stood in
for: the game's allocator and its table of names, and a material at play, of which only the flags are taken (tests/graphics/model_object.py
compares those). Run by the test ledger (docs/testing.md), which sets MSR_PROGRAM."""
import os
from pathlib import Path
import random
import struct
import subprocess
import sys

ROOT = Path(__file__).resolve().parents[2]
sys.path[:0] = [str(ROOT / "tests"), str(ROOT / "tools"), str(ROOT / "tests" / "resource")]
from harness.original import MEMORY, RETURN  # noqa: E402
from model_files import Builder, call, damaged, hexed, text, things, uc, word, words  # noqa: E402
from unicorn import UC_HOOK_CODE  # noqa: E402
from unicorn import arm_const as arm  # noqa: E402

LOADED, MANAGER, HOLDER, NAME, FILE, ROOM = MEMORY, MEMORY + 0x80, MEMORY + 0xC0, MEMORY + 0xE0, MEMORY + 0x100, MEMORY + 0x400000
ALLOCATE, FREE = RETURN + 0x100, RETURN + 0x104
room, names, whirls, fresh = [ROOM], {}, {}, [0xCD]   # the last: what lies in memory that nothing has set


def argument(i):
    return uc.reg_read(getattr(arm, f"UC_ARM_REG_R{i}"))


def allocate(size):
    at, room[0] = room[0], room[0] + (size + 23 & ~7)
    if room[0] > MEMORY + 0x1000000:
        raise SystemExit("the test's memory is full")
    uc.mem_write(at, bytes(fresh) * size)
    return at


def name_of():
    """0x1B2D94: the record of a name, one for each."""
    name = text(argument(1))
    if name not in names:
        names[name] = allocate(0x18)
        uc.mem_write(names[name] + 0x10, struct.pack("<I", sum(ord(c) * 31 ** i for i, c in enumerate(name)) & 0xFFFFFFFF))
    uc.mem_write(argument(0), struct.pack("<I", names[name]))
    return argument(0)


def no_name():
    """0x1B2FE0, which the maker of a thing at play begins with. Nothing here reads it."""
    uc.mem_write(argument(0), struct.pack("<I", ROOM))
    return argument(0)


def material():
    at, thing = argument(0), argument(1)
    uc.mem_write(at, struct.pack("<I", thing))
    uc.mem_write(at + 0x74, bytes(uc.mem_read(thing + 0xC4, 4)))
    return at


STOOD_IN = {ALLOCATE: lambda: allocate(argument(1)), FREE: lambda: 0, 0x1B2D94: name_of, 0x1B2FE0: no_name, 0x1B3180: lambda: argument(0), 0x57A890: material, 0x57A83C: lambda: 0}


def stand_in(_uc, at, _size, _data):
    uc.reg_write(arm.UC_ARM_REG_R0, STOOD_IN[at]())
    uc.reg_write(arm.UC_ARM_REG_PC, uc.reg_read(arm.UC_ARM_REG_LR))


uc.mem_write(ALLOCATE, struct.pack("<2I", 0xE12FFF1E, 0xE12FFF1E))
for one in STOOD_IN:
    uc.hook_add(UC_HOOK_CODE, stand_in, begin=one, end=one)
uc.hook_add(UC_HOOK_CODE, lambda *_: whirls.__setitem__(argument(0), (argument(2), uc.reg_read(arm.UC_ARM_REG_S0))), begin=0x578BE8, end=0x578BE8)
call(0x5FEEAC)   # the joint of what is in the world, 0x7C2840
uc.mem_write(MANAGER, struct.pack("<I", MANAGER + 4) + bytes(0x20) + struct.pack("<2I", ALLOCATE, FREE))
uc.mem_write(0x704A34, struct.pack("<2I", 0, MANAGER))

# The vtables of the rules: how many numbers they work on, and their way.
RULES = {0x6E7B38: (1, 0), 0x6E7AF0: (1, 1), 0x6E7C0C: (1, 2), 0x6E7CC4: (1, 3), 0x6E7AA8: (1, 4), 0x6E7A48: (1, 5), 0x6E7C54: (1, 13),
         0x6E7B08: (2, 0), 0x6E7AC0: (2, 1), 0x6E7BDC: (2, 2), 0x6E7C94: (2, 3), 0x6E7A78: (2, 4), 0x6E7A18: (2, 5), 0x6E7BC4: (2, 6), 0x6E7C24: (2, 13),
         0x6E7B20: (3, 0), 0x6E7AD8: (3, 1), 0x6E7BF4: (3, 2), 0x6E7CAC: (3, 3), 0x6E7A90: (3, 4), 0x6E7A30: (3, 5), 0x6E7B98: (3, 8), 0x6E7A60: (3, 9),
         0x6E7B68: (3, 10), 0x6E7B80: (3, 11), 0x6E7B50: (3, 12), 0x6E7C3C: (3, 13)}
VALUES = {0x24: 0, 0x34: 1, 0x4C: 2, 0x64: 3, 0x7C: 4, 0x94: 5, 0xAC: 6, 0xC4: 7, 0xD4: 8, 0xE8: 9, 0xF8: 10, 0x10C: 11}
BETWEEN = {0x6E7C6C: 0, 0x6E7C80: 1, 0x6E7BB0: 2}


def between(one):
    kind = BETWEEN[word(one)]
    return f" {kind}" + (f" {word(one + 4):x} {uc.mem_read(one + 8, 1)[0]}" if kind == 2 else "")


def rule(one, of):
    count, way = RULES[word(one)]
    said = f" ({VALUES[word(one + 4) - of]} {way}"
    data = one + 8
    if way in (0, 1, 5):
        size = {0: count, 1: 2 * count, 5: 2 + 3 * count}[way]
        said += f" {hexed(words(data, size))}" + (f" {uc.mem_read(data + 4 * size, 1)[0]}" if way == 1 else "")
    elif way in (2, 3):
        said += rule(word(data), of)
    elif way == 4:
        said += f"{between(word(data))} {word(data + 4):x}"
        for i in range(count):
            keys, two, first, without, at = words(one + 0x10 + 4 * count + 0x14 * i, 5)
            said += f" [{keys} {two} {first if keys else 0:x} {without:x}" + (f" {hexed(words(at, 4 * keys))}" if keys else "") + "]"
    elif way == 6:
        pictures = word(one + 0xC)
        said += f"{between(word(data))} {pictures} {hexed(words(one + 0x10, 3) + words(word(one + 0x1C), pictures))}"
    elif way == 8:
        said += f" {word(one + 0x10):x} {uc.mem_read(one + 0x14, 1)[0]}"
    elif way == 9:
        axis, angle = whirls[one]
        said += f" {hexed(words(axis, 3))} {angle:x}"
    elif way == 10:
        said += f" {VALUES[word(data) - of]}"
    elif way == 13:
        said += rule(word(data), of) + f" {word(one + 0xC):x}"
    return said + ")"


# Where a set has what is the same for all, how many words that is, and where the array is.
NUMBERS = [(0xC, 1, 0x10), (0x1C, 1, 0x20), (0x2C, 1, 0x30), (0x3C, 3, 0x48), (0x54, 3, 0x60), (0x6C, 3, 0x78), (0x84, 3, 0x90), (0x9C, 3, 0xA8), (0xB4, 3, 0xC0),
           (0xCC, 1, 0xD0), (0xDC, 2, 0xE4), (0xF0, 1, 0xF4), (0x100, 2, 0x108), (0x114, 3, 0x120)]


def byte(at, count=1):
    return " ".join(str(b) for b in uc.mem_read(at, count))


def make(place, data):
    """The original's effect of this file."""
    room[0] = ROOM
    names.clear()
    whirls.clear()
    uc.mem_write(LOADED, bytes(0x80))
    uc.mem_write(LOADED + 0x18, struct.pack("<I", FILE))
    uc.mem_write(FILE, data)
    call(0x550EEC, LOADED, 0, FILE)
    one = call_for(0x5781B0, allocate(0xE8))
    uc.mem_write(one + 0x40, place)
    resource = allocate(0x40)
    uc.mem_write(resource + 0x30, struct.pack("<2I", LOADED, 6))
    uc.mem_write(one + 8, struct.pack("<I", resource))
    call(0x5773C4, one)
    return one


def original(place, data):
    one = make(place, data)
    sets, materials, nodes, _, emitters = words(one + 0x14, 5)
    at_sets, at_materials, at_nodes, at_emitters = words(one + 0x28, 4)
    at_sets, at_materials = words(at_sets, sets), words(at_materials, materials)
    out = [f"effect {sets} {materials} {nodes} {word(one + 0x20)} {hexed(words(one + 0x38, 2))} {hexed(words(one + 0x40, 16))} {word(one + 0x80):x} {byte(one + 0xE4, 4)}"]
    for s in at_sets:
        if any(words(s + 0x234, 4)):
            raise SystemExit("a new set has vertices")
        most = word(s + 0x288)
        out.append("set" + "".join(f" {hexed(words(s + same, count))}{'.' if not most else '+' if word(s + each) else '-'}" for same, count, each in NUMBERS))
        joint = word(word(word(s + 0x148) + 0xC))
        out.append(f"with {byte(s + 0x244)} {hexed(words(s + 0x248, 17))} {word(s + 0x28C)} {hexed(words(s + 0x294, 16))} {hexed(words(s + 0x2D4, 16))} {byte(s + 0x318, 4)}"
                   f" {sum(i * n for i, n in enumerate(words(word(s + 0x290), most)))}")
        out.append(f"mesh {hexed(words(s + 0x13C, 2))} {hexed(words(s + 0x14C, 57))} {byte(s + 0x230)} {'effect' if joint == one + 0x40 else 'world' if joint == 0x7C2840 else '?'} {hexed(words(word(word(s + 0x148)), 12))}")
        for name, at in (("birth", 0x124), ("step", 0x130)):
            count = word(s + at + 8)
            out.append(name + "".join(rule(r, s) for r in words(word(s + at), count)))
    out.extend(f"material {text(word(word(m)))}" for m in at_materials)
    for node in words(at_nodes, nodes):
        mesh, of, own, m0C = words(node, 4)
        out.append(f"node {at_sets.index(mesh - 0x13C)} {at_materials.index(of)} {own} {m0C:x} {byte(node + 0x10, 2)}")
    for e in words(at_emitters, emitters):
        out.append(f"emitter {at_sets.index(word(e + 4))} {hexed(words(e + 8, 3))} {hexed(words(e + 0x14, 16))} {hexed(words(e + 0x54, 14))} {byte(e + 0x8C)}")
    for name in sorted({text(word(p)) for p in things(word(FILE + 0x24))}):
        uc.mem_write(NAME, struct.pack("<I", names[name]))
        out.append(f"parameter {name} {word(call_for(0x576C28, one, NAME)):x}")
    return "\n".join(out) + "\n"


def call_for(function, *arguments):
    call(function, *arguments)
    return argument(0)


def drawn_effect(rng, only=None):
    """`only`: these ways of rules, in an effect that can go on."""
    b = Builder(rng, bytes(0x28))

    def number(most=9.0):
        return struct.unpack("<I", struct.pack("<f", rng.choice((0.0, 1.0, -1.0, rng.uniform(-most, most), rng.uniform(-most, most)))))[0]

    def numbers(count):
        return [number() for _ in range(count)]

    def kind_of_between(three=0):
        kind = rng.randrange(3)
        return kind, b.words(number(), rng.randrange(256)) if kind == 2 else 0

    def some(most, make):
        return [make() for _ in range(rng.randrange(most + 1))]

    def rule_words(value, depth=0):
        """A rule's words, for one that lies in another too."""
        count = 1 if value in (0, 7, 9) else 2 if value in (8, 10) else 3
        ways = [0, 1, 4, 5] + [2, 3, 13] * (depth < 2) + [6] * (count == 2) + [8, 9, 10, 11, 12] * (count == 3)
        way = rng.choice([way for way in ways if way in only] if only else ways)
        out = [value, way]
        if way in (0, 1, 5):
            out += numbers({0: count, 1: 2 * count, 5: 2 + 3 * count}[way]) + [rng.randrange(256)] * (way == 1)
        elif way in (2, 3):
            out += rule_words(value, depth + 1)
        elif way == 4:
            kind, bend = kind_of_between()

            def curve():
                keys = rng.randrange(4)
                return b.words(keys, number(), *numbers(4 * keys))
            out += [kind, number(), bend, b.list([curve() for _ in range(count + (rng.random() < 0.2))])]
        elif way == 6:
            kind, bend = kind_of_between()
            pictures = rng.randrange(9)
            out += [kind, *struct.unpack("<I", struct.pack("<f", pictures + rng.choice((0, 0.3, -0.4, 0.49)))), bend, rng.randrange(1, 9), rng.randrange(1, 9),
                    *(rng.randrange(8) for _ in range(pictures))]
        elif way == 8:
            out += [number(), rng.randrange(2)]
        elif way == 9:
            out += numbers(4)
        elif way == 10:
            out += [rng.choice((1, 2, 3, 4, 5, 6, 11))]
        elif way == 13:
            out += [number(), *rule_words(value, depth + 1)]
        return out

    def one_rule():
        return b.words(*rule_words(rng.randrange(11)))

    def one_set():
        birth, steps = some(4, one_rule), some(4, one_rule)
        rules.extend(birth + steps)
        return b.words(rng.randrange(2), rng.choice((0, 1, 7, 100, 1000, 1001, 0xFFFFFFFF)), rng.choice((0, 1, 2, 2, 0xFFFFFFFF)), *numbers(27), b.list(birth), b.list(steps))

    def one_material():
        return b.words(b.text(), b.text(), *b.any(35), *([0] * 6), *b.any(21), b.text(), *b.any(4))
    rules = []
    sets = [one_set() for _ in range(rng.randrange(1, 4))]
    materials = [one_material() for _ in range(rng.randrange(1, 4))]
    drawn = some(4, lambda: b.words(rng.randrange(30), rng.randrange(len(sets)), rng.choice(materials)))
    def rates():
        if not only:
            return numbers(6)
        return struct.unpack("<6I", struct.pack("<6f", rng.choice((-1.0, 0.0, 0.5, 2.0)), rng.choice((0.0, 0.0, 0.1, -0.1)), rng.uniform(0, 9), rng.choice((0.0, 0.3, 1.0, 1.5)),
                                                rng.uniform(0, 0.2), rng.choice((0.0, 0.4, -1.0))))

    def period():
        return struct.unpack("<I", struct.pack("<f", rng.uniform(0.01, 0.1)))[0]
    emitters = some(4, lambda: b.words(*rates(), rng.randrange(6), *numbers(10), rng.choice(sets)))
    names_of = ["MinPeriod", "TimeStepRestricted", "Preload", "BlockRotate"]
    parameters = some(4, lambda: b.words(b.put(rng.choice(names_of).encode() + b"\0"), rng.choice((period() if only else number(), 0x3F000000, 0x3F000001))))
    b.data[:0x28] = struct.pack("<4s2If6I", b"MPSY", 0x120001, period() if only else number(), 0, *map(b.list, (sets, materials, drawn, emitters, rules, parameters)))
    b.put(bytes(4))
    return bytes(b.data)


def of_the_dump():
    import packs
    rom, seen = packs.RomFs(os.environ["MSR_DUMP"]), set()
    for path in rom.files:
        if path.endswith(".pkg"):
            pack = rom.read(path)
            for name, start, end in packs.read_pack(pack):
                if name not in seen and pack[start:start + 4] == b"MPSY":
                    seen.add(name)
                    yield pack[start:end]


def main():
    ours = subprocess.Popen([os.environ["MSR_PROGRAM"]], stdin=subprocess.PIPE, stdout=subprocess.PIPE)

    def ask(place, data):
        ours.stdin.write(struct.pack("<I", len(data)) + place + data)
        ours.stdin.flush()
        size = ours.stdout.read(4)
        if len(size) != 4:
            raise SystemExit(f"our program stopped with {ours.wait()}")
        return ours.stdout.read(struct.unpack("<I", size)[0]).decode("latin-1")

    def compare(what, place, data):
        wanted, got = original(place, data).split("\n"), ask(place, data).split("\n")
        if got != wanted:
            pair = next(((w, g) for w, g in zip(wanted, got) if w != g), (f"{len(wanted)} lines", f"{len(got)}"))
            raise SystemExit(f"{what}:\n  the original: {pair[0]:.900}\n  ours:         {pair[1]:.900}")
        for line in wanted:
            if line.startswith(("birth", "step")):
                rules[0] += line.count("(")

    def somewhere(rng):
        """With an inverse: of one without the original keeps what lay on its stack."""
        return struct.pack("<16f", *(rng.uniform(-3, 3) for _ in range(12)), 0, 0, 0, 1)

    rng, count, rules, real = random.Random("particle_files"), 0, [0], sys.argv[1:] == ["real"]
    for data in of_the_dump() if real else (drawn_effect(rng) for _ in range(300)):
        compare(f"effect number {count}", somewhere(rng), data)
        count += 1
    refused = 0
    for _ in range(0 if real else 600):
        refused += ask(somewhere(rng), damaged(rng, drawn_effect(rng))) == "damaged\n"
    if not real and not 200 < refused < 600:
        raise SystemExit(f"{refused} of 600 damaged files refused")
    print(f"{count} effects with {rules[0]} rules made as the original makes them" + (f"; {refused} of 600 spoiled ones refused, the rest made" if not real else ""))


if __name__ == "__main__":
    main()
