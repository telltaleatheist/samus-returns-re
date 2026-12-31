#!/usr/bin/env python3
"""The camera as Ridley comes to a new stage, RIDLEYPRESETCHANGE, ours (src/game/camera/ridley_camera.h) against the original's: as it is made (0x421EDC), given the camera (0x421D6C), its steps (0x421C44 with 0x421240, 0x421A10, 0x421B50, the
offsets from 0x421934 on, and what is around the drops, 0x5BF6C8), whether it is over (0x42115C), started over (0x421178), and as it ends (0x421DCC). Drawn drops fly out in drawn regions and are taken one by one, a drawn Samus has room for more
Aeion or gets some, and up to two other cameras come after it. After each step all that it has is compared bit by bit, with how fast the game goes, whether the drops keep to that, her Aeion and whether Ridley was told.

Stood in for: what metroid_camera.py names; the class of Ridley's AI (0x1EB828); her Aeion (0x144C58) and that it changes (0x168724); the game's speed (0x1809DC); that all creatures go on (0x26CDA8); the tags of her action (0x1ED38C), none; and the cameras that come after it
(0x2E9F68, their vtables' +0x20 and +0x2C). Run by the test ledger (docs/testing.md), which sets MSR_PROGRAM."""
import os
from pathlib import Path
import random
import struct
import subprocess
import sys

sys.path.insert(0, str(Path(__file__).resolve().parent))
import metroid_camera as metroid  # noqa: E402
from metroid_camera import CLOCK, S, at, bits, boundary, guest, handle, uc, word, words, zeros  # noqa: E402

now = metroid.now
DROPS, FIGHT, COUNT = 0x76F2AC, 0x76F228, 40
AIM, OVER = 0x7000, 0x7010
FLOATS = ("x", "y", "z", "delta", "clock", "field", "roll", "cx", "cy", "cz", "ax", "ay", "az", "most", "amount")
WHOLE = ("has aeion", "ridley", "what")
found = {}


def another():
    return next((its["at"] for its in now["others"] if not its["over"]), 0)


def aims():
    its = next(each for each in now["others"] if each["at"] == guest.arg(0))
    if uc.reg_read(S[0]) or guest.arg(1) != 1:
        raise SystemExit("the next camera is asked otherwise")
    its["over"] |= its["ends"]
    guest.put(its["at"] + 0x58, *its["wants"])
    return 0


def speed():
    if uc.reg_read(S[1]):
        raise SystemExit("the speed isn't changed at once")
    now["speed"] = uc.reg_read(S[0])
    return 0


def amount():
    guest.put(guest.arg(0) + 0x34, uc.reg_read(S[0]))
    return 0


def goes_on():
    now["on"] = guest.arg(1)
    return 0


uc.mem_map(0x7000, 0x1000)
for address, answer in {0x1EB828: lambda: int(guest.arg(0) == at["ai"] and now["ridley"] == 1), 0x2E9F68: another, AIM: aims, OVER: lambda: int(next(each["over"] for each in now["others"] if each["at"] == guest.arg(0))),
                        0x144C58: lambda: at["aeion"] if now["has aeion"] else 0, 0x168724: amount, 0x1809DC: speed, 0x26CDA8: goes_on, 0x1ED38C: lambda: 0}.items():
    if address not in guest.CALLED:
        uc.hook_add(guest.UC_HOOK_CODE, guest.at_call, begin=address, end=address)
    guest.CALLED[address] = answer

NAMES = [*"time field".split(), *(f"{a}.{b}" for a in ("now", "wanted") for b in "px py pz dx dy dz field roll depth".split()), *(f"{a}.{b}" for a in ("followed", "to follow") for b in "xyz"), "distance before", "distance", "wants distance",
         *"last.x last.y last.z push.x push.y pushes.x pushes.y".split(), *(f"to middle.{b}" for b in "xyz"), *(f"{a}.{b}" for a in ("least", "most") for b in "xyz"), *(f"from.{b}" for b in "px py pz dx dy dz field roll depth".split()), "aeion before",
         "share", "interp", "amount", "speed", "saw", "back", "full", "shown", "over", "keeps", "told", "on"]


class Original(metroid.Original):
    def __init__(self, file):
        super().__init__(file)
        at.update(ridley=zeros(0x1D0), ai=zeros(0xF08), animation=zeros(0x180), aeion=zeros(0x40), drops=zeros(0x3400), fight=zeros(0x98), others=[zeros(0x9C), zeros(0x9C)])
        table = zeros(0x80)
        guest.put(at["ridley"] + 0x16C, at["ai"])
        guest.put(at["ridley"] + 0x15C, at["animation"])
        guest.put(DROPS, at["drops"])
        uc.mem_write(at["drops"] + 0x3310, b"\1")
        guest.put(FIGHT, at["fight"])
        guest.put(at["fight"] + 0x90, handle(at["ridley"]))
        guest.put(table + 0x20, AIM)
        guest.put(table + 0x2C, OVER)
        for each in at["others"]:
            guest.put(each, table)
        made = zeros(0x1CC)
        guest.call(0x421EDC, made)
        guest.put(made + 0x8C, handle(at["part"]))
        self.at = made
        now.update(speed=bits(1), on=0)

    def step(self, given, drops, others):
        now.update(given, others=[dict(at=its, over=over, ends=ends, wants=wants) for its, (over, ends, *wants) in zip(at["others"], others)])
        c, player, p, drop = self.at, at["player"], at["part"], at["drops"]
        guest.put(guest.GAME + 0xF0, at["player's"])
        guest.put(guest.GAME + 0xFC, at["player's"])
        place = [given[name] for name in "xyz"]
        guest.put(player + 0xFC, *place)
        for i in range(3):
            guest.put(player + 0x70 + 16 * i, place[i])
        guest.put(word(CLOCK) + 0x28, given["clock"])
        guest.put(p + 0xCC, given["field"], given["roll"])
        guest.put(at["view"] + 0x44, bits(1))
        guest.put(at["view"] + 0x50, bits(45))
        guest.put(at["view"] + 0x78, *(given[name] for name in ("ax", "ay", "az")))
        guest.put(at["aeion"] + 0x30, given["most"], given["amount"])
        guest.put(at["fight"] + 0x90, handle(at["ridley"]) if given["ridley"] else 0)
        for i in range(COUNT):
            uc.mem_write(drop + 4 + i * 0xB0 + 0x7D, bytes([i < len(drops)]))
            if i < len(drops):
                guest.put(drop + 4 + i * 0xB0 + 0x84, *drops[i])
        what = given["what"]
        if what == 1:
            self.virtual(0x18, at["camera"])
        elif what == 2:
            self.virtual(0x1C)
        elif what == 3:
            self.virtual(0x44)
        if word(c + 0xC):
            uc.reg_write(S[0], given["delta"])
            self.virtual(0x28)
        self.virtual(0x2C)
        over = uc.reg_read(guest.R[0]) & 0xFF
        numbers = (*words(c + 0x28, 2), *words(c + 0x34, 18), *words(c + 0xFC, 9), *words(c + 0x12C, 7), *words(c + 0x170, 9), *words(c + 0x198, 10), *words(c + 0x1C4, 1), *words(p + 0xE8, 1), word(at["aeion"] + 0x34), now["speed"])
        return " ".join([*(f"{x:08x}" for x in numbers), *(str(uc.mem_read(c + way, 1)[0]) for way in (0x194, 0x195, 0x1C0, 0x1C8)), str(over), str(uc.mem_read(drop + 0x3310, 1)[0]), str(uc.mem_read(at["ai"] + 0xB25, 1)[0]), str(now["on"])])


def main():
    rng = random.Random("ridley_camera")
    ours = subprocess.Popen([os.environ["MSR_PROGRAM"]], stdin=subprocess.PIPE, stdout=subprocess.PIPE, text=True)
    steps = 0
    for turn in range(90):
        regions = [boundary.a_region(rng, 900) for _ in range(3)]
        file = boundary.file_of(regions)
        original = Original(file)
        print("regions", file.hex(), file=ours.stdin)
        low_x, low_y, high_x, high_y = boundary.box_of(regions[0])
        x, y, z = rng.uniform(low_x, high_x), rng.uniform(low_y, high_y), rng.choice((0, 0, 30))
        cx, cy = rng.uniform(low_x, high_x), rng.uniform(low_y, high_y)
        drops = [[cx, cy, rng.choice((0, 0, 20)), rng.uniform(-900, 900), rng.uniform(-600, 900)] for _ in range(rng.choice((0, 1, 2, 10, 24, 40)))]
        most, amount, room = rng.choice((1000, 1400)), 0, rng.random() < 0.75
        amount = rng.uniform(0, 900) if room else most
        has, ridley, others, takes_after = rng.random() < 0.95, rng.choice((1, 1, 1, 1, 2, 0)), [], rng.randrange(5, 60)
        for i in range(90):
            what = 1 if i == 0 else 0 if rng.random() < 0.985 else rng.choice((1, 2, 3))
            delta = rng.choice((1 / 30, 1 / 30, 1 / 30, 1 / 150, 0.05))
            for its in drops:
                its[0] += its[3] * delta
                its[1] += its[4] * delta
                its[4] -= rng.choice((0, 900)) * delta
            if drops and (rng.random() < 0.03 or i > takes_after and rng.random() < 0.5):
                drops.pop(rng.randrange(len(drops)))
            if i == takes_after and room:
                amount = min(most, amount + 100)
            if i == 0 or rng.random() < 0.08:
                others = [(int(rng.random() < 0.2), int(rng.random() < 0.2), *(bits(each) for each in (x + rng.uniform(-300, 300), y + rng.uniform(-300, 300), rng.uniform(800, 2500), rng.uniform(-0.3, 0.3), rng.uniform(-0.3, 0.3), -1,
                                                                                                      rng.choice((45, 30)), rng.choice((0, 0.2)), rng.uniform(300, 2000)))) for _ in range(rng.choice((1, 1, 2)))]
            if all(over or ends for over, ends, *_ in others):   # the original goes on with the next one without looking whether there is any
                others[-1] = (0, 0, *others[-1][2:])
            x += rng.uniform(-10, 10)
            numbers = dict(x=x, y=y, z=z, delta=delta, clock=rng.choice((delta, 1 / 60)), field=rng.choice((45, 45, 45, 30)), roll=rng.choice((0, 0, 0.1)), cx=x + rng.uniform(-300, 300), cy=y + rng.uniform(-200, 200), cz=rng.choice((1665.8, 900)),
                           ax=rng.uniform(-0.3, 0.3), ay=0.1, az=-1, most=most, amount=amount)
            given = {name: bits(value) for name, value in numbers.items()} | {"has aeion": int(has), "ridley": ridley, "what": what}
            seen = [[bits(v) for v in its[:3]] for its in drops]
            print("step", *(f"{given[name]:x}" for name in (*FLOATS, *WHOLE)), f"{len(seen):x}", *(f"{each:x}" for its in seen for each in its), len(others), *(f"{each:x}" for its in others for each in its), file=ours.stdin, flush=True)
            wanted, got = original.step(given, seen, others).split(), ours.stdout.readline().split()
            if wanted != got:
                raise SystemExit(f"turn {turn}, step {i} differs, the original's first: {[(name, w, g) for name, w, g in zip(NAMES, wanted, got) if w != g][:12]}, {len(wanted)} {len(got)} {len(NAMES)}, after {numbers} {what} {len(seen)} drops {len(others)}")
            its = dict(zip(NAMES, wanted))
            amount = struct.unpack("<f", bytes.fromhex(its["amount"])[::-1])[0]
            for name, so in {"slow": its["speed"] == "3e4ccccd", "shows the drops": its["saw"] == "1" and its["back"] == "0", "a single drop": len(seen) == 1 and its["back"] == "0", "the drops faster": its["keeps"] == "0", "on the way back": its["back"] == "1",
                             "back": its["share"] == "3f800000", "her Aeion filled": its["full"] == "1", "Ridley told": its["told"] == "1", "kept in its region": "80000000" != its["pushes.x"] != "00000000", "ends": what == 2, "started over": what == 3}.items():
                found[name] = found.get(name, 0) + bool(so)
            steps += 1
    if min(found.values()) < 20:
        raise SystemExit(f"too few of a kind: {found}")
    print(f"{steps} steps alike: " + ", ".join(f"{count} {name}" for name, count in found.items()))


if __name__ == "__main__":
    main()
