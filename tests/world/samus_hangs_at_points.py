#!/usr/bin/env python3
"""The Grapple Beam draws Samus to a point, where she hangs, ours (src/game/world/samus_grapple.cpp) against the original's: her states' step (0x6A9D88) from the moment the beam holds the point on, with 0x3F8520, 0x435DB0, 0x4361AC, 0x436454,
0x3F6998, 0x436120, 0x4362BC, 0x3F72A8, 0x444BE8, 0x435B74, 0x435AC4, 0x3F6EC4 and 0x3F6DBC, and how it ends: 0x34B690, 0x34B81C, 0x435D7C. Then what else looks at it: which touches stop her (0x435A48), the jump button (0x2D5F28,
0x399214), and where she can be hit (0x2CA9B4).

Drawn points, places, turns, speeds and numbers of the tunable, step by step. What is started, how she moves and turns, the frame, the gun's lock and the beam are compared bit by bit.

Stood in for in the original: what samus_pulls does, and how an action moves her by itself (0x353E4C; `actions` has it). Run by the test ledger (docs/testing.md), which sets MSR_PROGRAM."""
import collections
import math
import os
import random
import subprocess
import sys

import samus_pulls as pulls
from samus_pulls import GRAPPLES, SPINS, bits, byte, guest, number, place, room, told, uc, word

SMALLEST, CROUCHES, RUNS, HANG, HANG_STATE = 8, 16, 32, 2, 3                                          # HANG is a kind of point
TUNED = 0x7C3E48
NUMBERS = 0x38, 0x44, 0x48, 0x54, 0x58, 0x5C, 0xAC, 0xB0, 0xB4                                         # as the probe's "tuned" has them
ACTIONS = pulls.ACTIONS + ("grappleinit", "grapplehanginit", "grapplehanginitshort", "grapplehang")
NAMES = {0x7084B4: "HangPoint", 0x708450: "grappleinit", 0x708448: "grapplehanginit", 0x70844C: "grapplehanginitshort", 0x708F14: "Unassigned", 0x708D9C: "Spin Jump Collider", 0x74ED98: "Need Smallest Hittable", 0x74ED9C: "To Morph Collider",
         0x7080F0: "Crouch", 0x7080F4: "Crouch Collider", 0x708BF0: "Run Collider", 0x708DC8: "Stand Collider", 0x708BEC: "Run"}
TAGS = {"Grapple": GRAPPLES, "Spin Jump": SPINS, "Need Smallest Hittable": SMALLEST, "Crouch": CROUCHES, "Run": RUNS}
AXES = (0, 0, 0), (1, 1, 1), (0, 1, 0), (0, -1, 0), (1, 0, 0), (-1, 0, 0), (0, 0, 1)                   # which the original makes as it starts
pulls.ACTIONS = ACTIONS
found = collections.Counter()


def moved():
    guest.put(guest.arg(0), *[0] * 7, *(0x3F800000 if i % 5 == 0 else 0 for i in range(16)))
    return 0


def started():
    done = pulls.started()
    if done:
        guest.put(pulls.now.node + 0x84, pulls.now.actions[pulls.now.action])
    return done


for each, does in {0x353E4C: moved, 0x1E1FF8: started, 0x1ED38C: lambda: int(bool(pulls.now.tags & TAGS.get(guest.said(guest.arg(1)), 0))), 0x2DECC8: lambda: 0, 0x3618A0: lambda: 0, 0x360B38: lambda: 0x111}.items():
    if each in guest.HOOKS:
        uc.hook_del(guest.HOOKS.pop(each))
    guest.CALLED[each] = does
    guest.HOOKS[each] = uc.hook_add(guest.UC_HOOK_CODE, guest.at_call, begin=each, end=each)


class Original(pulls.Original):
    def __init__(self, at, angles, wide, places, kind=HANG):
        super().__init__(kind, 0, 0, at, places)
        for where, text in NAMES.items():
            guest.new_name(where, text.encode())
        for start in (0x7C3D04, 0x7C3D70, 0x7C3F28):
            guest.put(start, *(bits(each) for axis in AXES for each in axis))
        guest.put(0x769370, 3), guest.put(0x7698DC, 3)              # a place whose matrix isn't made of its angles yet; the same
        place(self.point_entity + 0x64, at, angles)
        if wide:
            its = self.colliders_of[word(self.point_entity + 0x1A0)][1]
            guest.new_name(its + 0x28, b"HangPoint")
            guest.put(word(its + 0x74) + 0x44, bits(-wide), bits(-50), bits(wide), bits(50))
        self.node, self.actions = room(0x100), {}
        for i, name in enumerate(ACTIONS):
            self.actions[name] = one = room(0x40)
            guest.put(one + 0x10, bits(10 / (i + 1)))
        guest.put(word(word(self.samus + 0x15C) + 0x30) + 0x144, self.node)

    def do(self, what, *given):
        moves, beam, first = self.moves, self.beam, []
        if what == "tuned":
            for offset, value in zip(NUMBERS, given):
                guest.put(TUNED + offset, value)
        elif what == "air":
            guest.put(moves + 0x148, given[0]), guest.put(moves + 0x2EC, given[1])
        elif what == "more":
            guest.put(moves + 0x150, *given[:3])
            its = word(self.samus + 0x15C)
            guest.put(its + 0xA8, given[3])
            place(its + 0x48, [bits(each) for each in (5, 6, 7)], given[4:])
        elif what == "jump":
            self.tags = given[0]
            uc.mem_write(beam + 0x391, b"\0")
            guest.call(0x2D5F28, self.gun)
            first = [f"lets go {byte(beam + 0x391)}"]
        elif what == "touch":
            guest.put(touch := room(0x38), 0, 0, 0, 0, 0, 0, 0, 0, *given, 0)
            guest.call(0x435A48, moves + 0x794 + 0x1BC, touch)
            first = [f"stops {uc.reg_read(guest.R[0]) & 0xFF}"]
            own = word(moves + 0x794 + 0x14)
            if first == ["stops 0"] and word(word(moves + 0x754) + 8) == 2 and own and word(own + 8) == HANG_STATE:
                guest.call(0x3F664C, moves + 0x794, touch, 0, 0)
                first.append(f"touched {uc.reg_read(guest.R[0]) & 0xFF}")
        elif what == "hittable":
            self.tags = given[0]
            guest.new_name(moves + 0x340, ("Unassigned", "Spin Jump Collider", "To Morph Collider")[given[1]].encode())
            guest.put(moves + 0x240, 0x222)
            guest.call(0x2CA9B4, moves)
            name = guest.said(moves + 0x340)
            first = [f"hit at {'' if name == 'Unassigned' else name}" + " as before" * (word(moves + 0x240) == 0x222)]
            guest.put(moves + 0x240, 0)
        elif what == "step":
            self.seconds, *given = given
            guest.put(self.node + 0x84, self.actions[ACTIONS[given[-1]]])
        said = super().do(what, *given)
        if what in ("holds", "drops"):
            return said
        its = lambda at, count: "".join(f" {each:x}" for each in guest.words(at, count))                        # noqa: E731
        grapple = moves + 0x794
        state = lambda at: word(word(at) + 8) if word(at) else 1                                                # noqa: E731
        lines = [f"hangs {state(grapple + 0x14)} {state(grapple + 0x1D0)} locked {byte(self.guns + 0xDB)}" + its(grapple + 0x270, 3) + its(grapple + 0x33C, 12) + its(grapple + 0x37C, 2) + its(grapple + 0x384, 5) + " added" + its(moves + 0x150, 3) + f" air {byte(moves + 0x81)}" + its(moves + 0x148, 1) + its(moves + 0x2EC, 1)]
        if what == "step":
            lines.append("frame" + its(self.frame + 0x60, 6) + its(self.frame + 0x78, 12))
        after = next(i for i, each in enumerate(said) if each.startswith("look")) + 1
        return [*first, *said[:after], *lines, *said[after:]]


def main():
    rng = random.Random("samus hangs at points")
    ours = subprocess.Popen([os.environ["MSR_PROGRAM"]], stdin=subprocess.PIPE, stdout=subprocess.PIPE, text=True)

    def send(line, answers=True):
        print(line, file=ours.stdin, flush=True)
        out = []
        while answers and (its := ours.stdout.readline()) not in (".\n", ""):
            out.append(its.rstrip("\n"))
        return out

    odd = lambda value: rng.choice((math.nan, math.inf, 0.0)) if rng.random() < 0.02 else value                 # noqa: E731
    for turn in range(int(os.environ.get("TURNS", 3000))):
        at = [bits(rng.uniform(-900, 900)), bits(rng.uniform(-200, 900)), 0]
        angles = [bits(rng.choice((0, 0, 0, 0.4, -1))), bits(rng.choice((0, 0, 0.0000099, 0.00001, -0.00002, 1.5707964, -1.5707964, 3.1415927, rng.uniform(-3, 3)))), bits(rng.choice((0, 0, 0, 1.5707964, -0.7)))]
        wide = rng.choice((0, 50, 60, rng.uniform(10, 200)))
        places = [[at[0], at[1], 0]] * 3
        theirs = Original(at, angles, wide, places)
        send(f"new {HANG:x} 0 0 " + told(f"{each:x}" for each in (*at, *angles, bits(wide), *sum(places, []))), answers=False)
        near = rng.choice((100, 150, 200))
        numbers = [bits(odd(each)) for each in (near, rng.choice((0, 300, 800)), rng.choice((1500, 3000, 400)), rng.choice((5000, 20000, 90000)), rng.choice((-1, 0, 3, 20)), rng.choice((0.05, 0.1, 0.3)), rng.choice((0, 5, 100)),
                                                rng.choice((0, 50, 1000)), rng.choice((0, 500, 9000)))]
        far, side = rng.choice((rng.uniform(0, near + 30), rng.uniform(100, 900), rng.uniform(100, 900), near)), rng.uniform(-math.pi, math.pi)
        side = rng.choice((side, side, math.pi / 2, -math.pi / 2, 0, math.pi))
        her = [number(at[0]) + far * math.cos(side), number(at[1]) + far * math.sin(side), rng.choice((0, 0, 30))]
        if rng.random() < 0.02:
            her[:2] = number(at[0]), number(at[1])
        faces, said, held, speed = rng.choice((1, -1)), [], False, [rng.choice((0, 300, -900)), rng.choice((0, -700, 400)), 0]
        steps = ["tuned"] + ["step"] * rng.randrange(2) + ["holds"]
        for i in range(rng.choice((4, 10, 16))):
            steps += ["more"] * (rng.random() < 0.3) + ["air"] * (rng.random() < 0.2) + ["step"] + ["hittable"] * (rng.random() < 0.2) + ["jump"] * (rng.random() < 0.2) + ["touch"] * (rng.random() < 0.2) + ["tuned"] * (rng.random() < 0.05)
            steps += ["drops"] * (rng.random() < 0.03) + ["dies", "lives"] * (rng.random() < 0.02)
        for step in steps:
            given = []
            if step == "holds":
                held, given = True, [bits(rng.choice((120, 140)))]
            elif step == "tuned":
                given = numbers = [each if rng.random() < 0.7 else bits(number(each) * 1.5) for each in numbers]
            elif step == "more":
                given = [bits(rng.choice((0, 900, -4000))), bits(rng.choice((0, -3700))), 0, rng.choice((0, 4, 6)), *(bits(each) for each in (rng.choice((0, 0.3)), rng.uniform(-3, 3), rng.choice((0, -0.5))))]
            elif step == "air":
                given = [bits(rng.uniform(0, 2)) for _ in range(2)]
            elif step == "jump":
                given = [rng.choice((GRAPPLES, GRAPPLES, GRAPPLES | SPINS))]
            elif step == "touch":
                given = [bits(odd(rng.choice((0, 1, -1, 0.9, 1.1, -0.9, 0.899, 1.1001, 0.7071, rng.uniform(-1.2, 1.2))))) for _ in range(2)]
            elif step == "hittable":
                given = [rng.choice((GRAPPLES, GRAPPLES, GRAPPLES, SPINS, SMALLEST)), rng.randrange(3)]
            elif step == "step":
                if said and rng.random() < 0.9:                    # she goes as she was told to, or something is in the way
                    of = next(each for each in said if each.startswith("look")).split()
                    speed = [number(int(each, 16)) for each in of[-3:]]
                delta = rng.choice((1 / 30, 1 / 30, 1 / 60, 0.1))
                if not all(map(math.isfinite, speed)):
                    speed = [0, 0, 0]
                her = [her[0] + max(-60, min(60, speed[0] * delta)), her[1] + max(-60, min(60, speed[1] * delta)), her[2]]
                faces = faces if rng.random() < 0.9 else -faces
                tags = (GRAPPLES if held and rng.random() < 0.97 else 0) | (SPINS if rng.random() < 0.1 else 0)
                turns = [rng.choice((0, 0, 0.3)), faces * rng.choice((1.5707964, 1.5707964, 0.7, 0)), rng.choice((0, 0, -0.2))]
                given = [bits(delta)] + [bits(each) for each in (*her, *turns, her[0] + rng.uniform(-3, 3), her[1], 0, 0, 0, *speed)] + [int(rng.random() < 0.2), 1, 0, tags, 9, rng.randrange(len(ACTIONS))]
            before, said_now = said, theirs.do(step, *given)
            mine = send(f"{step} " + told(f"{each:x}" for each in given), answers=step not in ("holds", "drops"))
            if mine != said_now:
                sys.exit(f"turn {turn}, {step} {[number(each) if each > 99 else each for each in given]}: differs\n  before " + "\n         ".join(before) + "\n  theirs " + "\n         ".join(said_now) + "\n  ours   " + "\n         ".join(mine))
            count(step, before, said_now)
            said = said_now or said
    ours.stdin.close()
    wanted = ("step", "dies", "drops", "she is drawn", "she is there at once", "she comes there", "she hangs", "she lets go as she is drawn", "she lets go as she hangs", "plays grappleinit", "plays grapplehanginit", "plays grapplehanginitshort",
              "plays fall", "lets go 0", "lets go 1", "stops 0", "stops 1", "touched 0", "hit at", "hit at Stand Collider", "hit at Spin Jump Collider", "hit at To Morph Collider", "no way to be hit as she is drawn")
    for each in wanted:
        if found[each] < 10:
            sys.exit(f"hardly any time {each}: {dict(found)}")
    print(", ".join(f"{many} {what}" for what, many in found.items()))


def count(step, before, said):
    found[step] += 1
    state = lambda lines: next((each.split()[1:3] for each in lines if each.startswith("hangs")), ["1", "1"])    # noqa: E731
    was, its = state(before), state(said)
    if step == "step":
        found["she is drawn"] += its == ["3", "2"]
        found["she hangs"] += was == its == ["3", "3"]
        found["she is there at once"] += was[0] == "1" and its == ["3", "3"]
        found["she comes there"] += was == ["3", "2"] and its == ["3", "3"]
        found["she lets go as she is drawn"] += was == ["3", "2"] and its[0] == "1"
        found["she lets go as she hangs"] += was == ["3", "3"] and its[0] == "1"
    for each in said:
        if each.startswith("plays "):
            found[each.rsplit(" ", 2)[0]] += 1
        elif each.split()[0] in ("lets", "stops", "touched", "hit"):
            found[each.strip()] += 1
            found["no way to be hit as she is drawn"] += each.strip() == "hit at" and its == ["3", "2"]


if __name__ == "__main__":
    main()
