#!/usr/bin/env python3
"""The animation trees, as ours reads them and puts them together (src/game/graphics/animation_tree.h) and as the original does (0x1C69A4), from
a made-up cartridge: what the file says, every node and control with its numbers, what hangs on what, and the parts of the player behind it.

Without an argument: drawn trees, and damaged ones, which only ours is given. With "real": every tree of the player's dump. Run by the test
ledger (docs/testing.md), which sets MSR_PROGRAM."""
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

TREES, CLASSES, NAME = 0x76F24C, 0x76F230, files.SCRATCH + 0x400
ANIMATED = ["CSkeletalAnimationNode", "CSimpleSkeletalAnimationNode", "CSkeletalMultiAnimation", "CSamusBaseAnimationNode"]
NODES = ANIMATED + ["CNodeFilterNode", "CAnimTreeNode"]
CONTROLS = ["CBoneControl", "CLookAtPosControl"]
PARTS = {0x6E8B50: "mixed", 0x6E8B88: "played", 0x6E8B20: "halves"}
records, initializers = {}, set()


# --- the original's side -----------------------------------------------------------------------------------------------------

def classes_wanted():
    reader = reflection.Reader(reflection.Image(os.environ["MSR_CODE_BIN"]))
    reader.calls = {reflection.CLASS_REGISTRAR: []}
    reader.read_classes()
    for c in reader.classes:
        records[c["record"]] = c["name"]
        if c["name"] in (*NODES, *CONTROLS, "CAnimatedNode", "CAnimTreeElement", "CAnimTreeControl", "CTypedObject"):
            initializers.add(c["init"])


for address in (0x107824, 0x18BAAC):
    files.CALLED.setdefault(address, lambda: 0)
    uc.hook_add(UC_HOOK_CODE, files.at_call, begin=address, end=address)


def name_at(at):
    return text_at(word(word(at)))


def byte(at):
    return uc.mem_read(at, 1)[0]


def hexed(at, count):
    return "".join(f" {word(at + 4 * i):08x}" for i in range(count))


def items(at, size=4):
    return range(word(at), word(at) + size * word(at + 4), size)


def in_order(table):
    node = word(table + 0x2C)
    while node:
        yield word(node + 4)
        node = word(node + 8)


def show_part(what, part):
    arguments = word(part + 0xC)
    entries = "".join(f" {name_at(e + 8)}{chr(byte(e + 4))}{word(e)}" for e in items(arguments, 0xC))
    values = arguments + 0x18
    held = bytes(uc.mem_read(word(values + 0x14), word(values + 0x18))).hex() if word(values + 0x18) else ""
    out.append(f"{what} {name_at(part + 4)} {name_at(part + 8)}{entries} {held}")


def show_file(file):
    out.append(f"file {name_at(file + 8)} {word(file + 4)} {name_at(file + 0xC)} {word(file + 0x64)}")
    for part in items(file + 0x10, 0x10):
        show_part("part", part)
    for part in items(file + 0x2C, 0x10):
        show_part("bends", part)
    for row in items(file + 0x48, 8):
        out.append(f"hangs {name_at(row)} {name_at(row + 4)}")


def show_tree(tree):
    show_file(word(tree + 0xFC))
    player = word(tree + 0x50)
    parts = [word(at) for at in items(player + 0x20)]
    nodes = {tree: "tree", 0: "none", **{node: name_at(word(node + 8) + 4) for node in in_order(tree + 0x6C)}}

    def hung(node):
        shares = [word(at) for at in items(node + 0x30)]
        return "".join(f" {nodes[word(at)]}:{share:08x}" for at, share in zip(items(node + 0x18), shares, strict=True)) + f" {word(node + 0x48):08x}"
    out.append(f"tree{hung(tree)} {word(tree + 0x100)}{hexed(tree + 0x104, 17)}{uc.mem_read(tree + 0x148, 3).hex()}")
    for node in nodes:
        if node in (0, tree):
            continue
        kind = records[files.slot(node, 8)]
        says = f"node {nodes[node]} {kind} {int(word(node + 0xC) == tree)} {byte(node + 0x10)} {nodes[word(node + 0x14)]}{hung(node)}"
        if kind == "CNodeFilterNode":
            says += f" part {parts.index(word(node + 0x4C))}"
        elif kind != "CAnimTreeNode":
            p = node + 0x5C
            says += f"{hexed(node + 0x50, 1)} {uc.mem_read(node + 0x54, 5).hex()}{hexed(p + 4, 2)} {byte(p + 0xC)}{hexed(p + 0x10, 8)} "
            says += f"{int(word(p + 0x30) == node)} {int(word(word(p + 0x34) + 8) == node + 0x4C)} {name_at(node + 0x94)} "
            says += "part none" if not word(node + 0x9C) else f"part {parts.index(word(node + 0x9C))}"
        if kind in ANIMATED[2:]:
            says += f"{hexed(node + 0xA0, 2)} {byte(node + 0xA8)}"
        if kind == ANIMATED[3]:
            says += f" {byte(node + 0xA9)}"
        out.append(says)
    joined = [word(at) for at in items(player + 0x74)]
    for control in map(word, items(tree + 0x9C)):
        kind, bends = records[files.slot(control, 8)], word(control + 0x14)
        says = f"control {name_at(word(control + 8) + 4)} {kind} {int(word(control + 0xC) == tree)} {byte(control + 0x10)} {byte(control + 0x18)}{hexed(control + 0x1C, 1)} "
        says += f"{joined.index(bends)} {name_at(control + 0x24)}{hexed(control + 0x28, 2)}{hexed(control + 0x34, 2)} {byte(control + 0x3C)}"
        says += f"{hexed(bends + 4, 1)} {int(word(bends + 8) == player)}{hexed(bends + 0xC, 17)} {uc.mem_read(bends + 0x52, 2).hex()}"
        if kind == CONTROLS[1]:
            says += f"{hexed(control + 0x40, 6)}{hexed(control + 0x5C, 8)} {uc.mem_read(bends + 0x50, 2).hex()}"
        out.append(says)
    out.append("animated" + "".join(f" {nodes[word(at)]}" for at in items(tree + 0xB4)))
    for named in map(word, items(tree + 0xCC)):
        out.append(f"named {name_at(named + 0x18)}" + "".join(f" {nodes[word(at)]}" for at in items(named)))
    def within(group):
        return "".join(f" {parts.index(word(at))}" for at in items(group + 8))
    out.append(f"player {word(player + 0x3C)} {word(player + 0x40)} {byte(player + 0x38)} {byte(player + 0x8C)} {len(joined)}{within(player)}")
    for part in parts:
        kind = PARTS[word(part)]
        out.append(f"plays {kind} {int(word(part + 4) == player)}" + (within(part) if kind == "halves" else hexed(part + 8, 3)))


def make(path):
    tree = call(0x1C69A4, word(TREES), files.name_of(path, NAME))
    out.append(f"made {int(tree != 0)}")
    if tree:
        show_tree(tree)


def boot():
    files.boot()
    begin()


def begin():
    for initializer in (0x6A3988, *sorted(initializers)):
        call(initializer)
    # The names that code compares with, each with the text that the original's initializer (0x603B8C) gives it.
    for name, at in ((0x708354, 0x60A87C), (0x707F34, 0x607F08), (0x708EB0, 0x61249C)):
        files.name_of(text_at(at), name)
    put(CLASSES, call(0x1A5820, files.allocate(0x58)))
    call(0x11E3E0, word(CLASSES))
    put(TREES, call(0x1C69DC, files.allocate(0x30)))


# --- drawn files -----------------------------------------------------------------------------------------------------------------

def text(value):
    return value.encode() + b"\0"


def listed(rows):
    return struct.pack("<I", len(rows)) + b"".join(rows)


def arguments(rng):
    values = {"f": lambda: struct.pack("<f", rng.uniform(-9, 9)), "i": lambda: struct.pack("<i", rng.randrange(-99, 99)), "b": lambda: bytes([rng.getrandbits(1)]),
              "s": lambda: text(rng.choice(("", "C01_Neck", "LOCAL"))), "c": lambda: listed([rng.randbytes(1) for _ in range(rng.randrange(5))])}

    def one():
        kind = rng.choice("ffsibcs")
        return text(rng.choice(("Bone", "Space", f"x{rng.randrange(9)}"))) + kind.encode() + values[kind]()
    return listed([one() for _ in range(rng.randrange(5))])


def tree_file(rng):
    count = rng.choice((1, 2, 3, 3, 5, 9))
    names = rng.sample(["Top", "Bottom", *rng.choice((["FullBody"], [])), *(f"n{i}" for i in range(9))], count)
    if count > 2 and rng.random() < 0.6:
        names[1:3] = rng.sample(["Top", "Bottom"], 2) if names[0] not in ("Top", "Bottom") else names[1:3]
        names = list(dict.fromkeys(names))
    kinds = [rng.choice(NODES) for _ in names]
    nodes = [text(n) + text(k) + arguments(rng) for n, k in zip(names, kinds)]
    controls = [text(f"c{i}") + text(rng.choice(CONTROLS)) + arguments(rng) for i in range(rng.choice((0, 1, 4)))]
    hangs = [text(names[i]) + text(names[rng.randrange(i)]) for i in range(1, len(names))]
    rng.shuffle(hangs)
    return b"MSAT\1\0\2\0" + listed(nodes) + listed(controls) + listed(hangs) + text(names[0])


def drawn(rng):
    paths = [f"system/animtrees/t{i}.bmsat" for i in range(40)] + ["here/t3.bmsat", "plain", "a.b.bmsat"]
    yield from (("file", path, tree_file(rng).hex()) for path in paths)
    yield ("boot",)
    yield from (("make", path) for path in (*paths, "missing.bmsat", *rng.choices(paths, k=5)))


def of_the_dump():
    import packs
    rom, seen = packs.RomFs(os.environ["MSR_DUMP"]), {}
    for path in rom.files:
        if path.endswith(".pkg"):
            pack = rom.read(path)
            seen.update({name: pack[start:end] for name, start, end in packs.read_pack(pack) if pack[start:start + 4] == b"MSAT"})
    yield from (("file", f"{i}.bmsat", data.hex()) for i, data in enumerate(seen.values()))
    yield ("boot",)
    yield from (("make", f"{i}.bmsat") for i in range(len(seen)))


def damaged(rng, data):
    data = bytearray(data)
    if rng.random() < 0.4:
        return bytes(data[:rng.randrange(len(data))])
    for _ in range(rng.randrange(1, 4)):
        data[rng.randrange(8, len(data))] = rng.randrange(256)
    return bytes(data)


def main():
    real, rng = sys.argv[1:] == ["real"], random.Random("animation_trees")
    classes_wanted()
    files.new()
    lines, wanted_lines = [], []
    for command in of_the_dump() if real else drawn(rng):
        out.clear()
        if command[0] == "file":
            files.cartridge["rom:/" + command[1]] = "whole", bytes.fromhex(command[2])
        else:
            {"boot": boot, "make": make}[command[0]](*command[1:])
        lines.append(" ".join(command))
        wanted_lines += out
    spoiled = 0 if real else 400
    lines += [f"damaged - {damaged(rng, tree_file(rng)).hex()}" for _ in range(spoiled)]
    answer = subprocess.run([os.environ["MSR_PROGRAM"]], input="\n".join(lines) + "\n", capture_output=True, text=True, errors="replace")
    if answer.returncode:
        raise SystemExit(f"our program stopped with {answer.returncode}: {answer.stderr[-500:]}")
    said = answer.stdout.splitlines()
    ours, refused = said[:len(said) - spoiled], said[len(said) - spoiled:].count("read 0")
    for i, (theirs, line) in enumerate(zip(wanted_lines, ours)):
        if theirs != line:
            raise SystemExit(f"line {i}:\n  the original: {theirs[:900]}\n  ours:         {line[:900]}")
    if len(ours) != len(wanted_lines):
        raise SystemExit(f"ours says {len(ours)} lines, not {len(wanted_lines)}")
    if not real and not spoiled // 3 < refused < spoiled:
        raise SystemExit(f"{refused} of {spoiled} damaged trees refused")

    def count(what):
        return sum(line.startswith(what + " ") for line in ours)
    print(f"{count('tree')} trees with {count('node')} nodes and {count('control')} controls as the original has them" +
          ("" if real else f"; {refused} of {spoiled} damaged ones refused"))


if __name__ == "__main__":
    main()
