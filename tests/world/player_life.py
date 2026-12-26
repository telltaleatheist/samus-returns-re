#!/usr/bin/env python3
"""Samus's life part, ours (src/game/world/player_life.h) against the original's (0x382AFC): a hit (0x384C94) with her suits, the game's modes, the time in which nothing can hurt
her and who it is from; how life is set and kept in her inventory with her tanks (0x3840C4, 0x382A84); her end at once (0x385CE0); her step, reset and what shots ask (0x38402C,
0x383424, 0x383624, 0x3832E4, 0x385D90); and the harm that a trigger's condition does (0x202CF0), at once and growing, or killing. After each request all that the part keeps is
compared, with the inventory, the hit, her speed and whether a random number was drawn.

Stood in for: the action's tags (0x1ED38C), the inventory's own work (0x1A9FE0, 0x1C895C, 0x368CD8), her movement's stop and its changes of ground, that she turns to who hit her and
reacts (0x3B68D8, 0x38493C), and what comes of no life (0x383D14, 0x382A18). Left out, as in ours: how she flashes (0x382CF0, 0x382BBC), her abilities (0x3099DC, 0x5A99A4,
0x270C60), sounds (0x593378), and whoever is told. Run by the test ledger (docs/testing.md), which sets MSR_PROGRAM."""
import collections
import os
from pathlib import Path
import random
import struct
import subprocess
import sys

sys.path.insert(0, str(Path(__file__).resolve().parent))
import life as base  # noqa: E402
from life import bits, byte, guest, out, room, uc, word  # noqa: E402

NAMES = {0x708578: b"Ignore Impact", 0x7085A4: b"Ignore Reaction", 0x7085A8: b"Ignore Rotate To Damage", 0x708010: b"Climbing", 0x75E984: b"Convert To Mb On Damage",
         0x7086CC: b"ITEM_GRAVITY_SUIT", 0x708708: b"ITEM_VARIA_SUIT", 0x708120: b"CurrentTanks"}
ITEMS = {guest.hash_of(name.encode()): name for name in ("ITEM_CURRENT_LIFE", "ITEM_MAX_LIFE")}
STOPS, GROUND, AIR, ALIVE = (guest.RETURN + 0x920 + 4 * i for i in range(4))
GAME = {"fusion": 0x1859, "hard": 0x185B}
found = collections.Counter()


def keeps():
    base.amounts[ITEMS[guest.arg(1)]] = uc.reg_read(base.S0)
    return 0


def dies():
    uc.mem_write(guest.arg(0) + 0x54, bytes(8))
    return base.say(f"dies {byte(guest.arg(2) + 0x1C)}")


NOTHING = (0x3099DC, 0x5A99A4, 0x270C60, 0x593378, 0x382CF0, 0x382BBC, 0x307608, 0x6B2694, 0x6B29DC, ALIVE)
STANDS = {each: lambda: 0 for each in NOTHING} | {
    0x1A9FE0: keeps, 0x383D14: dies, 0x38493C: lambda: base.say("reacts"), 0x3B68D8: lambda: base.say(f"turns {guest.arg(2)}"), 0x103580: lambda: base.say("draws"),
    0x382A18: lambda: base.say(f"lost all of {uc.reg_read(base.S0):x}"), STOPS: lambda: base.say(f"stops {guest.arg(1)}"), GROUND: lambda: base.say("ground"), AIR: lambda: base.say("air")}
for at, its in STANDS.items():
    if at in guest.HOOKS:
        uc.hook_del(guest.HOOKS.pop(at))
    guest.CALLED[at] = its
    guest.HOOKS[at] = uc.hook_add(guest.UC_HOOK_CODE, guest.at_call, begin=at, end=at)
base.player = 0


class Original:
    def __init__(self):
        guest.begin()
        for at, text in (base.NAMES | NAMES).items():
            guest.new_name(at, text)
        uc.mem_write(guest.GAME, bytes(0x1C00))
        guest.put(0x79B174 + 0x38, bits(0.75), bits(0.5), bits(2), bits(1.5))
        guest.put(0x76F320, room(0xC70))
        self.entity, self.moves, self.items, self.animation, self.other, self.other_life = (room(size) for size in (0x1C8, 0xC00, 0x64, 0x40, 0x1C8, 0xC0))
        self.part = guest.call(0x382AFC, 0) or uc.reg_read(guest.R[0])
        guest.put(self.part + 8, self.entity)
        guest.put(self.part + 0x28, room(0x60))
        table = room(0x200)
        guest.put(self.moves, table)
        for offset, at in ((0xCC, STOPS), (0x104, GROUND), (0x88, AIR), (0x14C, ALIVE), (0x164, 0x5A9AD4)):
            guest.put(table + offset, at)
        guest.put(self.moves + 8, self.entity)
        guest.put(self.entity + 0x15C, self.animation)
        self.action = room(0xD4)
        base.amounts.clear()

    slot = base.Original.slot
    stream = base.Original.stream

    def do(self, what, *given):
        part, entity, answer = self.part, self.entity, None
        if what == "around":
            how, *amounts, tags = given
            base.tags.clear(), base.tags.update(each for bit, each in enumerate(TAGS) if tags >> bit & 1)
            base.amounts.clear()
            base.amounts.update({name: value for bit, (name, value) in enumerate(zip(HAS, amounts)) if how >> bit & 1})
            guest.put(entity + 0x18C, self.items if how & 16 else 0)
            for offset in (0x148, 0x14C, 0x150):
                guest.put(entity + offset, self.moves if how & 32 else 0)
            guest.put(self.moves + 0x128, bits(1), bits(2), bits(3))
            uc.mem_write(self.moves + 0x81, bytes([how >> 6 & 1]))
            uc.mem_write(self.moves + 0x1B0, bytes([how >> 7 & 1]))
            uc.mem_write(guest.GAME + 0x1859, bytes([how >> 8 & 1]))
            uc.mem_write(guest.GAME + 0x185B, bytes([how >> 9 & 1]))
            guest.put(self.other + 0x12C, self.other_life if how & 1024 else 0)
            uc.mem_write(self.other_life + 0x51, bytes([1 + (how >> 11 & 1)]))
        elif what == "poke":
            for offset, value in zip((0x34, 0x38, 0x3C, 0x40, 0x44, 0x48, 0x4C, 0x50, 0x51, 0xC0, 0xD8), given):
                uc.mem_write(part + offset, bytes([value]) if offset in (0x40, 0x48, 0x50, 0x51) else struct.pack("<I", value))
        elif what == "hit":
            how, damage, kinds, says, x = given
            hit = room(0x80)
            guest.put(hit + 4, damage, self.other if how & 16 else 0)
            uc.mem_write(hit + 0xC, bytes(how >> bit & 1 for bit in range(4)))
            uc.mem_write(hit + 0x1C, bytes([how >> 5 & 1]))
            guest.put(hit + 0x28, x, bits(5), bits(6))
            guest.put(hit + 0x50, says)
            guest.put(hit + 0x58, guest.name(b""), guest.name(b""))
            guest.put(hit + 0x64, kinds)
            answer = f"{self.slot(0x8C, hit)} {word(hit + 4):x}"
        elif what == "trigger":
            time, how, damage, first, seconds, kinds, since = given
            at = self.action
            guest.put(guest.GAME + 0x1860, time)
            guest.put(at, self.other)
            guest.put(at + 0x8C, damage)
            uc.mem_write(at + 0x90, bytes([how & 1, 0, how >> 1 & 1]))
            uc.mem_write(at + 0xA8, bytes([how >> 2 & 1, how >> 3 & 1, how >> 4 & 1]))
            guest.put(at + 0xC0, kinds, how >> 5 & 1, first, seconds)
            if since:
                guest.put(at + 0xD0, since)
            guest.put(entity + 0x12C, part)
            guest.call(0x202CF0, at, entity)
            answer = f"{word(at + 0xD0):x}"
        elif what in ("life", "most", "step"):
            uc.reg_write(base.S0, given[0])
            self.slot({"life": 0x80, "most": 0x84, "step": 0x54}[what], *([1] if what == "life" else []))
        elif what == "die":
            self.slot(0x88, given[0], 0)
        elif what == "reset":
            guest.put(entity + 0x15C, 0)
            self.slot(0x4C, 0)
            guest.put(entity + 0x15C, self.animation)
        elif what in ("level", "ends", "plays"):
            self.slot({"level": 0x50, "ends": 0x60, "plays": 0x3C}[what], 0)
        elif what == "lets":
            answer = self.slot(0x90, 0, given[0], 0)
        elif what == "tanks":
            call = room(0x34)
            guest.new_name(call + 4, b"CurrentTanks")
            uc.mem_write(call + 8, bytes(uc.mem_read(self.stream(b""), 0x24)))
            guest.call(0x1D1240, call + 8, 0, 0)
            answer = f"{self.slot(0x6C, call)} {bytes(uc.mem_read(word(call + 0x1C), 4)).hex()}"
        if "draws" in out:                                       # ours says it at the end
            out.remove("draws"), out.append("draws")
        if answer is not None:
            out.append(f"answers {answer}")
        w = lambda offset: f"{word(part + offset):x}"            # noqa: E731
        out.append(f"part {w(0x34)} {w(0x38)} {w(0x3C)} {byte(part + 0x40)} {w(0x44)} {byte(part + 0x48)} {w(0x4C)} {byte(part + 0x50)} {byte(part + 0x51)} {w(0x54)} {w(0x58)} "
                   f"{w(0x98)} {w(0x9C)} {w(0xA0)} {w(0xC0)} {w(0xCC)} {w(0xD0)} {w(0xD4)} {w(0xD8)}")
        out.append(" ".join(["speed"] + [f"{word(self.moves + 0x128 + 4 * i):x}" for i in range(3)] + [f"{base.amounts[name]:x}" if name in base.amounts else "-" for name in HAS[:2]]))
        done = out[:]
        out.clear()
        return done


HAS = ("ITEM_CURRENT_LIFE", "ITEM_MAX_LIFE", "ITEM_VARIA_SUIT", "ITEM_GRAVITY_SUIT")
TAGS = ("Ignore Impact", "Ignore Reaction", "Ignore Rotate To Damage", "Climbing", "Ignore Damage", "Ignore Death")
NAN, LEAST = 0x7FC00000, 0x34000000
KINDS = [1 << i for i in (0, 11, 16, 16, 16, 17, 18, 19, 21, 23, 25)]


def requests(rng):
    a, f = rng.choice, lambda *values: bits(rng.choice(values))
    yield ("around", a((3, 3, 0, 2)) | a((0, 0, 4, 8, 12)) | a((16, 16, 0)) | a((32, 32, 32, 0)) | rng.randrange(4) << 6 | a((0, 0, 256, 512, 768)) | a((0, 1024, 3072)),
           f(99, 45.5, 0, 250), f(99, 199, 299), f(1, 1, 0), f(1, 1, 0), sum(1 << rng.randrange(6) for _ in range(1)) if rng.random() < 0.35 else 0)
    yield ("poke", f(99, 199, 299), a((bits(99), bits(99), bits(150.5), bits(20), bits(8), 0, NAN)), f(0, 0, 0, 0.5), a((0, 0, 0, 1)), f(0, 0, 0, 0.5), a((0, 0, 0, 0, 1)),
           f(0, 0, 0, 1.2, -1), a((0, 0, 0, 0, 0, 1)), a((1, 1, 1, 1, 1, 2, 0)), f(1.5, 1), f(0, 0.25, 0.01))
    for _ in range(4):
        what = a(("hit", "hit", "hit", "hit", "trigger", "trigger", "trigger", "life", "most", "step", "step", "die", "reset", "level", "ends", "plays", "lets", "tanks"))
        damage = a((bits(15), bits(15), bits(14), bits(30), bits(500), bits(0.05), bits(0.1), 0, bits(-5), LEAST, LEAST + 1, NAN))
        kinds = sum({a(KINDS) for _ in range(a((1, 1, 1, 2)))})
        if what == "hit":
            yield what, a((0, 0, 0, 1)) | a((0, 0, 0, 2)) | a((0, 0, 0, 4)) | a((0, 0, 8)) | a((16, 16, 0)) | a((0, 32)), damage, kinds, a((0, 8, 0x38)), f(7, -7)
        elif what == "trigger":
            yield (what, f(10, 11, 12.5, 15), a((0, 0, 0, 1)) | a((0, 2)) | a((0, 4)) | a((0, 8)) | a((0, 0, 16)) | a((0, 32, 32)), damage, f(1, 0, 20), a((bits(5), bits(5), bits(0), NAN)), kinds,
                   a((0, 0, bits(-1), bits(10))))
        elif what in ("life", "most"):
            yield what, a((bits(99), bits(99.000005), bits(99.0001), bits(299), bits(20), bits(1000), 0, bits(-3), NAN))
        elif what == "step":
            yield what, f(1 / 30, 1 / 60, 0.3, 1.2)
        elif what == "die":
            yield what, a((0, 1))
        elif what == "lets":
            yield what, a((1, 0x8000))
        else:
            yield (what,)


def main():
    rng = random.Random("player life")
    ours = subprocess.Popen([os.environ["MSR_PROGRAM"]], stdin=subprocess.PIPE, stdout=subprocess.PIPE, text=True)

    def send(*line):
        print(*(each if isinstance(each, str) else f"{each:x}" for each in line), file=ours.stdin, flush=True)
        said = []
        while (its := ours.stdout.readline()) not in (".\n", ""):
            said.append(its.rstrip("\n"))
        return said

    count = 0
    for _ in range(1200):
        theirs = Original()
        send("new")
        for line in (each for _ in range(4) for each in requests(rng)):
            wanted, got = theirs.do(*line), send(*line)
            count += 1
            found.update([line[0]] + [each.split(" ")[0] for each in wanted if each[:4] not in ("part", "spee")] + [f"{line[0]} {each[:9]}" for each in wanted if each[:7] == "answers"])
            if wanted != got:
                raise SystemExit(f"request {count}: {line}\n  original {wanted}\n  ours     {got}")
    for each in ("dies", "alive", "lost", "reacts", "turns", "draws", "stops", "ground", "air", "hit answers 0", "hit answers 1", "hit answers 7"):
        if found[each] < 30:
            raise SystemExit(f"hardly any case of {each}: {found}")
    print(f"{count} requests alike, {found['hit']} hits, {found['trigger']} by triggers, {found['dies']} deaths")


if __name__ == "__main__":
    main()
