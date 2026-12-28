#!/usr/bin/env python3
"""Ground that a creature electrifies, ours against the original's: the area over a path (0x5A3060; src/game/world/electric_area.h), the places of the sparks along it (0x24A778), what is made for the first who may do it and let
go with the last (0x24A3CC, 0x24A70C), and the sparks as they are shown, take their steps and are hidden (0x24A210, 0x11483C, 0x24A1D0; src/game/graphics/electric_ground.h). Then the attack that does it (src/game/world/moheek_ai.h):
that it begins (0x3960A0), what its action sets off (0x395E80) and its end (0x395FF0); and that its collider's hits get through the Screw Attack (0x3ABEDC). Then the giant mine of an Alpha
(src/game/world/electric_mine_movement.h): how it begins (0x42E7FC, 0x42E2F0), comes to the ground and electrifies it (0x42E03C), whom it hurts (0x42E45C), and its end (0x42E37C with 0x390E44). Paths, places, colors and sizes are drawn, NaN among them where the original comes
to an end; all is compared bit by bit.

Stood in for: how far the creature reaches to its side (0x5AFD78: drawn), the texture and the pass as in `picture_pool`, which of its colliders has the name (0x19DEA4: the one there is, or none), and the hit itself (0x326564). For the mine: what any projectile
does (0x36A820, 0x36C9A8, 0x36AA1C), its effects, colliders and scripts (0x1C5C40, 0x17FF4C, 0x35E4B4, 0x1E5358, 0x35F6B4, 0x20F0F0), and the effect of its hit.
Not in it: the shorter path that its settings can ask for (their +0xA8), and the collider's shape, which `moheek_electric_in_play` has.
Run by the test ledger (docs/testing.md), which sets MSR_PROGRAM."""
import collections
import math
import os
from pathlib import Path
import random
import subprocess
import sys

sys.path.insert(0, str(Path(__file__).resolve().parent))
import picture_pool as base  # noqa: E402
from picture_pool import bits, byte, flags, guest, real, room, uc, word  # noqa: E402

SHARED, SIZE, ELECTRIC, NAN = 0x76F218, 0x71F4, 0x708218, 0x7FC00000
now = {"side": 0, "collider": 0, "effects": {}, "scripts": [], "damage": None, "said": []}
HURT, SHOW_HIT, KIND_OF_SHAPE = (guest.RETURN + 0xD00 + 4 * i for i in range(3))
SCRIPTS = ("OnFloorExplosion", "OnDestroy")


def side():
    real(now["side"])
    return 0


def enable():
    its = now["effects"].get(guest.said(guest.arg(1)))
    if its and its[0] != guest.arg(2):
        its[0], its[2] = guest.arg(2), 0
    return 0


def activate():
    its = now["effects"].get(guest.said(guest.arg(1)))
    if its:
        its[0], its[1] = its[0] | guest.arg(2), guest.arg(2)
        if guest.arg(3) and its[0]:
            its[2] = 1
    return 0


def new_collider():
    now["shape"], now["collider_made"] = room(0x40), room(0x90)
    guest.put(now["shape"], room(0x20))
    guest.put(word(now["shape"]) + 8, KIND_OF_SHAPE)
    guest.put(now["collider_made"] + 0x74, now["shape"])
    if [guest.said(guest.arg(i)) for i in (1, 2)] != ["damage"] * 2:
        raise SystemExit("another collider")
    now["damage"] = [word(uc.reg_read(guest.arm.UC_ARM_REG_SP) + 4) or guest.arg(3)]
    return now["collider_made"]


def take_outline():
    first, corners = guest.words(guest.arg(1), 2)
    now["damage"] += [corners, *(each for i in range(corners) for each in guest.words(first + 12 * i, 2))]
    return 0


def gone():
    if guest.said(guest.arg(1)) != "damage":
        raise SystemExit("another collider goes")
    now["damage"] = None
    return 0


def hurt():
    now["said"] += [0xAA]
    return 1


def show_hit():
    now["said"] += [0xBB, *guest.words(guest.arg(1), 3), *guest.words(guest.arg(2), 3)]
    return 0


for each, its in {0x1C5C40: enable, 0x17FF4C: activate, 0x35E4B4: new_collider, 0x1E5358: take_outline, 0x1ED028: lambda: 0, 0x35F6B4: gone, 0x20F0F0: lambda: now["scripts"].append(guest.text_at(guest.arg(1)).decode()) or 1,
                  0x36A820: lambda: 0, 0x36C9A8: lambda: 0, 0x36AA1C: lambda: guest.arg(0), HURT: hurt, SHOW_HIT: show_hit, KIND_OF_SHAPE: lambda: 0x10, 0x1EB828: lambda: guest.arg(0), 0x5AFD78: side, 0x19DEA4: lambda: now["collider"], 0x326564: lambda: 0, 0x19B120: lambda: 0}.items():
    if each in guest.HOOKS:
        uc.hook_del(guest.HOOKS.pop(each))
    guest.CALLED[each] = its
    guest.HOOKS[each] = uc.hook_add(guest.UC_HOOK_CODE, guest.at_call, begin=each, end=each)


class Original(base.Original):
    def __init__(self):
        super().__init__()
        guest.new_name(ELECTRIC, b"electrify")
        self.shared = room(SIZE)
        guest.put(SHARED, self.shared)
        self.entity, self.ai, self.settings, self.attack, self.its = room(0x1C8), room(0x924), room(0x264), room(0x14), room(0x94)
        guest.put(self.ai + 8, self.entity), guest.put(self.ai + 0x28, self.settings), guest.put(self.ai + 0x814, self.settings)
        guest.put(self.settings + 0xA8, bits(-1.0))
        for at, thing in ((0x148, room(0x400)), (0x158, room(0x400)), (0x16C, self.ai), (0x1A0, room(0x94))):
            guest.put(self.entity + at, thing)
        guest.put(self.attack + 8, self.entity, self.its, self.its)
        self.collider = room(0x90)

        for at, name in ((0x751A8C, b"wave"), (0x751A90, b"bolttage"), (0x751A88, b"damage")):
            guest.new_name(at, name)
        self.mine, self.falls, self.left_by, self.victim, self.life = room(0x1C8), room(0x390), room(0xE00), room(0x1C8), room(0xB4)
        guest.put(self.falls, table := room(0x140))
        guest.put(table + 0xFC, HURT), guest.put(table + 0x124, SHOW_HIT)
        guest.put(self.falls + 8, self.mine)
        guest.put(self.mine + 0x124, handle := room(0xC))
        guest.put(handle, 0, 1000, self.mine)
        self.shooter, self.other = room(0xC), room(0xC)
        guest.put(self.shooter, 0, 1000, self.entity)
        guest.put(self.other, 0, 1000, self.victim)
        guest.put(self.mine + 0xBC, 3)
        guest.put(0x76F320, room(0xC70))
        now.update(effects={}, scripts=[], damage=None, said=[])

    def of_the_mine(self):
        f, m = self.falls, self.mine
        kept = word(self.left_by + 0xCB0)
        its = [*(word(m + each) for each in (0x70, 0x80, 0x90, 0xF4)), byte(f + 0x38C), byte(f + 0x34C), word(f + 0x350), word(f + 0x340), 0 if not kept else 1 if word(kept + 8) == m else 2,
               *(each for name in ("wave", "bolttage") for each in now["effects"].get(name, [9])), *(now["scripts"].count(each) for each in SCRIPTS), *(now["damage"] or [0]), *now["said"]]
        now["scripts"], now["said"] = [], []
        return its + self.ground()

    def do_mine(self, has_shooter, has_colliders, has_effects):
        m = self.mine
        guest.put(self.entity + 0x16C, self.left_by)
        guest.put(self.falls + 0x178, self.shooter if has_shooter else 0)
        guest.put(m + 0x1A0, room(0x94) if has_colliders else 0)
        guest.put(m + 0x194, room(0x108) if has_effects else 0)
        guest.put(m + 0x140, room(0x70))
        guest.put(m + 0xF4, bits(-1.0))
        now["effects"] = {"wave": [1, 1, 0], "bolttage": [0, 1, 0]} if has_effects else {}
        guest.call(0x42E2F0, self.falls)
        cleared = [word(self.falls + 0x358), word(self.falls + 0x384)]
        guest.call(0x42E7FC, self.falls)
        self.entity_ai()
        return cleared + self.of_the_mine()

    def entity_ai(self):
        guest.put(self.entity + 0x16C, self.ai)

    def do_falls(self, seed, half, closed, has_floor, floor, x, y, z, goes_after, left, delta, count, *points):
        guest.call(0x101000 | 1, seed)
        self.do_area(half, closed, count, *points)
        uc.mem_write(self.falls + 0x354, bytes(uc.mem_read(self.ai + 0x884, 0x34)))
        flags(self.falls + 0x34C, has_floor)
        guest.put(self.falls + 0x350, floor)
        guest.put(self.falls + 0x388, goes_after)
        guest.put(self.mine + 0xF4, left)
        for offset, value in ((0x70, x), (0x80, y), (0x90, z)):
            guest.put(self.mine + offset, value)
        real(delta)
        guest.call(0x42E03C, self.falls)
        return self.of_the_mine()

    def do_meets(self, whom, has_life, cannot, not_for, *turned):
        guest.put(self.mine + 0xA4, *turned)
        guest.put(self.victim + 0x12C, self.life if has_life else 0)
        flags(self.life + 0x48, cannot)
        guest.put(self.life + 0x4C, not_for)
        guest.put(self.entity + 0x12C, self.life)
        guest.call(0x42E45C, self.falls, self.victim if whom else self.entity)
        return [uc.reg_read(guest.R[0]), *self.of_the_mine()]

    def do_goes(self, another):
        if another:
            guest.put(self.left_by + 0xCB0, self.other)
        guest.put(self.entity + 0x16C, self.left_by)
        flags(self.shared + 0x164, 1)
        guest.call(0x42E37C, self.falls)
        self.entity_ai()
        guest.put(self.left_by + 0xCB0, 0) if not another else None
        return self.of_the_mine()

    def begin_area(self):
        at = self.ai + 0x884
        guest.put(at, 0, 0, 0, 4, 0x0701, guest.ALLOCATOR)

    def held(self, at):
        if not (held := word(self.shared + at)):
            return [0]
        item = word(held + 0xEC)
        return [1, *self.item(held), byte(item + 0x2F4), *guest.words(item + 0x2D4, 4), *guest.words(item + 0x2E4, 4), *guest.words(item + 0x2C4, 4), word(item + 0x218)]

    def ground(self):
        s = self.shared
        count = word(s + 0x71F0)
        drawn = lambda at: [*guest.words(at, 7), *uc.mem_read(at + 0x1C, 5)]                             # noqa: E731
        return [word(s + 0x160), byte(s + 0x164), count, *self.held(0x168), *self.held(0x39AC), *(each for i in range(count) for at in (0x16C, 0x39B0) for each in drawn(s + at + 0x24 * i))]

    def rows(self):
        return [each for i in range(400) for each in uc.mem_read(self.shared + 0x188 + 0x24 * i, 2)]

    def do_area(self, half, closed, count, *points):
        now["side"] = half
        self.begin_area()
        guest.put(self.ai + 0x4C, at := room(12 * count + 4), count)
        flags(self.ai + 0x68, closed)
        for i in range(count):
            guest.put(at + 12 * i, *points[2 * i:2 * i + 2], 1)
        guest.call(0x5A3060, self.ai, self.ai + 0x884)
        area = self.ai + 0x884
        first, corners = guest.words(area, 2)
        return [corners, word(area + 0x18), byte(area + 0x1C), byte(area + 0x1D), word(area + 0x30), *(each for i in range(corners) for each in guest.words(first + 12 * i, 3))]

    def do_places(self, z, scale, count, *points):
        corners, to = room(12 * count + 4), room(12 * 400 + 4)
        for i in range(count):
            guest.put(corners + 12 * i, *points[2 * i:2 * i + 2], 0)
        guest.put(at := room(4), corners)
        real(z, scale)
        guest.call(0x24A778, self.shared, at, to, count)
        return guest.words(to, 1 + 3 * word(to))

    def do_use(self, seed):
        guest.call(0x101000 | 1, seed)
        first = not word(self.shared + 0x160)
        guest.call(0x24A3CC, self.shared)
        return self.ground() + (self.rows() if first else [])

    def do_drop(self):
        guest.call(0x24A70C, self.shared)
        return self.ground()

    def do_show(self, seed, scale, *rest):
        guest.call(0x101000 | 1, seed)
        color, count, places = rest[:4], rest[4], rest[5:]
        guest.put(at := room(16), *color)
        guest.put(to := room(4 + 12 * count), count, *places)
        real(scale)
        guest.call(0x24A210, self.shared, to, at)
        guest.call(0x103580 | 1)
        return [uc.reg_read(guest.R[0]), *self.ground()]

    def do_hide(self):
        guest.call(0x24A1D0, self.shared)
        return self.ground()

    def do_step(self):
        guest.call(0x11483C, self.shared)
        return self.ground()

    def do_begins(self):
        guest.call(0x3960A0, self.attack)
        return self.ground()

    def do_ends(self, has):
        now["collider"] = self.collider if has else 0
        guest.call(0x395FF0, self.attack)
        return [byte(self.collider + 0x8A), *self.ground()]

    def do_event(self, seed, has, z, scale, *color):
        guest.call(0x101000 | 1, seed)
        now["collider"] = self.collider if has else 0
        guest.put(self.entity + 0x90, z)
        guest.put(self.its + 0x84, scale, *color)
        guest.call(0x395E80, self.attack)
        return [byte(self.collider + 0x8A), *self.ground()]

    def do_hit(self, kinds, which):
        hit, collider = room(0x100), room(0x90)
        guest.new_name(collider + 0x28, (b"", b"electrify", b"body")[which])
        guest.put(hit + 0x54, collider if which else 0)
        guest.put(hit + 0x64, kinds)
        guest.call(0x3ABEDC, room(0x1EC), self.entity, hit)
        return [word(hit + 0x64)]


def main():
    rng = random.Random("electric ground")
    a = rng.choice
    found = collections.Counter()
    ours = subprocess.Popen([os.environ["MSR_PROGRAM"]], stdin=subprocess.PIPE, stdout=subprocess.PIPE, text=True)

    def path(most=8):
        points, at, way = [], [rng.uniform(-3000, 3000), rng.uniform(-3000, 3000)], a((0, 1, 2, 3))
        for _ in range(rng.randrange(most)):
            points.append(tuple(at))
            angle, far = way * math.pi / 2 + a((0, 0, 0.3, 1.0)), a((0, 30, 35, 70, 100, rng.uniform(1, 900)))
            at = [at[0] + far * math.cos(angle), at[1] + far * math.sin(angle)]
            way += a((0, 1, -1))
        return [bits(each) for at in points for each in at]

    def color():
        return [NAN if rng.random() < 0.05 else bits(a((0, 0.4, 0.7, 1, 1.5, -0.5, rng.random()))) for _ in range(4)]

    def requests():
        uses = 0
        for _ in range(40):
            points = path()
            if rng.random() < 0.1 and points:
                points[rng.randrange(len(points))] = NAN
            yield "area", bits(a((0, 38, 62.5, rng.uniform(0, 200)))), int(len(points) > 4 and rng.random() < 0.5), len(points) // 2, *points
            points = path(a((3, 8, 40)))
            yield "places", bits(rng.uniform(-100, 100)), bits(a((1, 1, 0.5, 2))), len(points) // 2, *points
            yield "hit", rng.getrandbits(32), a((0, 1, 1, 2))
            if uses and rng.random() < 0.15:
                uses -= 1
                yield ("drop",)
            elif not uses or rng.random() < 0.1:
                uses += 1
                yield "use", rng.getrandbits(31)
            if not uses:
                continue
            how = a(("show", "attack", "attack"))
            if how == "show":
                count = a((0, 1, 20, 90, 399, 400, 401, 430)) if rng.random() < 0.3 else rng.randrange(30)
                yield "show", rng.getrandbits(31), bits(a((0.5, 1, 2, rng.uniform(0, 1.4)))), *color(), count, *(bits(rng.uniform(-9000, 9000)) for _ in range(3 * count))
            else:
                points = path(5)
                yield "area", bits(a((38, 62.5))), int(len(points) > 4 and rng.random() < 0.5), len(points) // 2, *points
                yield ("begins",)
                yield "event", rng.getrandbits(31), int(rng.random() < 0.9), bits(rng.uniform(-100, 100)), bits(a((0.5, 0.5, 1))), *color()[:3]
            for _ in range(rng.randrange(12)):
                yield ("step",)
            if rng.random() < 0.5:
                yield ("mine", *(int(rng.random() < 0.85) for _ in range(3)))
                floor = rng.uniform(-900, 900)
                for _ in range(3):
                    points = path(5)
                    yield ("falls", rng.getrandbits(31), bits(a((38, 62.5))), int(len(points) > 4 and rng.random() < 0.3), int(rng.random() < 0.8), bits(floor), bits(rng.uniform(-900, 900)), bits(a((floor, floor + 30, floor - 0.5, floor - 40))),
                           bits(rng.uniform(-100, 100)), bits(a((0.33, 1))), bits(a((-1, -1, 0.1))), bits(1 / 30), len(points) // 2, *points)
                    yield "meets", int(rng.random() < 0.8), int(rng.random() < 0.8), int(rng.random() < 0.2), bits(a((0, 0, 0, 1))), *(bits(rng.uniform(-3, 3)) for _ in range(3))
                yield "goes", int(rng.random() < 0.2)
            if rng.random() < 0.8:
                yield ("hide",) if how == "show" else ("ends", int(rng.random() < 0.9))

    count = 0
    for _ in range(30):
        theirs = Original()
        print("new", file=ours.stdin, flush=True), ours.stdout.readline()
        for what, *given in requests():
            wanted = theirs.do(what, *given)
            print(what, *(f"{each:x}" for each in given), file=ours.stdin, flush=True)
            got = ours.stdout.readline().strip()
            count += 1
            found[what] += 1
            found[f"{what}: something"] += len(wanted.split()) > 60
            if wanted != got:
                one, other = wanted.split(), got.split()
                where = next((i for i, (x, y) in enumerate(zip(one, other)) if x != y), min(len(one), len(other)))
                raise SystemExit(f"request {count}: {what} {given[:12]}\n  {len(one)} and {len(other)} values, the first apart at {where}\n  original {one[where:where + 12]}\n  ours     {other[where:where + 12]}")
    for case in ("area", "places: something", "use: something", "drop", "show: something", "step: something", "event: something", "ends", "hit", "mine", "falls: something", "meets", "goes"):
        if found[case] < 30:
            raise SystemExit(f"hardly any case of {case}: {found}")
    print(f"{count} requests alike: {found['area']} areas, {found['places']} lines with sparks, {found['use']} times taken into use, {found['event']} attacks, {found['falls: something']} giant mines at the ground, {found['step']} steps, {found['hit']} hits")


if __name__ == "__main__":
    main()
