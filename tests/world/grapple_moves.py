#!/usr/bin/env python3
"""A block that Samus moves with the Grapple Beam, ours (src/game/world/grapple_point.cpp) against the original's: how it goes along once she has pulled it (0x3A5964, 0x3A66B0), whether there is room for it (0x5BBF58, with 0x6BAF3C), where its
colliders end below as play begins (0x3A69FC, 0x5B5468), and where the save puts it back (0x3A5D7C).

Drawn blocks, turned and not, with drawn boxes, layers, a wall that may be in the way, and Samus at either side, several pulls in a row. Where the block is, what the save has and where its dust is seen are compared bit by bit.

Stood in for in the original: scripts and effects (0x20F0F0, 0x17FF4C, 0x1A058C, 0x2648FC, whose place and turn are looked at; 0x19E630, a joint that is not turned), and the save's own (0x3A61D0, 0x1ED424, 0x1C5428, 0x1D1240, 0x1D1230). What its
part INTERPOLATION is told, so that it is seen to glide, is compared too. Run by the test ledger (docs/testing.md), which sets MSR_PROGRAM."""
import collections
import os
import random
import struct
import subprocess
import sys

import samus_pulls as pulls
from samus_pulls import beams, bits, guest, number, room, told, uc, word

now = None
found = collections.Counter()


def shown():
    now.dust = [uc.reg_read(beams.S0 + i) for i in range(6)], guest.arg(2), guest.arg(3)
    return 1


def section():
    guest.put(one := room(0x80), 0, item := room(12), 1)
    guest.put(item, word(word(now.point + 0x34) + 0x10), 0, ord("i"))
    return one


def read():
    guest.put(guest.arg(1), now.used)
    return 0


def used():
    now.used = guest.arg(2)
    guest.put(guest.arg(0) + 0x44, now.used)
    return 0


def begin_hooks():
    hooks = {0x20F0F0: lambda: 0, 0x17FF4C: lambda: 0, 0x1C5C40: lambda: 0, 0x1A058C: lambda: 1, 0x2648FC: shown, 0x19E630: lambda: 1, 0x3A61D0: used}
    for each in (*hooks, 0x3A66B0):
        if each in guest.HOOKS:
            uc.hook_del(guest.HOOKS.pop(each))
    for each, does in hooks.items():
        guest.CALLED[each] = does
        guest.HOOKS[each] = uc.hook_add(guest.UC_HOOK_CODE, guest.at_call, begin=each, end=each)


def with_save(does):                                                                                       # these are the level's own too, as it is read
    before, added = dict(guest.CALLED), []
    for each, answer in {0x1ED424: lambda: 0, 0x1C5428: section, 0x1D1240: lambda: 0, 0x1D1230: read}.items():
        guest.CALLED[each] = answer
        if each not in guest.HOOKS:
            added.append(uc.hook_add(guest.UC_HOOK_CODE, guest.at_call, begin=each, end=each))
    does()
    guest.CALLED.clear(), guest.CALLED.update(before)
    for each in added:
        uc.hook_del(each)


class Original(pulls.Original):
    def __init__(self, used_before, at, turned, how, boxes, wall):
        global now
        super().__init__(3, 0, 0, at, [box[6:9] for box in boxes])
        now = self
        self.used, self.dust = used_before, None
        begin_hooks()
        guest.put(0x76F2C4, 0)                                    # what tests two colliders, made once: its memory was taken back
        guest.put(0x704A44, 0x100000, 0x7C0000)                   # a text there is never given back
        point, entity = self.point, self.point_entity
        guest.put(entity + 0x60, self.level.at)
        pulls.place(entity + 0x64, at, [0, turned, 0])
        guest.put(entity + 0xBC, 3)
        guest.put(entity + 0x148, 0)
        guest.call(0x3B849C, seen := room(0x84))
        guest.put(seen + 0x50, how)
        self.seen = seen if how < 3 else 0
        guest.put(entity + 0x168, self.seen)
        guest.put(entity + 0x160, model := room(0x40))
        guest.put(model + 0x30, room(0x100))
        colliders = self.colliders_of[word(entity + 0x1A0)]
        space = self.level.space(0)
        guest.put(word(entity + 0x1A0) + 0x30, rows := room(0x1C * 3), 3)
        for i in range(3):
            guest.put(rows + 0x1C * i + 0x18, colliders[i])
        guest.call(0x1D279C, other := room(0x90))
        guest.call(0x1D1A40, shape := room(0x54))
        guest.put(other + 0x74, shape)
        for one, box in zip((*colliders, other), (*boxes, wall)):
            shape = word(one + 0x74)
            guest.put(shape + 0x44, *box[:4])
            guest.put(shape + 4 + 0xC, box[4]), guest.put(shape + 4 + 0x1C, box[5])
            for i in range(3):
                guest.put(one + 0x34 + 0x10 * i, *(0x3F800000 if i == j else 0 for j in range(3)), box[6 + i])
            uc.mem_write(one + 0x88, struct.pack("<HB", box[9], box[10]))
            uc.mem_write(one + 0x8E, b"\1")
            if one != other:
                guest.call(0x1D1EC0, space, one)
            guest.call(0x1B44D4, space, one)
        guest.call(0x1D2248, space)
        guest.put(point, 0x6D7080)
        uc.mem_write(word(point + 0x28) + 0x34, b"\0")
        guest.put(point + 0x38, *at)                              # by 0x3A58DC, which makes a name too
        guest.new_name(point + 0x34, b"entity_block_used")
        with_save(lambda: guest.call(0x3A69FC, point))

    def at(self):
        return [word(self.point_entity + 0x70 + 0x10 * i) for i in range(3)]

    def glides(self):
        return " glides " + " ".join(f"{word(self.seen + each):x}" for each in (0x48, 0x50, 0x54, 0x58)) if self.seen else ""

    def pull(self, her, finished):
        for i in range(3):
            guest.put(self.samus + 0x70 + 0x10 * i, her[i])
        self.dust = None
        guest.call(0x3A5964, self.point, self.samus, finished)


signed = lambda value: value - (value >> 31 << 32)                                                             # noqa: E731


def main():
    rng = random.Random("grapple moves")
    ours = subprocess.Popen([os.environ["MSR_PROGRAM"]], stdin=subprocess.PIPE, stdout=subprocess.PIPE, text=True)
    for turn in range(int(os.environ.get("TURNS", 2000))):
        at = [bits(rng.choice((250, -8250.5, rng.uniform(-9000, 9000)))), bits(rng.uniform(-900, 900)), bits(rng.choice((0, 0, 7)))]
        x, y = number(at[0]), number(at[1])
        turned = bits(rng.choice((0, 0, 0, 3.1415927, -1.5707964, 0.4)))
        before = rng.choice((0, 0, 1, 0xFFFFFFFF))
        moved = x + 100 * signed(before)
        big = rng.choice((50, 100, 150)), rng.choice((50, 50, 100, 200))
        boxes = []
        for aside in (0, -1, 1):
            off = rng.choice((0, 0, rng.uniform(-9, 9))), rng.choice((0, 0, rng.uniform(-9, 9)))
            sides = [bits(each) for each in (-big[0], rng.choice((-big[1], 0)), big[0], big[1])]
            boxes.append([*sides, *map(bits, off), bits(x + aside * rng.choice((0, 0, 10))), at[1], 0, rng.choice((0x80, 0x81, 1, 0x400, 0)), int(rng.random() < 0.9)])
        side = rng.choice((1, -1))
        far = big[0] + 25 + rng.choice((99, 100, 101, 60, 199, 201, 300, 20))
        wall = [*map(bits, (-25, -25, 25, 25)), 0, 0, bits(moved + side * far), bits(y + rng.choice((0, 0, big[1] + 24, big[1] + 25, big[1] + 26, 900))), 0, rng.choice((1, 1, 1, 0x80, 9)), int(rng.random() < 0.95)]
        how = rng.choice((1, 1, 1, 0, 2, 3))                       # it is seen to be, or 3: without the part
        steps = [([bits(moved + rng.choice((1, -1, side, side)) * rng.uniform(100, 400)) if rng.random() < 0.97 else bits(moved), at[1], 0], int(rng.random() < 0.9)) for _ in range(rng.choice((1, 2, 4)))]
        theirs = Original(before, at, turned, how, boxes, wall)
        said = [" ".join(f"{each:x}" for each in theirs.at()) + f" {signed(word(theirs.point + 0x44))} {word(theirs.point + 0x4C):x}"]
        found["the save moves it"] += before != 0
        for her, finished in steps:
            old, was = theirs.at(), theirs.used
            theirs.pull(her, finished)
            new = theirs.at()
            line = " ".join(f"{each:x}" for each in new) + f" {signed(word(theirs.point + 0x44))} {signed(theirs.used)}"
            line += theirs.glides()
            if theirs.dust and new != old:
                place, link, joint = theirs.dust
                assert (link, joint, place[3], place[5]) == (0, 4, 0, 0), theirs.dust
                line += " dust " + " ".join(f"{each:x}" for each in (*place[:3], place[4]))
            found["it moves" if new != old else "she lets go early" if not finished else "there is no room" if her[0] != old[0] else "she is above it"] += 1
            found["it is back"] += was != 0 and theirs.used == 0
            said.append(line)
        print(told(f"{each:x}" for each in (before, *at, turned, how, *sum(boxes, []), *wall, len(steps), *sum(([*her, finished] for her, finished in steps), []))), file=ours.stdin, flush=True)
        mine = []
        while (its := ours.stdout.readline()) not in (".\n", ""):
            mine.append(its.rstrip("\n"))
        if mine != said:
            sys.exit(f"turn {turn}, turned {number(turned)}, before {signed(before)}: differs\n  boxes {[[number(each) if each > 0xFFFF else each for each in box] for box in (*boxes, wall)]}\n  her {[number(her[0]) for her, _ in steps]}\n  theirs "
                     + "\n         ".join(said) + "\n  ours   " + "\n         ".join(mine))
    ours.stdin.close()
    for each in ("the save moves it", "it moves", "she lets go early", "there is no room", "she is above it", "it is back"):
        if found[each] < 10:
            sys.exit(f"hardly any time {each}: {dict(found)}")
    print(", ".join(f"{many} {what}" for what, many in found.items()))


if __name__ == "__main__":
    main()
