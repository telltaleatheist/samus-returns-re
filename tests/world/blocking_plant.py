#!/usr/bin/env python3
"""The plant that fills a passage, ours (src/game/world/blocking_plant_ai.h) against the original's (vtable 0x6D9EFC): what a hit does to it (0x3CED70), that it is kept as dead once it is (0x3CED38,
0x3CE8A0), and how it comes from its spawn point (0x3CEDB8). Its name, what the board has under it and other values there are drawn. Compared after each: the action that starts, whether it sleeps, the hit's
own action, and what the board has, which is the original's own (as in pool.py). Its settings are in `actor_files`.

Stood in for: the start of an action (0x1E1FF8). Not compared: its state, which is one that nothing begins (0x5CA968).
Run by the test ledger (docs/testing.md), which sets MSR_PROGRAM."""
import os
from pathlib import Path
import random
import subprocess
import sys

sys.path.insert(0, str(Path(__file__).resolve().parent))
import pool  # noqa: E402
from pool import BOARD, NAMES, base, byte, found, guest, room, say, uc, value_of, word  # noqa: E402

VTABLE = 0x6D9EFC
WERE = {0x725D7C: b"relaxdeath", 0x7085F0: b"impact", 0x708230: b""}


def starts():
    seconds = uc.reg_read(base.S0)
    found["plays"] += 1
    return say(f"plays {guest.said(guest.arg(1))} {seconds:x} {guest.arg(2):x} {guest.arg(3)}", 1)


for each in (0x1E1FF8,):
    if each in guest.HOOKS:
        uc.hook_del(guest.HOOKS.pop(each))
    guest.CALLED[each] = starts
    guest.HOOKS[each] = uc.hook_add(guest.UC_HOOK_CODE, guest.at_call, begin=each, end=each)


class Original:
    def __init__(self, name, animated, sleeps, may_sleep):
        guest.begin()
        for at, text in {**NAMES, **WERE}.items():
            guest.new_name(at, text)
        uc.mem_write(guest.GAME, bytes(0x1C00))
        guest.put(guest.GAME + 0x318, room(0x400))
        guest.call(0x114D0C, BOARD)
        self.name = name.encode()
        self.part, self.entity, self.life = room(0x8E0), room(0x1C8), room(0x80)
        guest.put(self.part, VTABLE)
        guest.put(self.part + 8, self.entity)
        guest.put(self.part + 0x1BC, room(0x60))
        guest.new_name(self.entity + 0xE0, self.name)
        guest.put(self.entity + 0x12C, self.life)
        guest.put(self.entity + 0x15C, room(0x100) if animated else 0)
        uc.mem_write(self.entity + 0x1C5, bytes([sleeps]))
        uc.mem_write(self.part + 0x21C, bytes([may_sleep]))

    def slot(self, offset, *arguments):
        guest.call(word(VTABLE + offset), self.part, *arguments)

    def do(self, what, *given):
        hit = room(0x80)
        guest.new_name(hit + 0x58, b"")
        answer = "-"
        if what == "board":
            its, on = given
            key = room(4)
            guest.put(key, guest.SECTION_ID)
            uc.mem_write(value := room(4), bytes([on]))
            guest.call(0x1DB19C, BOARD, key, guest.new_name(room(4), its.encode()), value)
        elif what == "locked":
            uc.mem_write(BOARD + 0x7C, bytes([given[0]]))
        elif what == "met":
            guest.put(hit + 0x64, given[0])
            self.slot(0x9C, hit)
            answer = str(uc.reg_read(guest.R[0]))
        elif what == "hurt":
            uc.mem_write(self.life + 0x51, bytes([given[0]]))
            self.slot(0xA4, hit)
        elif what == "comes":
            self.slot(0x150)
        elif what == "renews":
            self.slot(0x34)
        base.out.append(f"answer {answer} '{guest.said(hit + 0x58)}' sleeps {byte(self.entity + 0x1C5)} {byte(self.part + 0x21C)} kept {value_of(guest.SECTION_ID, self.name + b'_Active')} {value_of(guest.SECTION_ID, b'Other_Active')}")
        done = base.out[:]
        base.out.clear()
        return done


def requests(rng, name):
    a = rng.choice
    for _ in range(rng.randrange(4, 14)):
        what = a(("met", "met", "hurt", "hurt", "comes", "comes", "comes", "board", "renews", "locked"))
        if what == "met":
            yield what, a((0x80, 0x81, 0x90, 1, 2, 0x40, 0x100, rng.getrandbits(24)))
        elif what == "hurt":
            yield what, a((0, 1, 1, 2))
        elif what == "board":
            yield what, a((name + "_Active", name + "_Active", "Other_Active")), rng.randrange(2)
        elif what == "locked":
            yield what, rng.random() < 0.3
        else:
            yield (what,)


def main():
    rng = random.Random("blocking_plant")
    ours = subprocess.Popen([os.environ["MSR_PROGRAM"]], stdin=subprocess.PIPE, stdout=subprocess.PIPE, text=True)

    def send(*line):
        print(*(each if isinstance(each, str) else f"{int(each):x}" for each in line), file=ours.stdin, flush=True)
        said = []
        while (its := ours.stdout.readline()) not in (".\n", ""):
            said.append(its.rstrip("\n"))
        return said

    count = 0
    for _ in range(1500):
        first = rng.choice(("BlockingPlant_001", "BlockingPlant_002", "a")), rng.random() < 0.9, rng.random() < 0.5, rng.random() < 0.5
        theirs, history = Original(*first), [first]
        send("new", *first)
        for line in requests(rng, first[0]):
            history.append(line)
            wanted, got = theirs.do(*line), send(*line)
            count += 1
            found[line[0]] += 1
            found["impact"] += "'impact'" in wanted[-1]
            found["dead"] += line[0] == "hurt" and line[1] == 2
            if wanted != got:
                raise SystemExit(f"request {count}, {line}, after {history[-8:]}\n  original {wanted}\n  ours     {got}")
    for each, least in {"plays": 300, "impact": 300, "dead": 300}.items():
        if found[each] < least:
            raise SystemExit(f"hardly any case of {each}: {found}")
    print(f"{count} requests alike: {found['impact']} hits made it twitch, {found['dead']} times it died, {found['plays']} times it came back dead")


if __name__ == "__main__":
    main()
