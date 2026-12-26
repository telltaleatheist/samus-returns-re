#!/usr/bin/env python3
"""What a creature or a thing drops, ours (src/game/world/drop_component.h) against the original's: what the settings say (0x3B4310, 0x2B36E0 with 0x2B5F84), how wide the creature is (0x2B6700), kind 87 of an action
(0x2B4BF4), all of it (0x2B6278) and a thing's end (0x2B6628 with 0x2B647C and 0x2B4B50): whether anything falls (0x2B36F0), the limits (0x2B4740), which kind (0x2B6178, 0x2B3754), Aeion (0x2B486C), and where to
and how far (0x2B3B84). Drawn numbers, NaN among them. What is asked for is compared bit by bit, with the numbers that the part and the limits keep and the random numbers.

Stood in for: the next random number (0x103580), which directions are open (0x2B3FB4: drawn), what flies out (0x546D20, 0x5469C8), who plays (0x1A5654), what they have (0x1C895C), the parts by name (0x1E9878, 0x1EB828) and the
action's tags (0x1ED38C). Not covered: a player with an ability that uses Aeion, as ours has none. Run by the test ledger (docs/testing.md), which sets MSR_PROGRAM."""
import collections
import math
import os
from pathlib import Path
import random
import subprocess
import sys

sys.path.insert(0, str(Path(__file__).resolve().parent))
import life as base  # noqa: E402
from life import bits, byte, guest, room, uc, word  # noqa: E402

S = [getattr(guest.arm, f"UC_ARM_REG_S{i}") for i in range(2)]
ITEMS = [f"ITEM_WEAPON_{what}_{which}" for what in ("MISSILE", "SUPER_MISSILE", "POWER_BOMB") for which in ("CURRENT", "MAX")]
NAMES = {0x7485E0: "DROP", 0x7081F8: "DROP", 0x707D2C: "ABILITY", 0x707CE4: "CONTROLLER", 0x707D74: "ADN", 0x7080D4: "Crazy", **dict(zip((0x70871C, 0x708720, 0x708734, 0x708738, 0x708728, 0x70872C), ITEMS))}
SIDES = ("None", "Front", "Back", "Up", "Down", "FrontUp", "FrontDown", "BackUp", "BackDown", "Player", "Sideways")
REALS = (0x30, 0x34, 0x38, 0x3C, 0x40, 0x44, 0x48, 0x4C, 0x7C, 0x80, 0x84, 0xA4, 0xA8, 0xAC)
WHOLE = (*range(0x58, 0x7C, 4), 0x90, 0x94, 0x98, 0x9C)
SWITCHES = (*range(0x88, 0x8F), 0xD0, 0xD1)
LIMITS, HOLDS, MOVES_TO = 0x74858C, 0x1B94, guest.RETURN + 0x970
found, now = collections.Counter(), {}


def draws():
    now["seed"] = (now["seed"] * 1103515245 + 12345) & 0x7FFFFFFF
    return now["seed"]


def part():
    return {"DROP": now["part"], "ABILITY": now["ability"]}.get(guest.said(guest.arg(1)), 0)


def amount():
    uc.reg_write(S[0], now["amounts"][ITEMS.index(guest.said(guest.arg(1)))])
    return 0


def directions():
    guest.put(guest.arg(2), *now["open"])
    return 0


def flies(dna):
    def its():
        stack = uc.reg_read(guest.arm.UC_ARM_REG_SP)
        given = guest.words(stack, 1 if dna else 5)
        raw, attracted, at_once, fades = (guest.words(given[1], 3), *given[2:]) if not dna else (now["raw"], now["attracted"], now["at once"], 0)
        assert guest.arg(1) == now["entity"]
        now["said"].append(" ".join([f"flies {now['definitions'].index(guest.arg(0)) + 1} {guest.said(guest.arg(3))}", *(f"{each & 0xFFFFFFFF:x}" for each in (
            *guest.words(guest.arg(2), 3), *(uc.reg_read(each) for each in S), *guest.words(given[0], 3), *raw, attracted, at_once, fades))]))
        return 0
    return its


for at, its in {0x103580: draws, 0x1E9878: part, 0x1EB828: lambda: 1, 0x1C895C: amount, 0x1A5654: lambda: now["player"], 0x2B3FB4: directions, 0x546D20: flies(False), 0x5469C8: flies(True),
                MOVES_TO: lambda: now["collider"], 0x1ED38C: lambda: now["tag"] if guest.said(guest.arg(1)) == "Crazy" else 0}.items():
    if at in guest.HOOKS:
        uc.hook_del(guest.HOOKS.pop(at))
    guest.CALLED[at] = its
    guest.HOOKS[at] = uc.hook_add(guest.UC_HOOK_CODE, guest.at_call, begin=at, end=at)


class Original:
    def __init__(self, given):
        """given: the settings' numbers, whole numbers, switches, side and joint."""
        reals, whole, switches, side, joint = given
        guest.begin()
        for at, name in NAMES.items():
            guest.new_name(at, name.encode())
        self.part, self.settings, self.entity, self.life, self.animation, self.moves, self.minds, player, handle = (room(size) for size in (0xB4, 0xD4, 0x1C8, 0x100, 0x140, 0x420, 0x900, 0x1C8, 0x10))
        now.update(part=self.part, ability=room(0xD4), entity=self.entity, player=player, definitions=[room(0x254) for _ in range(8)], said=[])
        guest.put(0x76F2AC, holds := room(0x3318))
        guest.put(holds + HOLDS + 8, *now["definitions"])
        for i, each in enumerate(now["definitions"]):
            guest.new_name(each + 0x234, b"ADN" if i == 7 else b"LIFE")
        guest.put(guest.GAME + 0xFC, handle)
        guest.put(handle + 8, player)
        self.energy = room(0x100)
        guest.put(player + 0x130, self.energy)
        guest.put(player + 0x18C, inventory := room(0x64))
        guest.put(inventory + 8, player)
        for at in (self.life, self.minds, self.moves):
            guest.put(at + 8, self.entity)
        guest.put(self.minds, table := room(0x150))
        guest.put(table + 0x140, 0x2B6170)
        guest.put(self.moves, table := room(0x140))
        guest.put(table + 0xFC, MOVES_TO)
        guest.put(self.animation + 0x30, 1)
        guest.put(self.entity + 0x15C, self.animation)
        guest.call(0x2B68D8, self.part)
        guest.call(0x3B4310, self.settings)
        guest.put(self.part + 8, self.entity)
        guest.put(self.part + 0x28, self.settings)
        guest.put(self.part + 0xB0, self.settings)
        for at, each in zip(REALS, reals):
            guest.put(self.settings + at, each)
        for at, each in zip(WHOLE, whole):
            guest.put(self.settings + at, each & 0xFFFFFFFF)
        for at, each in zip(SWITCHES, switches):
            uc.mem_write(self.settings + at, bytes([each]))
        guest.new_name(self.settings + 0xA0, joint.encode())
        uc.mem_write(text := room(16), side.encode() + b"\0")
        guest.call(0x16E660, self.settings + 0xBC, text)
        guest.call(0x2B36E0, self.part)

    def around(self, how, died_of, amounts, energy, opened, tunables, seed):
        """how, bits: 1 it is an enemy, 2 it has an AI, 4 it is dead, 8 it died specially, 16 as it charged, 32 its action's tag, 64 the statue played, 128 the part is on."""
        now.update(seed=seed, amounts=amounts, open=opened, tag=how >> 5 & 1, raw=guest.words(self.part + 0x88, 3), attracted=byte(self.part + 0x94))
        now["at once"] = byte(self.part + 0x9C)
        guest.put(self.entity + 0x138, self.life if how & 1 else 0)
        guest.put(self.entity + 0x12C, self.life)
        guest.put(self.entity + 0x16C, self.minds if how & 2 else 0)
        uc.mem_write(self.life + 0x51, bytes([1 + (how >> 2 & 1)]))
        guest.put(self.life + 0xD0, died_of)
        uc.mem_write(self.life + 0xD4, bytes([how >> 3 & 1, how >> 4 & 1]))
        uc.mem_write(LIMITS, bytes([how >> 6 & 1]))
        uc.mem_write(self.part + 0x18, bytes([how >> 7 & 1]))
        guest.put(self.energy + 0x34, energy[1], energy[0])
        guest.put(0x798BD4 + 0x84, *tunables[:2])
        guest.put(0x78F068 + 0x48, tunables[2])
        uc.mem_write(0x78F068 + 0x4C, bytes([tunables[3]]))
        uc.mem_write(0x78F068 + 0x54, bytes([tunables[4]]))

    def do(self, what, *given):
        if what == "width":
            kind, *numbers = given
            shape = room(0x54)
            guest.put(shape, 0x6E74E0 if kind & 1 else 0x6E74B8)
            for i in range(4):
                guest.put(shape + 4 + 0x14 * i, bits(1))
            guest.put(shape + 0x44, *numbers)
            now["collider"] = collider = room(0x90)
            guest.put(collider + 0x74, shape)
            guest.put(self.moves + 0x1BC, collider if kind >> 1 == 1 else 0, 0)
            now["collider"] = collider if kind >> 1 != 3 else 0
            guest.put(self.entity + 0x158, self.moves if kind >> 1 else 0)
            guest.call(0x2B6700, self.part)
        elif what == "action":
            guest.call(0x2B4BF4, self.part, 87, 0)
        elif what == "falls":
            guest.call(0x2B6278, self.part, self.part + 0x30)
        elif what == "thing":
            guest.put((hit := room(0x80)) + 0x64, given[0], 0)
            guest.call(0x2B6628, self.part, hit)
        elif what == "renew":
            guest.put(self.part + 0xAC, 3)
            guest.call(0x2B5F64, self.part)

    def lines(self):
        at, said = self.part, now["said"]
        now["said"] = []
        usual = [*guest.words(at + 0x30, 16), *guest.words(at + 0x74, 4), byte(at + 0x84), *guest.words(at + 0x88, 3), byte(at + 0x94), byte(at + 0x95), word(at + 0x98), byte(at + 0x9C), *guest.words(at + 0xA0, 2)]
        show = lambda what, all_: " ".join([what, *(f"{each & 0xFFFFFFFF:x}" for each in all_)])   # noqa: E731
        return said + [show(f"part {guest.said(at + 0x70)}", [*usual, *guest.words(at + 0xA8, 2)]), show("limits", guest.words(LIMITS + 8, 8)), show("drew", [now["seed"]])]


def main():
    rng = random.Random("drops")
    ours = subprocess.Popen([os.environ["MSR_PROGRAM"]], stdin=subprocess.PIPE, stdout=subprocess.PIPE, text=True)
    a = rng.choice
    some = lambda *of: bits(a(of) if rng.random() < 0.985 else math.nan)   # noqa: E731

    def send(what, *given):
        print(what, *(each if isinstance(each, str) else f"{each & 0xFFFFFFFF:x}" for each in given), file=ours.stdin, flush=True)
        said = []
        while (its := ours.stdout.readline()) not in (".\n", ""):
            said.append(its.rstrip("\n"))
        return said

    def compare(turn, step, theirs, mine):
        if mine != theirs:
            sys.exit(f"turn {turn}, {step}: differs\n  theirs {theirs}\n  ours   {mine}")

    for turn in range(2500):
        low = a((0, 0, 1))
        weight = lambda: some(0, 0, 0.1, 0.25, 0.5, 1, 40, rng.random())   # noqa: E731
        reals = [some(0, 0, 0.3, 0.7), *(weight() for _ in range(2)), some(1, 1, 0.5, 0), weight(), weight(), some(0, 0.05, 0.3, 1), some(0, 0, 0, 1), some(-5, 0, 50), some(20, 100), some(10, 0, 60), *(some(0, 25.5, -80) for _ in range(3))]
        count = lambda *of: a(of)   # noqa: E731
        boosted = [count(0, 1, 2), count(2, 3), count(0, 1), count(1, 2)] if turn % 3 else [a((-1, 1, 2)) for _ in range(4)]
        whole = [count(0, 1, 2), count(2, 4), count(0, 1), count(1, 2), count(1, 1, 3, 6), *boosted, count(0, 1, 2), count(2, 3, 4), a((-1, -1, 0, 1)), a((-1, -1, 1, 3))]
        switches = [int(rng.random() < p) for p in (0.15, 0.3, 0.3, 0.4, 0.4, 0.4, 0.4, 0.5, 0.3)]
        side, joint = a(SIDES), a(("DC_Root", "-"))
        now["seed"] = 0
        theirs = Original((reals, whole, switches, side, joint.strip("-")))
        guest.put(LIMITS + 8, *[4] * 4, *[0] * 4)
        compare(turn, "new", theirs.lines(), send("new", *reals, *whole, *switches, side, joint))
        numbers = [bits(rng.uniform(-90, 90)) for _ in range(4)]
        for step in (("width", rng.randrange(8), *(numbers if rng.random() < 0.9 else [bits(math.nan), *numbers[1:]])), ("renew",)):
            theirs.do(*step)
            compare(turn, step, theirs.lines(), send(*step))
        for _ in range(3):
            how = sum(1 << i for i, p in enumerate((0.85, 0.5, 0.6, 0.2, 0.3, 0.15, 0.5, 0.96)) if rng.random() < p)
            full = low or rng.random() < 0.3
            amounts = [some(*of) for most in ((24, 0, 9, 9.5), (10, 0), (5, 0)) for m in [a(most)] for of in ((m, m if full else a((0, 5, 9, 10, 9.25))), (m,))]
            opened = [a((0, 0, 0xFFFFFFFF)) for _ in range(8)] if rng.random() < 0.8 else [0xFFFFFFFF] * 8 if rng.random() < 0.5 else [a((0, 1, 2, 0xFFFFFFFF)) for _ in range(8)]
            around = [how, a((1, 4, 0x20, 0x80, 0x81, 0x200, 0x800)), *amounts, some(99, 99, 30), some(99, 99, 199), *opened, some(0.8), some(0.3), a((0, 1, 2, 2)), a((0, 1)), a((0, 1, 1)), rng.getrandbits(31)]
            theirs.around(around[0], around[1], amounts, around[8:10], opened, around[18:23], around[23])
            send("around", *around)
            step = a((("action",), ("action",), ("falls",), ("thing", a((1, 0x800, 0x80000000, 0x80000800, 4)))))
            theirs.do(*step)
            said = theirs.lines()
            compare(turn, step, said, send(*step))
            found[step[0]] += 1
            for line in said:
                if line.startswith("flies"):
                    found[f"kind {line.split()[1]}"] += 1
            found["nothing"] += not said[0].startswith("flies")
            found["all shut"] += said[0].startswith("flies") and opened == [0xFFFFFFFF] * 8
            found["a limit reached"] += any(int(each, 16) and int(each, 16) == int(most, 16) for most, each in zip(said[-2].split()[1:5], said[-2].split()[5:]))
    for each in ("action", "falls", "thing", *(f"kind {i}" for i in range(1, 9)), "nothing", "all shut", "a limit reached"):
        if found[each] < 40:
            sys.exit(f"hardly any case of {each}: {found}")
    print(", ".join(f"{count} {what}" for what, count in sorted(found.items())))


if __name__ == "__main__":
    main()
