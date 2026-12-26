#!/usr/bin/env python3
"""Who touches one who can be hurt, ours (src/game/world/damage_component.h) against the original's (0x2EDDB8): a step (0x2EDFC8) with her colliders (0x5B5268), all that touches them in the level's
space (0x1BD84C) and which contact counts of each (0x6BA084), and the layers that an actor file gives (0x2EDE54). Boxes and circles are drawn, near each other and as near as another; the depth of
hers is NaN at times.

Stood in for: the attack parts, which say what they are told and answer as drawn. Not run, as ours leaves it out: that she is at a melee attack (she has no gun here).
Run by the test ledger (docs/testing.md), which sets MSR_PROGRAM."""
import collections
import os
from pathlib import Path
import random
import struct
import subprocess
import sys

sys.path[:0] = [str(Path(__file__).resolve().parent), str(Path(__file__).resolve().parents[1] / "collision")]
import finds  # noqa: E402,F401
import moves  # noqa: E402
import space  # noqa: E402
from space import guest, uc, word  # noqa: E402

NAN = 0x7FC00000
ATTACKS = guest.RETURN + 0x940
S0 = guest.arm.UC_ARM_REG_S0
out, found = [], collections.Counter()


def bits(value):
    return struct.unpack("<I", struct.pack("<f", value))[0]


def room(count):
    uc.mem_write(at := guest.allocate(count), bytes(count))
    return at


def touched():
    part, touch, theirs = guest.arg(0), guest.arg(2), guest.arg(3)
    number, answer = guest.words(part + 0xA0, 2)
    three = lambda at: " ".join(f"{each:x}" for each in guest.words(at, 3))   # noqa: E731
    out.append(f"touch {number} {guest.said(word(word(touch) + 8) + 0x28)} {guest.said(theirs + 0x28)} {word(touch + 0x30):x} {three(touch + 8)} {three(touch + 0x14)} "
               f"{word(uc.reg_read(guest.arm.UC_ARM_REG_SP))}")
    return answer


for each, does in {ATTACKS: touched, 0x1D1534: lambda: 1, 0x1ED054: lambda: 0}.items():     # a file has colliders; nobody hears that they change
    guest.CALLED[each] = does
    guest.HOOKS[each] = uc.hook_add(guest.UC_HOOK_CODE, guest.at_call, begin=each, end=each)


class Original:
    def do(self, what, *given):
        if what == "level":
            self.level, self.things = moves.Original(bytes.fromhex(given[0]), space.file_of([], [])), []
            guest.new_name(0x707F18, b"Body")
            guest.call(0x2EDDB8)
            self.part = uc.reg_read(guest.R[0])
            uc.mem_write(self.part + 0x18, b"\1")
        elif what == "thing":
            data, how, answer = given
            entity, body, life, attack = room(0x1C8), room(0x94), room(0xC0), room(0xA8)
            guest.call(0x361D58, body)
            guest.put(body + 8, entity)
            guest.new_name(at := room(4), b"its.bmscd")
            guest.put(body + 0x28, settings := room(0x54))
            guest.call(0x1912A8, settings + 0x30, word(at))
            uc.mem_write(settings + 0x44, b"\1\0")
            guest.load(bytes.fromhex(data))
            guest.call(0x35E1A0, body)
            colliders = [word(word(body + 0x30) + 0x1C * i + 0x18) for i in range(word(body + 0x34))]
            for each in colliders:
                guest.call(0x1B44D4, self.level.space(0), each)
            guest.put(attack, room(0xB0))
            guest.put(word(attack) + 0x98, ATTACKS)
            guest.put(attack + 0xA0, len(self.things), answer)
            for offset, thing in ((0x1A0, body), (0x180, attack if how & 1 else 0), (0x12C, life if how & 2 else 0)):
                guest.put(entity + offset, thing)
            uc.mem_write(life + 0x50, bytes([how >> 4 & 1, 2 if how & 4 else 1]))
            uc.mem_write(entity + 0x40, bytes([how >> 3 & 1]))
            self.things.append(colliders)
            if len(self.things) == 1:
                guest.put(self.part + 8, entity)
        elif what == "at":
            which, one, *place = given
            for row, value in enumerate(place):
                guest.put(self.things[which][one] + 0x34 + 16 * row + 12, value)
            uc.mem_write(self.things[which][one] + 0x8E, b"\1")
            guest.call(0x1D2248, self.level.space(0))
        elif what == "layers":
            data = b"".join(each.strip("-").encode() + b"\0" for each in given)
            guest.call(0x1D13D4, at := room(0x24))
            uc.mem_write(filled := room(len(data)), data)
            uc.mem_write(guest.STACK_TOP - 64, bytes(16))
            guest.call(0x1D1378, at, filled, len(data), 1)
            guest.call(0x2EDE54, self.part, at)
        elif what == "usual":
            guest.put(self.part + 0x34, 0x01000020)
            guest.new_name(self.part + 0x30, b"Body")
        elif what == "step":
            uc.reg_write(S0, given[0])
            guest.call(0x2EDFC8, self.part)
        layers = word(self.part + 0x34)
        out.append(f"part {layers & 0xFFFF:x} {layers >> 16:x} '{guest.said(self.part + 0x30)}'")
        done = out[:]
        out.clear()
        return done


def box(name, layer, wide, high, x, y, marked=1):
    return name + b"\0\0\0" + layer + b"\0" + bytes([marked]) + b"AABOX2D\0" + struct.pack("<5f", x, y, 0, wide, high)


def circle(name, layer, radius, x, y, marked=1):
    return name + b"\0\0\0" + layer + b"\0" + bytes([marked]) + b"CIRCLE\0" + struct.pack("<4f", x, y, 0, radius)


def file_of(*rows):
    return (b"MSCD" + bytes(4) + struct.pack("<I", 1) + b"layer\0" + struct.pack("<I", len(rows)) + b"".join(rows)).hex()


def requests(rng):
    a = rng.choice
    near = lambda: a((0, 0, 10, -10, 40, -40, rng.uniform(-90, 90)))        # noqa: E731
    size = lambda: a((20, 60, 100, rng.uniform(5, 150)))                    # noqa: E731

    def one(name, layer):
        marked = int(rng.random() < 0.85)
        return box(name, layer, size(), size(), near(), near(), marked) if rng.random() < 0.6 else circle(name, layer, size() / 2, near(), near(), marked)

    yield "level", file_of(box(b"floor", b"GENERIC", 500, 50, 0, -400))
    mine = rng.randrange(1, 4)
    yield "thing", file_of(*(one(b"hers%d" % i, a((b"HITTABLE_PLAYER", b"HITTABLE_PLAYER", b"CHARACTER_PLAYER"))) for i in range(mine))), a((2, 2, 0, 18, 18)), 0
    counts = [mine]
    crowd = rng.random() < 0.2
    for _ in range(a((6, 12)) if crowd else rng.randrange(1, 5)):
        counts.append(rng.randrange(1, 4))
        how = sum(bit for bit, share in ((1, .92), (2, .85), (4, .2), (8, .1)) if rng.random() < share)
        yield ("thing", file_of(*(one(b"its%d" % i, a((b"DAMAGE", b"DAMAGE", b"DAMAGE", b"HITTABLE_ENEMY", b"HITTABLE_ENEMY_NO_AUTOAIM"))) for i in range(counts[-1]))), how, a((0, 1, 1, 2, 4, 5, 7)))
    yield ("usual",)
    for _ in range(6):
        for which, count in enumerate(counts):
            for each in range(count):
                if rng.random() < 0.5:
                    yield "at", which, each, bits(near()), bits(near()), a((0, 0, bits(30), NAN)) if which == 0 else a((0, bits(-20)))
        if rng.random() < 0.3:
            texts = (a(("-", "HITTABLE_PLAYER", "CHARACTER_PLAYER|HITTABLE_PLAYER", "nothing")), a(("-", "DAMAGE", "HITTABLE_ENEMY", "DAMAGE|HITTABLE_ENEMY_NO_AUTOAIM", "ALL")), a(("-", "Other")))
            yield ("layers", *texts)
        yield "step", a((bits(1 / 60), bits(1 / 30)))


def main():
    rng = random.Random("damage")
    ours = subprocess.Popen([os.environ["MSR_PROGRAM"]], stdin=subprocess.PIPE, stdout=subprocess.PIPE, text=True)
    theirs, count = Original(), 0
    for _ in range(400):
        for line in requests(rng):
            print(*(each if isinstance(each, str) else f"{each:x}" for each in line), file=ours.stdin, flush=True)
            wanted, got = theirs.do(*line), []
            while (its := ours.stdout.readline()) not in (".\n", ""):
                got.append(its.rstrip("\n"))
            count += 1
            if wanted != got:
                raise SystemExit(f"request {count}: {line}\n  original {wanted}\n  ours     {got}")
            if line[0] == "step":
                touches = [each.split(" ")[1:4] for each in wanted if each.startswith("touch")]
                found["steps"] += 1
                found["touches"] += len(touches)
                found["steps with several"] += len({each[0] for each in touches}) > 1
                found["more than one contact with a collider"] += len(touches) != len(set(map(tuple, touches)))
                found["ten or more"] += len(touches) >= 10
    if min(found[each] for each in ("touches", "steps with several", "more than one contact with a collider", "ten or more")) < 10:
        raise SystemExit(f"hardly any of something: {found}")
    print(f"{count} requests alike: " + ", ".join(f"{its} {each}" for each, its in found.items()))


if __name__ == "__main__":
    main()
