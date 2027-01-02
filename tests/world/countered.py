#!/usr/bin/env python3
"""What a blow against a boss's attack leads to, ours against the original's: whether it counters the attack (src/game/world/ability_component.h, 0x5ACD34), where that puts the creature and what it plays
(ai_attack_component.h, 0x325634), and how the player may take hold of it then (grab_component.h, 0x5A92D0 and 0x5A9688 with 0x5A93D8), and that she lets be what died of her blow before she took hold (0x2BFE08). All is drawn: how the two stand and look, what the action says and
since when the blow lasts, a wall in the creature's way, its joint in the action, and the kinds of hold with where she has to be.

Stood in for: the action's tags (0x5B33F8, 0x1ED38C), its start (0x1E1FF8), the joint in it (0x20A35C, whose own calls are the game's anyway), what a class is (0x1EB828), the kind of a collider (0x5B4BCC),
whether she can be held at all (0x5A9860: holds has it) and hangs (0x1EB9D4), and whether the way to its new place is free (0x5DE638): our side is asked, with the original's own way. Not compared: the ground
under her, which the original looks for and doesn't use. Run by the test ledger (docs/testing.md), which sets MSR_PROGRAM."""
import collections
import math
import os
from pathlib import Path
import random
import struct
import subprocess
import sys

sys.path.insert(0, str(Path(__file__).resolve().parent))
import life as base  # noqa: E402
from branches import Branches  # noqa: E402
from life import S0, bits, byte, guest, room, uc, word  # noqa: E402

SP = guest.arm.UC_ARM_REG_SP
NAMES = {0x707E60: b"Attack Fail Action", 0x708E3C: b"SyncBlockAction", 0x708E40: b"SyncBlockNoGrabAction", 0x708E44: b"SyncBlockWindowTime", 0x708020: b"Collider", 0x707D2C: b"ABILITY",
         0x70814C: b"DC_Grab", 0x707F9C: b"Can Be Grabbed"}
WINDOW = 0x77A678 + 0x3C                             # the time for a counter where the action says none
MAY, MAY_BY_HIT, FIRST = guest.RETURN + 0x900, guest.RETURN + 0x910, 0x7049EC
found, now = collections.Counter(), {}
f32 = lambda value: struct.unpack("<f", struct.pack("<f", value))[0]   # noqa: E731


WEAPON, NEVER = 0x5E50, {0x2BFE2C: "whoever strikes has a movement"}                            # the class of what flies, here


def joint():
    out = guest.arg(3)
    assert guest.said(guest.arg(2)) == "DC_Grab" and uc.reg_read(S0) == 0
    if now["joint"]:
        uc.mem_write(out, struct.pack("<16I", *now["joint"]))
    return int(bool(now["joint"]))


def starts():
    assert uc.reg_read(S0) == bits(-1) and guest.arg(2) == 0
    now["started"] = guest.said(guest.arg(1))
    return now["starts"]


def way_is_free():
    """The space, the layers, the shape, where from, the way, and who is told."""
    place, way, told = guest.arg(3), *guest.words(uc.reg_read(SP), 2)
    assert guest.arg(1) == 3 and guest.arg(2) == now["shape"]
    x, y = word(place + 0xC), word(place + 0x1C)
    hit, share = now["send"]("way", x, y, *guest.words(way, 2))[0].split()
    if hit == "1":
        guest.put(told + 0x30, int(share, 16))
        found["a wall is in the way"] += 1
    return int(hit)


for at, its in {0x5B33F8: lambda: now["says"], 0x1ED38C: lambda: now["open"], 0x1E1FF8: starts, 0x20A35C: joint, 0x1EB828: lambda: int(guest.arg(0) == now["shot"]) if guest.arg(1) == WEAPON else now["is"], 0x11F1EC: lambda: WEAPON, 0x5B4BCC: lambda: now["kind"],
                0x5A9860: lambda: now["can"], 0x1EB9D4: lambda: now["hangs"], 0x5DE638: way_is_free, 0x32FFA4: lambda: 0, 0x163ACC: lambda: guest.allocate(4), 0x1E9878: lambda: now["ability"],
                0x1EB9FC: lambda: now["collider"], 0x1A5654: lambda: 0, MAY: lambda: now["may"], MAY_BY_HIT: lambda: now["by_hit"]}.items():
    if at in guest.HOOKS:
        uc.hook_del(guest.HOOKS.pop(at))
    guest.CALLED[at] = its
    guest.HOOKS[at] = uc.hook_add(guest.UC_HOOK_CODE, guest.at_call, begin=at, end=at)


def begin():
    guest.begin()
    for at, text in NAMES.items():
        guest.new_name(at, text)
    uc.mem_write(guest.GAME, bytes(0x1C00))
    guest.put(WINDOW, bits(0.34))
    guest.put(0x79A998, 0, 0, bits(1))                   # made as the program starts: ahead and up
    guest.put(0x79A968, 0, bits(1), 0)
    for mask in (0x75DC84, 0x74D914, 0x75760C):
        guest.put(mask, 3)
    now.update(says=0, open=0, joint=None, starts=1, kind=0, can=1, hangs=0, ability=0, collider=0, may=1, shot=0, **{"is": 1})


def entity(x, y, z, *angles):
    its = room(0x1C8)
    guest.put(its + 0x64, *(bits(1) if i % 5 == 0 else 0 for i in range(16)))
    guest.put(its + 0xB0, bits(1), bits(1), bits(1), 7)
    guest.put(at := room(12), *angles)
    guest.call(0x1D7200, its, at, 0)
    guest.put(at, x, y, z)
    guest.call(0x1D73E0, its, at, 0)
    uc.mem_write(its + 0xF8, b"\0"), uc.mem_write(its + 0x108, b"\0")
    return its


def values(given):
    """What an action says with a tag: names, kinds and values."""
    at, rows, data = room(0x54), room(0xC * len(given) + 0xC), b""
    for i, (name, kind, value) in enumerate(given):
        guest.put(rows + 0xC * i, guest.hash_of(name.encode()), len(data), ord(kind))
        data += struct.pack("<I", value) if kind != "s" else value.encode() + b"\0"
    guest.put(at, rows, len(given))
    stream = base.Original.stream(None, data)
    uc.mem_write(at + 0x30, bytes(uc.mem_read(stream, 0x24)))
    guest.put(at + 0x44, word(stream + 0x14))
    return at


def counters(hers, theirs, begun, seconds, boss, says, touched):
    begin()
    melee, who, mind = room(0x100), entity(0, 0, 0, 0, theirs, 0), room(0x900)
    guest.put(melee + 8, entity(0, 0, 0, 0, hers, 0))
    uc.mem_write(melee + 0x87, bytes([begun]))
    guest.put(melee + 0x88, seconds)
    guest.put(who + 0x16C, mind)
    guest.put(mind + 0x814, room(4))
    guest.put(who + 0x15C, room(0x40))
    guest.put(who + 0x1A0, room(4))
    now["is"] = boss
    now["says"] = values(says) if says is not None else 0
    guest.new_name(kind := room(4), touched.strip("-").encode())
    now["kind"] = kind
    guest.call(0x5ACD34, melee, who, room(4) if touched != "-" else 0)
    return [str(uc.reg_read(guest.R[0]))]


def countered(place, hers, kind, says, starts_, joint_, fail, blow):
    begin()
    own, her, part, melee = entity(*place), entity(*hers), room(0x1EC), room(0x100)
    guest.put(part + 8, own)
    guest.put(part + 0xC8, fail)
    guest.put(melee + 0x8C, blow)
    guest.put(own + 0x15C, room(0x40))
    guest.put(own + 0x148, room(8))
    guest.put(collider := room(0x90), 0)
    now.update(says=values(says) if says is not None else 0, starts=starts_, joint=joint_, ability=melee, collider=collider, shape=room(4), started="-")
    guest.put(collider + 0x74, now["shape"])
    guest.put(guest.GAME + 0x318, guest.SCENARIO)
    guest.put(guest.SCENARIO + 0x4D8, room(4))
    grab = 0
    if kind:
        grab = room(0x6C)
        uc.mem_write(grab + 0x14, bytes([kind - 1]))
    guest.call(0x325634, part, her, grab)
    known = word(own + 0xBC)
    assert known & 1
    return [f"plays {now['started'] or '-'} {word(part + 0xD8):x} {word(part + 0x1C4)} moved {byte(own + 0xF8)} {byte(own + 0x108)} at " + " ".join(f"{word(own + at):x}" for at in (0x70, 0x80, 0x90))
            + " by " + " ".join(f"{each:x}" for each in guest.words(own + 0xA4, 3))]


def reach(own, hers, in_air, joint_, ready, open_, may, by_hit, can, hangs, goes_in, kinds, by, state, asked):
    begin()
    its, her, part, settings, mind, table = entity(*own), entity(*hers), room(0xFC), room(0x4C), room(0x900), room(0x200)
    guest.put(part + 8, its)
    guest.put(part + 0xF4, settings)
    uc.mem_write(part + 0x44, bytes([ready]))
    guest.put(its + 0xF4, goes_in)
    guest.put(its + 0x16C, mind)
    guest.put(mind, table)
    guest.put(table + 0xD0, MAY_BY_HIT, MAY)
    guest.put(its + 0x15C, room(0x40))
    guest.put(her + 0x184, room(0xFC))
    guest.put(her + 0x5C, of := room(0x120))
    guest.put(her + 0x150, room(4))
    for who, up in zip((her, its), in_air):
        guest.put(who + 0x148, moves := room(0x200))
        uc.mem_write(moves + 0x81, bytes([up]))
    guest.new_name(of + 0x38, b"samus")
    now.update(joint=joint_, open=open_, may=may, by_hit=by_hit, can=can, hangs=hangs)
    where, all_ = settings + 0x38, []
    for name, action, target, passes, *ranges in kinds:
        guest.put(where, grab := room(0x70))
        guest.new_name(grab + 4, name.encode()), guest.new_name(grab + 8, action.encode())
        guest.put(grab + 0xC, word(FIRST) + 4)
        if target != "-":
            guest.new_name(grab + 0xC, target.encode())
        uc.mem_write(grab + 0x15, bytes([passes]))
        for at, (*box, she_stands, it_stands) in zip((0x1C, 0x44), ranges):
            guest.put(grab + at, *box, bits(-1), bits(-1), 4 * she_stands, 4 * it_stands)
        where = grab + 0x6C
        all_.append(grab)
    answers = []
    for function in (0x5A92D0, 0x5A9688):
        guest.call(function, part, her, 0)
        got = uc.reg_read(guest.R[0])
        answers.append(str(all_.index(got) if got else -1))
    shot, hit, holds = room(0x1C8), room(0x80), word(her + 0x184)      # by nobody, by her, by a shot of hers or by one of nobody's
    now["shot"] = room(0x200)
    guest.put(shot + 0x148, now["shot"])
    guest.put(now["shot"] + 0x178, handle(her if by == 2 else 0))
    guest.put(hit + 8, (0, her, shot, shot)[by])
    uc.mem_write(holds + 0x48, bytes([state]))
    guest.put(holds + 0x4C, handle((0, its, her)[asked]))
    guest.call(0x2BFE08, part, hit)
    asks = word(holds + 0x4C) and word(word(holds + 0x4C) + 8)
    found["she lets it be"] += bool(state) and not byte(holds + 0x48)
    return [" ".join(answers), f"asks {byte(holds + 0x48)} {[0, its, her].index(asks)}"]


def handle(of):
    guest.put(at := room(12), 0, 9, of)
    return at if of else 0


def matrix(rng, x, y):
    turn = rng.uniform(-3, 3)
    c, s = math.cos(turn), math.sin(turn)
    return tuple(bits(f32(each)) for each in (c, -s, 0, x, s, c, 0, y, 0, 0, 1, rng.uniform(-20, 20), 0, 0, 0, 1))


def place(rng, turned):
    a = rng.choice
    side = f32(a((-1, 1)) * math.pi / 2)
    angles = (0, side, 0) if not turned else (f32(rng.uniform(-1.5, 1.5)), a((side, f32(rng.uniform(-3, 3)))), a((0, f32(rng.uniform(-0.5, 0.5)))))
    return tuple(bits(f32(each)) for each in (rng.uniform(-400, 400), rng.uniform(-300, 300), a((0, 0, rng.uniform(-9, 9))), *angles))


def flat(values_):
    return [each for value in values_ for each in (flat(value) if isinstance(value, (tuple, list)) else (value,))]


GOING = random.Random("how long it is there yet")


def draw(rng):
    a = rng.choice
    chance = lambda share: int(rng.random() < share)   # noqa: E731
    what = a(("counters", "countered", "countered", "reach", "reach"))
    if what == "counters":
        side = lambda: bits(f32(a((math.pi / 2, -math.pi / 2, math.pi / 2, -math.pi / 2, 0, 1.2, -1.2))))   # noqa: E731
        says = None if chance(0.05) else []
        if says is not None:
            if chance(0.93):
                says.append(("SyncBlockAction", "s", a(("fail", "fail", "fail", ""))))
            if chance(0.4):
                says.append(("SyncBlockWindowTime", *a((("f", bits(0.2)), ("f", bits(0.5)), ("f", bits(-1)), ("i", 1), ("i", 0)))))
            if chance(0.5):
                says.append(("Collider", "s", a(("", "head", "core,head", "core,body,head", "body", "headless"))))
        return what, side(), side(), chance(0.95), bits(f32(a((0.05, 0.1, 0.19, 0.2, 0.3, 0.33999999, 0.34, 0.341, 0.45, 0.7)))), chance(0.95), says, a(("head", "head", "core", "body", "-", "arm"))
    if what == "countered":
        kind = a((0, 1, 2, 2))
        says = None if chance(0.04) else [each for each in (("SyncBlockAction", "s", a(("open", "open", "open", ""))), ("SyncBlockNoGrabAction", "s", a(("closed", "closed", "closed", "")))) if chance(0.95)]
        own, hers = place(rng, chance(0.6)), place(rng, 0)
        return what, own, hers, kind, says, chance(0.95), matrix(rng, rng.uniform(-60, 60), rng.uniform(-60, 60)) if chance(0.9) else None, bits(f32(rng.uniform(0, 3))), rng.randrange(3)
    own, hers = place(rng, 0), place(rng, 0)
    ranges = lambda: (*(bits(each) for each in (-1000, -a((100, 200, 600)), -1000, 1000, a((100, 200, 600)), 1000)), chance(0.3), chance(0.15))   # noqa: E731
    kinds = [(a(("samus", "samus", "samus", "other")), a(("one", "two")), a(("-", "third")), chance(0.1), ranges(), ranges()) for _ in range(rng.randrange(1, 4))]
    x, y = (struct.unpack("<f", struct.pack("<I", each))[0] + rng.uniform(-150, 150) for each in own[:2])
    return what, own, hers, (chance(0.2), chance(0.3)), matrix(rng, x, y) if chance(0.95) else None, chance(0.9), chance(0.9), chance(0.95), chance(0.85), chance(0.95), chance(0.05), bits(GOING.choice((*12 * (-1,), 0, 2))), kinds, a((0, 1, 1, 1, 2, 2, 3)), a((0, 1, 1, 1, 2)), a((0, 1, 1, 1, 2))


def main():
    rng = random.Random("countered")
    ours = subprocess.Popen([os.environ["MSR_PROGRAM"]], stdin=subprocess.PIPE, stdout=subprocess.PIPE, text=True)

    def send(*line):
        print("\t".join("~" if each is None else each if isinstance(each, str) else f"{each:x}" for each in line), file=ours.stdin, flush=True)
        said = []
        while (its := ours.stdout.readline()) not in (".\n", ""):
            said.append(its.rstrip("\n"))
        return said

    def told(line):
        """A list goes with how many it has; nothing at all is a ~."""
        for each in line:
            if isinstance(each, list):
                yield len(each)
                yield from flat(each)
            elif isinstance(each, tuple):
                yield from flat(each)
            else:
                yield each

    now["send"] = send
    count = 6000
    ways = Branches(uc, (0x2BFE08, 0x2BFEBC))
    for number in range(count):
        what, *given = draw(rng)
        wanted = {"counters": counters, "countered": countered, "reach": reach}[what](*given)
        got = send(what, *told(given))
        if wanted != got:
            raise SystemExit(f"request {number}: {what} {given}\n  original {wanted}\n  ours     {got}")
        found[f"{what} {wanted[0].split(' at ')[0] if what == 'reach' or what == 'counters' else wanted[0].split()[1]}"] += 1
    for each in ("counters 0", "counters 1", "countered open", "countered closed", "countered -", "a wall is in the way", "reach -1 -1", "reach 0 0", "reach 0 -1", "reach 1 1", "she lets it be"):
        if found[each] < 40:
            raise SystemExit(f"hardly any case of {each}: {found}")
    ways.check(20, NEVER)
    print(f"{count} requests alike; {dict(found)}")


if __name__ == "__main__":
    main()
