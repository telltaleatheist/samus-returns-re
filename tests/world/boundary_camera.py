#!/usr/bin/env python3
"""What keeps the camera's view in a region, ours (src/game/camera/boundary_camera.h) against the original's (0x35D504, with 0x35D220, 0x35C85C, 0x35C260
and 0x35B0F8). A followed place goes its way through a region and out of it, from step to step, and each time the controller looks for where the camera
wants to be. The region, what a controller of a class of its own would say of itself (what it looks at, how much higher it stands) and the player are
drawn. After each step the controller, the four corners, the wait it asks its part for and what it said of the height are compared bit by bit.

"drawn": regions of drawn walls, wider and narrower than the view, with steps and slopes. "real": the regions of the first level on the player's cartridge.
"looked for": which region it is, is not given but found (0x35BB8C, with 0x159030, 0x5E37AC and 0x5AB358), on drawn regions that lie over one another and
on the real ones; a script holds the camera in one now and then; and the region before is forgotten when it is out of sight (0x35BF38). Run by the test ledger (docs/testing.md), which sets MSR_PROGRAM."""
import os
from pathlib import Path
import random
import struct
import subprocess
import sys

ROOT = Path(__file__).resolve().parents[2]
sys.path[:0] = [str(ROOT / "tests/collision"), str(ROOT / "tests/world"), str(ROOT / "tests"), str(ROOT / "tools")]
import colliders  # noqa: E402
import space  # noqa: E402
from space import guest, uc, word, words  # noqa: E402

HOOK, TABLE = guest.RETURN + 0x600, 0x6D3228
SUB_AREAS, FADE, FIND = 0x76F240, guest.GAME + 0x75C, 0x35BB8C
at, told, now = {}, [], {}


def f32(x):
    return struct.unpack("<f", struct.pack("<f", x))[0]


def bits(x):
    return struct.unpack("<I", struct.pack("<f", x))[0]


def number(name):
    def answer():
        uc.reg_write(guest.arm.UC_ARM_REG_S0, now[name])
        return 0
    return answer


def take_lift():
    told.append("lift" + "".join(f" {uc.reg_read(getattr(guest.arm, f'UC_ARM_REG_S{i}')):08x}" for i in (0, 1)))
    return 0


def find_region():
    region = now["region"]
    guest.put(at["part"] + 0xC80, at["handles"][region] if region >= 0 else 0)
    uc.mem_write(guest.arg(2), bytes([now["outside"]]))
    return now["changed"]


OWN = {0x88: number("tx"), 0x8C: number("ty"), 0x90: number("tz"), 0x94: number("ex"), 0x98: number("ey"), 0x9C: number("ez"),
       0xA0: number("lift"), 0xA4: take_lift, 0xA8: number("most"), 0xAC: lambda: now["fast"], 0xB0: lambda: now["eases"], 0xB4: find_region}
for way, answer in OWN.items():
    guest.CALLED[HOOK + way] = answer
    uc.hook_add(guest.UC_HOOK_CODE, guest.at_call, begin=HOOK + way, end=HOOK + way)
guest.CALLED[0x2DFA04] = lambda: 0                 # the sub-area that has the region: sub_area_parts.py
uc.hook_add(guest.UC_HOOK_CODE, guest.at_call, begin=0x2DFA04, end=0x2DFA04)
# What a step is told: numbers as their bits, and whole numbers.
FLOATS = ("fx", "fy", "fz", "tx", "ty", "tz", "ex", "ey", "ez", "lift", "most", "py", "tall", "field", "delta")
WHOLE = ("fast", "region", "outside", "changed", "jumps", "keeps", "stands", "held", "fading", "waits", "camera", "player", "held_in", "eases")


def zeros(size):
    made = guest.allocate(size)
    uc.mem_write(made, bytes(size))
    return made


def handle(to):
    made = zeros(16)
    guest.put(made + 4, 9)
    guest.put(made + 8, to)
    return made


class Original:
    def __init__(self, file, first, looks, changes):
        self.shapes = space.Original(space.file_of([], []), file)
        regions = self.shapes.colliders
        at.clear()
        guest.new_name(0x708230, b"")
        at.update(part=zeros(0xC90), handles=[handle(each) for each in regions], regions=regions, rectangle=zeros(0x118), areas=zeros(0x1C8), player=zeros(0x1D0),
                  camera=zeros(0x100), view=zeros(0x1F0))
        for axis, way in ((0x78E438, (0, 1, 0)), (0x78E450, (1, 0, 0)), (0x746DA8, (40, 24))):   # up, right and how much isn't counted at each side, which the game's start sets
            guest.put(axis, *map(bits, way))
        guest.call(0x1A71A8, at["areas"])
        guest.put(SUB_AREAS, at["areas"])
        self.names = [guest.said(each + 0x28).encode() for each in regions] + [b"nowhere"]
        guest.put(guest.GAME + 0x318, self.shapes.at if looks else 0)
        for name in self.names if looks else ():
            self.shapes.named(0x179BBC, name)
        for one, other, seconds, interp in changes:
            for i, each in enumerate((one, other)):
                guest.new_name(guest.ARGUMENTS + 4 * i, self.names[each])
            for i, value in enumerate((interp, seconds)):
                uc.reg_write(getattr(guest.arm, f"UC_ARM_REG_S{i}"), value)
            guest.call(0x2DFAE0, at["areas"], guest.ARGUMENTS, guest.ARGUMENTS + 4)
        guest.put(FADE, at["rectangle"], 0)
        guest.put(at["camera"] + 0xEC, at["view"])
        at["player's"] = handle(at["player"])
        made = guest.allocate(0x154)
        guest.call(0x35D5BC, made)
        table = guest.allocate(0xC0)
        uc.mem_write(table, bytes(uc.mem_read(TABLE, 0xC0)))
        for way in OWN:
            guest.put(table + way, FIND if looks and way == 0xB4 else HOOK + way)
        guest.put(made, table)
        guest.put(made + 0x8C, handle(at["part"]))
        guest.put(made + 0x34, *first)
        self.at = made

    def step(self, given):
        now.update(given)
        told.clear()
        c = self.at
        guest.put(c + 0xFC, *(given[x] for x in ("fx", "fy", "fz")))
        uc.mem_write(c + 0x128, bytes([given["keeps"], given["stands"]]))
        guest.put(c + 0xC, at["camera"] if given["camera"] else 0)
        guest.put(at["view"] + 0x50, given["field"])
        uc.mem_write(at["areas"] + 0x1BC, bytes([given["held"]]))
        guest.new_name(at["areas"] + 0x1C0, self.names[given["held_in"]])
        uc.mem_write(at["rectangle"] + 0xE4, bytes([given["fading"]]))
        uc.mem_write(FADE + 5, bytes([given["waits"]]))
        guest.put(guest.GAME + 0xFC, at["player's"])
        guest.put(at["player"] + 0xFC, 0, given["py"], 0)
        guest.put(at["player"] + 0xD0, given["tall"])
        uc.reg_write(guest.arm.UC_ARM_REG_S0, given["delta"])
        guest.call(0x35D504, c, given["jumps"])
        p, last = at["part"], word(c + 0x150)
        held = word(p + 0xC7C)
        uc.reg_write(guest.arm.UC_ARM_REG_S0, given["delta"])
        guest.call(0x35BF38, c, c + 0xFC)
        of = lambda way: at["regions"].index(word(word(p + way) + 8)) if word(p + way) and word(word(p + way) + 8) else -1  # noqa: E731
        self.forgot = held != 0 and of(0xC7C) < 0
        waits = word(p + 0xC88)
        numbers = (*words(c + 0x2C, 1), *words(c + 0x34, 6), *words(c + 0x58, 6), *words(c + 0x98, 1), *words(c + 0x9C, 12), *words(c + 0x12C, 7), *words(c + 0x124, 1),
                   *words(p + 0xE8, 1), *words(p + 0xF0, 1), *words(p + 0xC84, 1))
        flags = [*uc.mem_read(c + 0x148, 5), int(waits != 0 and word(waits + 8) == c), at["regions"].index(last) if last else -1, of(0xC7C), of(0xC80)]
        return " ".join([*(f"{x:08x}" for x in numbers), *map(str, flags), *told])


class Both:
    def __init__(self, file, first, looks, changes):
        self.original = Original(file, first, looks, changes)
        print("regions", file.hex(), *(f"{x:08x}" for x in first), int(looks), file=ours.stdin)
        for one, other, *numbers in changes:
            print("change", one, other, *(f"{x:08x}" for x in numbers), file=ours.stdin)
        self.count = 0

    def step(self, **given):
        self.count += 1
        given = {name: bits(given[name]) for name in FLOATS} | {name: int(given[name]) for name in WHOLE}
        print("step", *(f"{given[name]:08x}" for name in FLOATS), *(given[name] for name in WHOLE), file=ours.stdin, flush=True)
        wanted, got = self.original.step(given), ours.stdout.readline().strip()
        if wanted != got:
            pairs = [f"{i}: {w} {g}" for i, (w, g) in enumerate(zip(wanted.split(), got.split())) if w != g]
            raise SystemExit(f"step {self.count} differs, the original's first: {pairs[:12]} ({len(wanted.split())}, {len(got.split())})")
        return wanted


def a_region(rng, spread=9000):
    """A room of the size of a view or some, with a step, a slope or a shaft here and there. Its corners go round one way or the other."""
    dx, dy = rng.uniform(-spread, spread), rng.uniform(-spread, spread)
    if rng.random() < 0.25:                   # a hall, with a hollow in its ceiling or floor that has one steep side and one that isn't
        x, up, slope = rng.uniform(800, 2200), rng.uniform(100, 400), rng.uniform(300, 700)
        corners = [(0, 0), (3000, 0), (3000, 600), (x + 100 + slope, 600), (x + 100, 600 + up), (x, 600 + up), (x, 600), (0, 600)]
        for axis in (0, 1):
            if rng.random() < 0.5:
                corners = [tuple(-v if i == axis else v for i, v in enumerate(corner)) for corner in reversed(corners)]
        return [(f32(x + dx), f32(y + dy)) for x, y in corners]
    wide, high = rng.choice((600, 1000, 1500, 2600, 6000)) * rng.uniform(0.8, 1.2), rng.choice((400, 700, 1000, 2200, 5000)) * rng.uniform(0.8, 1.2)
    floor, ceiling = [(0, 0)], [(wide, high)]
    for along, base, sign in ((floor, 0, 1), (ceiling, high, -1)):
        cuts = sorted(rng.uniform(0.1, 0.9) * wide for _ in range(rng.choice((0, 0, 1, 2, 3))))
        y = base
        for x in cuts if sign > 0 else reversed(cuts):
            after = base + sign * rng.choice((0, 0.15, 0.3, 0.45)) * high
            along += [(x, y), (x + sign * rng.choice((0, 0, 0, 40, 200)), after)]
            y = after
        along.append((wide, y) if sign > 0 else (0, y))
    floor[0], ceiling[0] = (0, 0), (wide, ceiling[1][1])
    corners = [(f32(x), f32(y)) for x, y in floor + ceiling]
    if rng.random() < 0.5:                    # the steps in its walls
        corners = [(y, x) for x, y in reversed(corners)]
    if rng.random() < 0.15:
        corners.reverse()
    return [(f32(x + dx), f32(y + dy)) for x, y in corners]


def box_of(points):
    return [f(p[i] for p in points) for f in (min, max) for i in (0, 1)]


def file_of(regions):
    data = b"MSCD" + bytes(4) + struct.pack("<I", 1) + b"layer\0" + struct.pack("<I", len(regions))
    for i, corners in enumerate(regions):
        data += b"region_%d\0\0\0CAMERA_RED\0\1POLYCOLLECTION2D\0" % i + bytes(12) + struct.pack("<IIf?", 1, len(corners), 0, True)
        data += b"".join(struct.pack("<2fI", *corner, 1) for corner in corners) + struct.pack("<8f", *box_of(corners), *box_of(corners)) + b"\0"
    return data


def walk(rng, file, regions, steps, seen, looks=False):
    """One followed place, from region to region. Its controller is the class's own, or one that says something of itself."""
    def at_random(corners):
        if rng.random() < 0.5:                # where a corner of it is seen
            x, y = rng.choice(corners)
            return [x + rng.uniform(-700, 700), y + rng.uniform(-450, 450)]
        least_x, least_y, most_x, most_y = box_of(corners)
        return [rng.uniform(least_x - 100, most_x + 100), rng.uniform(least_y - 100, most_y + 100)]
    a_name = lambda: rng.randrange(-1, len(regions))  # noqa: E731
    changes = [(a_name(), a_name(), bits(rng.choice((0, -1, 0.05, 2))), bits(rng.choice((0, -1, 3, 20)))) for _ in range(rng.choice((0, 4, 12)))]
    both = Both(file, [bits(rng.uniform(-3000, 3000)) for _ in range(6)], looks, changes)
    held, held_in, was = False, -1, -1
    region = rng.randrange(len(regions))
    place, goal, lift = at_random(regions[region]), at_random(regions[region]), 0
    plain, ez, tall, camera = rng.random() < 0.3, rng.choice((700, 1100, 1500, 2200)), rng.uniform(40, 180), rng.random() < 0.9
    given = dict(fz=0, tx=0, ty=0, tz=0, ex=0, ey=0, ez=ez, lift=0, most=0, py=0, tall=tall, field=45, delta=f32(1 / 30), fast=0, outside=0, changed=0, keeps=1, stands=0, held=0,
                 fading=0, waits=0, camera=camera, player=1, eases=0)
    eases = rng.random() < 0.4
    for i in range(steps):
        change = i > 0 and rng.random() < 0.06
        if change:
            region = rng.randrange(-1, len(regions))
            if region >= 0 and rng.random() < 0.7:
                goal = at_random(regions[region])
        pace = rng.choice((1, 8, 60, 400))
        for axis in (0, 1):
            place[axis] += max(-pace, min(pace, goal[axis] - place[axis]))
        if max(abs(goal[axis] - place[axis]) for axis in (0, 1)) < 1:
            goal = at_random(regions[region])
        if not plain:
            given.update(tx=rng.choice((0, 80, -80)), ex=rng.choice((0, 80, -80)), ty=rng.choice((0, 60)), ey=rng.choice((0, 60)), most=280 * rng.choice((1, 1, 0.1)),
                         lift=rng.choice((0, rng.uniform(-200, 280), rng.uniform(0, 280), 1e-6)), fast=rng.random() < 0.3,
                         eases=rng.random() < (0.9 if eases else 0.1))
        if looks and rng.random() < 0.04:
            held, held_in = not held, a_name()
        result = both.step(**given | dict(fx=place[0], fy=place[1], py=place[1] + rng.choice((0, 0, rng.uniform(-300, 300))), region=region, outside=rng.random() < 0.1, changed=change and rng.random() < 0.7,
                                          jumps=i == 0 or rng.random() < 0.03, keeps=rng.random() < 0.97, stands=rng.random() < 0.02, held=held if looks else rng.random() < 0.1, held_in=held_in,
                                          fading=rng.random() < 0.2, waits=rng.random() < 0.1, field=rng.choice((45, 45, 45, 30)))).split()
        push, flags = [x != "00000000" for x in result[31:33]], result[37:42]
        for name, is_so in (("across", push[0]), ("up or down", push[1]), ("both", all(push)), ("a new region", flags[1] == "1"), ("a wait for it", flags[2] == "1"),
                            ("x held", flags[3] == "1"), ("y held", flags[4] == "1"), ("lifted", "lift" in result), ("eased", given["eases"] and any(push))):
            seen[name] = seen.get(name, 0) + is_so
        if looks:
            now_in = int(result[45])
            for name, is_so in (("into another", now_in != was), ("the one before out of sight", both.original.forgot), ("held", held)):
                seen[name] = seen.get(name, 0) + is_so
            was = now_in
    return steps


def said(steps, seen):
    if not all(seen.values()):
        raise SystemExit(f"never seen: {[name for name, times in seen.items() if not times]}")
    return f"{steps} steps want what the original's do: " + ", ".join(f"{name} {times}" for name, times in seen.items())


def drawn(rng):
    steps, seen = 0, {}
    for _ in range(150):
        regions = [a_region(rng) for _ in range(3)]
        steps += walk(rng, file_of(regions), regions, 60, seen)
    return said(steps, seen)


def camera_files(level="s000"):
    import packs
    rom = packs.RomFs(os.environ["MSR_DUMP"])
    return sorted({pack[start:end] for path in rom.files if path.endswith(".pkg") and level in path for pack in [rom.read(path)] for _, start, end in packs.read_pack(pack)
             if pack[start:start + 4] == b"MSCD" and b"camera" in pack[start:end].lower()})


def regions_in(data):
    regions = []
    for each in space.Original(space.file_of([], []), data).colliders:
        dx, dy = (struct.unpack("<f", uc.mem_read(each + 0x40 + more, 4))[0] for more in (0, 0x10))
        regions.append([(x + dx, y + dy) for polygon in space.rows(word(each + 0x74) + 0x44, 0x30) for corner in space.rows(polygon, 0xC)
                        for x, y in [struct.unpack("<2f", uc.mem_read(corner, 8))]])
    return regions


def real(rng, looks=False):
    steps, seen, count = 0, {}, 0
    for data in camera_files():
        regions = regions_in(data)
        count += len(regions)
        for _ in range(12):
            steps += walk(rng, data, regions, 100, seen, looks)
    return f"{count} regions, " + said(steps, seen)


def looked_for(rng):
    steps, seen = 0, {}
    for _ in range(60):
        regions = [a_region(rng, 900) for _ in range(6)]
        steps += walk(rng, file_of(regions), regions, 100, seen, True)
    return f"{said(steps, seen)}\n{real(rng, True)}"


if __name__ == "__main__":
    ours = subprocess.Popen([os.environ["MSR_PROGRAM"]], stdin=subprocess.PIPE, stdout=subprocess.PIPE, text=True)
    print({"drawn": drawn, "real": real, "looked for": looked_for}[sys.argv[1]](random.Random(sys.argv[1])))
