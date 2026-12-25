#!/usr/bin/env python3
"""A level's blocks that break, ours (src/game/world/blocks.h) against the original's: a made-up .bmsbk is read (0x14B6DC with 0x179F3C, 0x163F50, 0x164170), with
the walls around its groups (0x1BBE5C, 0x1EBA78); those that no sub-area has get a group (0x161094); groups are turned on and off, also from one into another
(0x188D74, 0x166038, 0x186844), and blocks change what they are (0x15D7AC). After each command everything the blocks hold is compared, and what they asked for.

The manager is made by its own constructor (0x12195C). What is put in the test's place, so not covered: the scenery's groups (0x1D6224), which every third time aren't
done yet; the pool of what is seen (0x1E96A8, 0x1D61E4), though moving a thing in it is compared (0x1E9680, 0x209D38); the space (0x1B44D4, 0x1D1EC0); the effects
and sounds of a change (0x180FC4); whether something is in a block's way (0x1D8160), which is drawn; the clock (0x1BD4FC); the blackboard, which has nothing
(0x1C5428); the Scan Pulse, which nobody has (0x1A54A0); and the lower screen's map, which isn't there (the game's +0x1464).

With "real": every .bmsbk of the player's dump with the sub-areas of its level, and each of its groups turned. Run by the test ledger (docs/testing.md), which sets
MSR_PROGRAM."""
import os
from pathlib import Path
import random
import struct
import subprocess
import sys

sys.path.insert(0, str(Path(__file__).resolve().parent))
import sub_areas as guest  # noqa: E402
from sub_areas import GAME, MANAGER, MEMORY, SCENARIO, UC_HOOK_CODE, allocate, arg, arm, call, hash_of, name, new_name, put, rows, texts, uc, word, words  # noqa: E402

BLOCKS, MODELS, SPACE, ID = GAME + 0x13D0, MEMORY + 0x2700, MEMORY + 0x2800, MEMORY + 0x2900
NONE, NO_MODEL = 0xFFFFFFFF, 6
KINDS = [b"undefined", b"power_beam", b"bomb", b"missile", b"super_missile", b"power_bomb", b"screw_attack", b"weight", b"baby", b"stone"]
KINDS_GUARDS = struct.unpack("<I", uc.mem_read(0x17A270, 4))[0]
lines, items, standing, seen = [], [], set(), {}
asked, now, may = 0, 0.0, 1
bits = lambda x: struct.unpack("<I", struct.pack("<f", x))[0]  # noqa: E731
hexed = lambda at, count: "".join(f" {one:08x}" for one in words(at, count))  # noqa: E731
byte = lambda at: uc.mem_read(at, 1)[0]  # noqa: E731
on_stack = lambda i: word(uc.reg_read(arm.UC_ARM_REG_SP) + 4 * i)  # noqa: E731


def scenery():
    global asked
    at_once = on_stack(0) & 0xFF
    lines.append(f"scenery {arg(2):08x} {arg(1)} {at_once}")
    if at_once:
        return 1
    asked += 1
    return 2 if (asked - 1) % 3 == 1 else 1


def shown():
    kind = (arg(1) - MODELS - 0x40) // 4
    lines.append(f"show {kind}{hexed(arg(2), 16)}")
    item = allocate(0x84)
    uc.mem_write(item, bytes(0x84))
    for at in (4, 0x18, 0x20):
        put(item + 0x44 + at, bits(60.0 + kind))
    put(on_stack(0), item)
    items.append(item)
    return 1


def hidden():
    lines.append(f"hide {items.index(arg(1))}")
    return 1


def changed():
    group = word(arg(0) + 0x34)
    lines.append(f"changed {word(group + 8)} {(arg(0) - word(group + 0x3C)) // 0x50} {arg(1)} {arg(2)}" + (f" {arg(3)}" if arg(2) else ""))
    return 0


def seconds():
    uc.reg_write(arm.UC_ARM_REG_S0, bits(now))
    return 0


# The heap (0x19E928, 0x1BEDB4) and what it gets back (0x2FE4A0, 0x30614C); the colliders' own store (0x192D38); the actors that no sub-area has (0x15E808).
HOOKED = {0x19E928: lambda: allocate(arg(0)), 0x1BEDB4: lambda: allocate(arg(0)), 0x2FE4A0: lambda: 0, 0x30614C: lambda: 0, 0x192D38: lambda: 1, 0x15E808: lambda: 0,
          0x1D6224: scenery, 0x1E96A8: shown, 0x1D61E4: hidden, 0x180FC4: changed, 0x1D8160: lambda: may, 0x1BD4FC: seconds, 0x1A54A0: lambda: 0,
          0x1B44D4: lambda: standing.add(arg(1)) or 0, 0x1D1EC0: lambda: standing.discard(arg(1)) or 0}
guest.CALLED.update(HOOKED)
guest.CALLED[0x1C5428] = lambda: 0
for hooked in HOOKED:
    uc.hook_add(UC_HOOK_CODE, guest.at_call, begin=hooked, end=hooked)


def groups():
    at, found = word(BLOCKS + 0x84), []
    while at:
        found.append(word(at + 4))
        at = word(at + 8)
    return found


def show():
    for group in groups():
        collider, walls = words(group + 0xA0, 2)
        lines.append(f"group {word(group + 8)} on {byte(group + 0xC)} there {int(collider in standing)} at{hexed(group + 0x10, 3)} size {word(group + 0x1C)} {word(group + 0x20)}"
                     f" collider {word(collider + 0x88) & 0xFFFF:04x} {byte(collider + 0x8A)} {byte(collider + 0x8C)} {byte(collider + 0x8D)}"
                     f" old {byte(collider + 0x8E)} {byte(walls + 0x6C)}")
        count = word(group + 0x38)
        every = words(word(group + 0x3C), 20 * count) if count else ()
        for i in range(0, len(every), 20):
            one = every[i:i + 20]
            text = (f"block {(one[1] & 0x3FF) >> 5} {one[2]} {one[3]} state {one[14] & 0xFF}" + "".join(f" {x:08x}" for x in one[4:9])
                    + f" cover {one[9]:08x} {one[10]:08x} at {one[11]:08x} {one[12]:08x} {one[14] >> 8 & 0xFF}")
            if (item := one[17]) != NONE:
                text += f" seen{hexed(item + 4, 16)}{hexed(item + 0x48, 12)} {byte(item + 0x78)}"
            lines.append(text)
        for at in rows(walls + 0x44, 0x30):
            lines.append(f"wall {word(at + 0x18):08x} {byte(at + 0x1C)} {byte(at + 0x1D)}" + "".join(" {:08x},{:08x},{}".format(*words(each, 3)) for each in rows(at, 0xC)))


def begin(areas):
    """The sub-areas, and a manager without blocks."""
    global asked, may
    guest.begin()
    items.clear(), standing.clear(), lines.clear()
    asked, may = 0, 1
    for at in (0x708230, 0x7049F8):
        new_name(at, b"")
    new_name(0x705A98, b"bg_SubArea__NO_SUBAREA_RUNTIME")
    put(0x756F18, NONE)
    put(0x76AA20, NONE)
    put(0x76F2C0, 0)
    uc.mem_write(KINDS_GUARDS, bytes(0x24))
    if areas:
        guest.original(areas, b"s0_Test", lambda area: None)
    uc.mem_write(BLOCKS, bytes(0x1E4))
    call(0x12195C, BLOCKS)
    put(SCENARIO + 0x4D8, SPACE)
    put(GAME + 0x145C, MODELS)
    put(MODELS, *(0 if kind == NO_MODEL else MODELS + 0x40 + 4 * kind for kind in range(9)))
    put(GAME + 0x1464, 0)


def names_of_areas():
    """The groups of blocks that the sub-areas have."""
    found = [area + 0x20 for area in rows(MANAGER + 0x158, 0x40)] + [setup + 0x28 for area in rows(MANAGER + 0x158, 0x40) for setup in rows(area + 4, 0x80)]
    return sorted({texts[word(at)] for at in found} - {b""})


def original(data, commands):
    global now, may
    lines.clear()
    guest.load(data)
    call(0x14B6DC, SCENARIO, ID, BLOCKS)
    show()
    for command in commands:
        what, *rest = command
        lines.append(" ".join(map(str, command)))
        if what == "covers":
            put(ID, name(b"board"))
            call(0x14C6A8, BLOCKS, 0, ID)
        elif what == "loose":
            call(0x161094, MANAGER)
        elif what in ("turn", "TURN"):
            group, on, *staying = rest
            put(ID, name(group.encode() if group != "-" else b""))
            if staying:
                put(ID + 4, name(staying[0].encode()))
            while True:
                call(0x166038, BLOCKS, ID + 4, ID, on) if staying else call(0x188D74, BLOCKS, ID, on)
                lines.append(f"turned {arg(0)}")
                if arg(0) or what == "turn":
                    break
        elif what == "state":
            group, block, state, quiet = rest
            call(0x15D7AC, word(groups()[group] + 0x3C) + 0x50 * block, state, quiet)
        elif what == "grown":
            group, block, left = rest
            put(word(groups()[group] + 0x3C) + 0x50 * block + 0x20, bits(left))
        elif what == "time":
            now, may = rest
        show()
    return "".join(line + "\n" for line in lines)


# --- the files ---
def written(some, named):
    data = b"MSBK" + struct.pack("<2I", 0x10003, len(some))
    for room, together, sets in some:
        data += struct.pack("<2iB", room, len(sets), together)
        for kind, blocks in sets:
            data += kind + b"\0" + struct.pack("<i", len(blocks))
            data += b"".join(struct.pack("<3f2if", *at, flag, 7, after) + cover + b"\0" + shared + b"\0" for at, flag, after, cover, shared in blocks)
    data += struct.pack("<i", len(named))
    return data + b"".join(each + b"\0" + struct.pack(f"<i{len(which)}I", len(which), *which) for each, which in named)


def a_group(rng, shared):
    """Up to 10 by 10 cells, more or less full. The original has room for no more, and for 33 shared covers."""
    wide, high, full = rng.choice((1, 2, 3, 5, 10)), rng.choice((1, 2, 3, 5, 10)), rng.choice((0.3, 0.6, 0.85, 1.0))
    column, row, z = rng.randrange(-60, 60), rng.randrange(-60, 60), rng.choice((0.0, 0.0, -50.0, 12.5))
    blocks = []
    for x in range(wide):
        for y in range(high):
            if rng.random() < full:
                at = (100.0 * (column + x) + rng.choice((0, 0, rng.uniform(-49, 49))), 100.0 * (row + y) + rng.choice((0, 0, rng.uniform(-49, 49))), z)
                cover, its_shared = (rng.choice((b"", f"sg_{rng.randrange(5)}".encode())), rng.choice((b"", b"", rng.choice(shared))))
                blocks.append((at, rng.randrange(3), rng.choice((0.0, 1.0, 4.0, 30.0)), cover, its_shared))
    if rng.random() < 0.6:
        rng.shuffle(blocks)
    together, sets, room = int(rng.random() < 0.7), [], len(blocks) + rng.randrange(3)
    while blocks:
        count = rng.randrange(1, len(blocks) + 1)
        sets.append((rng.choice(KINDS), blocks[:count]))
        blocks = blocks[count:]
    return room, together, sets


def made(room, together, sets):
    """How many blocks each group of it has."""
    each = [len(blocks) for _, blocks in sets]
    return [sum(each)] if together or not each else [1] * sum(each)


def a_run(rng):
    some = [a_group(rng, [f"sg_all{i}".encode() for i in range(33 if rng.random() < 0.15 else 2)]) for _ in range(rng.randrange(1, 7))]
    left = 32                        # of those that saves remember: with more the original writes over what comes after its list
    for _, _, sets in some:
        for i, (kind, blocks) in enumerate(sets):
            if kind in (b"super_missile", b"power_bomb"):
                left -= len(blocks)
                if left < 0:
                    sets[i] = (b"missile", blocks)
    sizes = [size for one in some for size in made(*one)]
    names = rng.sample(names_of_areas(), min(3, len(names_of_areas()))) + [b"bg_more"] * rng.choice((1, 1, 2))
    named = []
    for each in names:
        which = sorted(rng.sample(range(len(sizes)), rng.randrange(len(sizes) + 1)))
        if rng.random() < 0.2:
            rng.shuffle(which)
        if rng.random() < 0.2:
            which.append(rng.choice((len(sizes), NONE)))
        named.append((each, which))
    commands, time = [("time", 5.0, 1), ("covers",), ("loose",)], 5.0
    texts_of = [each.decode() for each in names] + ["bg_none", "bg_SubArea__NO_SUBAREA_RUNTIME"]
    full = [i for i, size in enumerate(sizes) if size]
    for _ in range(26):
        what = rng.random()
        if what < 0.45:
            staying = (rng.choice(texts_of),) if rng.random() < 0.4 else ()
            commands.append((rng.choice(("TURN", "TURN", "TURN", "turn")), rng.choice(texts_of), int(rng.random() < 0.6), *staying))
        elif what < 0.6:
            time += rng.choice((0.5, 1.0, 3.0, 40.0))
            commands.append(("time", time, int(rng.random() < 0.8)))
        elif full:
            group = rng.choice(full)
            block = rng.randrange(sizes[group])
            if rng.random() < 0.2:
                commands.append(("grown", group, block, rng.choice((0.0, 0.0625, 0.125, 0.3125, 0.5, 0.75))))
            commands.append(("state", group, block, rng.choice((0, 1, 2, 2)), rng.randrange(2)))
    return written(some, named), commands


def of_the_dump():
    import packs
    rom = packs.RomFs(os.environ["MSR_DUMP"])
    for path in sorted(rom.files):
        if path.endswith(".pkg"):
            pack = rom.read(path)
            found = {pack[start:start + 4]: pack[start:end] for _, start, end in packs.read_pack(pack) if pack[start:start + 4] in (b"MSBK", b"MSSA")}
            if b"MSBK" in found:
                yield found[b"MSBK"], found.get(b"MSSA", b"")


def groups_in(data):
    """How many blocks the player's file has, and the names of its groups."""
    at = 8

    def one(form):
        nonlocal at
        values = []
        for letter in form:
            if letter == "s":
                end = data.index(b"\0", at)
                values.append(data[at:end])
                at = end + 1
            else:
                values.append(struct.unpack_from("<" + letter, data, at)[0])
                at += struct.calcsize(letter)
        return values
    blocks, names = 0, []
    for _ in range(one("i")[0]):
        _, sets, _ = one("iib")
        for _ in range(sets):
            _, count = one("si")
            blocks += count
            for _ in range(count):
                one("fffiifss")
    for _ in range(one("i")[0]):
        each, count = one("si")
        names.append(each)
        at += 4 * count
    if at != len(data):
        raise SystemExit("a file of the dump goes on after its groups")
    return blocks, names


def main():
    ours = subprocess.Popen([os.environ["MSR_PROGRAM"]], stdin=subprocess.PIPE, stdout=subprocess.PIPE)

    def ask(areas, data, commands):
        sent = "".join(" ".join(map(str, command)) + "\n" for command in commands).encode()
        for part in (areas, data, sent):
            ours.stdin.write(struct.pack("<I", len(part)) + part)
        ours.stdin.flush()
        length = ours.stdout.read(4)
        if len(length) != 4:
            raise SystemExit(f"our program stopped with {ours.wait()}")
        return ours.stdout.read(struct.unpack("<I", length)[0]).decode()

    def compare(what, areas, data, commands):
        wanted = original(data, commands)
        got = ask(areas, data, commands)
        if got != wanted:
            pairs = list(zip(wanted.split("\n"), got.split("\n")))
            at = next((n for n, (theirs, its) in enumerate(pairs) if theirs != its), len(pairs) - 1)
            if what.startswith("file"):   # what the player's files say is not printed
                raise SystemExit(f"{what}: line {at} differs")
            before = next((line for line, _ in reversed(pairs[:at]) if line.split(" ")[0] in ("turn", "TURN", "state", "loose", "covers", "time", "grown")), "the reading")
            raise SystemExit(f"{what}, line {at}, after {before}:\n  the original: {pairs[at][0]:.700}\n  ours:         {pairs[at][1]:.700}")
        for line in wanted.split("\n"):
            kind = line.split(" ")[0]
            seen[kind] = seen.get(kind, 0) + 1
        return wanted

    if sys.argv[1:] == ["real"]:
        files = blocks = most = 0
        for data, areas in of_the_dump():
            begin(areas)
            count, names = groups_in(data)
            commands = [("time", 5.0, 1), ("covers",), ("loose",)] + [("TURN", each.decode(), on) for on in (1, 0) for each in dict.fromkeys(names)]
            wanted = compare(f"file {files}", areas, data, commands).split("\n")
            files, blocks = files + 1, blocks + count
            most = max(most, *(int(line.split(" ")[11]) * int(line.split(" ")[12]) for line in wanted if line.startswith("group")))
        if not files:
            raise SystemExit("no such file in the dump")
        print(f"{files} files with {blocks} blocks read and turned as the original does; the largest group has {most} cells")
        return
    rng = random.Random("blocks")
    for i in range(40):
        areas = guest.made_up(rng)[0]
        begin(areas)
        data, commands = a_run(rng)
        compare(f"made-up file {i}", areas, data, commands)
    whole = written([a_group(rng, [b"sg_all"]) for _ in range(3)], [(b"bg_more", [0, 1])])
    for end in (0, 4, 8, 11, *range(12, len(whole), 31), len(whole) - 1):
        if (answer := ask(b"", whole[:end], [])) != "damaged\n":
            raise SystemExit(f"a file cut off at {end} gives {answer:.300}")
    if any(seen.get(kind, 0) < 50 for kind in ("show", "hide", "changed", "scenery", "wall")):
        raise SystemExit(f"too little happened: {seen}")
    print("40 made-up files as the original does, those cut off refused: " + ", ".join(f"{count} {kind}" for kind, count in sorted(seen.items()) if kind))


if __name__ == "__main__":
    main()
