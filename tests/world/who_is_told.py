#!/usr/bin/env python3
"""Who is told of what, and who is in a list for as long as it is in play, ours against the original's: an attack part hears of its movement's steps (0x3253D0 with 0x2BA5B8 and 0x2B90FC) and has a charge end
when that was stopped (0x32555C with 0x2A64B4 and 0x3714E4), an attack of several strikes hears of its actions' ends (0x3DF788 with 0x353148 and 0x3519B4), a level's ways no longer tell one of their polygons
(0x54166C, 0x541724, with 0x5414F4 and 0x5415B0, which begin it), a sound with a place comes into the scenario and leaves it (0x3DFF5C, 0x3E0068), and a collider is taken away by its name (0x35F6B4).

Who joins and who leaves is drawn, some who listen already and some who aren't there; a sound doesn't come in twice, as nothing enters the scenario twice. Stood in for in the original: what class a thing is of, the start of an action (0x1E1FF8), whether the space has a collider (0x5DE1E4), that
it is taken out of it (0x1D1EC0), who hears of the collider (0x1ED054), and its end (0x1925DC).
Run by the test ledger (docs/testing.md), which sets MSR_PROGRAM."""
import collections
import os
from pathlib import Path
import random
import subprocess
import sys

sys.path.insert(0, str(Path(__file__).resolve().parent))
import sub_areas as guest  # noqa: E402
from branches import Branches  # noqa: E402
from sub_areas import uc, word, words  # noqa: E402

PREPARE, STEPPED, STRIKES, CLOSED, OPENED, ENTERED, LEFT, REMOVE = 0x3253D0, 0x32555C, 0x3DF788, 0x541724, 0x54166C, 0x3DFF5C, 0x3E0068, 0x35F6B4
CHARGE, TRIPLE = 0x11ECA8, 0x12117C
S0 = guest.arm.UC_ARM_REG_S0
NEVER = {(0x325428, 0x325528): "how a handle to a thing is made and counted: there is memory, and it stays for as long as the thing", (0x3DF7EC, 0x3DF8EC): "the same",
         0x3255A0: "the attack was read before", (0x541670, 0x54167C): "whoever is given is someone", (0x541728, 0x541734): "the same", (0x5416A4, 0x5416A8): "the one just found is in the chain",
         (0x5416F0, 0x541710): "as before", (0x54175C, 0x541760): "as before", (0x5417A8, 0x5417C8): "as before", (0x3DFF84, 0x3E0024): "how a list grows, as all do", 0x3E0044: "there is room now",
         0x3E0090: "the one just found is in the list", 0x3E00AC: "as before", 0x35F714: "each has a collider", 0x35F760: "who ends things later is there"}
found, now = collections.Counter(), {"is": {}, "starts": 0, "in space": set(), "said": []}


def room(count):
    at = guest.allocate(count)
    uc.mem_write(at, bytes(count))
    return at


def a_list(at):
    guest.put(at, 0, 0, 0, 4, 0x0701, guest.ALLOCATOR)


def action_starts():
    animation, name, first, second = (guest.arg(i) for i in range(4))
    if first or second or word(uc.reg_read(guest.arm.UC_ARM_REG_SP)) or uc.reg_read(S0) != 0xBF800000:
        raise SystemExit("the original starts the action otherwise")
    now["said"].append(f"plays {guest.said(name)}")
    return now["starts"]


def leaves_space():
    now["in space"].discard(guest.arg(1))
    now["said"].append("leaves the space")
    return 0


for at, its in {0x1EB828: lambda: int(now["is"].get(guest.arg(0)) == guest.arg(1)), 0x1E1FF8: action_starts, 0x5DE1E4: lambda: int(guest.arg(1) in now["in space"]), 0x1D1EC0: leaves_space,
                0x1ED054: lambda: now["said"].append(f"told {guest.arg(1)}") or 0, 0x1925DC: lambda: now["said"].append("ends") or 0, 0x19E928: lambda: guest.allocate(guest.arg(0))}.items():
    guest.CALLED[at] = its
    if at not in guest.HOOKS:
        guest.HOOKS[at] = uc.hook_add(guest.UC_HOOK_CODE, guest.at_call, begin=at, end=at)


class Original:
    def __init__(self):
        guest.begin()
        self.entity = room(0x1C8)
        self.movements, self.animations = [room(0x360) for _ in range(2)], [room(0x140) for _ in range(2)]
        for each in self.movements:
            for at in (0x308, 0x320, 0x338):
                a_list(each + at)
        for each in self.animations:
            for at in (0xD8, 0xF0, 0x108):
                a_list(each + at)
        self.parts, self.strikes = [room(0x1EC) for _ in range(3)], [room(0x24) for _ in range(3)]
        for each in self.parts + self.strikes:
            guest.put(each + 8, self.entity)
        self.settings = room(0xC0)
        guest.new_name(self.settings + 0x88, b"chargeend")
        self.attack = room(0x20)
        self.mesh = room(0x140)
        for at in (0x3C, 0x7C):
            guest.put(self.mesh + at + 0x10, guest.ALLOCATOR)
        self.hearers = [room(8) for _ in range(4)]
        for each in self.hearers:
            guest.put(each, self.entity, self.entity)
        self.scenario, self.sounds = room(0x560), [room(0xC8) for _ in range(5)]
        a_list(self.scenario + 0x2D0)
        self.collision, game = room(0x80), room(0x31C)
        guest.put(0x76F314, game)
        guest.put(game + 0x318, room(0x500))
        guest.put(0x76F2C0, room(0x40))

    def told(self, at, whose):
        first, count = words(at, 2)
        return [whose.index(each) for each in words(first, count)] if count else []

    def chain(self, at):
        count, node, its = word(at + 4), word(at + 8), []
        while node:
            its.append(self.hearers.index(word(node)))
            node = word(node + 4)
        if count != len(its):
            raise SystemExit("the original's chain has another length than it says")
        return its

    def do(self, what, *given):
        out = now["said"] = []
        lists = lambda *of: "lists" + "".join(" |" + "".join(f" {each}" for each in one) for one in of)     # noqa: E731
        if what == "part":
            who, of = given
            guest.put(self.entity + 0x158, self.movements[of - 1] if of else 0)
            guest.call(PREPARE, self.parts[who])
            out.append(lists(*(self.told(each + 0x308, [part + 0x1DC for part in self.parts]) for each in self.movements)))
        elif what == "strikes":
            who, of = given
            guest.put(self.entity + 0x15C, self.animations[of - 1] if of else 0)
            guest.call(STRIKES, self.strikes[who])
            out.append(lists(*(self.told(each + 0xD8, [part + 0x14 for part in self.strikes]) for each in self.animations)))
        elif what == "stepped":
            how, kind, ends, acts, now["starts"] = given
            part = self.parts[0]
            guest.put(self.entity + 0x15C, self.animations[0] if acts else 0)
            guest.put(self.attack + 8, self.entity, 0, self.settings)
            uc.mem_write(self.attack + 0x18, bytes([ends]))
            now["is"] = {self.attack: {1: self.charge, 2: self.triple}.get(kind, 0)}
            guest.put(part + 0xD0, self.attack if kind else 0)
            guest.call(STEPPED, part, how)
            out.append(f"is ending {uc.mem_read(self.attack + 0x18, 1)[0]}")
        elif what == "hears":
            who, on = given
            for add, take in ((0x5414F4, CLOSED), (0x5415B0, OPENED)):
                guest.call(add if on else take, self.mesh, self.hearers[who])
            closed, opened = self.chain(self.mesh + 0x3C), self.chain(self.mesh + 0x7C)
            if closed != opened:
                raise SystemExit("the original's two lists differ")
            out.append(lists(closed))
        elif what == "sound":
            who, on = given
            on &= who not in self.told(self.scenario + 0x2D0, self.sounds)
            guest.call(ENTERED if on else LEFT, self.sounds[who], self.scenario)
            out.append(lists(self.told(self.scenario + 0x2D0, self.sounds)))
        elif what == "remove":
            name, *rows = given
            guest.put(rows_at := room(0x1C * 8), 0)
            now["in space"] = set()
            for i, row in enumerate(rows):
                for at in (0, 4, 8):
                    guest.new_name(rows_at + 0x1C * i + at, b"abcd"[row & 3:(row & 3) + 1] if at == 0 else b"")
                guest.put(rows_at + 0x1C * i + 0x10, i)
                guest.put(rows_at + 0x1C * i + 0x18, collider := room(0x80))
                if row & 4:
                    now["in space"].add(collider)
            guest.put(self.collision + 0x30, rows_at, len(rows), 8, 4, 0x0701, guest.ALLOCATOR)
            guest.call(REMOVE, self.collision, guest.new_name(room(4), b"abcd"[name:name + 1]))
            first, count = words(self.collision + 0x30, 2)
            out.append(lists([word(first + 0x1C * i + 0x10) for i in range(count)]) + f" in space {len(now['in space'])}")
        return out


def main():
    rng = random.Random("who is told")
    ours = subprocess.Popen([os.environ["MSR_PROGRAM"]], stdin=subprocess.PIPE, stdout=subprocess.PIPE, text=True)

    def send(*line):
        print(*line, file=ours.stdin, flush=True)
        said = []
        while (its := ours.stdout.readline()) not in (".\n", ""):
            said.append(its.rstrip("\n"))
        return said

    Original()
    for name, getter in (("charge", CHARGE), ("triple", TRIPLE)):
        guest.call(getter)
        setattr(Original, name, uc.reg_read(guest.R[0]))
    ways = Branches(uc, (PREPARE, PREPARE + 348), (STEPPED, STEPPED + 108), (STRIKES, STRIKES + 372), (CLOSED, CLOSED + 184), (OPENED, OPENED + 184), (ENTERED, ENTERED + 268), (LEFT, LEFT + 144),
                    (REMOVE, REMOVE + 200))
    for _ in range(100):
        theirs = Original()
        send("new")
        for _ in range(120):
            what = rng.choice(("part", "strikes", "stepped", "hears", "hears", "sound", "sound", "remove"))
            chance = lambda of: int(rng.random() < of)                              # noqa: E731
            given = {"part": lambda: (rng.randrange(3), rng.choice((0, 1, 1, 2))), "strikes": lambda: (rng.randrange(3), rng.choice((0, 1, 1, 2))),
                     "stepped": lambda: (rng.choice((1, 2, 3, 6, 6, 6)), rng.randrange(4), chance(0.3), chance(0.8), chance(0.7)), "hears": lambda: (rng.randrange(4), chance(0.5)),
                     "sound": lambda: (rng.randrange(5), chance(0.5)), "remove": lambda: (rng.randrange(4), *(rng.randrange(8) for _ in range(rng.randrange(6))))}[what]()
            wanted, got = theirs.do(what, *given), send(what, *given)
            found[what] += 1
            if wanted != got:
                raise SystemExit(f"{what} {given}:\n  original {wanted}\n  ours     {got}")
    conditions = ways.check(20, NEVER)
    print(f"{sum(found.values())} requests alike, each of {conditions} conditions both ways: " + ", ".join(f"{count} {what}" for what, count in found.items()))


if __name__ == "__main__":
    main()
