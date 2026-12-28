#!/usr/bin/env python3
"""What the Lightning Armor does to a creature that touches Samus, ours (src/game/world/ai_component.h) against the original's: that it is pushed (0x25803C), thrown away (0x2560D4 with 0x2560EC) or
shocked (0x255CE8), what a blow in time does to one that takes a hit (0x255E08), and how long it stays electrified (0x2592F8). Drawn places and speeds, floors near and far, and actions that it has or hasn't. After each the hit it takes, the actions that
begin, its movement, how it is turned and its times are compared.

Stood in for: the action's tags (0x1ED38C), the start of an action (0x1E1FF8), the floor that the space finds (0x1BD84C, by its height), what it does as it leaves the ground (its movement's vtable
+0x88) and the hit (its life part's vtable +0x8C). It never lets itself be pushed here, as `melee_hits` has that. Not in it: the lightning on it, for which there is no effects part, and that the
moheek and the tsumuri keep their side (0x3374D4, 0x37166C). Run by the test ledger (docs/testing.md), which sets MSR_PROGRAM."""
import collections
import os
from pathlib import Path
import random
import struct
import subprocess
import sys

sys.path.insert(0, str(Path(__file__).resolve().parent))
from life import S0, bits, byte, guest, out, room, say, uc, word  # noqa: E402

NAMES = {0x708BB4: b"right", 0x7087C4: b"left", 0x7085F0: b"impact", 0x708220: b"Electrified", 0x70859C: b"Ignore Push", 0x7049F8: b"", 0x75CA44: b"lightning"}
HIT, AIR, NOTHING_DONE = (guest.RETURN + at for at in (0x910, 0x920, 0x930))
ACTIONS = ("leftimpact", "rightimpact", "impact")
NO_ACTIONS, NO_MOVEMENT, NO_LIFE, NO_SPEED, ELECTRIFIED, IN_AIR = (1 << i + 3 for i in range(6))
found, now = collections.Counter(), {}
real_of = lambda number: struct.unpack("<f", struct.pack("<I", number))[0]   # noqa: E731


def starts():
    name = guest.said(guest.arg(1))
    say(f"plays {name} {guest.arg(2):x}")
    return int(name in ACTIONS and now["how"] >> ACTIONS.index(name) & 1)


def floor():
    assert guest.arg(1) == 1
    listener = word(uc.reg_read(guest.arm.UC_ARM_REG_SP))
    if not now["floor"]:
        return 0
    guest.put(listener + 0x10, now["floor"])
    return 1


def hit():
    at = guest.arg(1)
    w = lambda *offsets: " ".join(f"{word(at + offset):x}" for offset in offsets)   # noqa: E731
    return say(f"hit {w(4)} {int(word(at + 8) == now['her'])} {byte(at + 0xC)} {byte(at + 0xD)} {byte(at + 0xE)} {byte(at + 0xF)} {byte(at + 0x1C)} {int(word(at + 0x20) == now['collider'])} "
               f"{w(*range(0x24, 0x54, 4))} {w(0x64)}")


STANDS = {0x1ED38C: lambda: int(guest.said(guest.arg(1)) == "Ignore Push" or (guest.said(guest.arg(1)) == "Electrified" and bool(now["how"] & ELECTRIFIED))), 0x1E1FF8: starts, 0x1BD84C: floor, HIT: hit,
          AIR: lambda: say("leaves the ground"), NOTHING_DONE: lambda: 0}
for at, its in STANDS.items():
    if at in guest.HOOKS:
        uc.hook_del(guest.HOOKS.pop(at))
    guest.CALLED[at] = its
    guest.HOOKS[at] = uc.hook_add(guest.UC_HOOK_CODE, guest.at_call, begin=at, end=at)


class Original:
    def __init__(self):
        guest.begin()
        for at, text in NAMES.items():
            guest.new_name(at, text)
        out.clear()
        self.who, self.her, self.ai, self.own, self.moves, self.hers, self.life, self.collider = (room(size) for size in (0x1C8, 0x1C8, 0x900, 0x120, 0x200, 0x200, 0x100, 0x90))
        guest.put(guest.SCENARIO + 0x4D8, room(0x10))
        for part, slots in ((self.ai, {0xF8: 0x255CE8, 0xFC: NOTHING_DONE}), (self.moves, {0x88: AIR}), (self.life, {0x8C: HIT})):
            table = room(0x200)
            guest.put(part, table)
            for slot, its in slots.items():
                guest.put(table + slot, its)
            guest.put(part + 8, self.who)
        guest.new_name(self.own + 0xD4, b"over")
        guest.put(self.ai + 0x814, self.own)
        guest.put(self.ai + 0x2D0, bits(-1), bits(-1))
        guest.put(self.who + 0x138, self.life)
        guest.put(self.who + 0x16C, self.ai)
        self.animation = room(0x40)
        for each in (self.who, self.her):
            guest.put(each + 0xB0, bits(1), bits(1), bits(1), 3)
        now.update(her=self.her, collider=self.collider)

    def do(self, what, how, floor_at, s0, s1, *rest):
        now.update(how=how, floor=floor_at)
        w = lambda at, count=1: " ".join(f"{each:x}" for each in guest.words(at, count))    # noqa: E731
        if what == "for":
            uc.reg_write(S0, s0)
            guest.put(self.who + 0x15C, 0 if how & NO_ACTIONS else self.animation)
            guest.call(0x2592F8, self.ai)
        else:
            (x, y, height), hers, speed, touch = rest[:3], rest[3:5], rest[5:7], rest[7:]
            guest.put(self.who + 0x15C, 0 if how & NO_ACTIONS else self.animation)
            guest.put(self.who + 0x148, 0 if how & NO_MOVEMENT else self.moves)
            guest.put(self.who + 0x12C, 0 if how & NO_LIFE else self.life)
            guest.put(self.her + 0x148, 0 if how & NO_SPEED else self.hers)
            guest.put(self.who + 0xD0, height)
            guest.put(self.who + 0xA4, 0, 0, 0)
            for entity, place in ((self.who, (x, y)), (self.her, hers)):
                guest.put(entity + 0x70, place[0])
                guest.put(entity + 0x80, place[1])
            guest.put(self.hers + 0x90, *speed)
            uc.mem_write(self.moves + 0x80, bytes([1, bool(how & IN_AIR)]))
            uc.mem_write(self.moves + 0x8C, b"\1")
            guest.put(self.moves + 0x128, bits(7), bits(8), bits(9))
            guest.put(self.life + 0xD0, 0)
            handle, at = room(12), room(0x38)
            guest.put(handle, 0, 100, self.collider)
            guest.put(at, handle, *touch)
            uc.reg_write(S0, s0)
            uc.reg_write(S0 + 1, s1)
            if what == "throws":
                guest.call(0x2560D4, self.ai, self.her)
            elif what == "strikes":
                guest.put(self.ai + 0x2CC, bits(-1))
                guest.call(0x255E08, self.ai, self.her)
                out.append(f"blow {word(self.ai + 0x2CC):x}")
            else:
                guest.call(0x25803C if what == "pushes" else 0x255CE8, self.ai, self.her, at)
        lines = out[:]
        out.clear()
        return lines + [f"times {w(self.ai + 0x2D0, 2)} moves {byte(self.moves + 0x80)} {byte(self.moves + 0x81)} {byte(self.moves + 0x8C)} {w(self.moves + 0x128, 3)} turned {w(self.who + 0xA4, 3)} "
                        f"died of {w(self.life + 0xD0)}"]


def request(rng):
    a, near = rng.choice, lambda size: rng.uniform(-size, size)      # noqa: E731
    how = sum(1 << i for i, chance in enumerate((0.2, 0.2, 0.7, 0.05, 0.1, 0.1, 0.1, 0.5, 0.3)) if rng.random() < chance)
    what = a(("pushes", "throws", "throws", "throws", "strikes", "shocks", "shocks", "for"))
    seconds = bits(a((0, 0.25, 0.25, 0.1, -1, 0.5)))
    if what == "for":
        return what, how, 0, seconds, 0
    x, y, height = near(900), near(900), rng.uniform(20, 300)
    hers = a(((x + near(200), y + near(200)), (x + near(200), y), (x, y)))
    speed = a(((near(900), near(900)), (near(900), 0), (0, 0), (float("nan"), near(9)), (near(9), float("nan"))))
    if rng.random() < 0.6:                       # she comes toward it, upward
        speed = ((x - hers[0]) * rng.uniform(1, 9), rng.uniform(1, 900))
    ground = 0 if rng.random() < 0.2 else bits(min(y - 1, y - height / 2 + near(100)))
    touch = [rng.randrange(9), *(bits(near(900)) for _ in range(10)), rng.randrange(32), 1]
    return what, how, ground, seconds, bits(a((0, 10, 10, 25))), *(bits(each) for each in (x, y, height, *hers, *speed)), *touch


def bits_of_half(line):                              # of her speed upward, which it gets half of with the floor near, else a quarter
    return f"{bits(real_of(line[11]) / 2):x}" if len(line) > 11 else ""


def main():
    rng = random.Random("armor_shocks")
    ours = subprocess.Popen([os.environ["MSR_PROGRAM"]], stdin=subprocess.PIPE, stdout=subprocess.PIPE, text=True)

    def send(*line):
        print(*(each if isinstance(each, str) else f"{each:x}" for each in line), file=ours.stdin, flush=True)
        lines = []
        while (its := ours.stdout.readline()) not in (".\n", ""):
            lines.append(its.rstrip("\n"))
        return lines

    count = 0
    for _ in range(1500):
        theirs = Original()
        send("new")
        for _ in range(8):
            line = request(rng)
            wanted, got = theirs.do(*line), send(*line)
            count += 1
            found[line[0]] += 1
            found['flies up, floor near' if wanted[-1].split()[7] == bits_of_half(line) else 'other'] += line[0] == 'throws'
            for each in wanted[:-1]:
                found[" ".join(each.split()[:2 if each[0] in "pl" else 1])] += 1
            if wanted != got:
                raise SystemExit(f"request {count}, {line}\n  original {wanted}\n  ours     {got}")
    for each in ("hit", "plays impact", "plays leftimpact", "plays rightimpact", "plays over", "leaves the", "flies up, floor near"):
        if found[each] < 50:
            raise SystemExit(f"hardly any case of {each}: {found}")
    print(f"{count} requests alike: " + ", ".join(f"{case} {times}" for case, times in sorted(found.items())))


if __name__ == "__main__":
    main()
