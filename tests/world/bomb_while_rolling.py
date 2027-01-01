#!/usr/bin/env python3
"""A press of fire while Samus's action doesn't let her fire (the tag "Cant Fire"), ours (src/game/world/gun_component.cpp) against the original's 0x2AC270: as she becomes the ball, in an
action with "2mb" in its name (0x1BECA4), the ball's gun is asked in her place (0x2AC304 to 0x2AC370, 0x2AC634 to 0x2AC6B8), its second one only if it is owned (0x5CC004), and nothing
if its part "FIRE" has a shot waiting (0x5A92A8, 0x2BD11C). Drawn: which of her guns, the actions of both, what the ball has. What both parts "FIRE" were asked for is compared, and
whether a shot is kept.

Stood in for in the original: what guns.py says, and the search for a tag (0x1ED304), and that a second gun can fire (0x5AA9A8). A shot of hers that waits in other actions is samus_shoots.
"""
import collections
import os
from pathlib import Path
import random
import struct
import subprocess
import sys

sys.path.insert(0, str(Path(__file__).resolve().parent))
import guns  # noqa: E402
from guns import amounts, byte, guest, room, uc, word  # noqa: E402

uc.hook_del(guest.HOOKS.pop(0x2AC270))
guest.CALLED.pop(0x2AC270)
now = {}
NAMES = "crouch2mb", "fall2mb", "spinfall2mb", "climb1m2mb", "crouch", "mb2relax", "meleecharge", ""


def tag():
    tree, found = guest.arg(0), guest.arg(2)
    has = guest.said(guest.arg(1)) == "Cant Fire" and now["cant"].get(tree, 0)
    guest.put(found, now["span"] if has else 0, 0)
    return int(has)


for at, its in {0x1ED304: tag, 0x1E9878: lambda: now["parts"].get((guest.arg(0), guest.said(guest.arg(1))), 0), 0x1EB828: lambda: int(guest.arg(0) != 0), 0x5AA9A8: lambda: 1}.items():
    if at in guest.HOOKS:
        uc.hook_del(guest.HOOKS.pop(at))
    guest.CALLED[at] = its
    guest.HOOKS[at] = uc.hook_add(guest.UC_HOOK_CODE, guest.at_call, begin=at, end=at)


def theirs(first, cant, action, runs, ball_cant, ball_action, there, second, owned, waits, kept):
    its = guns.Original(True)
    for at, text in ((0x707FAC, b"Cant Fire"), (0x749E14, b"2mb"), (0x708490, b"GUN"), (0x7082E0, b"FIRE"), (0x7082E8, b"Fire Action Shot"), (0x7082E4, b"Fire Action"),
                     (0x707F48, b"Buffer Input"), (0x749E18, b"Buffer Input Action"), (0x749E1C, b"Buffer Input Action Forbidden")):
        guest.new_name(at, text)
    link = word(guest.GAME + 0xF4)
    ball, her_part, kind = word(link + 8), its.part, room(0x80)
    guest.call(0x2BD0BC, guest.ALLOCATOR)
    fires = uc.reg_read(guest.R[0])
    guest.put(its.ball + 0x30, handle := room(0xC))
    guest.put(handle + 8, fires)
    guest.put(fires + 8, ball)
    guest.put(span := room(0xC), 0, 0, room(0x60))
    now.update(span=span, parts={}, cant={})
    for whose, name, is_running, cannot in ((its.entity, action, runs, cant), (ball, ball_action, 1, ball_cant)):
        guest.put(whose + 0x15C, plays := room(0x140))
        guest.put(plays + 0x30, tree := room(0x100))
        guest.put(tree + 0xB4, listed := room(4), 1)
        guest.put(listed, node := room(0xA0))
        uc.mem_write(node + 0x10, bytes([is_running]))
        guest.put(node + 0x84, act := room(0xF8))
        guest.new_name(act + 0x20, name.encode())
        now["cant"][tree] = cannot and is_running
    for part in (its.ball, her_part):
        its.part = part
        its.told(0x2A874C, b"beam\0CPowerBeamGun\0third\0" + bytes(4) + b"\0burst\0charge\0\0\0sound\0" + struct.pack("<2i", 0, 0))
        if part == her_part or second:
            its.told(0x2A91D4, b"missile\0CMissileGun\0shot\0" + bytes(4) + b"item\0left\0at\0sound\0" + bytes(1))
    amounts[its.others, "item"] = owned
    amounts[its.inventory, "item"] = 1
    for part in (her_part, its.ball):
        guns_first, seconds = guest.rows(part + 0x6C, 0x18), list(guest.rows(part + 0x84, 4))
        guest.put(part + 0x9C, word(next(iter(guest.rows(guns_first[0], 4)))), word(seconds[0]) if seconds else 0)
        uc.mem_write(part + 0xAC, bytes([kept]))
    if waits:
        guest.put(fires + 0x30, word(its.ball + 0x9C))
    if there & 1:
        now["parts"][ball, "GUN"] = its.ball
    if there & 2:
        now["parts"][ball, "FIRE"] = fires
    if not there & 4:
        guest.put(link + 8, 0)
    guest.call(0x2AC270, her_part, first)
    return [f"{who} {byte(part + 0xAC)} {guest.said(word(at + 0x30) + 0x10) if word(at + 0x30) else '-'} {byte(at + 0x34)} {word(at + 0x38) if word(at + 0x30) else 0} {byte(at + 0x3C)} {byte(at + 0x3D)}"
            for who, part, at in (("hers", her_part, its.fires), ("ball's", its.ball, fires))]


def main():
    rng, found = random.Random("2mb"), collections.Counter()
    ours = subprocess.Popen([os.environ["MSR_PROGRAM"]], stdin=subprocess.PIPE, stdout=subprocess.PIPE, text=True)
    for turn in range(600):
        often = lambda share: int(rng.random() < share)
        case = (often(0.5), often(0.85), rng.choice(NAMES), often(0.95), often(0.1), rng.choice(("relax", "crouch2mb")) if turn % 10 == 0 else "relax", 7 if often(0.8) else rng.randrange(8), often(0.7), often(0.6), often(0.15), often(0.5))
        if case[4] and "2mb" in case[5]:                         # it would ask itself without an end
            continue
        original = theirs(*case)
        print(*(each or "-" for each in map(str, case)), file=ours.stdin, flush=True)
        mine = [ours.stdout.readline().rstrip("\n") for _ in original]
        if mine != original:
            sys.exit(f"turn {turn}, {case}: differs\n  theirs {original}\n  ours   {mine}")
        first, cant, action, runs, ball_cant, _, there, second, owned, waits, _ = case
        hers, balls = (each.split()[2] for each in original)
        rolls = cant and runs and "2mb" in action
        found["shots of hers"] += hers != "-"
        found["bombs"] += rolls and not waits and balls == "beam"
        found["by the second button"] += rolls and not first and balls == "missile"
        found["a first one by the second button, without a second"] += rolls and not first and not waits and not second and balls == "beam"
        found["and with one that isn't owned"] += rolls and not first and not waits and second and not owned and balls == "beam"
        found["with one that waits"] += bool(rolls and waits and there == 7)
        found["without the ball or a part of it"] += bool(rolls and there != 7 and balls == "-")
        found["in another action that can't"] += bool(cant and runs and not rolls and hers == balls == "-")
        found["the ball can't either"] += bool(rolls and ball_cant and there == 7 and balls == "-")
    if min(found.values()) < 3:
        sys.exit(f"too few of a kind: {dict(found)}")
    print(", ".join(f"{count} {what}" for what, count in found.items()))


if __name__ == "__main__":
    main()
