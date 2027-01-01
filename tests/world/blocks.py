#!/usr/bin/env python3
"""A level's blocks that break, ours (src/game/world/blocks.h) against the original's: a made-up .bmsbk is read (0x14B6DC with 0x179F3C, 0x163F50, 0x164170), with
the walls around its groups (0x1BBE5C, 0x1EBA78); those that no sub-area has get a group (0x161094); groups are turned on and off, also from one into another
(0x188D74, 0x166038, 0x186844), and blocks change what they are (0x15D7AC). Blocks are looked for by where they are touched (0x5B4B04, 0x5B4980), someone heavy
stands on them (0x2B3654), and time goes on at any speed (0x1218EC, 0x135480, 0x144F88), so that they come back if nothing is in the way (0x1D8160): shapes on the
layers, and Samus as she hangs (0x1EB978, 0x1EB9D4, 0x5A9AD4). Each block has a polygon of the creatures' ways of its own, which it opens and closes
(0x1E51BC), and someone hears of each (0x1E51F4, 0x5414F4, 0x5415B0). After each command everything the blocks hold is compared, and what they asked for.

The original's own are the manager (0x12195C), the space (0x178E5C, 0x1B44D4, 0x1D1EC0, 0x1D2248, 0x1BD84C) and the pool of what is seen (0x156990, 0x1E96A8,
0x1D61E4, 0x1E9680). What is put in the test's place, so not covered: the scenery's groups (0x1D6224), which every third time aren't done yet; the effects and sounds
of a change (0x180FC4); the clock (0x1BD4FC); the blackboard, which has nothing or says which blocks are broken (0x1C5428; `take_blocks_back_0014C6A8` has all of it); the Scan Pulse, which nobody has (0x1A54A0); the lower screen's map, which
isn't there (the game's +0x1464); Samus's class and her action's tags (0x1EB828, 0x1ED38C), which are drawn. That a dead player stops the time is only the original's.

With "real": every .bmsbk of the player's dump with the sub-areas of its level, and each of its groups turned. Run by the test ledger (docs/testing.md), which sets
MSR_PROGRAM."""
import os
from pathlib import Path
import random
import struct
import subprocess
import sys

sys.path.insert(0, str(Path(__file__).resolve().parent))
sys.path.insert(1, str(Path(__file__).resolve().parents[1] / "collision"))
import space  # noqa: E402
import sub_areas as guest  # noqa: E402
from sub_areas import GAME, MANAGER, MEMORY, SCENARIO, UC_HOOK_CODE, allocate, arg, arm, call, hash_of, name, new_name, put, rows, texts, uc, word, words  # noqa: E402

BLOCKS, MODELS, ID = GAME + 0x13D0, MEMORY + 0x2700, MEMORY + 0x2900
POOL_AT, SCREEN, SPEED, HANG, CLIMBING, SAMUS_MOVES = 0x76F358, 0x76F360, 0x70EBF8, 0x708494, 0x708010, 0x791CE4
POOL_ITEMS, POOL_SIZE = 0x9C44, 0x155D2C
NONE, NO_MODEL, NOT_IN_POOL = 0xFFFFFFFF, 6, 4
KINDS = [b"undefined", b"power_beam", b"bomb", b"missile", b"super_missile", b"power_bomb", b"screw_attack", b"weight", b"baby", b"stone"]
KINDS_GUARDS = struct.unpack("<I", uc.mem_read(0x17A270, 4))[0]
lines, seen, there, tags = [], {}, {}, set()
asked, now = 0, 0.0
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


def changed():
    group = word(arg(0) + 0x34)
    lines.append(f"changed {word(group + 8)} {(arg(0) - word(group + 0x3C)) // 0x50} {arg(1)} {arg(2)}" + (f" {arg(3)}" if arg(2) else ""))
    return 0


def seconds():
    uc.reg_write(arm.UC_ARM_REG_S0, bits(now))
    return 0


# The heap (0x1BEDB4; 0x19E928 is hooked by colliders.py) and what it gets back (0x2FE4A0, 0x30614C); the actors that no sub-area has (0x15E808);
# the camera's shape (0x179BBC).
HOOKED = {0x1BEDB4: lambda: allocate(arg(0)), 0x2FE4A0: lambda: 0, 0x30614C: lambda: 0, 0x15E808: lambda: 0, 0x179BBC: lambda: 0,
          0x1D6224: scenery, 0x180FC4: changed, 0x1BD4FC: seconds, 0x1A54A0: lambda: 0,
          0x1EB828: lambda: int(word(arg(0) + 0x80) == arg(1)), 0x1ED38C: lambda: int(arg(1) in tags)}
HEARS = 0x6B7A44                                                # an AI's own function for it, which here only says so


def hears():
    lines.append(f"told of {arg(1)}")
    return 0


HOOKED[HEARS] = hears
guest.CALLED.update(HOOKED)
seek_in_file = guest.CALLED[0x1D1240]
guest.CALLED[0x1C5428] = lambda: there.get("section", 0)
guest.CALLED[0x1D1240] = lambda: 0 if of_section() else seek_in_file()


def of_section():
    return there.get("section") and arg(0) == there["section"] + 0x34


def read(_uc, _address, _size, _data):
    """0x1D1230 for the section's number; a file is read by the original's own."""
    if of_section():
        put(arg(1), there["bits"])
        uc.reg_write(arm.UC_ARM_REG_PC, uc.reg_read(arm.UC_ARM_REG_LR))


uc.hook_add(UC_HOOK_CODE, read, begin=0x1D1230, end=0x1D1230)
for hooked in HOOKED:
    uc.hook_add(UC_HOOK_CODE, guest.at_call, begin=hooked, end=hooked)


def groups():
    at, found = word(BLOCKS + 0x84), []
    while at:
        found.append(word(at + 4))
        at = word(at + 8)
    return found


def number(item):
    return (item - there["pool"] - POOL_ITEMS) // 0x84


def show():
    pool, layer = there["pool"], there["layer"]
    taken, used = word(pool + 0x155D1C), word(pool + 0x155D24)
    lines.append(f"pool {word(layer + 0x10C)} taken" + "".join(f" {number(each)}" for each in words(pool + 4, taken + 3)) + " used"
                 + "".join(f" {number(each)}" for each in words(pool + 0x14C084, used)))
    for group in groups():
        collider, walls = words(group + 0xA0, 2)
        lines.append(f"group {word(group + 8)} on {byte(group + 0xC)} there {int(word(collider + 0x2C) != 0)} at{hexed(group + 0x10, 3)} size {word(group + 0x1C)} {word(group + 0x20)}"
                     f" collider {word(collider + 0x88) & 0xFFFF:04x} {byte(collider + 0x8A)} {byte(collider + 0x8C)} {byte(collider + 0x8D)}"
                     f" old {byte(collider + 0x8E)} {byte(walls + 0x6C)}")
        count = word(group + 0x38)
        every = words(word(group + 0x3C), 20 * count) if count else ()
        for i in range(0, len(every), 20):
            one = every[i:i + 20]
            text = (f"block {(one[1] & 0x3FF) >> 5} {one[2]} {one[3]} state {one[14] & 0xFF}" + "".join(f" {x:08x}" for x in one[4:9])
                    + f" cover {one[9]:08x} {one[10]:08x} at {one[11]:08x} {one[12]:08x} {one[14] >> 8 & 0xFF} gives {one[15]:08x} {one[16]:08x}"
                    + f" open {byte(one[18] + 0x38)}")
            if (item := one[17]) != NONE:
                text += f" seen {number(item)} {word(item + 0x7C)} {word(item + 0x80)}{hexed(item + 4, 16)}{hexed(item + 0x48, 12)} {byte(item + 0x78)}"
            lines.append(text)
        for at in rows(walls + 0x44, 0x30):
            lines.append(f"wall {word(at + 0x18):08x} {byte(at + 0x1C)} {byte(at + 0x1D)}" + "".join(" {:08x},{:08x},{}".format(*words(each, 3)) for each in rows(at, 0xC)))


def room(size):
    at = allocate(size)
    uc.mem_write(at, bytes(size))
    return at


def pool_and_models():
    """The pool, a layer for it, and a model for each kind but one: a mesh with eight corners. That of another kind isn't one for the pool."""
    pool = there["pool"] = room(POOL_SIZE)
    call(0x156990, pool)
    call(0x156930, pool)
    put(POOL_AT, pool)
    screen, scene, passes, its_pass, layer = (room(size) for size in (0x240, 0x4C, 4, 0x8C, 0x144))
    put(SCREEN, screen)
    put(screen + 0x214, scene)
    put(scene, passes, 1)
    put(passes, its_pass)
    put(its_pass + 0x18, layer)
    put(layer + 0x108, 0, 0, 0, 10, 0x0F01, guest.ALLOCATOR)
    there["layer"] = layer
    for kind in range(9):
        if kind == NO_MODEL:
            put(MODELS + 4 * kind, 0)
            continue
        held, item, model, nodes, mesh = room(0x1B4), room(0x2C8), room(0x53C), room(0x14), room(0x100)
        put(MODELS + 4 * kind, held)
        put(held + 0xE8, item)
        put(held + 0xF0, item)
        uc.mem_write(item + 0x2C1, bytes([kind != NOT_IN_POOL]))
        put(item + 0x44, model)
        put(model + 0x28, 1, nodes)
        put(nodes, mesh)
        for i in range(8):
            put(mesh + 0x94 + 12 * i, *map(bits, (float(50 + kind) if i & 1 else -50.0, 40.0 if i & 2 else -50.0, 30.0 if i & 4 else -float(kind))))


def names():
    """What the original's blocks have from its start, and that time goes on as it does."""
    for at in (0x708230, 0x7049F8):
        new_name(at, b"")
    for at, text in ((0x756F58, b"PB_AND_SM_0"), (0x756F68, b"VIGNETTE_0")):
        new_name(at, text)
    new_name(0x705A98, b"bg_SubArea__NO_SUBAREA_RUNTIME")
    put(0x756F18, NONE)
    put(0x76AA20, NONE)
    put(SPEED, bits(1.0))
    uc.mem_write(KINDS_GUARDS, bytes(0x24))


def begin(areas, bodies=space.file_of([], [])):
    """The sub-areas, a space with the bodies' shapes that may stand in the way, and a manager without blocks."""
    global asked
    world = space.Original(bodies, space.file_of([], []))   # which begins anew
    lines.clear(), tags.clear()
    asked = 0
    there.update(bodies=world.colliders, space=world.space(0))
    names()
    put(SCENARIO + 0x4D8, world.space(0), world.space(1))
    if areas:
        guest.original(areas, b"s0_Test", lambda area: None)
    uc.mem_write(BLOCKS, bytes(0x1E4))
    call(0x12195C, BLOCKS)
    put(GAME + 0x145C, MODELS)
    pool_and_models()
    put(GAME + 0x1464, 0)
    handle, samus, moves, life, model, table, states, hangs = (room(size) for size in (0x10, 0x1C8, 0x800, 0x60, 0x40, 0x200, 0x10, 0x40))
    there.update(handle=handle, samus=samus, moves=moves, life=life, hangs=hangs)
    put(GAME + 0xFC, 0)
    put(handle + 8, samus)
    put(samus + 0x12C, life)
    put(samus + 0x15C, model)
    put(moves, table)
    put(moves + 8, samus)
    put(table + 0x164, 0x5A9AD4)
    put(moves + 0x760, states, hangs)
    put(hangs + 8, 3)


def samus(what, x, y):
    """what, bits: there, she moves as Samus, hangs, climbs, is dead, the state has her place."""
    put(GAME + 0xFC, there["handle"] if what & 1 else 0)
    put(there["samus"] + 0x148, there["moves"] if what & 2 else 0)
    put(there["moves"] + 0x80, SAMUS_MOVES)
    tags.clear()
    tags.update(tag for bit, tag in ((4, HANG), (8, CLIMBING)) if what & bit)
    uc.mem_write(there["life"] + 0x51, bytes([2 if what & 16 else 0]))
    put(there["moves"] + 0x75C, 2 if what & 32 else 1)
    for at in ([there["hangs"] + 0x1C + 4 * i for i in range(3)], [there["samus"] + 0x70 + 0x10 * i for i in range(3)]):
        own = at[0] == there["samus"] + 0x70
        for each, value in zip(at, (x, y, 0.0) if own != bool(what & 32) else (1e6, 1e6, 0.0)):
            put(each, bits(value))


def names_of_areas():
    """The groups of blocks that the sub-areas have."""
    found = [area + 0x20 for area in rows(MANAGER + 0x158, 0x40)] + [setup + 0x28 for area in rows(MANAGER + 0x158, 0x40) for setup in rows(area + 4, 0x80)]
    return sorted({texts[word(at)] for at in found} - {b""})


def original(data, commands):
    global now
    lines.clear()
    guest.load(data)
    call(0x14B6DC, SCENARIO, ID, BLOCKS)
    mesh, number = room(0x94), 0
    for join, at in (0x5415B0, 0x40), (0x5414F4, 0x80):      # who hears that one closes, and that one opens
        put(mesh + at + 0xC, guest.ALLOCATOR)
        put(hears := room(8), 1, HEARS)
        call(join, mesh, hears)
        call(join, mesh, hears)
    for group in groups():
        for block in range(word(group + 0x3C), word(group + 0x3C) + 0x50 * word(group + 0x38), 0x50):
            number += 1
            put(polygon := room(0x3C), number)
            put(polygon + 0x34, mesh)
            put(block + 0x48, polygon, 0x1E51BC)
    show()
    for command in commands:
        what, *rest = command
        lines.append(" ".join(map(str, command)))
        if what == "covers":
            put(ID, name(b"board"))
            if rest:                                     # the level's section has that number, by whose bits blocks are broken
                there.update(section=room(0x60), bits=rest[0])
                put(there["section"] + 4, room(12), 1)
                put(word(there["section"] + 4), hash_of(b"PB_AND_SM_0"), 0, ord("u"))
            call(0x14C6A8, BLOCKS, 0, ID)
            there["section"] = 0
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
        elif what == "back":
            call(0x391EBC, BLOCKS, rest[0], 1)
        elif what == "grown":
            group, block, left = rest
            put(word(groups()[group] + 0x3C) + 0x50 * block + 0x20, bits(left))
        elif what == "time":
            now = rest[0]
        elif what == "speed":
            put(SPEED, bits(rest[0]))
        elif what == "step":
            uc.reg_write(arm.UC_ARM_REG_S0, bits(rest[0]))
            call(0x1218EC, BLOCKS)
        elif what == "stand":
            call(0x2B3654, word(groups()[rest[0]] + 0x3C) + 0x50 * rest[1])
        elif what == "touch":
            group, *numbers = rest
            put(ID, *map(bits, (*numbers[:2], 0.0, *numbers[2:])))
            call(0x5B4B04, groups()[group], ID, ID + 12 if len(numbers) > 2 else 0)
            lines.append(f"touched {(arg(0) - word(groups()[group] + 0x3C)) // 0x50 if arg(0) else -1}")
        elif what == "body":
            which, inside, x, y = rest
            body = there["bodies"][which]
            put(body + 0x40, bits(x))
            put(body + 0x50, bits(y))
            uc.mem_write(body + 0x8E, b"\1")
            if inside != (word(body + 0x2C) != 0):
                call(0x1B44D4 if inside else 0x1D1EC0, there["space"], body)
        elif what == "sort":
            call(0x1D2248, there["space"])
        elif what == "samus":
            samus(*rest)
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


def some_bodies():
    """Circles and boxes, most of them on the layer that holds blocks off."""
    out, layers = [], (b"BREAKABLE_TILE_BLOCKER", b"GENERIC|BREAKABLE_TILE_BLOCKER", b"BREAKABLE_TILE_BLOCKER", b"GENERIC")
    for i in range(8):
        kind = b"CIRCLE\0" + struct.pack("<4f", 0, 0, 0, 30) if i % 2 else b"AABOX2D\0" + struct.pack("<5f", 0, 0, 0, 80, 40)
        out.append(b"body_%d\0\0\0" % i + layers[i // 2] + b"\0\1" + kind)
    return b"MSCD" + bytes(4) + struct.pack("<I", 1) + b"layer\0" + struct.pack("<I", len(out)) + b"".join(out)


def a_life(rng, commands, places, full, sizes):
    """Blocks that are touched, stood on and broken, and come back when nothing is in the way."""
    near = lambda: tuple(100.0 * (v // 100) + rng.choice((50, 0, 100, -10, 110, -60, 160, 200, -100, rng.uniform(-150, 250))) for v in rng.choice(places)[:2])  # noqa: E731
    for _ in range(45):
        what, group = rng.random(), rng.choice(full)
        block = rng.randrange(sizes[group])
        if what < 0.4:
            commands.append(("step", rng.choice((1 / 30, 1 / 60, 0.5, 1.0, 2.0, 40.0))))
        elif what < 0.6:
            commands.append(("state", group, block, rng.choice((1, 2, 2, 2)), 0))
        elif what < 0.68:
            commands.append(("stand", group, block))
        elif what < 0.75:
            commands.append(("speed", rng.choice((1.0, 0.1, 0.25))))
        elif what < 0.83:
            commands.append(("touch", group, *near(), *rng.choice(((), (rng.choice((1.0, -1.0, 0.0)), rng.choice((1.0, -1.0, -0.0)))))))
        elif what < 0.93:
            commands.append(("body", rng.randrange(8), int(rng.random() < 0.6), *near()))
            if rng.random() < 0.7:
                commands.append(("sort",))
        elif what < 0.97:
            commands.append(("samus", rng.choice((1, 3, 7, 7, 7, 15, 15, 39, 39, 47, 5, 0, 23)), *near()))
        else:                                        # a boss's script asks for a whole group, and may name one that isn't there
            commands.append(("back", rng.choice((group + 1, group + 1, 0, 99))))


def beside_samus():
    """A weight's block and a missile's come back, or don't, with Samus hanging at each place around them where the answer changes."""
    commands = [("time", 5.0), ("covers",), ("TURN", "bg_more", 1)]
    edges = lambda *each: [at + by for at in each for by in (0, -0.01, 0.01)]  # noqa: E731
    for group, x in enumerate((0.0, 1000.0)):
        for is_ in (7, 15):
            for right, up in [(60, down) for down in edges(50, -50, -150)] + [(aside, 0) for aside in edges(50, 160, -60, 0)] + [(-20, -100), (20, 30)]:
                commands += [("state", group, 0, 2, 0), ("samus", is_, x + right, float(up)), ("step", 2.0), ("samus", 1, x, 0.0), ("step", 0.5)]
    return written([(1, 1, [(kind, [((x, 0.0, 0.0), 0, 1.0, b"", b"")])]) for kind, x in ((b"weight", 0.0), (b"missile", 1000.0))], [(b"bg_more", [0, 1])]), commands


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
    commands, time = [("time", 5.0), ("covers", *rng.choice(((), (rng.getrandbits(32),)))), ("loose",)], 5.0
    texts_of = [each.decode() for each in names] + ["bg_none", "bg_SubArea__NO_SUBAREA_RUNTIME"]
    full = [i for i, size in enumerate(sizes) if size]
    for _ in range(26):
        what = rng.random()
        if what < 0.45:
            staying = (rng.choice(texts_of),) if rng.random() < 0.4 else ()
            commands.append((rng.choice(("TURN", "TURN", "TURN", "turn")), rng.choice(texts_of), int(rng.random() < 0.6), *staying))
        elif what < 0.6:
            time += rng.choice((0.5, 1.0, 3.0, 40.0))
            commands.append(("time", time))
        elif full:
            group = rng.choice(full)
            block = rng.randrange(sizes[group])
            if rng.random() < 0.2:
                commands.append(("grown", group, block, rng.choice((0.0, 0.0625, 0.125, 0.3125, 0.5, 0.75))))
            commands.append(("state", group, block, rng.choice((0, 1, 2, 2)), rng.randrange(2)))
    if full:
        commands.append(("samus", 1, 1e6, 1e6))
        a_life(rng, commands, [at for _, _, sets in some for _, blocks in sets for at, *_ in blocks], full, sizes)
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

    bodies = some_bodies()

    def ask(areas, data, commands):
        sent = "".join(" ".join(map(str, command)) + "\n" for command in commands).encode()
        for part in (areas, bodies, data, sent):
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
            before = next((line for line, _ in reversed(pairs[:at]) if line.split(" ")[0] in ("turn", "TURN", "state", "loose", "covers", "time", "grown", "step", "stand", "touch", "body", "samus", "speed", "sort")), "the reading")
            raise SystemExit(f"{what}, line {at}, after {before}:\n  the original: {pairs[at][0]:.700}\n  ours:         {pairs[at][1]:.700}")
        for line in wanted.split("\n"):
            kind = line.split(" ")[0]
            seen[kind] = seen.get(kind, 0) + 1
        return wanted

    if sys.argv[1:] == ["real"]:
        files = blocks = most = 0
        for data, areas in of_the_dump():
            begin(areas, bodies)
            count, names = groups_in(data)
            commands = [("time", 5.0), ("covers",), ("loose",)] + [("TURN", each.decode(), on) for on in (1, 0) for each in dict.fromkeys(names)]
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
        begin(areas, bodies)
        data, commands = a_run(rng)
        compare(f"made-up file {i}", areas, data, commands)
    begin(b"", bodies)
    compare("the blocks beside her", b"", *beside_samus())
    whole = written([a_group(rng, [b"sg_all"]) for _ in range(3)], [(b"bg_more", [0, 1])])
    for end in (0, 4, 8, 11, *range(12, len(whole), 31), len(whole) - 1):
        if (answer := ask(b"", whole[:end], [])) != "damaged\n":
            raise SystemExit(f"a file cut off at {end} gives {answer:.300}")
    if any(seen.get(kind, 0) < 50 for kind in ("changed", "scenery", "wall", "step", "touched")):
        raise SystemExit(f"too little happened: {seen}")
    print("40 made-up files as the original does, those cut off refused: " + ", ".join(f"{count} {kind}" for kind, count in sorted(seen.items()) if kind))


if __name__ == "__main__":
    main()
