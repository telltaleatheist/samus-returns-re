#!/usr/bin/env python3
"""What is seen of the five beams' shots, ours (src/game/combat/shot_pictures.h, src/game/graphics/billboards.h) against the original's: the numbers it is set up
with (0x117F34), how those of three beams grow and fade (0x5AB7C8, 0x5AB830, 0x5AB920, 0x5ABA34, 0x5ABAB0), the lists that the step of all shots fills (0x273E94, 0x595DD0, 0x59613C) and hands over (0x13E1FC), what a shot keeps of them, and the corners
made of them (0x587194, 0x5872D8, the turns 0x1E94F4). All bit by bit.

"shots": Samus's shots, charged ones and those of the Beam Burst too, among drawn shapes, as in shots.py, which has the rest of it. "corners": drawn pictures, mirrored,
of no size, turned and not. "boxes": pictures that are on all sides of a box (0x155810), as many as fit and more. With all, the material that they are drawn in (0x174B44, 0x1729D4) and what is told to it. Stood in for: the pass's object made from a
texture (0x141F70: one without a texture and without a pass), the shader's file and the buffers for the chip.
Run by the test ledger (docs/testing.md), which sets MSR_PROGRAM."""
import os
import random
import struct
import subprocess
import sys

import shots
from shots import MOST, SHOT, bits, byte, floats, guest, space, uc, word, words

BEAMS, LOOKS, ROOM = 5, 3, 125
BOXES = 40                                                   # as many as the blocks that the Scan Pulse shows
PICTURED = [(beam, look) for beam in range(BEAMS) for look in range(LOOKS) if beam > 1 or look < 2]   # the others have no pictures
ready, corners_drawn = [], 0


def hand_out():
    guest.put(guest.arg(2), ready.pop())
    return word(guest.arg(2))


def room_for_corners():
    at = guest.arg(0) + guest.arg(1) * 0x14
    if not word(at + 0x228):
        guest.put(at + 0x228, guest.allocate(word(guest.arg(0) + 0x21C) * 0xC0))
    guest.put(at + 0x220, guest.allocate(0x60), guest.allocate(0x60))
    uc.mem_write(at + 0x230, b"\1")
    return 0


def count_corners():
    global corners_drawn
    corners_drawn = guest.arg(1) // 6 * 4
    return 0


SET_UP = 0x117F34
for at in (0x595DD0, 0x59613C, SET_UP):
    uc.hook_del(guest.HOOKS.pop(at))
for at, its in {0x141F70: hand_out, 0x5870A8: room_for_corners, 0x1B493C: count_corners, 0x1BEDB4: lambda: guest.allocate(guest.arg(0)),
                **{each: lambda: 0 for each in (0x19446C, 0x193768, 0x19366C, 0x54A440, 0x1D95E4, 0x1B4818, 0x2FE4A0, 0x193518, 0x193478,
                                             0x19E2B8, 0x1B2EBC, 0x1D0DD4, 0x1B3180, 0x1B28E8, 0x193B78, 0x1B17B8)}}.items():
    guest.CALLED[at] = its
    guest.HOOKS[at] = uc.hook_add(guest.UC_HOOK_CODE, guest.at_call, begin=at, end=at)


class Original(shots.Original):
    def __init__(self, walls, cameras):
        later = uc.hook_add(guest.UC_HOOK_CODE, guest.at_call, begin=SET_UP, end=SET_UP)   # which making the shots calls: here it is a step
        super().__init__(walls, cameras)
        uc.hook_del(later)
        guest.put(0x70B530, 0x400, 1)                          # as many as the sprites' indices are for (0x1D5850)
        guest.put(0x76F2D8, 1), guest.put(0x76F334, 1)         # the resources and the shaders
        for i in range(4):
            guest.put(0x777C68 + 20 * i, 0x3F800000)           # the joint, by a static constructor
        guest.put(0x7090A0, 0x3F800000, 0x3F800000)            # by a static constructor (0x5F0BE0)
        self.on = False

    def item_lines(self, held):
        item = word(held + 0xEC)
        yield "item" + bits(byte(held + 0x10 + 0xCF), byte(held + 0x10 + 0xD1), word(item + 0x21C), *words(item + 0x24C, 3), *words(item + 0x258, 3), *words(item + 0x2B4, 4),
                            *words(item + 0x2D4, 8), *words(item + 0x2C4, 4), byte(item + 0x2F4), byte(item + 0x2F6))
        material = item + 0x140
        yield "material" + bits(word(material + 0xC), word(material + 0x64), *words(material + 0x6C, 4), *words(word(material + 0x7C), 3), *uc.mem_read(material + 0xB8, 5), byte(material + 0xBE),
                                *uc.mem_read(material + 0x3F, 12), word(material + 0x4C) == item + 0x264, *words(item + 0x268, 9))
        yield "node" + bits(word(item + 0x200) == item + 0x48, word(item + 0x204) == material, *words(item + 0x208, 2), byte(item + 0x211), *words(word(word(item + 0x54)), 12))

    def picture(self, at):
        return bits(*words(at, 7), *uc.mem_read(at + 0x1C, 5))

    def filled(self, held, fill=True):
        global corners_drawn
        item = word(held + 0xEC)
        count = word(item + 0x218)
        yield "given" + bits(count)
        yield from ("picture" + self.picture(word(item + 0x214) + 0x24 * i) for i in range(count))
        corners_drawn, fresh = 0, byte(item + 0x2F7)
        guest.call(0x580BCC, held + 0x10)
        its = word(item + 0x228 + 0x14 * word(item + 0x248))
        shots.found["corners", "some" if corners_drawn else "none"] += 1
        if fresh:
            yield "seen" + bits(corners_drawn // 4 * 6, word(item + 0x48) != 0, word(word(item + 0x54) + 4) != 0, byte(item + 0x210))
        for i in range(corners_drawn):
            yield "corner" + bits(*words(its + 0x30 * i, 12))

    def all_held(self):
        return [word(self.shots + list_at + 4 * (3 * beam + look)) for beam, look in PICTURED for list_at in (0xA8, 0xE4)]

    def do(self, what, which, a, b, more):
        if what == "P":
            guest.call(0x101000 | 1, 1)
            for _ in range(2 * BEAMS * LOOKS):
                held = self.room(0xF0)
                guest.call(0x1733DC, held, 0)
                guest.call(0x174B44, word(held + 0xE8))
                ready.append(held)
            guest.call(SET_UP, self.shots)
            self.on = True
            lines = [line for held in self.all_held() for line in self.item_lines(held)]
            for beam, look in PICTURED:
                at = self.shots + 0x13D88 + 0xCC * beam + 0x44 * look
                parts, count = words(at, 2)
                lines.append("look" + bits(count, *words(at + 0x14, 4), *words(at + 0x34, 2)))
                lines += ["part" + bits(*words(parts + 0x34 * i, 7), *words(parts + 0x34 * i + 0x20, 5)) for i in range(count)]
                if word(at + 0x3C):
                    lines.append("grows" + bits(*words(word(at + 0x40), 24)))
            return lines + ["begins" + bits(*uc.mem_read(self.shots + 0x120 + 0x1194 * i + 0x24 * j + 0x1C, 2)) for i in range(9) for j in range(ROOM)]
        if what == "G":
            held = self.all_held()[which]
            item = word(held + 0xEC)
            if b & 2 and not word(item + 0x2AC):
                guest.put(item + 0x2AC, 1)
                guest.call(0x155810, item, BOXES)
            uc.mem_write(item + 0x24C, more[:12])
            uc.mem_write(item + 0x2B4, more[12:28])
            uc.mem_write(item + 0x2F6, bytes([b & 1]))
            self.drawn = self.room(len(more))
            uc.mem_write(self.drawn, more[28:])
            guest.call(0x13E1FC, item, self.drawn, a)
            uc.mem_write(held + 0xE3, b"\1")
            return list(self.filled(held))
        lines = super().do(what, which, a, b, more)
        if what == "T" and self.on:
            for i in self.flying():
                at = word(self.shots) + SHOT * i
                kept = word(at + 0x104)
                lines.append(f"kept {i}" + bits(kept))
                lines += ["picture" + self.picture(at + 0x108 + 0x24 * j) for j in range(5) if kept >> j & 1]
            for held in self.all_held():
                lines += self.filled(held)
        return lines


space.Original = Original


def fly(rng):
    for turn in range(3):
        both = shots.walls(rng, *((rng.randrange(-1500, 1500), rng.randrange(-1500, 1500), 200, 100) for _ in range(8)))
        both.do("P")
        for i in range(150):
            shots.shooter(both, (0, 0, 0), tag=0)
            if rng.random() < (0.5, 0.9, 0.05)[turn]:
                how = rng.choice((0, 0, 0, shots.CHARGED, shots.THREE))
                along = shots.direction(rng)
                both.do("F", 0, rng.randrange(BEAMS), how, floats(rng.uniform(-90, 90), rng.uniform(-90, 90), rng.choice((0, 5)), *along, 0, 0, 0))
            both.do("T", more=floats(rng.choice(shots.STEPS)))
        both.do("E")
        both.do("T", more=floats(1 / 30))                      # none is left to be seen, and then none is told of again
        both.do("T", more=floats(1 / 30))
    # A time that is no number: they never stop growing.
    both = shots.walls(rng, (9000, 0, 1, 1))
    both.do("P")
    shots.shooter(both, (0, 0, 0), tag=0)
    for beam in range(BEAMS):
        both.do("F", 0, beam, 0, floats(0, 50 * beam, 0, *shots.direction(rng), 0, 0, 0))
    for step in (1 / 30, float("nan"), 1 / 30):
        both.do("T", more=floats(step))
    # As many as there are.
    both = shots.walls(rng, (9000, 0, 1, 1))
    both.do("P")
    shots.shooter(both, (0, 0, 0))
    for i in range(MOST):
        both.do("F", 0, 0, 0, floats(0, 0, 0, *shots.direction(rng), 0, 0, 0))
    both.do("T", more=floats(1 / 60))


def corners(rng, boxes=False):
    both = shots.walls(rng, (9000, 0, 1, 1))
    both.do("P")
    size = lambda: rng.choice((*(() if boxes and i % 2 else (0,)), 1, -1, 127, -128, rng.randrange(-128, 128)))   # noqa: E731
    for i in range(24 if boxes else 120):
        count = rng.choice((1, 3, BOXES - 1, BOXES, BOXES + 1) if boxes else (0, 1, 3, 30, ROOM, ROOM + 1))
        flat = 1e30 if i % 40 == 39 else 1
        pictures = b"".join(floats(*(rng.uniform(-9000, 9000) * flat for _ in range(3)), *(rng.choice((0, 1, rng.uniform(-0.5, 1.5), float("nan"))) for _ in range(4)))
                            + struct.pack("<2B2bB3x", rng.randrange(256), rng.randrange(256), *((0, 0) if i % 10 == 9 else (size(), size())), rng.randrange(256)) for _ in range(count))
        both.do("G", rng.randrange(2 * len(PICTURED)), count, (rng.random() < 0.6) + 2 * boxes, floats(rng.choice((0.5, 1)), rng.choice((0.125, 1, 0.3)), rng.choice((1, 1.2, 2)),
                                                                       *(rng.choice((1, rng.uniform(-0.5, 1.5))) for _ in range(4))) + pictures)


if __name__ == "__main__":
    space.ours = subprocess.Popen([os.environ["MSR_PROGRAM"]], stdin=subprocess.PIPE, stdout=subprocess.PIPE)
    {"shots": fly, "corners": corners, "boxes": lambda rng: corners(rng, True)}[sys.argv[1]](random.Random(sys.argv[1]))
    print("; ".join(f"{a} {b}: {n}" for (a, b), n in sorted(shots.found.items())))
