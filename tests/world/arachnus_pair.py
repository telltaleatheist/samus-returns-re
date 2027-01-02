#!/usr/bin/env python3
"""Arachnus on his feet and as the ball, who are two creatures in one fight, ours (src/game/world/arachnus.h, arachnus_ball.h) against the original's: how the ball makes the other (0x3C2BD0, in 0x3C2BB0), what
it shares with him: whether they fight (0x3C2E78), the fight's camera (0x3C3868), who made them (0x3C3ABC), the level they are in (0x3C338C, 0x3C33D8) and that he goes with it (0x3C2EE4); that it is the
boss once it is turned on (0x3C3988); the attacks of both (0x3C38BC, 0x37EBD8) and what each forgets (0x37D414, 0x3C2BB0). Then how the stomp on his feet becomes the ball's (0x37EF20), and what is so once
his death was shown (0x37DBA8): Samus hears again, he is beaten for good, the picture leans as before, and the Spring Ball's square is known to the map.

Stood in for: what `arachnus` names, how an actor is made (0x1C8540), what every boss does before (0x2E79BC, 0x2E98F8, 0x5C9614, 0x2E7B58, 0x25C318, 0x2E9B34, 0x2E7284), who is deleted (0x1D71EC), the lists of a level
(0x1D7F6C), and the map (0x1AE614, 0x270C3C, 0x1CEE98, 0x1F5AEC), which `minimap` has. Run by the test ledger (docs/testing.md), which sets MSR_PROGRAM."""
import math
import os
from pathlib import Path
import random
import subprocess
import sys

sys.path.insert(0, str(Path(__file__).resolve().parent))
import arachnus  # noqa: E402
from arachnus import S0, bits, byte, guest, now, out, real, room, row, say, stand_in, uc, word, yes  # noqa: E402
from branches import Branches  # noqa: E402

MAKES, SHARES, AWAY, ENTERS, LEAVES, CAMERA, POINT, TURNED_ON, STOMPS, SHOWN = 0x3C2BD0, 0x3C2E78, 0x3C2EE4, 0x3C338C, 0x3C33D8, 0x3C3868, 0x3C3ABC, 0x3C3988, 0x37EF20, 0x37DBA8
LENGTHS = {MAKES: 664, SHARES: 104, AWAY: 96, ENTERS: 48, LEAVES: 48, CAMERA: 84, POINT: 56, STOMPS: 1152, SHOWN: 580}
COUNTED = "how many hold a handle or a name, which the game does everywhere"
MADE = "the one it just made, and what he always has"
NEVER = {(0x3C2C0C, 0x3C2C2C): "the list of actors is there", (0x3C2C58, 0x3C2D24): COUNTED, (0x3C2D2C, 0x3C2D74): MADE, (0x3C2D80, 0x3C2D90): "it has its entity", (0x3C2D94, 0x3C2E58): COUNTED,
         0x3C2E90: "the original would read through null", (0x3C2F2C, 0x3C2F3C): COUNTED, (0x37EF64, 0x37EF78): "the original would read through null", (0x37EF8C, 0x37EFA0): "a section that isn't there is made",
         (0x37F0A4, 0x37F1AC): "how the list of a section grows", (0x37F1E4, 0x37F224): "its names", (0x37F238, 0x37F374): "the same", 0x37F384: "its board is there",
         (0x37DC14, 0x37DC24): "a section that isn't there is made", 0x37DCD8: "its board is there"}
SQUARE = 200.0
NAMES = {0x708C0C: b"s020_area2", 0x707C5C: b"BattleFinished", 0x7079A0: b"springballiconX", 0x7079A4: b"springballiconY", 0x718D20: b"Params", 0x722E1C: b"WantsLaunchStomp"}
state = {"is one": 1}


def kept():
    """The section asked for, with its one value."""
    state["section"] = ""
    for name in ("s020_area2", "Params"):
        if word(guest.arg(1)) in (word(guest.name(name.encode()) + 0x10), guest.name(name.encode())):
            state["section"] = name
    if state["section"] not in ("s020_area2", "Params"):
        raise SystemExit(f"it asks for another section, {word(guest.arg(1)):x}")
    return state["values"]


def reads():
    uc.mem_write(guest.arg(1), bytes([state["value"]]))
    return 1


def writes():
    if guest.arg(2) != 1:
        raise SystemExit("it writes something else")
    state["value"] = byte(guest.arg(1))
    return 1


def sets_truth():
    if guest.said(guest.arg(1)) != "BattleFinished":
        raise SystemExit(f"it sets {guest.said(guest.arg(1))}")
    first, count = word(state["values"] + 4), word(state["values"] + 8)
    if all(word(first + 12 * i) != guest.hash_of(b"BattleFinished") for i in range(count)):
        guest.put(first + 12 * count, guest.hash_of(b"BattleFinished"), 0, ord("b"))
        guest.put(state["values"] + 8, count + 1)
    state["value"] = guest.arg(2) & 0xFF
    return 0


def sets_number():
    return say(f"{guest.said(guest.arg(2))} {word(guest.arg(3))}")


def cell():
    """The square of that place, as the map's own are laid out."""
    column, line = (math.floor(real(uc.reg_read(S0 + i)) / SQUARE) for i in range(2))
    state["cell"] = state["cells"][line * 4 + column]
    return state["cell"] if state["square"] != 1 else 0


def updates():
    return say(f"updates {int(guest.arg(1) == state['cell'])}")


class Original(arachnus.Original):
    def __init__(self):
        super().__init__()
        for at, text in NAMES.items():
            guest.new_name(at, text)
        uc.mem_write(guest.GAME + 0x524, b"\0")              # nobody holds the kept values
        state.update(values=room(0x5C), entries=room(0x40), names=room(0x10), cells=[room(8) for _ in range(16)])
        for i, each in enumerate(state["cells"]):
            guest.put(each, square := room(0x20))
            uc.mem_write(square + 0x19, bytes([i % 4, i // 4]))
            uc.mem_write(each + 4, b"\1")
        self.graphics, self.settings_of_ball, self.point = word(0x76F360), room(0x354), room(4)
        guest.put(self.others, 0x6D8DA8, 0, self.other)
        guest.put(self.others + 0xA84, self.settings_of_ball)
        guest.put(self.her + 0x13C, room(4))
        for at, its in {
            0x1C8540: self.makes, 0x1D71EC: lambda: say(f"he goes {int(guest.arg(0) == self.entity)}"), 0x1D7F6C: lambda: say(f"he is in it {int(guest.arg(0) == state['scenario'] and guest.arg(1) == self.entity)}"),
            0x2E7B58: lambda: 0, 0x5C9614: lambda: 0, 0x2E7284: lambda: 0, 0x2E9B34: lambda: 77, 0x1EB828: lambda: state["is one"], 0x16E660: self.takes_camera, 0x1AE614: lambda: int(state["map"] != 1),
            0x270C3C: lambda: int(state["map"] != 2), 0x1CEE98: cell, 0x1DB444: sets_number, 0x1F5AEC: updates, 0x1C5428: kept, 0x1D1230: reads, 0x1D1378: writes, 0x218A3C: sets_truth, 0x1D1240: lambda: 1,
            0x19B320: lambda: guest.put(self.drawer + 0x9008, uc.reg_read(S0)) or 0, 0x1C6B04: lambda: 1}.items():
            stand_in(at, its)

    def makes(self):
        if guest.said(guest.arg(2)) != "feet":
            raise SystemExit("it makes another actor")
        uc.mem_write(self.entity + 0x1C4, b"\1")
        return self.entity if state["made"] else 0

    def takes_camera(self):
        if guest.arg(0) != self.ai + 0x94C:
            raise SystemExit("another text is set")
        return say(f"his camera '{guest.text_at(guest.arg(1)).decode()}'")

    def board(self, section, name, has, value):
        """A value of that name after another one, one of another kind, or none, and then maybe nothing at all."""
        state["value"] = value
        its = state["values"]
        first = 1 if has else 1 - value                  # so many before it
        guest.put(its, 0, state["entries"], first + bool(has), 4, 4)
        guest.put(its + 0x18, guest.ALLOCATOR, state["names"], 0, 4, 4)
        guest.put(its + 0x30, guest.ALLOCATOR)
        uc.mem_write(its + 0x58, b"\0")
        guest.put(state["entries"], guest.hash_of(b"another"), 0, ord("b"), guest.hash_of(name), 0, ord("i" if has == 2 else "b"))

    def is_true(self, name):
        """As the game reads it: a value of another kind, which keeps its kind when it is written, is none."""
        first, count = word(state["values"] + 4), word(state["values"] + 8)
        return int(any(word(at) == guest.hash_of(name) and byte(at + 8) == ord("b") for at in range(first, first + 12 * count, 12)) and state["value"] == 1)

    def do(self, ours, what, *given):
        if what in ("new", "scene", "his", "settings"):
            return super().do(ours, what, *given)
        ai, others, entity, ball = self.ai, self.others, self.entity, self.other
        if what == "pair":                               # whom the ball knows, and what both are
            knows, its_ai, going, level = given
            state["is one"] = int(its_ai != 2)           # or its part of that name is another
            guest.put(others + 0xAE4, self.handles[2] if knows else 0)
            for each in self.handles[0], self.handles[2]:
                guest.put(each + 4, 1000)                # others hold them too
            guest.put(entity + 0x16C, ai if its_ai else 0)
            uc.mem_write(entity + 0x40, bytes([going]))
            uc.mem_write(entity + 0x1C4, b"\1")
            guest.put(guest.GAME + 0x318, scenario := room(0x54C) if level else 0)
            state["scenario"] = scenario
        elif what == "shares":
            uc.mem_write(others + 0xA5C, bytes([given[0]]))
            uc.mem_write(ai + 0xA5C, bytes([given[1]]))
            guest.call(SHARES, others)
            out.append(f"he fights {byte(ai + 0xA5C)}")
        elif what == "away":
            guest.call(AWAY, others)
            out.append(f"it knows him {int(word(others + 0xAE4) != 0)}")
        elif what in ("enters", "leaves"):
            guest.call({"enters": ENTERS, "leaves": LEAVES}[what], others, state["scenario"])
        elif what == "camera":
            guest.put(others + 0x94C, word(guest.name(b"arena")))
            guest.call(CAMERA, others)
        elif what == "point":
            guest.put(ball + 0xE0, guest.name(b"a point"))
            guest.put(entity + 0xE0, guest.name(b""))
            guest.call(POINT, others)
            out.append(f"he is of '{guest.said(entity + 0xE0)}'")
        elif what == "on":
            state["is one"] = 1
            guest.put(self.turns + 0x90, 0)
            guest.call(TURNED_ON, others)
            out.append(f"the boss {int(word(self.turns + 0x90) == self.handles[0])}")
        elif what == "makes":
            named, state["made"] = given
            knew, state["is one"] = word(ai + 0xAE8), 1
            guest.put(others + 0xAE4, 0)
            guest.put(ai + 0xAE8, 0)
            guest.put(entity + 0x160, 0)
            guest.put(entity + 0x16C, ai)
            uc.mem_write(ai + 0x2D, b"\1")
            uc.mem_write(others + 0xAE8, b"\1")
            guest.put(self.settings_of_ball + 0x33C, guest.name(b"feet" if named else b""))
            guest.call(0x3C2BB0, others)                 # as it is used again
            its = word(others + 0xAE4)
            out.append(f"awake {byte(others + 0xAE8)} made {int(its == self.handles[2])}"
                       + (f" on {byte(entity + 0x1C4)} knows it {int(word(ai + 0xAE8) == self.handles[0])} stands for another {byte(ai + 0x2D)}" if its else ""))
            guest.put(ai + 0xAE8, knew)
            uc.mem_write(entity + 0x1C4, b"\1")
        elif what == "forgets":
            guest.put(ai + 0xAEC, given[0])
            guest.call(0x37D414, ai)
            out.append(f"made {word(ai + 0xAEC)}")
        elif what == "attacks":
            for its, takes, parts, own in ((others, 0x3C38BC, (0xA88, 0xAAC, 0xAD0), (0x194, 0x228, 0x2B8)), (ai, 0x37EBD8, (0xA88, 0xAAC, 0xAD4), (0x194, 0x250, 0x31C))):
                creature = room(0xAF8)
                settings = self.settings if its == ai else self.settings_of_ball
                guest.put(creature, word(its), 0, word(its + 8))
                guest.put(creature + 0x28, settings)
                guest.put(creature + 0x818, 0)
                for at, table in zip(parts, (0x6D6C58, 0x6D7BA0, 0x6D8F68) if its == others else (0x6D9CF0, 0x6D9D3C, 0x6D4B00)):
                    guest.put(creature + at, table)
                guest.call(takes, creature)
                out.append(f"attacks {word(creature + 0x818)} " + " ".join(f"{int(word(creature + 0x81C + 4 * i) == creature + at)} {int(word(creature + at + 0xC) == settings + its_own)}"
                                                                       for i, (at, its_own) in enumerate(zip(parts, own))))
        elif what == "stomps":
            has, value, he_has_ai = given
            self.board(b"Params", b"WantsLaunchStomp", has, value)
            guest.put(entity + 0x16C, ai if he_has_ai else 0)
            guest.put(ball + 0x16C, others)
            state["is one"] = int(he_has_ai != 2)
            guest.call(STOMPS, self.attack)
            guest.put(entity + 0x16C, ai)
            out.append(f"wants to stomp {self.is_true(b'WantsLaunchStomp')}")
            self.creatures()
        elif what == "shown":
            has, value, she, there, state["map"], state["square"], slanted, x, y = given
            self.board(b"s020_area2", b"BattleFinished", has, value)
            now["target"], now["there"] = self.her if she else 0, there
            for i, each in enumerate((x, y, 0)):
                guest.put(self.left + 0x70 + 0x10 * i, each)
            guest.put(0x723700, slanted)
            guest.put(self.drawer + 0x9008, bits(5.0))
            at = math.floor(real(y) / SQUARE) * 4 + math.floor(real(x) / SQUARE)
            kept_square = word(state["cells"][at])
            guest.put(state["cells"][at], 0 if state["square"] == 2 else kept_square)
            guest.call(SHOWN)
            guest.put(state["cells"][at], kept_square)
            out.append(f"beaten {self.is_true(b'BattleFinished')} slanted {word(self.drawer + 0x9008):x}")
        done = out[:]
        out.clear()
        return done


def requests(rng):
    a = rng.choice
    often = lambda share=0.9: int(rng.random() < share)      # noqa: E731
    for turn in range(1200):
        yield ("scene", a((0, 2)), 0, *(bits(rng.uniform(-900, 900)) for _ in range(3)), bits(1.5), 1, *(bits(rng.uniform(-900, 900)) for _ in range(3)), bits(90))
        yield "his", 1, int(rng.random() < 0.1), 1, 0, 0, 2, 1, 1, 0, bits(a((0.0, 0.3))), 1, 0, 0, 0, 0, 0, 0, 0, 0, 1, 0, 0
        for what in ("shares", "away", "enters", "leaves", "camera", "point"):
            knows = 1 if what == "shares" else often(0.8)
            yield "pair", knows, a((1, 1, 1, 0, 2)), int(rng.random() < 0.2), often(0.8)
            yield (what, *((rng.randrange(2), rng.randrange(2)) if what == "shares" else ()))
        yield ("on",)
        yield "makes", often(0.8), often(0.8)
        yield "forgets", rng.randrange(1, 5)
        yield "stomps", a((0, 1, 1, 2)), rng.randrange(2), a((1, 1, 1, 1, 0, 2))
        yield ("shown", a((0, 1, 1, 2)), rng.randrange(2), often(), often(), a((0, 0, 0, 0, 1, 2)), a((0, 0, 0, 0, 1, 2)), bits(a((1.0, 0.5))), *(bits(rng.randrange(4) * SQUARE + a((1, 100, 199))) for _ in range(2)))
    yield ("attacks",)


def main():
    ours = subprocess.Popen([os.environ["MSR_PROGRAM"]], stdin=subprocess.PIPE, stdout=subprocess.PIPE, text=True)

    def send(*line):
        print(*(each if isinstance(each, str) else f"{each:x}" for each in line), file=ours.stdin, flush=True)
        said = []
        while (its := ours.stdout.readline()) not in (".\n", ""):
            said.append(its.rstrip("\n"))
        return said

    theirs, count = Original(), 0
    ways = Branches(uc, *((first, first + length) for first, length in LENGTHS.items()))
    for line in requests(random.Random("arachnus pair")):
        name = line[0] if line[0] in ("scene", "his") else "pair_" + line[0]
        got = send(name, *line[1:])
        wanted = theirs.do(got, *line)
        count += 1
        if sorted(wanted) != sorted(got):
            raise SystemExit(f"request {count}: {line}\n  original " + "\n           ".join(wanted) + "\n  ours     " + "\n           ".join(got))
    print(f"{count} requests alike, each of {ways.check(15, NEVER)} conditions both ways")


if __name__ == "__main__":
    main()
