#!/usr/bin/env python3
"""The part of Samus that has her Aeion, ours (src/game/world/special_energy_component.h) against the original's (0x3BC0D4, vtable 0x6D8AF0): made, taken from what she has (0x3BC14C by its three slots of the
vtable), set, added to, used up and filled (0x168724, 0x168714, 0x3BC088, 0x3BC3F8), its most set (0x5E68D4) and its lock. Drawn numbers, those that the code compares with and NaN among them, while who plays is she
herself, another with or without items, or nobody. Compared bit by bit after each: what the part keeps, what it answers, which items are set to what, and when those are called who listen.

Stood in for: the items (0x368CD8, 0x1C895C, 0x1A9FE0), who plays (0x1A5654), her other parts by name (0x1E9878: none, as ours tells no abilities), and of her Reserve Tank
of Aeion what tanks_noted.py says: it fills her up in the very call that would leave her none. Run by the test ledger (docs/testing.md), which sets MSR_PROGRAM."""
import os
from pathlib import Path
import random
import subprocess
import sys

sys.path.insert(0, str(Path(__file__).resolve().parent))
import life as base  # noqa: E402
import tanks_noted  # noqa: E402
from life import NAN, S0, bits, byte, found, guest, room, uc, word  # noqa: E402

MOST, AMOUNT = b"ITEM_MAX_SPECIAL_ENERGY", b"ITEM_CURRENT_SPECIAL_ENERGY"
NAMES = {0x7086C8: AMOUNT, 0x7086D8: MOST, 0x707D2C: b"ABILITY"}
HEARS = guest.RETURN + 0x940
SHORT = {guest.hash_of(MOST): "most", guest.hash_of(AMOUNT): "amount"}
BORDERS = [bits(each) for each in (0.0, -0.0, 0.25, 0.49999997, 0.5, 1.0, 10.0, 25.0, 999.99994, 1000.0, 1000.0001, 1050.0, 1200.0, 2200.0, -1.0, -30.0, 1e-6, 1e30)] + [NAN, NAN | 1 << 31]
now = {}


def sets():
    whose = {now["items"]: "hers", now["other_items"]: "the other's"}[guest.arg(0)]
    assert guest.arg(2) == guest.arg(3) == 1
    (base.amounts if whose == "hers" else now["others"])[{"most": MOST, "amount": AMOUNT}[SHORT[guest.arg(1)]].decode()] = uc.reg_read(S0)
    found[f"sets {whose}"] += 1
    if now["player"]:                                 # ours tells it by the listeners of items, who hear nothing without a player
        base.say(f"sets {whose} {SHORT[guest.arg(1)]} {uc.reg_read(S0):x}")
    return 0


def hears():
    found["listeners called"] += 1
    return base.say(f"hears {guest.arg(0)}", 1)


for at, its in {0x1A9FE0: sets, 0x1A5654: lambda: now["player"], HEARS: hears}.items():
    if at in guest.HOOKS:
        uc.hook_del(guest.HOOKS.pop(at))
    guest.CALLED[at] = its
    guest.HOOKS[at] = uc.hook_add(guest.UC_HOOK_CODE, guest.at_call, begin=at, end=at)
tanks_noted.listen()


class Original:
    def __init__(self):
        guest.begin()
        for at, text in NAMES.items():
            guest.new_name(at, text)
        uc.mem_write(guest.GAME, bytes(0x1C00))
        listeners, self.entity, self.other, self.settings = room(8), room(0x1C8), room(0x1C8), room(0x60)
        for i in range(2):
            guest.put(listeners + 4 * i, room(12))
            guest.put(word(listeners + 4 * i), 0, i + 1, HEARS)
        guest.put(guest.GAME + 0x1700, listeners, 2, 2)
        tanks_noted.begin()
        now.update(player=0, others={}, items=room(0x64), other_items=room(0x64))
        self.part = guest.call(0x3BC0D4, 0) or uc.reg_read(guest.R[0])
        guest.put(self.part + 8, self.entity)
        guest.put(self.part + 0x28, self.settings)

    def do(self, what, *given):
        base.out.clear()
        answers = ""
        if what == "around":
            who, items, most, amount = given
            guest.put(self.entity + 0x18C, now["items"] if items & 1 else 0)
            guest.put(self.other + 0x18C, now["other_items"] if items & 2 else 0)
            now["player"] = (0, self.entity, self.other)[who]
            base.amounts.clear(), now["others"].clear()
            base.amounts.update({name.decode(): value for bit, name, value in ((4, MOST, most), (8, AMOUNT, amount)) if items & bit})
        elif what == "has":
            guest.put(self.part + 0x30, *given[:2])
            uc.mem_write(self.part + 0x38, bytes([given[2]]))
        elif what == "tanks":
            tanks_noted.take(*given)
        elif what in ("begin", "renew", "reset"):
            guest.call(word(word(self.part) + {"begin": 0x2C, "renew": 0x34, "reset": 0x4C}[what]), self.part, guest.GAME + 0x4A8)
        else:
            if given:
                uc.reg_write(S0, given[0])
            guest.call({"set": 0x5E68C4, "add": 0x168714, "use": 0x3BC088, "most": 0x5E68D4, "fill": 0x3BC3F8}[what], self.part)
            if what in ("use", "fill"):
                answers = f" answers {uc.reg_read(guest.R[0])}"
                found[f"{what}{answers}"] += 1
        return base.out + [f"has {word(self.part + 0x30):x} {word(self.part + 0x34):x} locked {byte(self.part + 0x38)}{answers}", "items" + "".join(f" {each.get(name.decode(), 0):x}" for each in (base.amounts, now["others"]) for name in (MOST, AMOUNT)), tanks_noted.said()]


def requests(rng):
    a = rng.choice

    def number():
        return a(BORDERS) if rng.random() < 0.4 else bits(rng.uniform(-50, 1500))

    def around():
        return "around", a((0, 1, 1, 1, 2)), rng.randrange(16), number(), number()

    yield around()
    for _ in range(40):
        what = a(("around", "tanks", "tanks", "has", "begin", "renew", "reset", "set", "set", "add", "add", "use", "use", "use", "most", "fill"))
        if what == "around":
            yield around()
        elif what == "tanks":
            yield what, *tanks_noted.drawn(rng, *(number() for _ in range(4)))
        elif what == "has":
            yield what, a((bits(1000), bits(1200), number())), number(), int(rng.random() < 0.2)
        elif what in ("set", "add", "use", "most"):
            yield what, number()
        else:
            yield (what,)


def main():
    rng = random.Random("Aeion")
    ours = subprocess.Popen([os.environ["MSR_PROGRAM"]], stdin=subprocess.PIPE, stdout=subprocess.PIPE, text=True)

    def send(what, *given):
        print(what, *(f"{each:x}" for each in given), file=ours.stdin, flush=True)
        said = []
        while (its := ours.stdout.readline()) not in (".\n", ""):
            said.append(its.rstrip("\n"))
        return said

    for turn in range(400):
        theirs = Original()
        send("new")
        for step, (what, *given) in enumerate(requests(rng)):
            said, mine = theirs.do(what, *given), send(what, *given)
            found[what] += 1
            if said != mine:
                sys.exit(f"turn {turn}, step {step}, {what} {[hex(each) for each in given]}: differs\n  theirs {said}\n  ours   {mine}")
    for each in ("begin", "renew", "reset", "set", "add", "most", "use answers 0", "use answers 1", "fill answers 1", "sets hers", "sets the other's", "listeners called"):
        if found[each] < 100:
            sys.exit(f"hardly any case of {each}: {found}")
    if tanks_noted.found["Aeion"] < 100:
        sys.exit(f"hardly any case of a tank: {tanks_noted.found}")
    found["fillings by the tank"] = tanks_noted.found["Aeion"]
    print(", ".join(f"{count} {what}" for what, count in sorted(found.items())))


if __name__ == "__main__":
    main()
