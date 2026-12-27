#!/usr/bin/env python3
"""A dead Metroid's DNA, ours against the original's, bit by bit after each step.

"camera": the controller ADN (src/game/camera/dna_camera.h) as it is made (0x2B3524), given what it follows (0x2B3178), the camera (0x24CF88) and its steps (0x2B34F0, with 0x2B2D1C,
0x2B3318 and 0x5A8D6C), asked to go back (0x2B348C) and at its end (0x2B34FC, 0x2B32A8, 0x2B2C1C). A drawn Samus and the DNA go about in drawn regions, and the clock with them.
"flight": the DNA's movement (src/game/world/dna_movement.h) as it is made (0x38CF44, 0x38C6AC), asked to go (0x38CB80) or to look for its way (0x38C820), and its steps (0x38C4C8,
with 0x38CBA8), to a drawn hand that moves. "hand": how far into her action Samus's hand points a drawn way (0x3C1464).

Stood in for: what metroid_camera.py names; where her hand is (0x5BDB64), the look-up of her part and that it is told (0x1E9878, 0x3C124C); that an entity is put somewhere (0x1D73E0),
which here only moves it; that the movement is told that it is in the air (0x344694); and the action (0x1D83EC). Not covered: the order in which her part goes on (0x3BFCF0), which alpha_dies has.
Run by the test ledger (docs/testing.md), which sets MSR_PROGRAM."""
import math
import os
from pathlib import Path
import random
import subprocess
import sys

sys.path.insert(0, str(Path(__file__).resolve().parent))
import metroid_camera as metroid  # noqa: E402
from metroid_camera import S, at, bits, boundary, guest, handle, uc, word, words, zeros  # noqa: E402

now = metroid.now
TICKS = 268111856                                  # in a second
FLOATS = ("x", "y", "z", "wide", "tall", "above", "ox", "oy", "oz", "owide", "otall", "oabove", "turn", "delta", "field", "cx", "cy", "cz", "seen")
at_calls = {"came": 0, "air": 0}


def floats(names):
    def answer():
        for register, name in zip(S, names):
            uc.reg_write(register, now[name])
        return 0
    return answer


def counts(what):
    def answer():
        at_calls[what] += 1
        return 0
    return answer


def put_there():
    for i, value in enumerate(words(guest.arg(1), 3)):
        guest.put(guest.arg(0) + 0x70 + 16 * i, value)
    return 0


def replace(calls):
    for address, answer in calls.items():
        if address not in guest.CALLED:
            uc.hook_add(guest.UC_HOOK_CODE, guest.at_call, begin=address, end=address)
        guest.CALLED[address] = answer


def say(line):
    print(line, file=ours.stdin, flush=True)


def compare(i, wanted, names, given):
    got = ours.stdout.readline().strip()
    if wanted != got:
        different = [f"{name}: {w} {g}" for name, w, g in zip(names, wanted.split(), got.split()) if w != g]
        raise SystemExit(f"step {i} differs, the original's first: {different[:12]}, after {given}")


CAMERA = [*"time field".split(), *(f"{a}.{b}" for a in ("now", "wanted") for b in "px py pz dx dy dz field roll depth".split()), *(f"{a}.{b}" for a in ("followed", "to follow") for b in "xyz"),
          "distance before", "distance", "wants distance", *"last.x last.y last.z push.x push.y pushes.x pushes.y since back-since from from.x from.y from.z".split(), "from field", "interp", "over", "goes back"]


class Camera(metroid.Original):
    def __init__(self, file):
        super().__init__(file)
        at.update(dna=zeros(0x1D0))
        self.dna = handle(at["dna"])
        guest.put(at["dna"] + 0x124, self.dna)
        made = zeros(0x180)
        guest.call(0x2B3524, made)
        guest.put(made + 0x8C, handle(at["part"]))
        self.at = made

    def step(self, given):
        now.update(given, tags=given["at zero"] << 4)
        c, player, dna, p = self.at, at["player"], at["dna"], at["part"]
        guest.put(guest.GAME + 0xFC, at["player's"])
        for one, o in ((player, ""), (dna, "o")):
            place = [given[o + name] for name in "xyz"]
            guest.put(one + 0xFC, *place)
            for i in range(3):
                guest.put(one + 0x70 + 16 * i, place[i])
            guest.put(one + 0xCC, given[o + "wide"], given[o + "tall"])
            guest.put(one + 0xD8, given[o + "above"])
        guest.put(player + 0xA4, 0, given["turn"], 0)
        guest.put(player + 0xBC, 7)
        guest.put(p + 0xCC, given["field"])
        for way, value in {0x44: bits(1), 0x50: given["seen"], 0x80: bits(-1)}.items():
            guest.put(at["view"] + way, value)
        what = given["what"]
        if what == 1:
            self.virtual(0x18, at["camera"])
        elif what in (2, 5, 6):
            self.virtual({2: 0x1C, 5: 0x34, 6: 0x44}[what])
        elif what in (3, 8):
            guest.call(0x2B3178, c, dna if what == 3 else 0)
        elif what == 4:
            guest.call(0x2B348C, c)
        elif what == 7:
            uc.mem_write(c + 0x15C, b"\1")
        if word(c + 0xC):
            uc.reg_write(S[0], given["delta"])
            self.virtual(0x28)
        self.virtual(0x2C)
        over = uc.reg_read(guest.R[0]) & 0xFF
        numbers = (*words(c + 0x28, 2), *words(c + 0x34, 18), *words(c + 0xFC, 9), *words(c + 0x12C, 7), *words(c + 0x160, 1), *words(c + 0x168, 6), *words(p + 0xE8, 1))
        return " ".join([*(f"{x:08x}" for x in numbers), str(over), str(uc.mem_read(c + 0x164, 1)[0])])


def camera(rng):
    steps, seen = 0, {}
    for _ in range(40):
        regions = [boundary.a_region(rng, 900) for _ in range(5)]
        original, has, follows, back, tick = Camera(boundary.file_of(regions)), False, False, False, rng.randrange(TICKS)
        say("regions " + boundary.file_of(regions).hex())
        low_x, low_y, high_x, high_y = boundary.box_of(regions[0])
        x, y, turn = rng.uniform(low_x, high_x), rng.uniform(low_y, high_y), math.pi / 2
        ox, oy, back_at = x + rng.uniform(-900, 900), y + rng.uniform(-300, 700), 0
        sizes = {"wide": rng.uniform(40, 120), "tall": rng.uniform(60, 180), "above": rng.choice((0, 75)), "owide": rng.uniform(0, 90), "otall": rng.uniform(0, 90), "oabove": rng.choice((0, 20))}
        for i in range(160):
            what = 5 if i == 1 else 3 if i in (0, 2) else 6 if i == 3 else 1 if i == 4 else 0
            if i > 4 and rng.random() < 0.05:
                what = rng.choice((1, 2, 3, 4, 4, 5, 6, 7, 8))
            if what in (2, 4) and not has:                 # the original goes back through null without the camera
                what = 0
            if what == 4:
                back_at = i
            has = has and what != 2 or what == 1
            tick += rng.choice((TICKS // 30, TICKS // 30, TICKS // 60, TICKS // 8, 0))
            x, ox, oy = x + rng.choice((0, 0, 9, -9)), ox + (x - ox) * 0.03, oy + (y - oy) * 0.03
            if rng.random() < 0.03:
                turn = rng.choice((-turn, 0, -0.0, math.nan))
            numbers = dict(sizes, x=x, y=y, z=rng.choice((0, 0, -30)), ox=ox, oy=oy, oz=rng.choice((0, 0, 200)), turn=turn, delta=rng.choice((1 / 30, 1 / 30, 1 / 60, 0.0001, 0.3)),
                           field=rng.choice((45, 45, 30)), cx=x + rng.uniform(-300, 300), cy=y + rng.uniform(-200, 200), cz=rng.choice((1665.8, 900)), seen=rng.choice((45, 45, 25, 60)))
            given = {name: bits(numbers[name]) for name in FLOATS} | {"at zero": int(rng.random() < 0.05), "tick": tick % (1 << 32), "what": what}
            say("step " + " ".join([*(f"{given[name]:08x}" for name in FLOATS), *(str(given[name]) for name in ("at zero", "tick", "what"))]))
            wanted = original.step(given)
            compare(i, wanted, CAMERA, (what, numbers))
            its = dict(zip(CAMERA, wanted.split()))
            for name, so in {"it follows": has and its["goes back"] == "0" and word(original.at + 0x154), "goes back": has and its["goes back"] == "1", "is back": its["goes back"] == "1" and its["wants distance"] == "43af0000",
                             "over": its["over"] == "1", "at the region's edge": has and its["pushes.x"] != "00000000", "at once": what == 1, "once more asked": what == 4 and back}.items():
                seen[name] = seen.get(name, 0) + bool(so)
            back = its["goes back"] == "1"
            steps += 1
    return boundary.said(steps, seen)


FLIGHT = [*(f"{a}.{b}" for a in ("place", "angles", "speed", "way") for b in "xyz"), "far", "state", "came", "in the air", "told"]


def flight(rng):
    replace({0x5BDB64: floats(("hx", "hy", "hz")), 0x1E9878: lambda: at["scanner"], 0x1EB828: lambda: 1, 0x3C124C: counts("came"), 0x1D73E0: put_there, 0x344694: counts("air")})
    steps, seen = 0, {}
    for _ in range(60):
        its, own, settings, samus = zeros(0x24C), zeros(0x1D0), zeros(0x38), zeros(0x1D0)
        at.update(scanner=zeros(0x244))
        guest.put(guest.GAME + 0xF0, handle(samus))
        guest.call(0x38CF44, its)
        guest.put(its + 8, own)
        guest.put(its + 0x28, settings)
        guest.put(its + 0x144, settings)
        guest.call(0x38C6AC, its)
        place, angles, hand = [rng.uniform(-900, 900) for _ in range(3)], [0, rng.uniform(-3, 3), rng.choice((0, 0.5))], [rng.uniform(-900, 900) for _ in range(3)]
        for i in range(3):
            guest.put(own + 0x70 + 16 * i, bits(place[i]))
        guest.put(own + 0xA4, *map(bits, angles))
        guest.put(own + 0xBC, 7)
        say("dna " + " ".join(f"{bits(x):08x}" for x in place + angles))
        friction = rng.choice((0, 0, 0, 0.5, 40))
        for i in range(120):
            what = 1 if i == 5 else rng.choice((0,) * 6 + (2,) * 20 + (1,)) if rng.random() < 0.98 else 3
            hand = [h + rng.choice((0, 0, 0, 5, -5)) for h in hand]
            if rng.random() < 0.01:
                hand[rng.randrange(3)] += rng.choice((900, -900))
            delta = rng.choice((1 / 30, 1 / 30, 1 / 60, 0.1))
            now.update(hx=bits(hand[0]), hy=bits(hand[1]), hz=bits(hand[2]))
            at_calls.update(came=0, air=0)
            guest.put(settings + 0x34, bits(friction))
            if what:
                guest.call({1: 0x38CB80, 2: 0x38C820, 3: 0x38C67C}[what], its)
            uc.reg_write(S[0], bits(delta))
            guest.call(0x38C4C8, its)
            say("flight " + " ".join([*(f"{bits(x):08x}" for x in (*hand, friction, delta)), str(what)]))
            state = word(word(its + 0x180) + 8)
            numbers = (*(word(own + 0x70 + 16 * k) for k in range(3)), *words(own + 0xA4, 3), *words(its + 0x128, 3), *words(its + 0x23C, 4))
            wanted = " ".join([*(f"{x:08x}" for x in numbers), str(state), str(at_calls["came"]), str(uc.mem_read(its + 0x81, 1)[0]), str(at_calls["air"])])
            compare(i, wanted, FLIGHT, (what, hand, friction, delta))
            for name, so in {"flies": state == 2, "came": at_calls["came"], "hangs": state == 1, "in the air": at_calls["air"]}.items():
                seen[name] = seen.get(name, 0) + bool(so)
            steps += 1
    return boundary.said(steps, seen)


def hand(rng):
    replace({0x5E3190: floats(("ax", "ay")), 0x1D83EC: lambda: at["action"]})
    scanner, own = zeros(0x244), zeros(0x1D0)
    at.update(action=zeros(0xF8))
    guest.put(scanner + 8, own)
    guest.put(own + 0x15C, zeros(0x140))
    guest.put(own + 0xBC, 7)
    for i in range(3000):
        way = [rng.choice((0, 1)) * rng.uniform(-900, 900) for _ in range(2)]
        angles = [rng.choice((0, 0, 0.4, -7)), rng.choice((1.5, -1.5, 0, -0.0)), 0]
        ahead, whole = rng.choice((1, -1, 0, -0.0)), rng.uniform(0.1, 3)
        now.update(ax=bits(angles[0]), ay=bits(angles[1]))
        guest.put(own + 0x6C, bits(ahead))
        guest.put(at["action"] + 0x10, bits(whole))
        guest.put(guest.ARGUMENTS, *map(bits, way))
        guest.call(0x3C1464, scanner, guest.ARGUMENTS)
        say("hand " + " ".join(f"{bits(x):08x}" for x in (*way, *angles, ahead, whole)))
        compare(i, f"{uc.reg_read(S[0]):08x}", ["seconds"], (way, angles, ahead, whole))
    return "3000 ways"


if __name__ == "__main__":
    ours = subprocess.Popen([os.environ["MSR_PROGRAM"]], stdin=subprocess.PIPE, stdout=subprocess.PIPE, text=True)
    for each in (camera, flight, hand):
        print(f"{each.__name__}: {each(random.Random(each.__name__))}")
