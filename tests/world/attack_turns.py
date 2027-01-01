#!/usr/bin/env python3
"""Who of several creatures chooses its attack first, and gives up its turn, ours (src/game/world/attack_turns.h) against the original's: 0x15CF18 and 0x27498C with 0x15CE68, 0x15CFA4,
0x15D048, 0x15CBC8, 0x15CDF8, 0x17FE94, 0x17FEA4 and 0x17FF20; the state's 0x371BEC and 0x371DB0, and its beginning (0x371E48, without a tree); 0x2744D4 and an AI's 0x256B58; joining and leaving (0x274AB8, 0x180B24) by an AI that is
turned on, begins and is turned off (0x25C318, 0x25C1AC, 0x255894). Numbers are NaN at times.

Stood in for: which attack a creature chooses (0x256CC4: drawn; attack_choice compares it), the target (0x19E80C), a part by its name (0x1E9878), what a thing is (0x1EB828), the action's
tags (0x1ED38C). Not run, as the original reads through null: a member that is gone, and choosing without a target. Not run, as it lasts no step: +0xC61 of the object at 0x76F320. Not run, as ours leaves it out: the pause (+0x94), the switch +0x84,
another order (+0x80), and what a cutscene stops.
Run by the test ledger (docs/testing.md), which sets MSR_PROGRAM."""
import collections
import os
from pathlib import Path
import random
import subprocess
import sys

sys.path.insert(0, str(Path(__file__).resolve().parent))
import attack_choice as choice  # noqa: E402

guest, uc, room, word, bits, now = choice.guest, choice.uc, choice.room, choice.word, choice.bits, choice.now
NAN, TURNS, COUNT, ATTACKS = choice.NAN, choice.TURNS, 4, 2
AI, STATE, TREE_SETTINGS, DEFAULT = choice.AI, 0x79A78C, 0x783638, 0x77C4A0
IDLE_TABLE, TREE_TABLE = 0x6CC290, 0x6D472C
EMPTY, CUTSCENES = 0x76F238, 0x76F320
out, found = [], collections.Counter()


def turns():
    return word(TURNS)


def chooses():
    its = Original.now
    which = its.ais.index(guest.arg(0))
    out.append(f"asks {which} {word(guest.arg(1) + 4):x} {word(guest.arg(1) + 8):x}")
    if not (picked := its.picks[which]):
        return 0
    out.append(f"by {guest.arg(2)}")
    return its.attacks[which][picked - 1]


guest.CALLED[0x256CC4] = chooses
guest.HOOKS[0x256CC4] = uc.hook_add(guest.UC_HOOK_CODE, guest.at_call, begin=0x256CC4, end=0x256CC4)


class Original(choice.Original):
    now = None

    def __init__(self):
        super().__init__()
        Original.now = self
        for each in (EMPTY, CUTSCENES):
            guest.put(each, room(0xC70))
        self.entities, self.ais, self.settings, self.parts, self.states, self.attacks = [], [], [], [], [], []
        self.picks = [0] * COUNT
        guest.put(turns() + 0x8C, bits(0.2))
        guest.put(turns() + 0x50, 5, guest.ALLOCATOR)
        for _ in range(COUNT):
            entity, ai, settings, part, state = room(0x1C8), room(0x924), room(0x1A8), room(0xE0), room(0x3C)
            guest.call(0x25C504, ai)
            guest.put(ai + 8, entity)
            guest.put(state + 0xC, entity)
            handle, machine = room(0xC), room(0x40)
            guest.put(handle + 8, state)
            guest.put(machine + 0xC, handle)
            theirs = []
            for number in range(ATTACKS):
                attack, its, preset, listed = room(0x10), room(0x84), room(0xA0), room(4)
                guest.put(attack, 0x6E0704, 0, entity, its)
                guest.call(0x2EC3FC, its)
                guest.put(listed, preset)
                if number == 0:
                    guest.put(its + 8, listed, 1)
                now["is"][preset] = DEFAULT
                theirs.append(attack)
            now["is"][ai], now["is"][state] = AI, STATE
            for them, one in ((self.entities, entity), (self.ais, ai), (self.settings, settings), (self.parts, part), (self.states, (state, machine)), (self.attacks, theirs)):
                them.append(one)

    def do(self, what, *given):
        if what == "creature":
            i, how, state, follows, preset, chosen, at_play, attacks, m1d4, m1d8, *place = given
            entity, ai, settings, part, (its_state, machine) = self.entities[i], self.ais[i], self.settings[i], self.parts[i], self.states[i]
            bit = lambda number: how >> number & 1                               # noqa: E731
            guest.put(entity + 0x16C, ai)
            guest.put(entity + 0x190, part if bit(0) else 0)
            now["parts"] = {**now.get("parts", {}), (entity, "AI"): ai}
            uc.mem_write(ai + 0x18, bytes([bit(2)]))
            uc.mem_write(entity + 0x1C4, bytes([bit(3)]))
            uc.mem_write(entity + 0x120, bytes([bit(4)]))
            guest.put(entity + 0x60, bit(5))
            for offset, number in ((0x68, 6), (0xAC, 7), (0x11C, 8), (0x11D, 11)):
                uc.mem_write(settings + offset, bytes([bit(number)]))
            now["is"][settings] = TREE_SETTINGS if bit(9) else 0
            guest.put(ai + 0x814, settings if bit(10) else 0)
            guest.put(ai + 0x28, settings if bit(9) and bit(10) else 0)
            uc.mem_write(settings + 0x99, bytes([follows]))
            guest.put(its_state, TREE_TABLE if state == 2 else IDLE_TABLE)
            guest.put(ai + 0x1BC, machine if state else 0)
            guest.put(ai + 0x1C0, preset, self.attacks[i][chosen - 1] if chosen else 0)
            guest.put(part + 0xD0, self.attacks[i][0] if at_play else 0)
            uc.mem_write(part + 0x2D, bytes([attacks]))
            guest.put(ai + 0x1D4, m1d4, m1d8)
            self.put(entity, place)
        elif what == "target":
            now["target"] = self.hers
            self.put(self.hers, given)
        elif what == "picks":
            self.picks = list(given)
        elif what in ("on", "off", "begin"):
            guest.call({"on": 0x25C318, "off": 0x255894, "begin": 0x25C1AC}[what], self.ais[given[0]])
        elif what == "gives":
            guest.call(0x2744D4, turns(), self.entities[given[0]])
        elif what == "choose":
            guest.call(0x15CF18, turns())
        elif what == "tree":
            guest.call(0x371E48, self.states[given[0]][0], 0)
        elif what == "step":
            uc.reg_write(choice.S0, given[0])
            guest.call(0x27498C, turns())
        if what in ("on", "off", "begin", "gives", "choose", "tree", "step"):
            node, said = word(turns() + 8), []
            while node:
                said.append(f"{self.entities.index(word(word(node) + 8))}:{word(node + 4):x}:{choice.byte(node + 8)}")
                node = word(node + 0xC)
            out.append("members " + (" ".join(said) or "-"))
            out.append("chosen " + " ".join(str(its.index(word(ai + 0x1C4)) + 1 if word(ai + 0x1C4) else 0) for ai, its in zip(self.ais, self.attacks)) + f" {word(turns() + 0x88):x}")
        done = out[:]
        out.clear()
        return done

    @staticmethod
    def put(entity, place):
        for offset, value in zip((0x70, 0x80, 0x90), place):
            guest.put(entity + offset, value)
        guest.put(entity + 0xBC, 3)
        uc.mem_write(entity + 0xF8, b"\1")


def requests(rng):
    a = rng.choice
    f = lambda *values: [NAN if value is None else bits(value) for value in values]   # noqa: E731
    odd = a((0.02, 0.1, 0.3))
    place = lambda: [NAN if rng.random() < 0.01 else bits(a((0, 0, 100, -100, 250, 80.5))) for _ in range(3)]   # noqa: E731
    yield "target", *place()
    for i in range(COUNT):
        how = sum(1 << number for number in range(12) if rng.random() >= odd)
        yield ("creature", i, how, a((0, 1, 2, 2, 2, 2)), a((0, 0, 1)), a((0, 0, 0, 1)), a((0, 0, 0, 1, 2)), int(rng.random() < 0.15), int(rng.random() < 0.15), a(f(0, 0, 0, 1, -1, None)),
               a(f(0.5, 2, 0, None)), *place())
    if rng.random() < 0.5:
        yield from (("on", i) for i in range(COUNT))
    for _ in range(8):
        yield "picks", *(a((0, 1, 1, 2)) for _ in range(COUNT))
        what = a(("on", "on", "on", "off", "begin", "gives", "gives", "choose", "tree", "tree", "step", "step", "step"))
        if what == "step":
            yield what, a(f(0.05, 0.1, 0.2, 0.5, 0, a((None, 0.033, 0.033, 0.033))))
        else:
            yield (what, *([] if what == "choose" else [rng.randrange(COUNT)]))


def main():
    rng = random.Random("attack_turns")
    ours = subprocess.Popen([os.environ["MSR_PROGRAM"]], stdin=subprocess.PIPE, stdout=subprocess.PIPE, text=True)

    def send(*line):
        print(*(each if isinstance(each, str) else f"{each:x}" for each in line), file=ours.stdin, flush=True)
        said = []
        while (its := ours.stdout.readline()) not in (".\n", ""):
            said.append(its.rstrip("\n"))
        return said

    count = 0
    for _ in range(400):
        theirs = Original()
        send("new")
        for line in (each for _ in range(12) for each in requests(rng)):
            wanted, got = theirs.do(*line), send(*line)
            count += 1
            asked = [each for each in wanted if each.startswith("asks")]
            found.update({line[0]: 1, "asked": len(asked), "several asked": len(asked) > 1, "chose": sum(each.startswith("by") for each in wanted), "by distance": sum("bf800000" not in each for each in asked),
                          "with a turn": len(asked) and sum(each.endswith(":1") for each in wanted[-2].split())})
            found["all chose"] += line[0] == "tree" and len(asked) > 0
            if wanted != got:
                raise SystemExit(f"request {count}: {line}\n  original {wanted}\n  ours     {got}")
    for each in ("on", "off", "begin", "gives", "choose", "tree", "all chose", "step", "asked", "several asked", "chose", "with a turn", "by distance"):
        if found[each] < 100:
            raise SystemExit(f"hardly any case of {each}: {found}")
    print(f"{count} requests alike, {found['asked']} times one asked which attack, {found['several asked']} times several at once, {found['chose']} chosen, {found['gives']} times a turn given up")


if __name__ == "__main__":
    main()
