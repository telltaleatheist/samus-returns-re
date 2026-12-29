#!/usr/bin/env python3
"""Samus swings from a point that the Grapple Beam holds, ours (src/game/world/samus_swing.cpp) against the original's: her states' step (0x6A9D88) from the moment the beam holds the point on, with her way there (0x43E4C4, 0x43E250, 0x3F6998,
0x2A1A94), how she hangs below it and swings (0x43CE10, 0x43D48C, 0x43CC58, 0x43D590, 0x43D9BC), the stick and the numbers (0x43D07C, 0x43EE04, 0x5CA294), her pushes (0x43DF0C, 0x43D818, 0x43EA54), how she turns (0x43E77C, 0x43EC88, 0x3F72A8),
the room that she needs (0x43E8C0), that no ground counts meanwhile (0x3F836C), and how it ends: 0x43D0E8, 0x43D048, a wall (0x43CC0C, 0x5CA270) and the jump button (0x399214).

Drawn points, places, speeds, sticks, actions, a wall and numbers of the tunable, step by step. What is started, how she moves and turns, all that the swing keeps, the frame and the beam are compared bit by bit.

Stood in for in the original: what samus_hangs_at_points does, which action plays and how far it is (0x19E888, 0x5B3498, 0x5B3900, 0x1D8444), what it names (0x5B3674), and how it moves her (0x5B4078). Run by the test ledger (docs/testing.md), which sets MSR_PROGRAM."""
import collections
import math
import os
import random
import struct
import subprocess
import sys

import samus_hangs_at_points as hangs
import samus_pulls as pulls
from samus_pulls import GRAPPLES, SPINS, bits, byte, guest, number, room, told, uc, word

KEEPS_PUSH, NO_SPIN, SWING = 64, 128, 1                                                                # SWING is a kind of point
NUMBERS = 0x3C, 0x40, 0x48, 0x4C, 0x50, 0x60, 0x64, 0x68, 0x6C, 0x70, 0x74, 0x78, 0x7C, 0x80, 0x84, 0x88, 0x8C, 0xA0, 0xA4, 0xA8, 0xB8   # as the probe's "numbers" has them
USUAL = 300, 550, 1500, 9000, 3, 0.1, 6000, 0.6, 0.3, 2, 1, 0.2, 4, 2500, 20000, 10, 0.1, 500, 1200, 900, 1
SWINGS = ("grappleupinit", "grappleloopend", "grappleturn", "grappleendforward", "grapplerelax", "grapplestartforward", "grapplebackward", "grappleforward2backward", "grapplebackward2forward", "grappleforward", "grapplebrake",
          "grappleinstantimpulse", "spinjumpinit", "relaxanalogwide", "crouchanalogwide", "fallanalog", "relaxanalogwideinvert", "crouchanalogwideinvert", "fallanaloginvert", "grapple2fall")
ACTIONS = hangs.ACTIONS + SWINGS
NAMES = dict(zip((0x708478, 0x708458, 0x708474, 0x708438, 0x708464, 0x708470, 0x708420, 0x708440, 0x708424, 0x70843C, 0x70842C, 0x708454, 0x708DB4, 0x708B84, 0x7080FC, 0x7082C8, 0x70F3A4, 0x70F3A8, 0x70F3AC, 0x70841C), SWINGS))
NAMES |= {0x708E30: "SwingAccelImpulseAnim", 0x708E34: "SwingEndAnim", 0x7085C4: "Ignore Stop Grapple Impulse", 0x7085BC: "Ignore SpinJump", 0x708354: "FullBody"}
hangs.ACTIONS = pulls.ACTIONS = ACTIONS
hangs.TAGS.update({"Ignore Stop Grapple Impulse": KEEPS_PUSH, "Ignore SpinJump": NO_SPIN})
SAYS = {"SwingEndAnim": 0x52BCF8, "SwingAccelImpulseAnim": 0x52B7A4}                                   # where the original's code has "grapplestartforward" and "grapplebackward"
STARTED = guest.CALLED[0x1E1FF8]
found = collections.Counter()
now_ = []                                                                                              # what the ground's own part was asked


def named():
    which = guest.said(guest.arg(2))
    if pulls.now.names[which]:
        guest.put(guest.arg(3), SAYS[which])
    return pulls.now.names[which]


def started():
    done = STARTED()
    if done:                                                                                           # half of the actions turn her
        now = pulls.now
        now.turns_her(ACTIONS.index(now.action) < 13 or ACTIONS.index(now.action) % 2 == 0, stays=False), guest.put(now.node + 0x6C, 0)
        now.frame_now = 1
    return done


def moved():
    guest.put(word(uc.reg_read(guest.arm.UC_ARM_REG_SP)), *(0x3F800000 if i % 5 == 0 else 0 for i in range(16)))
    return 0


for each, does in {0x19E888: lambda: int(guest.said(guest.arg(1)) == pulls.now.action), 0x5B3498: lambda: pulls.now.name_at[pulls.now.action], 0x5B3900: lambda: pulls.now.name_at[ACTIONS[pulls.now.before]], 0x1D8444: lambda: pulls.now.frame_now,
                   0x5B3674: named, 0x5B4078: moved, 0x1E1FF8: started, 0x1ED304: lambda: 0, 0x2CAD70: lambda: now_.append(1) or 0}.items():
    if each in guest.HOOKS:
        uc.hook_del(guest.HOOKS.pop(each))
    guest.CALLED[each] = does
    guest.HOOKS[each] = uc.hook_add(guest.UC_HOOK_CODE, guest.at_call, begin=each, end=each)


class Original(hangs.Original):
    def __init__(self, at, angles, places, wall):
        self.names, self.before, self.frame_now = {each: 0 for each in SAYS}, 0, 0
        pulls.FAR_BOX = pulls.FAR_BOX[:-20] + struct.pack("<5f", *map(number, wall[:2]), 0, 50, 50)
        super().__init__(at, angles, 0, places, SWING)
        for where, text in NAMES.items():
            guest.new_name(where, text.encode())
        self.name_at = {}
        for each in ACTIONS:
            guest.new_name(at := room(4), each.encode())
            self.name_at[each] = at
        for start in (0x7C3DDC,):
            guest.put(start, *(bits(each) for axis in hangs.AXES for each in axis))
        guest.put(self.point_entity + 0x60, self.level.at)
        guest.put(0x76F2C4, 0)                                    # what tests two colliders, made once: its memory was taken back
        guest.put(0x704A44, 0x100000, 0x7C0000)     # a text there is never given back

    def turns_her(self, does, stays=True):
        tree = word(word(self.samus + 0x15C) + 0x30)
        uc.mem_write(tree + 0x149, bytes([does]))
        guest.put(tree + 0x144, self.node if does or stays else 0)

    def do(self, what, *given):
        moves, plays, first = self.moves, word(self.samus + 0x15C), []
        swing = moves + 0x794 + 0x54
        if what == "numbers":
            for offset, value in zip(NUMBERS, given):
                guest.put(hangs.TUNED + offset, value)
            uc.mem_write(hangs.TUNED + 0x90, bytes([given[-1]]))
        elif what == "plays":
            self.before, self.frame_now, into, turns, self.names["SwingEndAnim"], self.names["SwingAccelImpulseAnim"], free = given
            guest.put(self.node + 0x6C, into), guest.put(self.aim + 0x100, free)
            self.turns_her(turns)
        elif what == "hits":
            guest.put(touch := room(0x38), 0, 0, 0, 0, 0, given[0], 0, 0, 0, bits(1), 0)
            own = word(moves + 0x794 + 0x14)
            if word(word(moves + 0x754) + 8) == 2 and own and word(own + 8) == 2:
                guest.call(0x43CC0C, swing, touch)              # its own part of 0x3F664C, that the usual one follows
                first = [f"goes on to touch {uc.reg_read(guest.R[0]) & 0xFF}"]
        elif what == "ground" and word(word(moves + 0x754) + 8) == 2:
            now_.clear(), guest.call(0x3F836C, moves + 0x794, room(8))
            first = ["the ground counts" if now_ else "the ground doesn't count"]
        said = super().do(what, *given)
        if what in ("holds", "drops"):
            return said
        its = lambda at, count: "".join(f" {each:x}" for each in guest.words(at, count))                        # noqa: E731
        state = lambda at: word(word(at) + 8) if word(at) else 1                                                # noqa: E731
        guest.call(0x1D9014, self.samus + 0x64) if not word(self.samus + 0x64 + 0x58) & 1 else None
        return [*first, *said, f"swing {state(swing + 0x14)} {state(swing + 0x50) - 1} push {byte(swing + 0x138)} {word(swing + 0x140)} stick {word(swing + 0x14C)} {word(swing + 0x150)} {byte(swing + 0x154)} hit {byte(swing + 0x160)}"
                f" waits {byte(swing + 0x161)} {word(swing + 0x164)}" + its(swing + 0x13C, 1) + its(swing + 0x144, 2) + its(swing + 0x158, 2) + " rises" + its(moves + 0x268, 4) + " faces" + its(self.samus + 0x64 + 0x40, 3)
                + " motion" + its(plays + 0xAC, 1)]


def main():
    rng = random.Random("samus swings")
    ours = subprocess.Popen([os.environ["MSR_PROGRAM"]], stdin=subprocess.PIPE, stdout=subprocess.PIPE, text=True)

    def send(line, answers=True):
        print(line, file=ours.stdin, flush=True)
        out = []
        while answers and (its := ours.stdout.readline()) not in (".\n", ""):
            out.append(its.rstrip("\n"))
        return out

    odd = lambda value: rng.choice((math.nan, math.inf, 0.0)) if rng.random() < 0.01 else value                 # noqa: E731
    for turn in range(int(os.environ.get("TURNS", 3000))):
        at = [bits(rng.uniform(-900, 900)), bits(rng.uniform(-200, 900)), 0]
        angles = [bits(rng.choice((0, 0, 0, 0.4))), bits(rng.choice((0, 0, 0, 0.0000099, -0.00002, 1.5707964, -1.5707964, rng.uniform(-3, 3)))), bits(rng.choice((0, 0, 0, 1.5707964)))]
        places = [[at[0], at[1], 0]] * 3
        wall = [bits(number(at[0]) + rng.uniform(-900, 900)), bits(rng.choice((-3000, -3000, number(at[1]) + rng.uniform(-900, 900)))), 0]
        theirs = Original(at, angles, places, wall)
        send(f"new {SWING:x} 0 0 " + told(f"{each:x}" for each in (*at, *angles, 0, *sum(places, []), *wall)), answers=False)
        numbers = [bits(odd(each * rng.choice((1, 1, 0.8, 1.3)))) for each in USUAL] + [int(rng.random() < 0.9)]
        near, far_ = number(numbers[0]), number(numbers[1])
        far = rng.choice((rng.uniform(0, 700), rng.uniform(near, far_), near, far_, far_ + 40)) if math.isfinite(near + far_) else 300
        side = rng.choice((rng.uniform(-math.pi, 0), rng.uniform(-math.pi, 0), -math.pi / 2, -math.pi / 2 + rng.uniform(-0.1, 0.1), rng.uniform(0, math.pi)))
        her = [number(at[0]) + far * math.cos(side), number(at[1]) + far * math.sin(side), rng.choice((0, 0, 0, 30))]
        if rng.random() < 0.02:
            her[:2] = number(at[0]), number(at[1])
        faces_, said, held, speed, stick, action = rng.choice((1, -1)), [], False, [rng.choice((0, 300, -900)), rng.choice((0, -700, 400)), 0], (0, 0), None
        steps = ["numbers", "tuned"] + ["plays", "step"] * rng.randrange(2) + ["plays", "holds"]
        for i in range(rng.choice((8, 16, 40))):
            steps += ["air"] * (rng.random() < 0.05) + ["plays"] * (rng.random() < 0.4) + ["step"] + ["jump"] * (rng.random() < 0.03) + ["hits"] * (rng.random() < 0.05) + ["ground"] * (rng.random() < 0.05) + ["hittable"] * (rng.random() < 0.03)
            steps += ["drops"] * (rng.random() < 0.02) + ["dies", "lives"] * (rng.random() < 0.005) + ["more"] * (rng.random() < 0.05)
        for step in steps:
            given = []
            if step == "holds":
                held, given = True, [bits(rng.choice((120, 140)))]
            elif step == "numbers":
                given = numbers
            elif step == "tuned":
                given = [bits(odd(each)) for each in (150, 300, number(numbers[2]), 20000, 3, 0.1, rng.choice((0, 5, 100)), rng.choice((0, 50, 1000)), rng.choice((0, 500, 9000)))]
            elif step == "plays":
                given = [rng.randrange(len(ACTIONS)), rng.choice((0, 14, 15, 16, 30)), bits(rng.uniform(0, 1)), int(rng.random() < 0.2), rng.randrange(2), rng.randrange(2), bits(rng.choice((0, 1.5707964, 1.5707965, 2, 3, 4.1887, 4.1889, 5)))]
            elif step == "more":
                given = [bits(rng.choice((0, 900))), bits(rng.choice((0, -3700))), 0, rng.choice((0, 4, 6)), 0, bits(rng.uniform(-3, 3)), 0]
            elif step == "air":
                given = [bits(rng.uniform(0, 2)) for _ in range(2)]
            elif step == "jump":
                given = [rng.choice((GRAPPLES, GRAPPLES | SPINS))]
            elif step == "hits":
                given = [bits(odd(rng.choice((0, 1, -1, 0.99999, 0.99998, 1.00001, -1.00002, 0.7071))))]
            elif step == "hittable":
                given = [rng.choice((GRAPPLES, SPINS)), rng.randrange(3)]
            elif step == "step":
                if said and rng.random() < 0.95:
                    of = next(each for each in said if each.startswith("look")).split()
                    speed = [number(int(each, 16)) for each in of[-3:]]
                    played = [each.split()[1] for each in said if each.startswith("plays ")]
                    action = ACTIONS.index(played[-1]) if played and played[-1] in ACTIONS else action
                delta = rng.choice((1 / 30, 1 / 30, 1 / 30, 1 / 60, 0.1))
                if not all(map(math.isfinite, speed)):
                    speed = [0, 0, 0]
                if rng.random() < 0.05:                        # a blow
                    speed = [rng.uniform(-1500, 1500), rng.uniform(-900, 900), 0]
                her = [her[0] + max(-90, min(90, speed[0] * delta)), her[1] + max(-90, min(90, speed[1] * delta)), her[2]]
                faces_ = faces_ if rng.random() < 0.95 else -faces_
                stick = stick if rng.random() < 0.8 else rng.choice(((0, 0), (1, 0), (-1, 0), (0, 1), (0, -1), (0.1, 0.9), (-0.7, -0.7), (0.05, -0.51), (0.11, 0.5), (rng.uniform(-1, 1), rng.uniform(-1, 1)), (1e-6, 0), (odd(0.2), odd(0.6))))
                tags = (GRAPPLES if held else 0) | (SPINS if rng.random() < 0.03 else 0) | (KEEPS_PUSH if rng.random() < 0.3 else 0) | (NO_SPIN if rng.random() < 0.05 else 0)
                turns = [rng.choice((0, 0, 0, 0.3)), faces_ * rng.choice((1.5707964, 1.5707964, 0.7, 0)), rng.choice((0, 0, 0, -0.2))]
                action = action if action is not None and rng.random() < 0.9 else rng.randrange(len(ACTIONS))
                given = [bits(delta)] + [bits(each) for each in (*her, *turns, her[0] + rng.uniform(-3, 3), her[1], 0, *stick, *speed)] + [int(rng.random() < 0.1), int(rng.random() < 0.9), rng.randrange(2), tags, 9, action]
            before, said_now = said, theirs.do(step, *given)
            mine = send(f"{step} " + told(f"{each:x}" for each in given), answers=step not in ("holds", "drops"))
            if mine != said_now:
                sys.exit(f"turn {turn}, {step} {[number(each) if each > 99 else each for each in given]}: differs\n  before " + "\n         ".join(before) + "\n  theirs " + "\n         ".join(said_now) + "\n  ours   " + "\n         ".join(mine))
            count(step, before, said_now)
            said = said_now or said
    ours.stdin.close()
    wanted = ("step", "dies", "drops", "she goes there", "she comes there and hangs", "she comes there and swings", "she hangs", "she swings", "she begins to swing", "she ends to swing", "she lets go on her way", "she lets go as she hangs",
              "she jumps off", "a push", "she brakes", "it gets shorter", "it gets longer", "the next length waits", "she hits a wall", "lets go 1", "the ground doesn't count", "goes on to touch 1", *(f"plays {each}" for each in SWINGS if each not in ("grappleforward", "relaxanalogwide", "crouchanalogwide", "fallanalog")))
    for each in wanted:
        if found[each] < 10:
            sys.exit(f"hardly any time {each}: {dict(found)}")
    print(", ".join(f"{many} {what}" for what, many in found.items()))


def count(step, before, said):
    found[step] += 1
    of = lambda lines: next((each.split() for each in lines if each.startswith("swing ")), ["swing", "1", "0"] + ["0"] * 12)   # noqa: E731
    was, its = of(before), of(said)
    if step == "step":
        found["she goes there"] += its[1] == "2"
        found["she comes there and hangs"] += was[1] != "3" and its[1:3] == ["3", "0"]
        found["she comes there and swings"] += was[1] != "3" and its[1:3] == ["3", "1"]
        found["she hangs"] += its[1:3] == ["3", "0"]
        found["she swings"] += its[1:3] == ["3", "1"]
        found["she begins to swing"] += was[1:3] == ["3", "0"] and its[1:3] == ["3", "1"]
        found["she ends to swing"] += was[1:3] == ["3", "1"] and its[1:3] == ["3", "0"]
        found["she lets go on her way"] += was[1] == "2" and its[1] == "1"
        found["she lets go as she hangs"] += was[1] == "3" and its[1] == "1"
        found["she jumps off"] += was[1] == "3" and its[1] == "1" and any(each.startswith(("plays spinjumpinit", "plays fall")) for each in said)
        found["a push"] += its[1:3] == ["3", "1"] and its[4:6] == ["1", "1"]
        found["she brakes"] += its[5] == "2"
        found["it gets shorter"] += was[1] == its[1] == "3" and was[8] == "2" and its[8] == "1"
        found["it gets longer"] += was[1] == its[1] == "3" and was[8] == "1" and its[8] == "2"
        found["the next length waits"] += its[13] == "1"
    found["she hits a wall"] += was[11] == "0" and its[11] == "1"
    for each in said:
        if each.startswith("plays "):
            found[each.rsplit(" ", 2)[0]] += 1
        elif each.split()[0] in ("lets", "goes") or each.startswith("the ground"):
            found[each.strip()] += 1


if __name__ == "__main__":
    main()
