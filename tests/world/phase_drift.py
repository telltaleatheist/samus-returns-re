#!/usr/bin/env python3
"""The Phase Drift, ours (src/game/world/phase_drift.h) against the original's: the ability (0x3CBBB0, vtable 0x6D9BD0) beside a Scan Pulse in the whole step of Samus's abilities part (0x309840), as it is given to her, chosen,
turned on and off, runs out of Aeion and is taken from her for a time (0x3CB958, 0x3CB8A4, 0x3CBC24, 0x3CBC78, 0x3CBDFC, 0x3CBCA0), with what it costs her (0x3CC3A0, 0x5BFBC4), alone and in a fight with each boss that has a price of its
own; and her part that slows time (0x40352C, vtable 0x6DC7F8): as it begins, goes on and ends (0x403E14, 0x403474, 0x403DB4), and as the game goes into another mode (0x403D14). After each request her abilities part, both abilities, her Aeion, the
part that slows time, the speed of time (0x70EBF8), the pitch of all sounds, the sounds that are asked for and the scripts are compared.

Stood in for: what tests/world/abilities.py does, the sounds, of which only what is asked for is kept, the model that no one sees (0x4035CC), and what chooses the effect on the finished picture (0x12B8B4), of which only the choice is kept. Not run: an actor without the part that slows time. What slows down with
it `phase_drift_in_play` has. Run by the test ledger (docs/testing.md), which sets MSR_PROGRAM."""
import collections
import os
from pathlib import Path
import random
import subprocess
import sys

sys.path.insert(0, str(Path(__file__).resolve().parent))
import abilities as ab  # noqa: E402
from life import bits, byte, guest, room, uc, word  # noqa: E402
import sounds_noted  # noqa: E402

DRIFT, ITEM = b"PhaseDisplacement", b"ITEM_SPECIAL_ENERGY_PHASE_DISPLACEMENT"
ab.WAVE, ab.ITEMS = DRIFT, {ab.PULSE: ab.ITEMS[ab.PULSE], DRIFT: ITEM}
TIME, SOUNDS, NUMBERS, LISTS = 0x70EBF8, 0x76F340, 0x77B080, 0x76F228
NAMES = {0x708A84: b"PHASEDISPLACEMENT", 0x70E7F0: b"actors/samus/ener_timeloop.wav", 0x708170: b"DEFAULT", 0x707DAC: b"alpha", 0x707DB0: b"alphaevolved", 0x7083AC: b"gamma", 0x7083B0: b"gammaevolved", 0x708FC4: b"zeta",
         0x708FC8: b"zetaevolved", 0x7089BC: b"omega", 0x7089C0: b"omegaevolved", 0x708B40: b"queen", 0x7089C8: b"ridley", 0x7089C4: b"manicminerbot", 0x70E1B0: b"OnBeginAbilitiesDisabled", 0x70E1B8: b"OnEndAbilitiesDisabled"}
BOSSES = [each.decode() for at, each in NAMES.items() if 0x707DAC <= at <= 0x708FC8 and at not in (0x708170, 0x708A84)] + ["arachnus"]
PRICES = {0x38: 100, 0x40: 90, 0x48: 80, 0x50: 70, 0x58: 60, 0x60: 50.5, 0x68: 200, 0x70: 101}      # as good as any
noted, found = sounds_noted.asked, collections.Counter()


def note(line):
    noted.append(line)
    return 0


def script():
    name = guest.text_at(guest.arg(1)).decode()
    return note(f"script {name}") if name.startswith("OnAbilityPD") else 0


def part_of():
    return {"ABILITY": ab.now["part"], "SPECIALENERGY": ab.now["aeion"], "PHASEDISPLACEMENT": ab.now["slows"]}.get(guest.said(guest.arg(1)), 0)


def look():
    ab.now["look"] = guest.arg(1)
    return 0


def number(i):
    return f" {uc.reg_read(ab.base.S0 + i):x}"


STANDS = {0x20F0F0: script, 0x306BC0: lambda: 0, 0x1E9878: part_of, 0x1EB828: lambda: int(guest.arg(0) != ab.now["no_boss"]), 0x4035CC: lambda: 0, 0x12B8B4: look,
          0x16C948: sounds_noted.STANDS[0x16C948], 0x19BB6C: lambda: note("loudness" + number(0)), 0x19BB40: lambda: note("fades" + number(0) + number(1))}
for at, its in STANDS.items():
    if at in guest.HOOKS:
        uc.hook_del(guest.HOOKS.pop(at))
    guest.CALLED[at] = its
    guest.HOOKS[at] = uc.hook_add(guest.UC_HOOK_CODE, guest.at_call, begin=at, end=at)


class Original(ab.Original):
    def __init__(self):
        ab.now.update(slows=0, no_boss=0, look=1)
        super().__init__()
        for at, text in NAMES.items():
            guest.new_name(at, text)
        for at, price in PRICES.items():
            guest.put(NUMBERS + at, bits(price))
        guest.put(TIME, bits(1))
        self.sounds, self.areas, self.lists, self.boss = room(0x1D50), word(0x76F240), room(0x98), room(0x1C8)
        guest.put(self.sounds + 0x1D3C, bits(1))
        guest.put(SOUNDS, self.sounds)
        guest.put(LISTS, self.lists)
        guest.put(self.boss + 0x16C, room(0xA84))
        guest.put(self.boss + 0x5C, room(0x40))
        guest.put(self.entity + 0x140, room(0x40))          # her script
        self.held = room(12)
        guest.put(self.held, 0, 1, self.boss)
        # The drift in the plain one's place.
        guest.call(0x40352C)
        self.slows = uc.reg_read(guest.R[0])
        guest.put(self.slows + 8, self.entity)
        ab.now["slows"] = self.slows
        kind = word(self.abilities[1] + 0x48)
        guest.call(0x3CBBB0)
        self.drift = self.abilities[1] = uc.reg_read(guest.R[0])
        guest.put(word(self.part + 0x30) + 4, self.drift)
        guest.call(0x5948CC, self.drift, self.part, kind)
        noted.clear()

    def do(self, what, *given):
        noted.clear()
        lines = []
        if what == "boss":
            name, is_there, is_boss, fights = given
            guest.put(self.lists + 0x90, self.held if is_there else 0)
            guest.put(word(self.boss + 0x5C) + 0x38, guest.name(name.encode()))
            ab.now["no_boss"] = 0 if is_boss else word(self.boss + 0x16C)
            uc.mem_write(word(self.boss + 0x16C) + 0xA5C, bytes([fights]))
        elif what == "factor":
            guest.put(self.slows + 0x30, *given)
        elif what == "crossing":
            guest.put(self.areas + 8, *given)
        elif what == "silent":                              # its sound has come to its end
            if held := word(self.drift + 0x140):
                guest.put(held, 0, 0)
        elif what == "mode":
            text, names = room(32), room(16)
            uc.mem_write(text, given[0].encode() + b"\0")
            guest.put(names, text, len(given[0]))
            guest.call(0x403D14, self.slows, names, names)
        elif what == "renew":
            guest.call(0x3CBDFC, self.drift)
        else:
            lines = super().do(what, *given)
            lines = [each for each in lines if not each.startswith("seen ")]     # what a blow shows: tests/world/abilities.py
        w = lambda at: f"{word(at):x}"                      # noqa: E731
        return lines + [f"drift {byte(self.drift + 0x148)} {w(self.drift + 0x14C)}", "slows " + " ".join(w(self.slows + at) for at in range(0x30, 0x60, 4)), f"time {w(TIME)} pitch {w(self.sounds + 0x1D3C)} look {ab.now['look']}", *noted]


def requests(rng):
    a = rng.choice
    some = lambda chance: int(rng.random() < chance)        # noqa: E731
    yield ("factor", bits(a((0.2, 0.2, 0.4, 0.75, 1))), bits(a((0.7, 0.7, 0.5))))
    if some(0.5):
        yield ("boss", a(BOSSES), some(0.9), some(0.85), some(0.85))
    for i in (0, 1):
        if some(0.95 if i else 0.4):
            yield ("unlock", i, 1)
    yield ("any",)
    delta = bits(a((1 / 60, 1 / 30, 1 / 30, 0.1)))
    down = 0
    for _ in range(rng.randrange(60, 160)):
        way = rng.random()
        if way < 0.9:
            messages = []
            if down:
                down -= 1
                messages += [0x100, 2 if down else 3, 0]
            elif some(0.09):
                down = a((1, 2, 3, 4))
                messages += [0x100, 1, 0]
            if some(0.02):
                messages += [*a(((0x400, 1, bits(1)), (0x200, 1, bits(1)), (0x200, 1, bits(-1)), (0x400, 1, bits(-1))))]
            yield ("step", some(0.01), some(0.01), some(0.01), 1 - some(0.01), delta, len(messages) // 3, *messages)
        elif way < 0.92:
            yield ("aeion", bits(a((1000, 1000, 1000, 40, 5, 0))))
        elif way < 0.94:
            yield ("boss", a(BOSSES), some(0.9), some(0.9), some(0.9))
        elif way < 0.955:
            yield ("crossing", a((0, 0, 1, 2)))
        elif way < 0.965:
            yield ("silent",)
        elif way < 0.975:
            yield ("mode", a(("INGAME", "INGAME", "INGAMEMENU", "MAPMENU")))
        elif way < 0.98:
            yield ("disable", bits(a((0, 0.1, 0.5))))
        elif way < 0.985:
            yield ("renew",)
        else:
            yield a((("any",), ("off", 0), ("off", 1), ("level",), ("turned",), ("begins",), ("over",), ("unlock", 1, 0), ("unlock", 1, 1)))


def main():
    rng = random.Random("phase drift")
    ours = subprocess.Popen([os.environ["MSR_PROGRAM"]], stdin=subprocess.PIPE, stdout=subprocess.PIPE, text=True)

    def send(*line):
        print(*(each if isinstance(each, str) else f"{each:x}" for each in line), file=ours.stdin, flush=True)
        said = []
        while (its := ours.stdout.readline()) not in (".\n", ""):
            said.append(its.rstrip("\n"))
        return said

    count = 0
    for _ in range(150):
        theirs, aeion, slow = Original(), None, False
        send("new")
        for line in requests(rng):
            wanted, got = theirs.do(*line), send(*line)
            count += 1
            if wanted != got:
                raise SystemExit(f"request {count}: {line}\n  original {wanted}\n  ours     {got}")
            for each in noted:
                found[" ".join(each.split()[:2]) if each.startswith("script") else each.split()[0] + (" back" if "bf800000" in each else "")] += 1
            left = word(theirs.aeion + 0x34)
            found["paid while slow"] += line[0] == "step" and slow and left < (aeion or 0)
            found["a boss's price"] += word(theirs.drift + 0x14C) != bits(100) and slow
            found["black"] += slow and word(theirs.areas + 8) == 2 and left == aeion and line[0] == "step"
            found["another mode"] += slow and line[0] == "mode" and word(theirs.sounds + 0x1D3C) == bits(1)
            aeion, slow = left, word(TIME) != bits(1)
    for each in ("script OnAbilityPDBegin", "script OnAbilityPDEnd", "sound", "fades", "fades back", "loudness", "paid while slow", "a boss's price", "black", "another mode"):
        if found[each] < 5:
            raise SystemExit(f"hardly any case of {each}: {found}")
    print(f"{count} requests alike: " + ", ".join(f"{case} {times}" for case, times in sorted(found.items())))


if __name__ == "__main__":
    main()
