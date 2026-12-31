#!/usr/bin/env python3
"""The drops in play, ours (src/game/world/drops_in_play.cpp) against the original's: their step (0x1255F8, 0x136B58), how Samus takes one (0x157158) or all (0x3C80B0), what she gets (0x141D24, 0x145114, 0x14DD78
from 0x141E08, 0x141E30 and 0x141E58; Aeion: 0x141E80), and that they go on as fast as ever in slow motion where a camera asks for it, and that their creatures' group counts them and waits no longer (0x1570DC, 0x165F2C). The places are drawn anew before a step, near to her and far, in and out of what the
code compares with, NaN among them; so are the balance file's numbers, her energy, missiles, beam and aim. Compared bit by bit: all that the places keep, the group's count and time, and what she has.

Stood in for: a wall (0x158E4C: one line, here by its formula), her parts by name (0x1E9878, 0x1EB828), her action's tag (0x1ED38C), the setting of her energy (her vtable's +0x80) and amounts (0x1C895C, 0x1A9FE0), that
the menus are told (0x15D9BC) and those who listen for Aeion (0x18A6B8), the effect (0x1A058C), and that a sound begins (0x16C948), of which both sides say what they ask for (sounds_noted.py), ends or gets louder (0x1B237C, 0x19BB6C, 0x19BC68: how loud isn't compared). Run by the test ledger (docs/testing.md), which sets MSR_PROGRAM."""
import math
import os
from pathlib import Path
import random
import struct
import subprocess
import sys

sys.path.insert(0, str(Path(__file__).resolve().parent))
import flying_drops as flying  # noqa: E402
import sounds_noted  # noqa: E402
from flying_drops import KINDS, S, bits, byte, found, guest, hers, now, room, uc, word  # noqa: E402

LIFE_SET, NO_TANK = guest.RETURN + 0x980, guest.RETURN + 0x990
ITEMS = (b"ITEM_A", b"ITEM_A_MOST", b"ITEM_B", b"ITEM_B_MOST", b"ITEM_C", b"ITEM_C_MOST")
real = lambda value: struct.unpack("<f", struct.pack("<I", value))[0]   # noqa: E731


def set_life():
    hers["life"] = uc.reg_read(S[0])
    guest.put(guest.arg(0) + 0x38, hers["life"])
    found["energy given"] += 1
    return 0


def amount():
    uc.reg_write(S[0], hers["items"][ITEMS.index(guest.said(guest.arg(1)).encode())])
    return 0


def set_amount():
    if guest.arg(1) == guest.hash_of(b"ITEM_CURRENT_SPECIAL_ENERGY"):
        return 0
    hers["items"][[guest.hash_of(each) for each in ITEMS].index(guest.arg(1))] = uc.reg_read(S[0])
    found["missiles given"] += 1
    return 0


def aeion_given():
    found["Aeion given"] += 1
    return 0


def tell():
    hers["told"] += 1
    return 0


def crosses():
    a, b = guest.words(guest.arg(1), 2), guest.words(guest.arg(2), 2)
    found["through a wall"] += (its := (real(a[0]) < 0) != (real(b[0]) < 0) and not any(map(math.isnan, map(real, (*a, *b)))))
    return int(its)


for at, its in {LIFE_SET: set_life, NO_TANK: lambda: 0, 0x1C895C: amount, 0x1A9FE0: set_amount, 0x15D9BC: tell, 0x18A6B8: aeion_given, 0x158E4C: crosses, 0x1B237C: lambda: 0, 0x19BB6C: lambda: 0, 0x19BC68: lambda: 0,
                0x1A058C: lambda: 0, 0x1ED38C: lambda: int(now["melee"]), 0x1E9878: lambda: now.get(guest.said(guest.arg(1)), 0)}.items():
    if at in guest.HOOKS:
        uc.hook_del(guest.HOOKS.pop(at))
    guest.CALLED[at] = its
    guest.HOOKS[at] = uc.hook_add(guest.UC_HOOK_CODE, guest.at_call, begin=at, end=at)
sounds_noted.listen()
for at in (0x14DADC, 0x14DBCC, 0x14DC4C):
    if at in guest.HOOKS:
        uc.hook_del(guest.HOOKS.pop(at))
        guest.CALLED.pop(at)
uc.mem_map(0, 0x1000)       # for the loudness of the sound the original reads the charge through null when she has no beam
TAKERS = {1: 0x141D24, 2: 0x141D24, 3: 0x141E08, 4: 0x141E58, 5: 0x141E30, 6: 0x141E80, 7: 0x141E80}


class Original(flying.Original):
    def __init__(self, amounts):
        super().__init__(amounts)
        guest.new_name(0x708490, b"GUN"), guest.new_name(0x7082E0, b"FIRE"), guest.new_name(0x757F8C, b"Melee Camera Allowed"), guest.new_name(0x757F90, b"onpick")
        for at, text in ((0x757F78, b"actors/samus/ener_bringloop.wav"), (0x757F7C, b"generic/lifeget.wav"), (0x757F84, b"generic/energyget.wav"), (0x757F88, b"generic/obtencion.wav"), (0x708170, b"DEFAULT")):
            guest.new_name(at, text)
        guest.put(0x757F94, *[0] * 8)                                # what is heard of those that were taken
        guest.put(0x76F218, room(0x71F4))
        for i, each in enumerate(ITEMS):
            guest.new_name(0x798BD4 + 0x50 + 4 * i, each)
        self.life, table, self.items, self.aims, self.aim, self.gun, self.fires, self.plays, self.aeion = room(0xF8), room(0x100), room(0x64), room(0x200), room(0x10), room(0x178), room(0x44), room(0x40), room(0x3C)
        guest.put(table + 0x80, LIFE_SET)
        guest.put(self.life, table)
        guest.put(self.aims + 0x38, self.aim)
        guest.put(self.player + 0x15C, self.plays)
        guest.put(self.player + 0x11C, bits(1))
        for kind, taker in TAKERS.items():
            guest.put(self.kinds[kind] + 0xC, taker)
        guest.new_name(0x708D8C, b"SPECIALENERGY"), guest.new_name(0x7086C8, b"ITEM_CURRENT_SPECIAL_ENERGY")
        self.handle, tank = room(0x10), room(0x20)
        guest.put(self.handle, 0, 1, self.player)
        guest.put(tank + 0x18, NO_TANK)
        guest.put(guest.GAME + 0x170, tank)

    def tunables(self, *given):
        guest.put(0x798BD4 + 0x38, *given[:6])
        guest.put(0x798BD4 + 0x8C, given[6])
        guest.put(0x78F068 + 0x50, given[7])
        guest.put(self.holds + 0x1BC0, *given[8:10])
        uc.mem_write(self.holds, bytes([given[10]]))
        uc.mem_write(self.holds + 0x1BBC, bytes([given[11]]))

    def of_group(self, waits, pause, since):
        uc.mem_write(self.group + 0xB8, bytes([waits]))
        guest.put(self.group + 0x98, since, pause)

    def samus(self, how, at, charge, life, items, aeion):
        for i in range(3):
            guest.put(self.player + 0x70 + 16 * i, at[i])
        now.update(player=self.player if how & 1 else 0, melee=how & 128, GUN=self.gun if how & 32 else 0, FIRE=self.fires if how & 64 else 0, SPECIALENERGY=self.aeion if how & 512 else 0)
        uc.mem_write(self.life + 0x51, bytes([2 if how & 2 else 1]))
        guest.put(self.life + 0x34, life[1], life[0])
        guest.put(self.player + 0x12C, self.life)
        guest.put(self.player + 0x18C, self.items if how & 4 else 0)
        guest.put(self.player + 0x1A8, self.aims if how & 8 else 0)
        guest.put(self.aim + 8, 3 if how & 16 else 1)
        guest.put(self.gun + 0xC0, *charge[:2])
        guest.put(self.gun + 0xCC, charge[2])
        uc.mem_write(self.gun + 0xD0, bytes([how >> 8 & 1]))
        guest.put(guest.GAME + 0xFC, self.handle if how & 1 else 0)
        guest.put(self.aeion + 0x30, aeion[1], aeion[0])
        hers.update(life=life[0], items=list(items), aeion=lambda: word(self.aeion + 0x34))

    def poke(self, which, out, toward, to_go, seconds, age, speed, way, in_rock, at, aims, attracted, fades, opacity, size, at_once):
        its = self.holds + 4 + 0xB0 * which
        for offset, value in ((0x50, out), (0x7C, in_rock), (0x9C, attracted), (0x9D, fades), (0xA8, at_once)):
            uc.mem_write(its + offset, bytes([value]))
        guest.put(its + 0x54, *toward, to_go, seconds, age, speed, *way)
        guest.put(its + 0x84, *at, *aims)
        guest.put(its + 0xA0, opacity, size)

    def drop(self, which):
        at = self.holds + 4 + 0xB0 * which
        return byte(at + 0x7D), byte(at + 0x50), word(at + 0x68), word(at + 0x6C), word(at + 0x60), word(at + 0xA0), byte(at + 0x7E)


def main():
    rng = random.Random("drops taken")
    ours = subprocess.Popen([os.environ["MSR_PROGRAM"]], stdin=subprocess.PIPE, stdout=subprocess.PIPE, text=True)
    a = rng.choice

    def flat(given):
        return [x for each in given for x in (flat(each) if isinstance(each, (list, tuple)) else [each])]

    def send(what, *given):
        print(what, *(f"{each & 0xFFFFFFFF:x}" for each in flat(given)), file=ours.stdin, flush=True)
        said = []
        while (its := ours.stdout.readline()) not in (".\n", ""):
            said.append(its.rstrip("\n"))
        return said

    def number(low, high):
        return bits(rng.uniform(low, high)) if rng.random() < 0.997 else bits(math.nan)

    def three(most):
        return [number(-most, most) for _ in range(3)]

    for turn in range(400):
        theirs = Original(amounts := [bits(float(rng.randrange(0, 60))) for _ in range(7)])
        send("new", amounts)
        around = (256, three(100), three(1), 0, [0] * 16, [0] * 64, [0] * 3)
        theirs.around(*around)
        send("around", around)
        numbers = [bits(each) for each in (a((1.0, 3.0, 8.0)), a((100.0, 700.0)), a((0.0, 10.0, 20.0)), a((0.0, 5.0)), a((0.1, 0.25)), a((1690000.0, 90000.0)), a((0.2, 0.5)), a((1.0, 4.0)), a((800.0, 300.0, 1500.0)),
                                           a((160.0, 1000.0, 5000.0)))] + [int(rng.random() < 0.9), int(rng.random() < 0.8)]
        theirs.tunables(*numbers)
        send("tunables", numbers)
        count = rng.randrange(1, 9)
        for each in range(count):
            given = (a(list(TAKERS)), 0, three(1), bits(50), [0] * 3, [0] * 3, bits(0.5), 0, 0, 0, three(300), [0] * 3)
            theirs.fly("placed", *given)
            mine = send("placed", given)
        for step in range(14):
            group = (int(rng.random() < 0.7), a((0, bits(2), bits(2), bits(math.nan))), bits(rng.uniform(1, 5)))
            theirs.of_group(*group)
            send("group", group)
            how = sum(1 << i for i, p in enumerate((0.98, 0.03, 0.95, 0.8, 0.1, 0.9, 0.8, 0.1, 0.7, 0.9)) if rng.random() < p)
            her = [rng.uniform(-400, 400), rng.uniform(-400, 400), 0.0]
            most = float(rng.randrange(20, 100))
            samus = (how, [bits(each) for each in her], (bits(a((0.5, 0.5, 0.5, 1.2))), bits(1.2), number(0, 1.4)), (number(0, most * 1.1), bits(most)), [number(0, 40) for _ in ITEMS],
                     (number(0, 1100), bits(1000)))
            theirs.samus(*samus)
            send("samus", samus)
            beyond = {}
            for which in range(count):
                far, angle = a((20, 45, 60, 150, 190, 300, 420, 700, 1250, 1900, 4500)) * rng.uniform(0.8, 1.1), rng.uniform(-math.pi, math.pi)
                at = [bits(her[0] + far * math.cos(angle)), bits(her[1] + far * math.sin(angle)), number(-3, 3)]
                given = (which, rng.randrange(2), three(1), number(0, 90), number(0.1, 1), a((number(0, 1), number(0, 1), number(4, 11), number(9, 21))), a((0, number(0, 900), number(900, 2000))), three(1), rng.randrange(2), at,
                         a(([0] * 3, three(0.002), three(100))), int(rng.random() < 0.1), int(rng.random() < 0.15), number(0, 1), number(0.3, 1.05), rng.randrange(2))
                beyond[which] = not given[11] and not (given[15] and numbers[11]) and far > 180 + (real(numbers[8]) if numbers[11] else 400)
                theirs.poke(*given)
                send("poke", given)
            if rng.random() < 0.5:                                   # what was taken isn't heard any more
                guest.put(0x757F94, *[0] * 8)
                send("quiet")
            before, waited = [theirs.drop(i) for i in range(count)], word(theirs.group + 0xBC)
            if rng.random() < 0.03:
                what, delta = "all", [int(rng.random() < 0.7)]
                guest.call(0x3C80B0, theirs.holds, *delta)
            else:
                what, delta = "step", [bits(a((1 / 60, 1 / 30, 0.1))), int(rng.random() < 0.7), bits(a((1.0, 0.2, 0.5)))]
                uc.mem_write(theirs.holds + 0x3310, bytes([delta[1]]))   # they keep to slow motion
                guest.put(word(0x76F314) + 0x374, delta[2])
                found["by the time without slow motion"] += not delta[1] and delta[2] != bits(1)
                uc.reg_write(S[0], delta[0])
                guest.call(0x1255F8, theirs.holds)
            heard = sounds_noted.said()
            found.update(each.split("/")[-1].split(".")[0] for each in heard)
            mine, said = send(what, delta), [f"brings {int(word(theirs.holds + 0x1B8C) != 0)}", *heard, *theirs.lines()]
            if mine != said:
                differ = next((pair for pair in zip(said, mine) if pair[0] != pair[1]), (said[-1], mine[-1:]))
                sys.exit(f"turn {turn}, step {step}, {what} {[hex(x) for x in delta]}, her {how:x}: differs\n  theirs {differ[0]}\n  ours   {differ[1]}")
            for which, was, is_ in zip(range(count), before, (theirs.drop(i) for i in range(count))):
                found["steps"] += was[0]
                found["gone or taken"] += was[0] and not is_[0]
                if was[0] and is_[0]:
                    found["comes"] += is_[2] == 0 and is_[3] != was[3]
                    found["pulled by her beam"] += is_[2] == 0 and is_[3] != was[3] and beyond[which]
                    found["flies out on"] += is_[4] != was[4]
                    found["slows down"] += is_[4] == was[4] and is_[2] != 0 and is_[3] < was[3]
                    found["fades"] += is_[5] != was[5]
                    found["blinks"] += is_[6] != was[6]
            found["the group goes on"] += group[0] and group[1] == bits(2) and waited > 0 and word(theirs.group + 0xBC) == 0 and word(theirs.group + 0x98) == 0
    for each in ("steps", "by the time without slow motion", "gone or taken", "comes", "pulled by her beam", "flies out on", "slows down", "fades", "blinks", "the group goes on", "energy given", "missiles given", "Aeion given", "through a wall", "ener_bringloop", "lifeget", "energyget", "obtencion"):
        if found[each] < 25:
            sys.exit(f"hardly any case of {each}: {found}")
    print(", ".join(f"{count} {what}" for what, count in sorted(found.items())))


if __name__ == "__main__":
    main()
