#!/usr/bin/env python3
"""The life parts of what covers a door, ours (src/game/world/door_shield_life.h) against the original's: a shield (0x3C7238: 0x3C5E04, 0x3C71D0, 0x3C6588, 0x3C6DA4, 0x3C6E08,
0x3C6354, 0x3C6098, 0x3C5FA0) and the eyes that ask for the Spazer Beam (table 0x6DD09C: 0x413EDC, 0x413FD4). Each request comes to a part whose fields were drawn, with no numbers
among them.

Stood in for: the start of an action (0x1E1FF8), the model's colors (0x5E0E30, 0x5860A4, 0x5863D0) and parts (0x553F20), a part turned on or off (0x17F5A0), an entity that goes
(0x1D71EC), the blackboard's section (0x1C5428; what is written there is the original's, 0x3C68CC), where it was made (0x2C1144), the action's tags (0x1ED38C), who plays (0x1A5654), the colliders
going out (0x35EF70). What is heard is compared as both ask for it (sounds_noted.py). Not compared here, though ours has it: the map (0x1AE614), and what its effects part
makes of a hit (0x588DAC, 0x212C44, 0x209B04) and of being told to dissolve (0x266F50), but for the seconds. What every life part does besides is tests/world/life.py's. Run by the test ledger (docs/testing.md), which sets MSR_PROGRAM."""
import collections
import os
from pathlib import Path
import random
import struct
import subprocess
import sys

sys.path.insert(0, str(Path(__file__).resolve().parent))
import life as base  # noqa: E402
from branches import Branches  # noqa: E402
import sounds_noted  # noqa: E402
from life import NAN, bits, byte, guest, out, room, uc, word  # noqa: E402

S0 = guest.arm.UC_ARM_REG_S0
NAMES = {0x708164: b"death", 0x74C06C: b"impacta", 0x74C070: b"impactb", 0x7081C8: b"doorshieldmissile", 0x7081D0: b"doorshieldsupermissile", 0x7081CC: b"doorshieldpowerbomb",
         0x7081D4: b"doorwave", 0x708D08: b"shield", 0x7081BC: b"doorcreature", 0x707F14: b"body", 0x708230: b"", 0x708170: b"DEFAULT", **dict.fromkeys((0x74C074, 0x74C078, 0x74C07C), b"props/doorchargecharge/missiledoor_hum.wav"), 0x74C250: b"C01_EyeLid_Ch", 0x74C254: b"C02_EyeLid_Ch",
         0x74C258: b"C03_EyeLid_Ch", 0x74C244: b"eye1", 0x74C248: b"eye2", 0x74C24C: b"eye3"}
LIDS = ("C01_EyeLid_Ch", "C02_EyeLid_Ch", "C03_EyeLid_Ch")
ROWS = (b"eye1", b"eye2", b"eye3", b"shield", b"body")
now, found = {}, collections.Counter()


def starts():
    name = guest.said(guest.arg(1))
    return base.say(f"starts {name} {guest.arg(2):x}", now["playable"] >> ("death", "impacta", "impactb").index(name) & 1)


def color_of():
    guest.put(guest.arg(3), *now["colors"][guest.arg(1)])
    return 1


def takes_color():
    now["colors"][guest.arg(1)] = list(guest.words(guest.arg(3), 4))
    now["changes"] = [each for each in now["changes"] if each[0] != guest.arg(1)]
    return 0


def changes_color():
    change = [guest.arg(1), guest.arg(2), *guest.words(guest.arg(3), 4), uc.reg_read(S0)]
    same = [i for i, each in enumerate(now["changes"]) if each[:2] == change[:2]]
    if same:
        now["changes"][same[0]] = change
    else:
        now["changes"].append(change)
    return 1


def shows():
    now["lids"][LIDS.index(guest.said(guest.arg(1)))] = guest.arg(2)
    return 0


def turned():
    assert guest.arg(0) == now["colliders"]
    uc.mem_write(guest.arg(0) + 0x18, bytes([guest.arg(1)]))
    return 0


def dissolves():
    """Once, while it has a model and isn't on its way out; it is lit up no more then."""
    its = now["cover"]
    if not byte(its + 0xE5) and not byte(now["entity"] + 0x40) and now["model"]:
        uc.mem_write(its + 0xE5, b"\1")
        guest.put(its + 0xF8, uc.reg_read(S0))
        guest.put(now["effects"] + 0x78, 0)
        found["dissolves"] += 1
    return 0


STANDS = {each: lambda: 0 for each in (0x2C1144, 0x1AE614, 0x20A154)} | {
    0x1E1FF8: starts, 0x5E0E30: color_of, 0x5860A4: takes_color, 0x5863D0: changes_color, 0x553F20: shows, 0x17F5A0: turned, 0x1C5428: lambda: now["section"],
    0x588DAC: lambda: 0, 0x212C44: lambda: 0, 0x209B04: lambda: 0, 0x266F50: dissolves, 0x1A5654: lambda: 0}
for at, its in STANDS.items():
    if at in guest.HOOKS:
        uc.hook_del(guest.HOOKS.pop(at))
    guest.CALLED[at] = its
    guest.HOOKS[at] = uc.hook_add(guest.UC_HOOK_CODE, guest.at_call, begin=at, end=at)
sounds_noted.listen()


def section_with(was):
    """With whether it was broken, unless nothing is kept (2); and it can be written to."""
    at, rows = room(0x5C), room(0xC)
    guest.put(at + 4, rows, int(was < 2), 1, 10, 0x0F01, guest.ALLOCATOR)
    guest.put(at + 0x18, 0, 0, 0, 10, 0x0F01, guest.ALLOCATOR)
    guest.put(rows, guest.hash_of(b"entity_Shield01_dead"), 0, ord("b"))
    stream = base.Original.stream(None, bytes([was & 1]))
    guest.call(0x1D1240, stream, 0, 0)
    uc.mem_write(at + 0x34, bytes(uc.mem_read(stream, 0x24)))
    return at


class Cover:
    def __init__(self, spazer):
        guest.begin()
        for at, text in (base.NAMES | NAMES).items():
            guest.new_name(at, text)
        uc.mem_write(guest.GAME, bytes(0x1C00))
        base.tags.clear(), base.amounts.clear()
        self.spazer = spazer
        self.part, self.entity, self.its, self.settings, self.model, self.held = room(0x118), room(0x1C8), room(0x120), room(0x68), room(0x2E4), room(0x1B4)
        colliders, rows, item, drawn = room(0x94), room(0x1C * len(ROWS)), room(0x100), room(0x53C)
        guest.call(0x3C7238, self.part)
        if spazer:
            guest.put(self.part, 0x6DD09C)
        guest.put(self.part + 8, self.entity)
        guest.put(self.part + 0x28, self.settings)
        guest.put(self.part + 0xC0, self.settings)
        guest.put(self.part + 0x108, self.settings)
        guest.new_name(self.entity + 0x3C, b"Shield01")
        guest.put(self.entity + 0x5C, self.its)
        guest.put(self.entity + 0xF4, bits(-1))
        guest.put(self.entity + 0x12C, self.part)
        guest.put(self.entity + 0x15C, room(0x34))
        self.effects, shared = room(0x108), room(0x44)
        guest.put(self.effects + 8, self.entity)
        guest.put(self.effects + 0x8C, room(0x114))
        guest.put(shared + 0x40, room(0x114))
        guest.put(0x76F218, shared)
        guest.put(self.entity + 0x194, self.effects)
        uc.mem_write(self.entity + 0x1C4, b"\1")
        guest.new_name(self.its + 0x38, b"")
        guest.put(self.held + 0xF0, item)
        guest.put(item + 0x44, drawn)
        guest.put(drawn + 0x20, 2)
        self.touched = [room(0x90) for _ in range(6)] + [0]
        for i, kind in enumerate(ROWS):
            guest.new_name(rows + 0x1C * i, b"some")
            guest.new_name(rows + 0x1C * i + 4, kind)
            guest.put(rows + 0x1C * i + 0x18, self.touched[i])
        guest.put(colliders + 0x30, rows, len(ROWS))
        uc.mem_write(colliders + 0x18, b"\1")
        now.update(entity=self.entity, effects=self.effects, cover=word(self.effects + 0x8C), model=False, playable=0, colors=[[0] * 4, [0] * 4], changes=[], lids=[0, 0, 0], colliders=colliders, sections=[section_with(was) for was in range(3)])
        now["section"] = now["sections"][2]

    def slot(self, offset, *arguments):
        guest.call(word(word(self.part) + offset), self.part, *arguments)
        return uc.reg_read(guest.R[0])

    def do(self, what, *given):
        part, entity = self.part, self.entity
        if what == "is":
            name, tint, effect, by_material, after, sounds, *colors = given
            for i in range(2):                                   # as it is hurt, and as it breaks
                file = (b"hurt.wav", b"end.wav")[i] * (sounds >> i & 1)
                uc.mem_write(text := room(16), file)
                guest.put(part + (0xC8, 0xDC)[i], text if file else 0, len(file), 0, 0, guest.hash_of(file))
            guest.new_name(self.its + 0x38, name.encode())
            uc.mem_write(part + 0xF4, bytes([tint]))
            guest.put(part + 0xF0, effect)
            uc.mem_write(self.settings + 0x60, bytes([by_material]))
            guest.put(self.settings + 0x64, after)
            now["colors"] = [list(colors[:4]), list(colors[4:])]
        elif what == "around":
            how, playable, most, life, goes_in, left, *shut = given
            guest.put(entity + 0x160, self.model if how & 1 else 0)
            guest.put(entity + 0x1A0, now["colliders"] if how & 2 else 0)
            guest.put(self.model + 0x30, self.held if how & 4 else 0)
            now["playable"], now["model"] = playable, how & 5 == 5
            guest.put(self.effects + 0x78, 0)
            uc.mem_write(now["cover"] + 0xE5, b"\0")
            guest.put(now["cover"] + 0xF8, 0)
            guest.put(part + 0x34, most, life)
            guest.put(part + 0x104, goes_in)
            guest.put(entity + 0xF4, left)
            if self.spazer:
                guest.put(part + 0x10C, *shut)
        elif what == "pre_begin":
            self.slot(0x2C)
        elif what in ("begin", "reset"):
            now["section"] = now["sections"][given[0]]
            self.slot(*((0x30,) if what == "begin" else (0x4C, guest.GAME + 0x4A8)))
        elif what == "step":
            base.real(given[0])
            self.slot(0x54)
        elif what == "lets":
            touch, handle = room(0x40), room(0xC)
            guest.put(handle + 8, self.touched[given[1]])
            guest.put(touch, handle)
            out.append(f"answers {self.slot(0x90, 0, given[0], touch)}")
        elif what == "hit":
            how, open_to, kinds, damage, which, was, locked = given
            now["section"] = section_with(was)
            uc.mem_write(guest.GAME + 0x4A8 + 0x7C, bytes([locked]))
            for at, bit in ((entity + 0x1C4, 0), (part + 0x18, 1), (entity + 0x120, 2), (part + 0x48, 3)):
                uc.mem_write(at, bytes([how >> bit & 1]))
            guest.put(part + 0xB4, open_to, how >> 5 & 1, base.ASKED if how & 16 else 0)
            hit = room(0x80)
            guest.put(hit + 4, damage)
            guest.put(hit + 0x20, self.touched[which])
            guest.put(hit + 0x64, kinds)
            answer = self.slot(0x8C, hit)
            out.append(f"answers {answer} {word(hit + 4):x}")
            uc.mem_write(guest.GAME + 0x4A8 + 0x7C, b"\0")
            its = now["section"]
            for row in guest.rows(its + 4, 12):
                assert guest.words(row, 1)[0] == guest.hash_of(b"entity_Shield01_dead") and byte(row + 8) == ord("b") and word(its + 8) == 1
                out.append(f"keeps entity_Shield01_dead {byte(word(its + 0x34 + 0x14) + word(row + 4))}")
            after = byte(word(its + 0x34 + 0x14) + word(word(its + 4) + 4)) if word(its + 8) else 2
            assert byte(its + 0x58) == int(after != was)          # it is to be saved if it changed
        w = lambda offset: f"{word(part + offset):x}"            # noqa: E731
        shut = "".join(" " + w(0x10C + 4 * i) for i in range(3)) if self.spazer else ""
        colors = "".join(f" {each:x}" for color in now["colors"] for each in color)
        changes = "".join(" change " + " ".join(f"{each:x}" for each in change) for change in now["changes"])
        out.append(f"part {w(0x34)} {w(0x38)} {byte(part + 0x51)} {w(0xF0)} {w(0x104)} {byte(part + 0xF4)} '{guest.said(part + 0xF8)}' {word(entity + 0xF4):x} {byte(entity + 0x40)} "
                   f"{byte(now['colliders'] + 0x18)}{shut} lit up {word(self.effects + 0x78):x} dissolves {byte(now['cover'] + 0xE5)} {word(now['cover'] + 0xF8):x} colors{colors}{changes} lids {' '.join(map(str, now['lids']))}")
        # What is said of its end and its colliders is tests/world/life.py's. Ours knows only at the end what is kept.
        done = [line for line in out if line.split(" ")[0] not in ("died", "alive", "lost", "into", "out")]
        out.clear()
        done = sorted(done, key=lambda line: ("keeps", "part ").index(line[:5]) + 1 if line[:5] in ("keeps", "part ") else 0)
        done[-1:-1] = sounds_noted.said()
        return done


ACTORS = ("doorshieldmissile", "doorshieldsupermissile", "doorshieldpowerbomb", "doorwave", "doorwave", "doorcreature", "doorcreature", "doorspazerbeam")
KINDS = (0x1, 0x2, 0x4, 0x8, 0x10, 0x20, 0x20, 0x40, 0x80, 0x2000, 0x4000, 0x4000, 0x4000, 0x8000)


def requests(rng, spazer, fresh):
    a, f = rng.choice, lambda *values: bits(rng.choice(values))
    if fresh:
        yield "is", a(ACTORS), rng.randrange(4), a((bits(0.15), bits(0.15), 0, bits(-1), NAN)), a((0, 1)), a((0, 0, bits(0.5), bits(-1), NAN)), a((3, 3, 3, 1, 2, 0)), *(f(0, 0.25, 0.5, 1) for _ in range(8))
        yield ("pre_begin",)
    yield ("around", a((7, 7, 7, 7, 7, 7, 3, 6, 5)), rng.randrange(8), a((bits(100), bits(1), bits(1), 0, NAN)), a((bits(100), bits(1), bits(30), 0, bits(-1), NAN)),
           a((0, 0, 0, bits(0.1), bits(0.5), NAN)), a((bits(-1), bits(-1), 0, bits(0.5), NAN)), *(a((0, 0, bits(0.15), bits(0.1), bits(0.1), NAN)) for _ in range(3) if spazer))
    if fresh:
        yield "begin", a((0, 1, 2, 2))
    for _ in range(6):
        what = a(("hit", "hit", "hit", "hit", "step", "step", "step", "lets", "lets", "reset", "pre_begin"))
        if what == "hit":
            yield (what, a((3, 3, 3, 3, 3, 3, 19, 51, rng.randrange(64))), a((0xFFFFFFFF, 0xFFFFFFFF, 2, 0x4020, 0)), sum({a(KINDS) for _ in range(a((1, 1, 2)))}),
                   a((bits(1), bits(30), bits(100), 0, NAN)), rng.randrange(7), a((0, 1, 2, 2, 2)), int(rng.random() < 0.1))
        elif what == "step":
            yield what, a((bits(1 / 30), bits(0.1), bits(0.2), bits(1)))
        elif what == "lets":
            yield what, a((0x2000, 0x4000, 0x8000, 0x8000, 0xE000, 1, 2)), a((3, 3, 4, 4, 0, 5, 6))
        elif what == "reset":
            yield what, a((0, 1, 2, 2))
        else:
            yield (what,)


LIST = "how the blackboard's lists grow: tests/engine/test_blackboard.py"
NEVER = {(0x3C68EC, 0x3C68F4): "its entity has a scenario", 0x3C690C: "the level has a section", (0x3C6958, 0x3C6984): "it is the only value there", (0x3C69DC, 0x3C69EC): "the same", (0x3C6A24, 0x3C6D08): LIST}


def main():
    rng = random.Random("shields")
    ours = subprocess.Popen([os.environ["MSR_PROGRAM"]], stdin=subprocess.PIPE, stdout=subprocess.PIPE, text=True)

    def send(*line):
        print(*(each if isinstance(each, str) else f"{each:x}" for each in line), file=ours.stdin, flush=True)
        said = []
        while (its := ours.stdout.readline()) not in (".\n", ""):
            said.append(its.rstrip("\n"))
        return said

    count, ways = 0, Branches(uc, (0x3C68CC, 0x3C68CC + 1112))
    for turn in range(1400):
        kind = ("shield", "spazer")[turn % 2]
        theirs = Cover(kind == "spazer")
        wanted, got, asked = theirs.do("nothing"), send("new", kind), []
        for line in (each for again in range(3) for each in requests(rng, kind == "spazer", again == 0)):
            if wanted != got:
                break
            asked.append(line)
            before = now["lids"][:]
            wanted, got = theirs.do(*line), send(*line)
            count += 1
            found.update(f"{kind} {' '.join(each.split(' ')[:2])}" for each in wanted if each[:5] != "part ")
            found.update([f"{kind} {line[0]}"] + ["a lid opens"] * (before > now["lids"]) + ["changes"] * bool(now["changes"]) + ["shows a hit"] * bool(word(theirs.effects + 0x78)))
        if wanted != got:
            raise SystemExit(f"{kind}, request {count}: {asked}\n  original {wanted}\n  ours     {got}")
    for each in ("shield answers 0", "shield answers 1", "shield answers 2", "spazer answers 0", "spazer answers 1", "spazer answers 2", "shield starts death", "spazer starts death",
                 "shield starts impacta", "shield starts impactb", "shield keeps entity_Shield01_dead", "spazer keeps entity_Shield01_dead", "a lid opens", "changes", "dissolves", "shows a hit", "shield sound props/doorchargecharge/missiledoor_hum.wav", "shield stops 3f000000", "shield sound of", "spazer sound of"):
        if found[each] < 20:
            raise SystemExit(f"hardly any case of {each}: {found}")
    print(f"{count} requests alike, {ways.check(20, NEVER)} conditions either way in what is kept (0x3C68CC), {found['shield starts death']} shields and {found['spazer starts death']} Spazer doors break, {found['a lid opens']} times an eye opens again")


if __name__ == "__main__":
    main()
