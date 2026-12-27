#!/usr/bin/env python3
"""The shared pool of small pictures, ours (src/game/graphics/picture_pool.h) against the original's: how a group is made with its random colors (0x14CFB0, the pool 0x189320), and how its pictures are set (0x2DB66C,
0x1C6904, 0x2DB3C4, 0x1C68C4, 0x416A8C, 0x1C6960) and take their steps (0x3A8108, 0x2DB6FC, 0x2DB3E4, 0x4168B4, 0x5AA8C0): strips, movements, fades and what they hang on, drawn, NaN among them. All that a picture and
what is drawn of it keep is compared bit by bit after each request.

Stood in for: the texture (0x1B17B8, 0x587078), the shader's file, the pass (0x19B1B4), and who is asked at a strip's or a movement's end. Not covered: a time, a length or a speed that never ends (the original hangs), and
lists of a movement that are too short. Run by the test ledger (docs/testing.md), which sets MSR_PROGRAM."""
import collections
import math
import os
from pathlib import Path
import random
import struct
import subprocess
import sys

sys.path.insert(0, str(Path(__file__).resolve().parent))
import life as base  # noqa: E402, F401
from life import bits, byte, guest, room, uc, word  # noqa: E402

THINGS, PICTURE, DRAWN = 4, 0xE4, 0x24
STRIP_ENDED, MOVEMENT_ENDED = guest.RETURN + 0x980, guest.RETURN + 0x984
POOL, TEXTURE = 0x76F2A4, 0x587078
found = collections.Counter()
told, stays, now = [], [0, 0], {}


def ended(what, things, which):
    found[f"{what} ended, {'stays' if stays[which] else 'goes on'}"] += 1
    told.append(f"{what} {(guest.arg(1) - guest.arg(0)) // PICTURE:x} {now[things].index(guest.arg(2)) + 1:x}")
    return stays[which]


for at, its in {STRIP_ENDED: lambda: ended("strip", "strips", 0), MOVEMENT_ENDED: lambda: ended("movement", "movements", 1), 0x1B17B8: lambda: 1, TEXTURE: lambda: 0, 0x19B1B4: lambda: 0, 0x1B2EBC: lambda: guest.new_name(guest.arg(0), b""),
                **{each: lambda: 0 for each in (0x19446C, 0x193768, 0x19366C, 0x54A440, 0x1D95E4, 0x1B4818, 0x2FE4A0, 0x193518, 0x193478, 0x19E2B8, 0x1B28E8, 0x193B78)}}.items():
    if at in guest.HOOKS:
        uc.hook_del(guest.HOOKS.pop(at))
    guest.CALLED[at] = its
    guest.HOOKS[at] = uc.hook_add(guest.UC_HOOK_CODE, guest.at_call, begin=at, end=at)


def flags(at, *values):
    uc.mem_write(at, bytes(values))


def real(*values):
    for i, value in enumerate(values):
        uc.reg_write(guest.arm.UC_ARM_REG_S0 + i, value)


class Original:
    def __init__(self):
        guest.begin()
        guest.put(0x70B530, 0x400, 1)                          # as many as the sprites' indices are for (0x1D5850)
        guest.put(0x76F2D8, 1), guest.put(0x76F334, 1)         # the resources and the shaders
        for i in range(4):
            guest.put(0x777C68 + 20 * i, 0x3F800000)           # the joint, by a static constructor
        guest.put(0x7090A0, 0x3F800000, 0x3F800000)            # by a static constructor (0x5F0BE0)
        self.pool, graphics, listed = room(0x94), room(0x220), room(0x40)
        guest.call(0x189320, self.pool)
        guest.put(POOL, self.pool), guest.put(0x76F360, graphics), guest.put(graphics + 0x210, listed)
        guest.put(listed + 4, guest.ALLOCATOR), guest.put(listed + 0x10, room(4), 1, 1)
        for things, size in (("strips", 0x20), ("movements", 0x68), ("carriers", 0x80), ("entities", 0x1C8)):
            now[things] = [room(size) for _ in range(THINGS)]
        self.group = 0

    def which(self, at, things):
        return now[things].index(word(at)) + 1 if word(at) else 0

    def one(self, which, things):
        return now[things][which - 1] if which else 0

    def picture(self, at):
        drawn = word(at + 0xC)
        return [word(at + 0x10), self.which(at + 8, "carriers"), byte(at + 0x14), byte(at + 0x15), *guest.words(at + 0x18, 3), byte(at + 0x24), self.which(at + 0x28, "strips"), self.which(at + 0x2C, "strips"),
                word(at + 0x30), word(at + 0x38), self.which(at + 0x44, "movements"), word(at + 0x48), self.which(at + 0x4C, "movements"), byte(at + 0x50), *guest.words(at + 0x54, 6), byte(at + 0x6C), word(at + 0x70),
                byte(at + 0x7C), *guest.words(at + 0x80, 2), *guest.words(at + 0x98, 18), byte(at + 0xE0), *guest.words(drawn, 7), *uc.mem_read(drawn + 0x1C, 5)]

    def item(self, held):
        item = word(held + 0xEC)
        return [byte(held + 0xDF), byte(held + 0xE1), word(item + 0x21C), *guest.words(item + 0x24C, 3), *guest.words(item + 0x258, 3), *guest.words(item + 0x2B4, 4), byte(item + 0x2F6), word(item + 0x20C),
                word(item + 0x1B4), byte(item + 0x1FA), byte(item + 0x1FB), *guest.words(word(item + 0x1BC), 3)]

    def pictures(self):
        return [each for i in range(self.count) for each in self.picture(self.first + PICTURE * i)]

    def do(self, what, *given):
        told.clear()
        its = list(given)
        out = getattr(self, "do_" + what)(*its)
        return " ".join([*told, *(f"{each:x}" for each in out or [])])

    def do_add(self, seed, texture, count, *rest):
        guest.call(0x101000 | 1, seed)
        name, given = room(4), room(0x3C)
        guest.new_name(name, b"some/texture" if texture else b"")
        guest.put(given, count, *rest[:11], rest[11], 0)
        flags(given + 0x38, *rest[12:])
        guest.call(0x14CFB0, self.pool, name, given)
        number = uc.reg_read(guest.R[0])
        guest.call(0x103580 | 1)
        out = [number, uc.reg_read(guest.R[0])]
        if number != 0xFFFFFFFF:
            guest.call(0x1C8ED8, self.pool, number)
            self.group = group = uc.reg_read(guest.R[0])
            self.count, self.first = guest.words(group + 4, 2)
            out += [word(group), byte(group + 0x14), *self.item(word(group + 0xC)), *self.pictures()]
            if count % 2:
                guest.put(group + 0x18, self.first, STRIP_ENDED, self.first, MOVEMENT_ENDED)
        return out

    def do_strip(self, which, number, *rest):
        guest.put(at := now["strips"][which], guest.name(b"strip%d" % number), *rest)

    def do_movement(self, which, number, loops, frames, has, *rest):
        at = now["movements"][which]
        uc.mem_write(at, bytes(0x68))
        guest.put(at, guest.name(b"movement%d" % number), loops)
        rows = [rest[i:i + 6] for i in range(0, len(rest), 6)]
        lists = [b"".join(struct.pack("<3I", *row[:3]) for row in rows), b"".join(struct.pack("<I", row[3]) for row in rows), bytes(row[5] for row in rows), b"".join(struct.pack("<I", row[4]) for row in rows)]
        for i, (offset, data) in enumerate(zip((8, 0x20, 0x38, 0x50), lists)):
            if i == 0 or has >> (i - 1) & 1:
                guest.put(at + offset, kept := room(len(data)), frames)
                uc.mem_write(kept, data)

    def do_carrier(self, which, has_entity, x, y, z, shown, scale, *rest):
        at, entity = now["carriers"][which], now["entities"][which]
        for i, each in enumerate((x, y, z)):
            guest.put(entity + 0x70 + 0x10 * i, each)
        guest.put(at + 4, entity if has_entity else 0)
        flags(at + 0x14, shown)
        guest.put(at + 0x18, scale, *rest[:3])
        flags(at + 0x28, rest[3])
        guest.put(at + 0x64, *rest[4:])

    def do_stays(self, *both):
        stays[:] = both

    def do_step(self, delta):
        held = word(self.group + 0xC)
        real(delta)
        guest.call(0x3A8108, self.pool)
        item = word(held + 0xEC)
        return [word(item + 0x218), int(word(item + 0x214) == word(self.group + 0x10)), byte(held + 0xE3), *self.pictures()]

    def of_one(self, which, address=0, *arguments):
        at = self.first + PICTURE * which
        if address:
            guest.call(address, at, *arguments)
        guest.call(0x5AA89C, at)
        return [uc.reg_read(guest.R[0]), *self.picture(at)]

    def do_reset(self, which):
        return self.of_one(which, 0x2DB66C)

    def do_place(self, which, *place):
        guest.put(at := room(12), *place)
        return self.of_one(which, 0x1C6904, at)

    def do_turn(self, which, turn):
        return self.of_one(which, 0x2DB3C4, turn)

    def do_show(self, which, strip, frame):
        return self.of_one(which, 0x1C68C4, self.one(strip, "strips"), frame)

    def do_move(self, which, factor, movement, frame, how):
        real(factor)
        guest.call(0x416A8C, self.first + PICTURE * which + 0x3C, self.one(movement, "movements"), frame, how)
        return self.of_one(which)

    def do_fade(self, which, seconds, *rest):
        guest.put(at := room(0x20), *rest[:8])
        guest.put(guest.STACK_TOP - 64, rest[9])
        real(seconds)
        return self.of_one(which, 0x1C6960, at, at + 0x10, rest[8])

    def do_set(self, which, carrier, own, shown, steps, strip, size, movement, factor):
        at = self.first + PICTURE * which
        guest.put(at + 8, self.one(carrier, "carriers")), flags(at + 0x7C, own), flags(at + 0x14, shown, steps), guest.put(at + 0x28, self.one(strip, "strips"))
        guest.put(at + 0x38, size), guest.put(at + 0x44, self.one(movement, "movements"), factor)
        return self.of_one(which)


def main():
    rng = random.Random("picture pool")
    ours = subprocess.Popen([os.environ["MSR_PROGRAM"]], stdin=subprocess.PIPE, stdout=subprocess.PIPE, text=True)
    theirs = Original()
    a, done = rng.choice, []

    def ask(what, *given):
        done.append((what, *(f"{each:x}" for each in given)))
        print(*done[-1], file=ours.stdin, flush=True)
        mine, expected = ours.stdout.readline().split(), theirs.do(what, *given).split()
        if mine != expected:
            where = next((i for i, (x, y) in enumerate(zip(mine, expected)) if x != y), min(len(mine), len(expected)))
            sys.exit(f"request {len(done)} differs at word {where} of {len(expected)}: theirs {expected[where:where + 8]}, ours {mine[where:where + 8]}\n  " + "\n  ".join(" ".join(each)[:300] for each in done[-8:]))
        return expected

    some = lambda *of: bits(a(of) if rng.random() < 0.99 else math.nan)   # noqa: E731
    part = lambda: some(0, 1, rng.uniform(0, 1), rng.uniform(-0.5, 1.5))   # noqa: E731
    place = lambda: [some(0, rng.uniform(-900, 900)) for _ in range(3)]   # noqa: E731
    flag = lambda chance=0.5: int(rng.random() < chance)   # noqa: E731

    def strip(which):
        columns = a((1, 4, 8))
        ask("strip", which, rng.randrange(3), rng.randrange(1, 12), rng.randrange(columns), rng.randrange(3), flag(), a((0, 1, 20, 127, 200, 0x114, 0xFFFFFFE0)), a((0, 1, 20, 127, 0xFFFFFFE0)), some(1, 1, 0, 0.5, 2.3))

    def movement(which):
        frames = rng.randrange(1, 12)
        ask("movement", which, rng.randrange(3), flag(), frames, rng.randrange(8), *(each for _ in range(frames) for each in (*place(), some(1, 1, 1.0005, 0.5, 1.7, 0, -1, 9), part(), rng.randrange(256))))

    def carrier(which):
        ask("carrier", which, flag(), *place(), flag(0.9), some(1, 1, 0.5, 2), *place(), rng.randrange(256), *place())

    for turn in range(36):
        jitter = lambda: some(0, 0, -1, 1, 0.2, rng.uniform(0, 1))   # noqa: E731
        its = [rng.randrange(1 << 32), flag(0.95), a((1, 2, 3, 6, 7)), a((1, 4, 8)), a((1, 2, 3)), *(part() for _ in range(4)), jitter(), *(jitter() for _ in range(4)), flag(), flag(), flag(), flag(0.95)]
        if turn % 12 == 5:
            its[2 + turn // 12 % 3] = 0
        if turn % 20 == 7:
            its[2], its[1] = 1100, 1                           # more than are drawn at once
        made = ask("add", *its)
        found["none made" if made[0] == "ffffffff" else "made"] += 1
        if made[0] == "ffffffff" or its[2] > 1000:
            continue
        for which in range(THINGS):
            strip(which), movement(which), carrier(which)
        for _ in range(150):
            which = rng.randrange(its[2])
            what = a(("reset", "place", "turn", "show", "show", "move", "move", "fade", "set", "set", "thing", "stays"))
            if what == "thing":
                a((strip, movement, carrier))(rng.randrange(THINGS))
            elif what == "stays":
                ask(what, flag(), flag())
            else:
                ask(what, which, *{"reset": lambda: (), "place": place, "turn": lambda: (rng.randrange(256),), "show": lambda: (rng.randrange(THINGS + 1), rng.randrange(14)),
                                   "move": lambda: (some(1, -1, 0, 2.5), rng.randrange(THINGS + 1), rng.randrange(14), rng.randrange(4)),
                                   "fade": lambda: (some(0.2, 0.1, 0, 1 / 30), *(part() for _ in range(8)), flag(), flag()),
                                   "set": lambda: (a((0, 0, *range(1, THINGS + 1))), flag(), flag(0.85), flag(0.9), rng.randrange(THINGS + 1), some(1, 1, 1.0009, 0.9985, 0.5, 1.8, 3), rng.randrange(THINGS + 1), some(0, 1, 2))}[what]())
            for _ in range(rng.randrange(3)):
                ask("step", bits(a((1 / 60, 1 / 30, 1 / 30, 0.11, 0))) if rng.random() < 0.997 else bits(math.nan))
                found["steps"] += 1
    ours.stdin.close()
    if ours.wait():
        sys.exit(f"ours ended with {ours.returncode}")
    for each in ("made", "none made", *(f"{what} ended, {how}" for what in ("strip", "movement") for how in ("stays", "goes on"))):
        if found[each] < 3:
            sys.exit(f"hardly any case of {each}: {found}")
    print(", ".join(f"{each}: {count}" for each, count in sorted(found.items())))


if __name__ == "__main__":
    main()
