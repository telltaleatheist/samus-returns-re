#!/usr/bin/env python3
"""What Samus's free aim goes to by itself, ours (CAimComponent::asked_angle, src/game/world/auto_aim.cpp) against the original's: 0x5A7CE8 with 0x5A65C0, 0x5A68C8,
0x5A82F8, 0x5A7C48 and 0x5A7B7C, asked as she fires and as she only aims, and 0x2A1858, by which she fires.

She stands or plays an action of the free aim, with a drawn model and its "DC_Shot". About the way that she aims are up to nine drawn colliders: boxes, circles and upright
capsules, on the layers that count, on the one that isn't aimed at and on others, of creatures and of things, two of one creature now and then, in the level's space. After each
question everything that the aim keeps of it is compared.

Stood in for in the original: whether a creature is on the screen (0x1BE718), which is drawn, and what a class is (0x1EB828). The laser's own question (0x29F608) is aim_laser.py's.
Run by the test ledger (docs/testing.md), which sets MSR_PROGRAM."""
import math
import os
import random
import struct
import subprocess
import sys

import samus_walks as walks
from samus_walks import actions, floats, guest, movements, real, word

ENEMY, NO_AUTO_AIM = 0x80, 0x1000
SHAPES = 0x1D1A40, 0x1D1AD0, 0x1D1B04                                   # their constructors: a box, a circle, a capsule
found = movements.found


class Original(movements.Original):
    seen = parts = ()
    lines_asked = 0

    def do(self, what, a, b, more):
        if what != "&":
            return super().do(what, a, b, more)
        aim = self.real_aim
        put, creatures = self.given(a, b, more)
        now, self.lines_asked = word(aim + 0x38), 0
        if b & 4:
            guest.put(aim + 0x38, aim + 0x90)                          # the free aim's state
            guest.call(0x2A1858, aim, 0)
        else:
            movements.with_float(-1)
            guest.call(0x5A7CE8, aim, aim + 0x1B4, 0x17 if b & 1 else 6)
        guest.put(aim + 0x38, now)
        whom = word(aim + 0x1F4) and word(word(aim + 0x1F4) + 8)
        said = "near" + movements.bits(*guest.words(aim + 0x1B4, 3), *guest.words(aim + 0x1CC, 6), creatures.index(whom) + 1 if whom else 0, *guest.words(aim + 0x1F8, 3),
                                       *guest.words(aim + 0x21C, 6), word(aim + 0x100))
        self.gone(put)
        return [*self.lines(), said]

    def given(self, count, bits, more):
        """What the aim has before it is asked, and who is about."""
        aim = self.real_aim
        its = word(aim + 0xFC)
        aims, rest = more[:64], more[64:]
        numbers = struct.unpack("<16I", aims)
        guest.put(its + 0x34, numbers[0])
        guest.put(aim + 0x1AC, *numbers[1:3])
        guest.put(aim + 0x104, *numbers[3:6])
        guest.put(aim + 0x15C, *numbers[6:10])
        guest.put(aim + 0x1B4, *numbers[10:13])
        guest.put(aim + 0x1F4, 0)                                      # the creatures of the last question are gone
        guest.uc.mem_write(aim + 0x1A8, bytes([bits >> 1 & 1]))
        return self.stand(count, rest)

    def stand(self, count, rest):
        """The colliders and whose they are, in the level's space."""
        self.seen, self.parts, put, creatures = set(), set(), [], []
        for i in range(count):
            kind, layers, bits, *of_it = struct.unpack("<10I", rest[40 * i:40 * i + 40])
            if not bits & 16 or not creatures:
                creatures.append(self.room(f"creature {i}", 0x1C8))
                guest.put(creatures[-1] + 0x70, of_it[0])
                guest.put(creatures[-1] + 0x16C, creatures[-1] if bits & 2 else 0)
                guest.put(creatures[-1] + 0x124, walks.handle_of(creatures[-1]))
                self.seen |= {creatures[-1]} if bits & 4 else set()
            part, collider, shape = self.room(f"part {i}", 0x94), self.room(f"collider {i}", 0x90), self.room(f"shape {i}", 0x54)
            guest.put(part + 8, creatures[-1])
            guest.call(0x1D279C, collider)
            guest.call(SHAPES[kind], shape)
            guest.put(shape + 0x44, *of_it[3:3 + (4, 3, 4)[kind]])
            guest.put(collider + 0x74, shape)
            guest.put(collider + 0x88, layers)
            guest.put(collider + 0x34, *movements.LEVEL_BITS[:3], of_it[0], *movements.LEVEL_BITS[4:7], of_it[1], *movements.LEVEL_BITS[8:11], of_it[2])
            guest.uc.mem_write(collider + 0x8C, bytes([bits >> 3 & 1]))
            guest.uc.mem_write(collider + 0x8A, bytes([bits >> 5 & 1]))
            guest.uc.mem_write(collider + 0x8E, b"\1")
            guest.put(collider + 8, part)
            self.parts |= {part} if bits & 1 else set()
            guest.call(0x1B44D4, self.space(0), collider)
            put.append(collider)
        guest.call(0x1D2248, self.space(0))
        return put, creatures

    def gone(self, put):
        for collider in put:
            guest.call(0x1D1EC0, self.space(0), collider)
        guest.call(0x1D2248, self.space(0))


movements.LEVEL_BITS = [0x3F800000, 0, 0, 0, 0, 0x3F800000, 0, 0, 0, 0, 0x3F800000, 0]
movements.Original = Original


def is_a():
    return int(guest.arg(1) == walks.COLLIDING and guest.arg(0) in movements.current.parts) or walks.is_a()


def about_the_way(rng, count, came, angle, cone, width):
    creatures = b""
    for _ in range(count):
        kind, big = rng.randrange(3), rng.choice((5, 20, 45))
        far, beside = rng.choice((60, 150, 210, 300, 500, 900, 1490, 1600, 2400)) * rng.uniform(0.8, 1.1), rng.choice((0, 0, 20, 32, 45, 60, 90, 200)) * rng.choice((1, -1)) + rng.uniform(-3, 3)
        if count < 3 and rng.random() < 0.4:                               # its edge alone comes into the cone
            beside = math.copysign(min(1, far / cone) * width + big * rng.uniform(0.2, 1.1), beside)
        x, y = came[0] + math.cos(angle) * far - math.sin(angle) * beside, came[1] + math.sin(angle) * far + math.cos(angle) * beside
        size = ((-big, -big / 2, big, big), (0, 0, big, 0), (0, big, big, big / 2))[kind]
        layers = rng.choice((ENEMY, ENEMY, ENEMY, ENEMY, ENEMY, ENEMY | 0x40, NO_AUTO_AIM, ENEMY | NO_AUTO_AIM, 0x40, 1))
        bits = sum(bit for bit, chance in ((1, 0.93), (2, 0.9), (4, 0.85), (8, 0.5), (16, 0.15), (32, 0.95)) if rng.random() < chance)
        creatures += struct.pack("<3I", kind, layers, bits) + floats(x, y, rng.choice((0, 0, 7)), *size)
    return creatures


def ask(rng, both):
    """One question. The creatures stand about the way from her muzzle at the angle that the stick asks for."""
    original = both.original
    aim, entity = original.real_aim, original.entity
    angle = rng.choice((rng.uniform(-math.pi, math.pi), math.pi / 4 * rng.randrange(8)))
    strength = rng.choice((1, 1, 1, 0.5, 0.34, 0.32, 0))
    pointed = strength * math.cos(angle), strength * math.sin(angle)
    length, width, cone = rng.choice(((2500, 50, 210), (1500, 30, 210), (800, 60, 100), (300, 5, 400)))
    side = rng.choice((1, -1)) * math.pi / 2
    closed = (rng.uniform(0, 6), rng.uniform(0, 6)) if rng.random() < 0.2 else (-1, -1)
    how = rng.choice((3, 3, 3, 3, 3, 7, 7, 2, 2, 1))
    whole = math.acos(max(-1, min(1, math.cos(angle) * (1 if side > 0 else -1))))
    whole = 2 * math.pi - whole if math.sin(angle) < 0 else whole
    off = rng.choice((0, 0.0005, -0.0005, 0.001, 0.3, -0.3, rng.uniform(-1, 1), math.nan if not how & 1 else 0))
    asked = rng.choice((whole, whole + off, whole + 0.001, whole - 0.001, whole + rng.uniform(-0.5, 0.5), whole - 2 * math.pi, rng.uniform(0, 6.3), math.nan if not how & 1 else 0))
    came = [0.0] * 3
    if original.asked_once:
        came = [real(aim + 0x1F8 + 4 * i) for i in range(3)]              # her muzzle, as it was last
    if not how & 1 and rng.random() < 0.04:
        pointed = (math.nan, 0.5)
    count = rng.choice((0, 1, 1, 2, 2, 3, 5, 9)) if how & 1 else 0
    creatures = about_the_way(rng, count, came, angle, cone, width)
    if rng.random() < 0.3:
        both.do("f", more=floats(0, rng.choice((1, -1)) * math.pi / 2, 0))
    other = [each * rng.choice((1, 1, 0.9)) for each in pointed]
    both.do("&", count, how, floats(length, width, cone, side, *closed, *(pointed + tuple(other) if how & 1 else tuple(other) + pointed), off, off, asked, 0, 0, 0) + creatures)
    original.asked_once = True
    found["asked as she fires"] += how & 1
    found["asked as she only aims"] += not how & 1
    if how & 1:
        turned, target = real(aim + 0x1B4), any(real(aim + 0x1D8 + 4 * i) for i in range(3))
        whom = word(aim + 0x1F4) != 0
        found["turned to one beside"] += whom and abs(turned) > 0.001
        found["straight at one already"] += target and not whom
        found["found none among some"] += count > 0 and not target
        if original.lines_asked > 1:                                      # straight ahead first, then one of the cone's edges
            found["beside the cone, met by its edge" if whom else "beside the cone, passed over"] += 1
        found["fired at one"] += how & 4 > 0 and whom
    else:
        found["what she had turned went on going"] += off == off and off != 0 and real(aim + 0x1B4) not in (0, off)
        found["what she had turned was kept"] += off == off and abs(off) > 0.002 and abs(real(aim + 0x1B4) - off) < 1e-6
        found["what she had turned was gone"] += off == off and abs(off) > 0.002 and real(aim + 0x1B4) == 0


def main(rng):
    walks.with_her_gun()
    guest.CALLED[0x1EB828] = is_a
    guest.CALLED[0x1BE718] = lambda: int(guest.arg(0) in movements.current.seen)
    guest.HOOKS[0x1BE718] = guest.uc.hook_add(guest.UC_HOOK_CODE, guest.at_call, begin=0x1BE718, end=0x1BE718)

    def asks_line(*_):
        if 0x5A68C8 <= guest.uc.reg_read(guest.arm.UC_ARM_REG_LR) < 0x5A72A8:
            movements.current.lines_asked += 1
    guest.uc.hook_add(guest.UC_HOOK_CODE, asks_line, begin=0x20B438, end=0x20B438)
    actions.PLAYED[:] = [f"{each}.bcskla" for each in "abcdefghijklmn"]
    Original.asked_once = False

    def questions(rng, both, *_, **__):
        both.do("Y", more=floats(0.4, 1, 0.45, 0.45, 15.7))
        movements.start(both, None, (rng.uniform(-300, 200), 100, 0), rng.choice((1, -1)))
        for i in range(260):
            if i == 0 or rng.random() < 0.1:
                its = rng.choice(walks.FREELY[:4]).encode() + b"\0"
                both.do("P", 0, len(its), its)
            ask(rng, both)
    walks.shoots = lambda rng, both, *rest, **more: questions(rng, both) or (lambda *_: None)
    walks.walked = lambda *_, **__: None
    walks.drawn(rng, aimed=True, freely=True, fires=True)
    for each in ("turned to one beside", "straight at one already", "found none among some", "beside the cone, met by its edge", "beside the cone, passed over", "fired at one", "what she had turned went on going", "what she had turned was kept",
                 "what she had turned was gone"):
        if found[each] < 20:
            raise SystemExit(f"hardly any {each}: {movements.summary()}")
    return movements.summary()


if __name__ == "__main__":
    actions.classes_wanted()
    movements.ours = subprocess.Popen([os.environ["MSR_PROGRAM"]], stdin=subprocess.PIPE, stdout=subprocess.PIPE)
    print(main(random.Random("near")))
