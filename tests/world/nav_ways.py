#!/usr/bin/env python3
"""The polygons that a level's creatures can go through, ours (src/game/world/nav_mesh.h) against the original's: a .bmsnav is read (0x16EE2C with 0x191CBC, 0x1B3330),
blocks that break open and close the polygons that they fill (0x191BEC, 0x191BBC, 0x1E51BC), and points are looked up in them (0x1BD584 with 0x1D93DC). All that ours
keeps is compared, bit by bit. And whole ways through them (src/game/world/nav_search.h) from one drawn place to another, for creatures of drawn widths (0x2DC8B4, 0x6BF6F0 with 0x6B8408, 0x6BF550,
0x5388C0, 0x5DB598, 0x5DB674, 0x6BEFB0): each place that they turn at. And the path along the ground from where a creature stands (src/game/world/ground_path.h; 0x5A0AD4 with
0x5AB010, 0x5AB07C, 0x5AAA88, 0x5DB818, 0x5DB92C, 0x5CE318, 0x38D4C4, 0x38D180; 0x5AFD78): its points, lengths and polygons, and why it ends; for the dump's files from each spawn
point whose creature is put on the ground.

Without an argument: made-up files, and damaged ones, which only ours is given. With "real": every such file of the player's dump. Stood in for: the file (as in
sub_areas.py), and the manager of the blocks with its groups, which is laid out here as 0x1BCF98 and 0x1D8540 look for them: the original's own reads them in the test
blocks; and for a path the creature: where it stands, its place (0x1D9E7C), its collider (0x1EB9FC) and its spawn point's route (its AI's vtable +0x110, +0x114). That a way
hears when a polygon closes (0x6B7FA8) isn't in it, as ours lacks it. The list at a file's end, which ours doesn't read, is cut off. Run by the test ledger (docs/testing.md), which sets MSR_PROGRAM."""
import os
from pathlib import Path
import random
import struct
import subprocess
import sys

sys.path.insert(0, str(Path(__file__).resolve().parent))
import sub_areas as guest  # noqa: E402
from sub_areas import GAME, MEMORY, allocate, arm, call, put, uc, word, words  # noqa: E402

MESH, PATH, POINT = MEMORY + 0x2A00, MEMORY + 0x2900, MEMORY + 0x2910
BLOCKS = GAME + 0x13D0
NOTHING = 0xFFFF
bits = lambda value: struct.unpack("<I", struct.pack("<f", value))[0]           # noqa: E731
byte = lambda at: uc.mem_read(at, 1)[0]                                          # noqa: E731
half = lambda at: struct.unpack("<H", uc.mem_read(at, 2))[0]                     # noqa: E731
groups = {}                                                                      # the blocks of each group, by its number
creature = {}                                                                    # what the original is told of the one whose path it looks for
grounds = {}                                                                     # how often a path along the ground went so
ITS_ROUTE, ITS_TOUCH, CREATURE = guest.RETURN + 0x140, guest.RETURN + 0x144, MEMORY + 0x2B80


def its_place():
    for register, value in zip((arm.UC_ARM_REG_S0, arm.UC_ARM_REG_S1, arm.UC_ARM_REG_S2), creature["place"]):
        uc.reg_write(register, value)
    return guest.arg(0)


marks = {}                                                                       # how many places of those ways are marked as narrow
went = {}                                                                        # how often a search ended so, and with corners on its way
for each, its in {0x1BEDB4: lambda: allocate(guest.arg(0)), 0x19E928: lambda: allocate(guest.arg(0)), 0x6B7FA8: lambda: 0,
                  0x1EB9FC: lambda: 1, 0x1D9E7C: its_place, ITS_ROUTE: lambda: creature["route"], ITS_TOUCH: lambda: creature["touch"]}.items():
    if each not in guest.HOOKS:
        guest.CALLED[each] = its
        guest.HOOKS[each] = uc.hook_add(guest.UC_HOOK_CODE, guest.at_call, begin=each, end=each)


def room(size):
    at = allocate(size)
    uc.mem_write(at, bytes(size))
    return at


def begin(blocks):
    """blocks: how many each group has; the groups are numbered from 1."""
    guest.begin()
    uc.mem_write(BLOCKS, bytes(0x1E4))
    groups.clear()
    put(BLOCKS + 0x68, buckets := room(4 * 7), 7, 7)
    for i, count in enumerate(blocks, 1):
        group, node = room(0xA8), room(0x14)
        put(group + 0x38, count, room(0x50 * count))
        groups[i] = word(group + 0x3C), count
        put(node, i, group, 0, 0, word(buckets + 4 * (i % 7)))
        put(buckets + 4 * (i % 7), node)


def read(data):
    put(0x779B90, 0xFFFF00FF, 0xFF, 0, 0, 0)     # an edge of nothing, as the static initializer leaves it (0x61DA48)
    uc.mem_write(MESH, bytes(0x140))
    for at in (8, 0x20, 0x11C):
        put(MESH + at, 0, 0, 0, 10, 0x0F01, guest.ALLOCATOR)
    put(MESH + 0xC0, guest.ALLOCATOR, 0, 0, room(4 * 61), 61, 61)
    guest.load(data)
    put(PATH, guest.name(b"a file"))
    call(0x16EE2C, MESH, PATH)


def polygons():
    return guest.rows(MESH + 8, 0x3C)


def show(lines):
    lines += ["corner {:08x} {:08x}".format(*words(at, 2)) for at in guest.rows(MESH + 0x20, 8)]
    for at in polygons():
        text = f"polygon {byte(at + 0x38)} {byte(at + 0x39)} of" + "".join(f" {half(each)}" for each in guest.rows(at + 4, 2))
        lines.append(text + "".join(f" | {byte(each)} {half(each + 2)} {byte(each + 4)}" + "".join(f" {one:08x}" for one in words(each + 8, 3)) for each in guest.rows(at + 0x1C, 0x14)))
    lines += ["box" + "".join(f" {each:08x}" for each in words(at, 5)) for at in guest.rows(MESH + 0x11C, 0x14)]
    at = word(MESH + 0xE8)
    while at:
        lines.append(f"route {guest.said(at)}" + "".join(f" {half(at + 8 + 2 * i)}" for i in range(word(at + 4))))
        at = word(at + 0x108)


def ground(search, route, *numbers):
    x, y, middle_x, middle_y, up_x, up_y, radius, least_up, after, before = numbers
    ai, vtable, entity, movement, settings, collider, held, path, name = (room(each) for each in (0xC, 0x118, 0x15C, 0x1C4, 0xDC, 0x90, 0xC, 0x150, 4))
    creature.update(place=(middle_x, middle_y, 0), route=guest.new_name(name, route.encode() if route != "-" else b""), touch=(touch := room(0x38)))
    put(vtable + 0x110, ITS_ROUTE, ITS_TOUCH)
    put(ai, vtable, 0, entity)
    put(entity + 0x158, movement)
    put(movement + 0x28, settings)
    put(movement + 0x1C0, collider)
    put(collider + 0x78, radius ^ 0x80000000, radius ^ 0x80000000, radius, radius)
    put(held, 0, 0, movement)
    put(touch, held, 0, x, y, 0)
    put(touch + 0x20, up_x, up_y, 0)
    for at in (path, path + 0x30):
        put(at, 0, 0, 0, 10, 0x0F01, guest.ALLOCATOR)
    put(search, MESH, MESH)
    put(0x76F238, search)
    call(0x38D43C, path)
    for register, value in zip((arm.UC_ARM_REG_S0, arm.UC_ARM_REG_S1, arm.UC_ARM_REG_S2), (least_up, after, before)):
        uc.reg_write(register, value)
    call(0x5A0AD4, ai, path, CREATURE, CREATURE + 1)
    ends, found = (byte(CREATURE), byte(CREATURE + 1)), guest.arg(0)
    how = "found nothing" if not found else ENDS[ends[0]] if ends[0] in (4, 5) else ENDS[ends[1]] if ends[1] == 5 else f"{ENDS[ends[0]]} and {ENDS[ends[1]]}"
    grounds[how] = grounds.get(how, 0) + 1
    return (f"ground {found} ends {ends[0]} {ends[1]} closed {byte(path + 0x1C)}" + "".join(" | {:08x} {:08x} {}".format(*words(at, 3)) for at in guest.rows(path, 0xC))
            + " long" + "".join(f" {word(at):08x}" for at in guest.rows(path + 0x30, 4)) + " by" + "".join(f" {half(path + 0x4C + 2 * i)}" for i in range(word(path + 0x48))))


ENDS = {0: "its length", 1: "too steep", 2: "its route's end", 3: "out of its route at once", 4: "all round", 5: "given up"}


def original(data, commands):
    lines = []
    read(data)
    search, way = room(0x1304), room(0xF50)
    call(0x181D80, search)
    for what, *rest in commands:
        if what == "show":
            show(lines)
        elif what == "block":
            group, block, state = rest
            at, count = groups.get(group, (0, 0))
            if block < count and state != states.get((group, block), 1):
                states[group, block] = state
                its = at + 0x50 * block
                if word(its + 0x4C):
                    call(word(its + 0x4C), word(its + 0x48), 0, state)
            lines.append("open" + "".join(f" {byte(each + 0x38)}" for each in polygons()))
        elif what == "go":
            radius, *places, through = rest
            put(search, MESH, MESH)
            put(POINT, *places)
            uc.reg_write(arm.UC_ARM_REG_S0, radius)
            call(0x2DC8B4, search, POINT, POINT + 8, through)
            call(0x6B82B4, way)
            call(0x6BF6F0, search + 4, way)
            found = guest.arg(0)
            places = [(*words(way + 0x18 + 0x18 * i, 2), byte(way + 0x24 + 0x18 * i)) for i in range(word(way + 0xC))] if found else []
            lines.append(f"way {found}" + "".join(f" {x:08x} {y:08x} {narrow}" for x, y, narrow in places))
            marks["narrow"] = marks.get("narrow", 0) + sum(each[2] for each in places)
            how = ("nowhere" if NOTHING in (half(search + 4 + 0x12E4), half(search + 4 + 0x12F0)) else "straight" if found and len(places) == 2 else "around corners" if found
                   else "given up as too far" if 150 in (word(search + 0x264), word(search + 0x4C0)) else "no way")
            went[how] = went.get(how, 0) + 1
        elif what == "ground":
            lines.append(ground(search, *rest))
        elif what == "at":
            put(POINT, *rest)
            found = []
            for through in (0, 1):
                call(0x1BD584, MESH, POINT, through)
                found.append(guest.arg(0))
            lines.append("in {} {}".format(*found))
    return "".join(line + "\n" for line in lines)


states = {}
tell = lambda counts: ", ".join(f"{count} {kind}" for kind, count in sorted(counts.items()))   # noqa: E731


def enough(least):
    if any(went.get(how, 0) < least for how in ("straight", "around corners", "given up as too far", "no way")):
        raise SystemExit(f"too few ways of some kind: {tell(went)}")
    if marks["narrow"] < least:
        raise SystemExit(f"too few narrow places: {marks}")


# --- the files ---
def file_of_blocks(blocks):
    data = b"MSBK" + struct.pack("<2I", 1, len(blocks))
    for i, count in enumerate(blocks):
        data += struct.pack("<2iB", count, 1, 1) + b"bomb\0" + struct.pack("<i", count)
        data += b"".join(struct.pack("<3f2if", 100.0 * j, 1000.0 * i, 0, 0, 0, 0) + b"\0\0" for j in range(count))
    return data + struct.pack("<i", 0)


def tree(boxes, numbers):
    """The records of a tree of these boxes, each with where those after it begin."""
    around = [f(boxes[i][k] for i in numbers) for k, f in enumerate((min, min, max, max))]
    if len(numbers) == 1:
        return [(0x80000000 | numbers[0], *around)]
    axis = max((0, 1), key=lambda k: around[k + 2] - around[k])
    numbers = sorted(numbers, key=lambda i: boxes[i][axis])
    parts = [tree(boxes, part) for part in (numbers[:len(numbers) // 2], numbers[len(numbers) // 2:])]
    out = [(None, *around)]
    for part in parts:
        out += [(each[0] if each[0] >> 31 else each[0] + len(out), *each[1:]) for each in part]
    return [(len(out), *around)] + out[1:]


def written(corners, faces, boxes, routes=()):
    data = b"MNAV" + struct.pack("<2I", 0xC0001, len(corners)) + b"".join(struct.pack("<2f", *at) for at in corners)
    data += struct.pack("<i", len(faces))
    for (group, block, flag), its, edges in faces:
        data += struct.pack("<3B", group, block, flag) + struct.pack(f"<i{len(its)}i", len(its), *its)
        if its:
            data += struct.pack("<i", len(edges)) + b"".join(struct.pack("<3i", *edge) for edge in edges)
    if corners and faces:
        data += struct.pack("<I", len(boxes)) + b"".join(struct.pack("<I4f", *box) for box in boxes)
    data += struct.pack("<i", len(routes)) + b"".join(name.encode() + struct.pack(f"<x{len(its) + 1}i", len(its), *its) for name, its in routes)
    return data + bytes(4)


def made_up(rng, blocks, reach=0):
    """Some cells of a grid whose lines are bent a little, some of them cut in two, each beside its neighbors."""
    wide, high, full = rng.randrange(1, 11), rng.choice((rng.randrange(1, 11), 25)), rng.choice((0.5, 0.75, 0.9, 1.0))
    size, bent = rng.choice((60.0, 100.0, 300.0)), rng.choice((0.0, 0.0, 0.2))
    left, low = (rng.uniform(-3000, 3000) for _ in range(2))
    if reach:                                                                    # all that is no farther than that from the middle
        wide = high = rng.randrange(2, 9)
        size, left, low = 2 * reach / wide, -reach, -reach
    corners = [(left + size * (x + rng.uniform(-bent, bent)), low + size * (y + rng.uniform(-bent, bent))) for y in range(high + 1) for x in range(wide + 1)]
    shapes = []
    for y in range(high):
        x = -1
        while (x := x + 1) < wide:
            if rng.random() < full:
                a = y * (wide + 1) + x
                if not bent and x + 1 < wide and rng.random() < 0.3:     # two in one, with a corner in the middle of a side
                    shapes.append([a, a + 1, a + 2, a + wide + 3, a + wide + 2, a + wide + 1])
                    x += 1
                    continue
                its = [a, a + 1, a + wide + 2, a + wide + 1]
                turn = rng.randrange(4)
                its = its[turn:] + its[:turn]
                shapes += [[its[0], its[1], its[2]], [its[2], its[3], its[0]]] if rng.random() < 0.3 else [its]
    rng.shuffle(shapes)
    sides = {(its[i], its[(i + 1) % len(its)]): (number, i) for number, its in enumerate(shapes) for i in range(len(its))}
    faces, boxes = [], []
    for its in shapes:
        beside = [(i, *sides[back]) for i in range(len(its)) if (back := (its[(i + 1) % len(its)], its[i])) in sides]
        filled = (255, 255) if not blocks or rng.random() < 0.8 else (rng.randrange(1, len(blocks) + 2), rng.randrange(5))
        faces.append(((*filled, rng.randrange(2)), its, beside))
        xs, ys = zip(*(corners[i] for i in its))
        boxes.append((min(xs), min(ys), max(xs), max(ys)))
    return corners, faces, tree(boxes, list(range(len(boxes)))) if boxes and rng.random() < 0.7 else []


def without_landings(data):
    """The player's file with nothing in its last list; and what is in it."""
    at = 8

    def take(form):
        nonlocal at
        values = struct.unpack_from("<" + form, data, at)
        at += struct.calcsize("<" + form)
        return values
    corners, faces = [take("2f") for _ in range(take("i")[0])], []
    for _ in range(take("i")[0]):
        of, its = take("3B"), take(f"{take('i')[0]}i")
        faces.append((of, its, [take("3i") for _ in range(take("i")[0])] if its else []))
    boxes = [take("I4f") for _ in range(take("I")[0])] if corners and faces else []
    for _ in range(take("i")[0]):
        at = data.index(b"\0", at) + 1
        take(f"{take('i')[0]}i")
    return data[:at] + bytes(4), corners, faces, boxes


def on_the_ground(level):
    """Of a level's list: where the spawn points are whose creatures are put on the ground, the route of each, and whether it makes hornoads."""
    at = 0
    while (at := level.find(b"SPAWNPOINT\0", at)) >= 0:
        place = struct.unpack_from("<2f", level, at - 28)
        at = level.index(b"\0", at + 11) + 1
        count, told, at = struct.unpack_from("<i", level, at)[0], [], at + 4
        for _ in range(count):
            kind, at = level[at], at + 4
            size = level.index(b"\0", at) + 1 - at if kind == ord("s") else 1 if kind == ord("b") else 4
            told, at = told + [level[at:at + size]], at + size
        if told[5] == b"\1":
            yield place, told[-1][:-1].decode() or "-", b"hornoad\0" in told


def of_the_dump():
    import packs
    rom = packs.RomFs(os.environ["MSR_DUMP"])
    for path in sorted(rom.files):
        if path.endswith(".pkg"):
            pack = rom.read(path)
            its = {pack[start:start + 4]: pack[start:end] for _, start, end in packs.read_pack(pack)}
            if b"MNAV" in its:
                yield its.get(b"MSLD", b""), its[b"MNAV"]


# --- what is asked ---
def some_place(rng, corners, faces, beside=None):
    """In a polygon, at one of its corners, beside one, or on an edge."""
    if beside:     # one of the 25 polygons nearest to there
        faces = sorted(faces, key=lambda face: sum((a - b) ** 2 for a, b in zip(corners[face[1][0]], beside)))[:25]
    its = [corners[i] for i in rng.choice(faces)[1]]
    kind = rng.random()
    if kind < 0.6:
        shares = [rng.random() for _ in its]
        return tuple(sum(share * at[k] for share, at in zip(shares, its)) / sum(shares) for k in (0, 1))
    if kind < 0.75:
        return rng.choice(its)
    if kind < 0.85:
        share, (a, b) = rng.random(), rng.sample(its, 2)
        return tuple(share * a[k] + (1 - share) * b[k] for k in (0, 1))
    return tuple(each + rng.uniform(-80, 80) for each in rng.choice(its))


def some_searches(rng, corners, faces, size, count):
    """From a place to another, by one of some width, that goes through what is closed or not."""
    out = []
    for _ in range(count):
        begins = some_place(rng, corners, faces)
        ends = some_place(rng, corners, faces, begins if rng.random() < 0.7 else None)
        out.append(("go", bits(rng.choice((0.0, 0.1, 0.3, 0.45, 0.6, rng.uniform(0, 1), -1.0)) * size), *map(bits, (*begins, *ends)), int(rng.random() < 0.3)))
    return out


def walls(corners, faces, level=False):
    """The edges with nothing beyond, each from its first corner to its second; or only those that one can stand on."""
    out = []
    for _, its, beside in faces:
        open_ones = {edge[0] for edge in beside}
        out += [(corners[its[i]], corners[its[(i + 1) % len(its)]]) for i in range(len(its)) if i not in open_ones]
    return [(a, b) for a, b in out if b[0] - a[0] > 0.01] if level else out


def ground_asked(route, at, middle, up, radius, least_up, after, before):
    return "ground", route, *map(bits, (*at, *middle, *up, radius, least_up, after, before))


def some_grounds(rng, corners, faces, routes, size, count):
    """From a place on a wall, of all kinds, or beside one; some numbers are NaN."""
    out = []
    for _ in range(count):
        a, b = rng.choice(walls(corners, faces))
        share = rng.choice((rng.random(), rng.random(), 0.0, 1.0))
        at = [a[k] + share * (b[k] - a[k]) for k in (0, 1)]
        length = max(((b[0] - a[0]) ** 2 + (b[1] - a[1]) ** 2) ** 0.5, 0.001)
        up = [(a[1] - b[1]) / length, (b[0] - a[0]) / length]
        middle = [at[k] + rng.choice((0.0, 0.05, 1.0, 60.0)) * up[k] for k in (0, 1)]
        if rng.random() < 0.15:
            at = [each + rng.uniform(-15, 15) for each in at]
        most = [rng.choice((-1.0, -1.0, -1.0, 0.0, rng.uniform(0, 6) * size)) for _ in range(2)]
        numbers = [*at, *middle, *up, rng.choice((0.0, 0.2, rng.random(), 1.5)) * size, rng.choice((0.7, 0.7, -1.0, -1.0, 0.0, 1.0)), *most]
        if rng.random() < 0.05:
            numbers[rng.randrange(len(numbers))] = float("nan")
        out.append(("ground", rng.choice(routes)[0] if routes and rng.random() < 0.6 else rng.choice(("-", "Unknown")), *map(bits, numbers)))
    return out


def some_routes(rng, corners, faces):
    """Names with corners that lie side by side in a file, or everywhere; one with none."""
    out = [("Empty", [])]
    for i in range(3):
        its = [each for _, face, _ in rng.sample(faces, min(len(faces), rng.randrange(1, 12))) for each in face] if i else [k for k in range(len(corners)) if rng.random() < 0.9]
        out.append((f"Route{i}", its[:128]))
    return out


def grounds_of(rng, level, corners, faces, count):
    """What the walkers of a level ask, each from the nearest ground under its spawn point; and as many from drawn places on walls. A hornoad is 40 wide to each side of its
    middle, as hornoad_in_play prints it; the others' widths are drawn."""
    out, on = [], walls(corners, faces, True)
    for (x, y), route, is_hornoad in on_the_ground(level):
        under = [(y - height, height, a, b) for a, b in on if a[0] <= x <= b[0] and (height := a[1] + (x - a[0]) / (b[0] - a[0]) * (b[1] - a[1])) <= y + 30]
        if under:
            _, height, a, b = min(under)
            for least_up in (0.7, -1.0):
                out.append(ground_asked(route, (x, height), (x, max(height, y)), (0.0, 1.0), 40.0 if is_hornoad else rng.choice((30.0, 60.0, 100.0)), least_up, -1.0, -1.0))
    return out, some_grounds(rng, corners, faces, [(asked[1],) for asked in out], 120.0, count)


def some_blocks(rng, faces, count):
    return [("block", *rng.choice([(of[0], of[1]) for of, _, _ in faces if of[:2] != (255, 255)] + [(1, 0)]), rng.choice((1, 2, 2))) for _ in range(count)]


def main():
    ours = subprocess.Popen([os.environ["MSR_PROGRAM"]], stdin=subprocess.PIPE, stdout=subprocess.PIPE)
    seen = {}

    def ask(blocks, data, commands):
        text = lambda command: " ".join(f"{each:x}" if command[0] in ("at", "go", "ground") and i and isinstance(each, int) else str(each) for i, each in enumerate(command)) + "\n"   # noqa: E731
        for part in (file_of_blocks(blocks), data, "".join(map(text, commands)).encode()):
            ours.stdin.write(struct.pack("<I", len(part)) + part)
        ours.stdin.flush()
        length = ours.stdout.read(4)
        if len(length) != 4:
            raise SystemExit(f"our program stopped with {ours.wait()}")
        return ours.stdout.read(struct.unpack("<I", length)[0]).decode()

    def compare(what, blocks, data, commands):
        begin(blocks)
        states.clear()
        wanted, got = original(data, commands), ask(blocks, data, commands)
        if got != wanted:
            pairs = list(zip(wanted.split("\n"), got.split("\n")))
            at = next((n for n, (theirs, its) in enumerate(pairs) if theirs != its), len(pairs) - 1)
            if what.startswith("file"):   # what the player's files say is not printed
                raise SystemExit(f"{what}: line {at} differs, a {pairs[at][0].split(' ')[0]!r}")
            raise SystemExit(f"{what}, line {at}:\n  the original: {pairs[at][0]:.900}\n  ours:         {pairs[at][1]:.900}")
        for line in wanted.split("\n"):
            kind = line.split(" ")[0]
            if kind == "in":
                kind = "found" if line != f"in {NOTHING} {NOTHING}" else "not found"
            seen[kind] = seen.get(kind, 0) + 1
        return wanted

    places = lambda rng, corners, faces, count: [("at", *map(bits, some_place(rng, corners, faces))) for _ in range(count)]   # noqa: E731
    if sys.argv[1:] == ["real"]:
        files, rng, points = 0, random.Random("ways, real"), 0
        for level, data in of_the_dump():
            data, corners, faces, _ = without_landings(data)
            blocks = [0] * max([of[0] for of, _, _ in faces if of[0] != 255] + [0])
            for of, _, _ in faces:
                if of[:2] != (255, 255):
                    blocks[of[0] - 1] = max(blocks[of[0] - 1], of[1] + 1)
            compare(f"file {files}", blocks, data, [("show",), *places(rng, corners, faces, 40), *some_searches(rng, corners, faces, 120.0, 30), *some_blocks(rng, faces, 6),
                                                        *places(rng, corners, faces, 40), *some_searches(rng, corners, faces, 120.0, 30)])
            asked, drawn = grounds_of(rng, level, corners, faces, 30)
            answers = compare(f"file {files}", blocks, data, [*asked, *some_blocks(rng, faces, 20), *asked, *drawn]).split("\n")
            points += sum(line.startswith("ground 1") and " 5 " not in line[:16] for line in answers[:len(asked)]) // 2
            files += 1
        if not files:
            raise SystemExit("no such file in the dump")
        enough(50)
        if points < 300:
            raise SystemExit(f"too few spawn points with a path along the ground: {points}")
        print(f"{files} files as the original does: " + tell(went) + f", {marks['narrow']} narrow places; along the ground from {points} spawn points, and in all: " + tell(grounds) + "; " + ", ".join(f"{count} {kind}" for kind, count in sorted(seen.items()) if kind))
        return
    rng = random.Random("ways")
    for i in range(120):
        blocks = [rng.randrange(1, 5) for _ in range(rng.choice((0, 2, 5)))]
        corners, faces, boxes = made_up(rng, blocks)
        commands = [("show",)]
        routes = some_routes(rng, corners, faces) if faces else []
        if faces:
            for _ in range(3):
                commands += places(rng, corners, faces, 10) + some_searches(rng, corners, faces, 100.0, 12) + some_blocks(rng, faces, 2) + some_grounds(rng, corners, faces, routes, 100.0, 25)
            commands.append(("go", bits(float("nan")), *map(bits, (*some_place(rng, corners, faces), *some_place(rng, corners, faces))), 0))
        commands += [("at", bits(float("nan")), bits(0.0)), ("at", bits(0.0), bits(float("nan")))]
        compare(f"made-up file {i}", blocks, written(corners, faces, boxes, routes), commands)
    square = [(0.0, 0.0), (100.0, 0.0), (100.0, 100.0), (0.0, 100.0)]
    whole = written(square, [((255, 255, 0), [0, 1, 2, 3], [(0, 1, 0)]), ((255, 255, 0), [0, 1, 2, 3], [(0, 0, 0)])], [], [("Route", [0, 1])])[:-4]
    for end in range(8, len(whole)):
        if (answer := ask([], whole[:end], [])) != "damaged\n":
            raise SystemExit(f"a file cut off at {end} gives {answer:.300}")
    for what, faces in {"a corner": [((255, 255, 0), [0, 1, 4], [])], "an edge": [((255, 255, 0), [0, 1, 2], [(3, 0, 0)])], "a polygon": [((255, 255, 0), [0, 1, 2], [(0, 1, 0)])],
                        "an edge of a polygon": [((255, 255, 0), [0, 1, 2], [(0, 0, 3)])]}.items():
        if (answer := ask([], written(square, faces, []), [])) != "damaged\n":
            raise SystemExit(f"a file with {what} that isn't there gives {answer:.300}")
    if any(seen.get(kind, 0) < 50 for kind in ("polygon", "box", "found", "not found", "open", "way")):
        raise SystemExit(f"too little happened: {seen}")
    enough(20)
    if any(sum(count for kind, count in grounds.items() if its in kind) < 20 for its in (*ENDS.values(), "found nothing")):
        raise SystemExit(f"too few paths along the ground of some kind: {tell(grounds)}")
    print("120 made-up files as the original does, damaged ones refused: " + tell(went) + f", {marks['narrow']} narrow places; along the ground: " + tell(grounds) + "; " + ", ".join(f"{count} {kind}" for kind, count in sorted(seen.items()) if kind))


if __name__ == "__main__":
    main()
