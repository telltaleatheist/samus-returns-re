#!/usr/bin/env python3
"""How what is seen of a thing goes to where it is, ours (src/game/world/interpolation_component.h) against the original's: its part from its constructor (0x3B849C) on, step by step (0x3B78D4 with 0x3B7750, 0x5228A8 and
0x243810), what an action's events ask of it (0x3B77E0), renewed (0x3B76F8), and who asks where a thing is seen (0x19B350, 0x5E2FA0, 0x5E2F40).

Drawn places, turns, times and tags. All that the part keeps is compared bit by bit after each request. Stood in for in the original: what the action at play says (0x1ED304), which is drawn, and memory (0x19E928).
Not in it: that it is read and written by name (0x3B8264).
Run by the test ledger (docs/testing.md), which sets MSR_PROGRAM."""
import collections
import math
import os
from pathlib import Path
import random
import struct
import subprocess
import sys

sys.path.insert(0, str(Path(__file__).resolve().parent))
import effects_noted  # noqa: E402
import sub_areas as guest  # noqa: E402
from sub_areas import uc, word, words  # noqa: E402

found, now = collections.Counter(), {"tag": None}
bits, real = effects_noted.bits, effects_noted.real
S0 = guest.arm.UC_ARM_REG_S0
TAGS = ("Interpolate Position", "Interpolate Rotation", "Interpolate Rotation in Action")
NAMES = dict(zip((0x70865C, 0x708660, 0x708664), TAGS)) | {0x708F10: "Type", 0x70866C: "Interpolation Speed", 0x708194: "Direction", 0x708E94: "Time"}
STREAM = 0x6E6E84                             # the table of functions of a stream in memory


def room(count):
    at = guest.allocate(count)
    uc.mem_write(at, bytes(count))
    return at


def values(given):
    """What an action says with a tag or an event: name, letter, bits."""
    its, rows, data = room(0x58), room(12 * len(given) + 12), room(4 * len(given) + 4)
    for i, (name, letter, value) in enumerate(given):
        guest.put(rows + 12 * i, guest.hash_of(name.encode()), 4 * i, ord(letter))
        guest.put(data + 4 * i, value)
    guest.put(its, rows, len(given))
    guest.put(its + 0x30, STREAM)
    guest.put(its + 0x44, data, 4 * len(given))
    return its


def says():
    tag, out = now["tag"], guest.arg(2)
    if not tag or guest.said(guest.arg(1)) != TAGS[tag[0]]:
        guest.put(out, 0, 0)
        return 0
    _, first, last, frame, given = tag
    guest.put(span := room(12), first, last, values(given))
    guest.put((node := room(0x100)) + 0x70, frame)
    guest.put(out, span, node)
    return 1


for each in (0x1D1318, 0x1D1240):             # a text out of a stream, and going to a place in it: here they are the original's own
    if each in guest.HOOKS:
        uc.hook_del(guest.HOOKS.pop(each))
for at, its in {0x19E928: lambda: guest.allocate(guest.arg(0)), 0x1ED304: says}.items():
    guest.CALLED[at] = its
    if at not in guest.HOOKS:
        guest.HOOKS[at] = uc.hook_add(guest.UC_HOOK_CODE, guest.at_call, begin=at, end=at)


class Original:
    def __init__(self, animated):
        guest.begin()
        for at, text in NAMES.items():
            guest.new_name(at, text.encode())
        guest.new_name(0x7049F8, b"")
        self.entity, self.moves, self.its, self.game = room(0x1C8), room(0x100), room(0x84), room(0x1900)
        guest.put(0x76F314, self.game)
        guest.call(0x3B849C, self.its)
        guest.put(self.its + 8, self.entity)
        guest.put(self.its + 0x28, room(0x30))
        uc.mem_write(self.its + 0x18, b"\1")
        for i in range(3):
            guest.put(self.entity + 0x64 + 0x14 * i, 0x3F800000)
            guest.put(self.entity + 0xB0 + 4 * i, 0x3F800000)
        guest.put(self.entity + 0xBC, 3)
        guest.put(self.entity + 0x148, self.moves)
        guest.put(self.entity + 0x168, self.its)
        guest.put(self.entity + 0x15C, animation := room(0x140) if animated else 0)
        if animated:
            guest.put(animation + 0x30, room(0x160))

    def do(self, what, *given):
        its, entity = self.its, self.entity
        says_too = []
        if what == "is":                                          # where it is and was, when its movement stepped, how fast its time goes
            for i in range(3):
                guest.put(entity + 0x70 + 0x10 * i, given[i])
            guest.put(entity + 0xA4, *given[3:6])
            guest.put(entity + 0xBC, 3)
            guest.put(self.moves + 0x68, *given[6:12])
            guest.put(self.moves + 0x10, given[12])
            guest.put(self.moves + 0x1C, given[13])
            guest.put(self.game + 0x1860, given[14])
            guest.put(0x70EBF8, given[15])
            guest.put(entity + 0x11C, given[16])
        elif what == "depth":
            guest.put(its + 0x78, *given)
        elif what == "tag":
            now["tag"] = given[0] if given else None
        elif what == "event":
            guest.call(0x3B77E0, its, given[0], values(given[1]))
        elif what == "step":
            uc.reg_write(S0, given[0])
            guest.call(0x3B78D4, its)
        elif what == "renew":
            guest.call(0x3B76F8, its)
        elif what == "seen":
            on, waits, enabled, has = given
            uc.mem_write(entity + 0x1C4, bytes([on]))
            uc.mem_write(entity + 0x120, bytes([waits]))                      # for its group, which it has none of
            uc.mem_write(its + 0x18, bytes([enabled]))
            uc.mem_write(entity + 0xF8, b"\1")
            guest.put(entity + 0x168, its if has else 0)
            guest.call(0x19B350, entity)
            says_too.append("seen " + " ".join(f"{each:x}" for each in words(uc.reg_read(guest.R[0]), 3)))
            for at in (0x5E2FA0, 0x5E2F40):
                guest.call(at, entity)
                says_too.append("shown " + " ".join(f"{uc.reg_read(S0 + i):x}" for i in range(3)))
            guest.put(entity + 0x168, its)
            uc.mem_write(entity + 0x1C4, b"\1")
            uc.mem_write(entity + 0x120, b"\0")
            uc.mem_write(its + 0x18, b"\1")
        return says_too + [f"place {' '.join(f'{each:x}' for each in words(its + 0x30, 6))}", f"times {' '.join(f'{each:x}' for each in words(its + 0x48, 8))}",
                           f"since {' '.join(f'{each:x}' for each in words(its + 0x68, 6))} {uc.mem_read(its + 0x80, 1)[0]}"]


def main():
    rng = random.Random("interpolation")
    ours = subprocess.Popen([os.environ["MSR_PROGRAM"]], stdin=subprocess.PIPE, stdout=subprocess.PIPE, text=True)

    def send(what, *given):
        flat = []
        for each in given:
            if isinstance(each, (tuple, list)):
                for one in each:
                    flat += [f"{len(one)}", *(part.replace(" ", "_") if isinstance(part, str) else f"{part:x}" for row in one for part in row)] if isinstance(one, list) else [f"{one & 0xFFFFFFFF:x}"]
            else:
                flat.append(f"{each & 0xFFFFFFFF:x}")
        print(what, *flat, file=ours.stdin, flush=True)
        out = []
        while (its := ours.stdout.readline()) not in (".\n", ""):
            out.append(its.rstrip("\n"))
        return out

    a = rng.choice
    floats = lambda *all: [bits(each) for each in all]                                                      # noqa: E731
    turn = lambda: a((0, math.pi / 2, -math.pi / 2, math.pi, -math.pi, rng.uniform(-3.2, 3.2), rng.uniform(-3.2, 3.2)))    # noqa: E731
    speed = lambda: a((0, 1, 3, 6, 15, 60, -1, rng.uniform(0, 40)))                                       # noqa: E731
    number = lambda value: ("i", int(value)) if value == int(value) and rng.random() < 0.3 and value >= 0 else ("f", bits(value))    # noqa: E731

    def tag():
        which, first, last = rng.randrange(3), rng.randrange(5), rng.randrange(5, 30)
        given = []
        if rng.random() < 0.9:
            given.append(("Type", "i", a((0, 0, 1, 2, 3, 3, 4)) if which == 1 else a((0, 0, 1, 2, 3))))
        if rng.random() < 0.6:
            given.append(("Interpolation Speed", *number(speed())))
        if rng.random() < 0.7:
            given.append(("Direction", "i", a((0, 0, 1, 1, 2, 0x101))))
        if rng.random() < 0.05:
            last = first
        return which, first, last, rng.randrange(first, last + 2), given

    for number_of in range(1500):
        animated = rng.randrange(8) > 0
        theirs = Original(animated)
        now["tag"] = None
        send("new", int(animated))
        at, angles, time = [rng.uniform(-9000, 9000), rng.uniform(-3000, 3000), 0], [0, turn(), 0], a((0, 0.01, 3, rng.uniform(0, 900)))
        for _ in range(35):
            what = a(("is",) * 3 + ("step",) * 7 + ("tag", "tag", "frame", "event", "seen", "depth", "renew"))
            if what == "is":
                before, turned = list(at), list(angles)
                at = [each + a((0, rng.uniform(-100, 100))) for each in at]
                if rng.random() < 0.5:
                    angles = [a((0, turn())), turn(), a((0, 0, turn()))]
                time += rng.uniform(0, 0.1)
                given = [*floats(*at, *angles, *before, *turned, a((0, 0, 0.1, 1 / 30, -1)), max(0, time - rng.uniform(0, 0.05)), time, a((1, 1, 1, 0.25)), a((-1, 0.5, 1, 2)))]
            elif what == "tag" or (what == "frame" and not now["tag"]):
                what, given = "tag", [tag()] if rng.random() < 0.8 else []
            elif what == "frame":
                which, first, last, frame, values_of = now["tag"]
                what, given = "tag", [(which, first, last, min(frame + rng.randrange(4), last + 1), values_of)]
            elif what == "event":
                said = [("Type", "i", a((0, 0, 1, 2))), ("Time", *number(a((0, 0.1, 0.8, 2)))), ("Interpolation Speed", *number(speed()))]
                rng.shuffle(said)
                given = [a((21, 22, 21, 22, 20)), said]
            elif what == "step":
                given = floats(a((1 / 60, 1 / 30, 1 / 30, 0, 0.1)))
            elif what == "seen":
                given = [rng.randrange(6) > 0, rng.randrange(6) == 0, rng.randrange(6) > 0, rng.randrange(6) > 0]
            elif what == "depth":
                given = floats(a((0, 0.05, 0.5)), a((0, 30, -200)))
            else:
                given = []
            said, mine = theirs.do(what, *given), send(what, *([given[0], [given[1]]] if what == "event" else [[*given[0][:4], given[0][4]]] if what == "tag" and given else given))
            if said != mine:
                raise SystemExit(f"thing {number_of}, {what} {given}, tag {now['tag']}: differs\n  theirs " + "\n         ".join(said) + "\n  ours   " + "\n         ".join(mine))
            found[what] += 1
            if what == "step":
                if now["tag"] and animated:
                    which, *_, values_of = now["tag"]
                    kind = next((each[2] for each in values_of if each[0] == "Type"), 0)
                    found[TAGS[which] + (f" {kind}" if which < 2 else "")] += 1
                how, turns = (word(theirs.its + each) for each in (0x50, 0x5C))
                found[f"place {how}"] += 1
                found[f"turn {turns}"] += 1
                found["time left"] += word(theirs.its + 0x48) > 0
            if any(math.isnan(real(each)) for each in words(theirs.its + 0x30, 6)):      # the original's way within half a turn never ends with one
                found["no number"] += 1
                break
    if min(count for what, count in found.items() if what != "no number") < 100 or len(found) < 24:
        sys.exit(f"too few of a kind: {dict(found)}")
    print(", ".join(f"{count} {what}" for what, count in found.items()))


main()
