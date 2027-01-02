#!/usr/bin/env python3
"""The guns of Samus's gun part, ours (src/game/world/gun_component.h, src/game/combat/guns.h) against the original's: made by an actor file's call (0x2A874C,
0x2A8368), chosen by name (0x2AD8C8, 0x2AD648, 0x2A9680, 0x2AA838), the strongest one that she has after a reset (0x2A7CAC, 0x2AA184, 0x2AC024, 0x5CC004,
0x27109C), and renewed (0x2A945C). The same of the secondary ones (0x2A91D4, 0x2A8EB0): readied and put away, also by the ball's part (0x2A8C14), when she begins to
play again (0x2A9E9C) or stops (0x2AA8C8), the next one (0x2AABEC); what the buttons do about it (0x2A7FE0); a charge that ends as a gun is put away (0x2ABEAC, 0x2A7CE4), and which gun can have one (0x2AA934); whether a missile can be fired (0x5AA9A8), how many are left (0x2DB8A8, 0x2DB884), one less (0x252170), what a missile is as it leaves (0x2DC420), which scripts and listeners are called of all this, and when (0x2ACD88, the end of her step), and the parts of her model that
show it (0x252CBC, 0x252064, 0x252DB0); and how the Grapple Beam's gun is chosen by itself and goes again (0x2A8A58, 0x2A89AC, 0x2A8DC8, 0x34CE40, 0x2D68B4, 0x5AA6F0). Drawn guns, all of the power beam's class and of the missiles', in drawn groups. After each call the groups, the gun in use and the part's fields
are compared.

The shot that a button asks for is samus_shoots.

Stood in for in the original: the actor out of the store (0x1C8540), whether she stands at a wall (0x2DC0A8: no); the search for a class by its name, the inventory's amounts, the ability at play (none), the scripts that are told, a beam's effects (0x2AF76C, 0x2AF958), the effect at the
muzzle (0x51A7C0, 0x51B248), how many missiles are at rest in the store (0x3300CC), of her Reserve Tank of missiles what tanks_noted.py says, and the part of her model that is shown or not (0x553F20), the color of its trail (0x2F4790, 0x57D830) is noted, whether a charge may begin (0x5CC460: with the Charge Beam; samus_shoots has the rest), its sounds and effects (0x2A94F0, 0x51A8AC), and the tags of her action (none). Run by the test ledger (docs/testing.md), which sets MSR_PROGRAM."""
import collections
import math
import os
from pathlib import Path
import random
import struct
import subprocess
import sys

sys.path.insert(0, str(Path(__file__).resolve().parent))
import sub_areas as guest  # noqa: E402
import tanks_noted  # noqa: E402
from sub_areas import uc, word, words  # noqa: E402

RECORDS = 0x78FFFC, 0x78F79C, 0x790214, 0x78FAA4, 0x7994B0      # the power beam's class and those it derives from
MISSILES = 0x78FDC4, 0x78FD38, 0x79038C, 0x78FAA4
SUPER, SUPER_FLIES, SUPER_NUMBERS, SUPER_GUNS = 0x790548, 0x793AF4, 0x790568, 0x6CFAFC      # the Super Missile's classes, its numbers, its gun's table
FLYING, NUMBERS = (0x793A68, 0x793C8C, 0x7944DC), 0x78FDE4        # the classes of its movement, and the tunable numbers
CREATE, CREATE_MISSILE, CREATE_SUPER = 0x2AF698, 0x2520E0, 0x2F8228
GRAPPLE, GRAPPLE_GUNS, CREATE_GRAPPLE = 0x78F9B8, 0x6CE498, 0x2D5E14
PARTS = "C01_Missile_Ch", "C01_MuzzleClosed_Ch", "C01_MuzzleOpened_Ch", "C01_SuperMissile_Ch"
HERS, OTHERS = 1, 2
BEAMS = "ITEM_WEAPON_PLASMA_BEAM", "ITEM_WEAPON_SPAZER_BEAM", "ITEM_WEAPON_WAVE_BEAM", "ITEM_WEAPON_CHARGE_BEAM"
amounts = {}
asked, found, at_rest, ball_part, shot, = [""], collections.Counter(), [0], [0], [0, 0]
NODE, NODES_CLASS = 0x77A1A8, guest.RETURN + 0xA00                # the class of her upper half in the animation tree, and what says that it is of it
shown = dict.fromkeys(PARTS, 1)
bits = lambda value: struct.unpack("<I", struct.pack("<f", value))[0]
KEEPS = 0x749E20                                   # "Gun Unpossess Check Cant Fire"
byte = lambda at: uc.mem_read(at, 1)[0]


loading = [0]
called = []                                       # scripts and who listens, in their order


def room(count):
    at = guest.allocate(count)
    uc.mem_write(at, bytes(count))
    return at


def amount():
    uc.reg_write(guest.arm.UC_ARM_REG_S0, bits(amounts.get((guest.arg(0), guest.said(guest.arg(1))), 0)))
    return bits(amounts.get((guest.arg(0), guest.said(guest.arg(1))), 0))


def tells():
    """What her script is told of a change of guns: whether it comes by itself, for a beam."""
    name = guest.text_at(guest.arg(1))
    if name == b"OnBeamWeaponChanged":
        called.append("a beam by itself" if guest.arg(3) & 0xFF else "a beam")
    elif name == b"OnMissileWeaponChanged":
        called.append("a missile")
    elif name in (b"OnMissileOpen", b"OnMissileClose", b"OnBombWeaponChanged"):
        called.append(name.decode())
    return 0


heard = [0]                                       # how often she did: every seventh time the HUD's panels are locked


def change():
    amounts[guest.arg(0), next(name.decode() for name in guest.ids if guest.hash_of(name) == guest.arg(1))] = struct.unpack("<f", struct.pack("<I", uc.reg_read(guest.arm.UC_ARM_REG_S0)))[0]
    return 0


keeps, ends = [0], [0]                            # whether her action lets a charge end as its gun is put away, and whether what is fired ends at a wall before the gun
said_shot = [0]                                          # an event's "Shot"
for each in (0x1D1240, 0x1D1318):                       # texts out of a stream: here the original's own
    uc.hook_del(guest.HOOKS.pop(each))
for at, its in {0x19E928: lambda: guest.allocate(guest.arg(0)), 0x1BEDB4: lambda: guest.allocate(guest.arg(0)), 0x1337E8: lambda: 0,
                0x1912A8: lambda: asked.__setitem__(0, guest.text_at(guest.arg(1))) or guest.arg(0), 0x1B28E8: lambda: guest.arg(0),
                0x1E15D8: lambda: {b"CPowerBeamGun": RECORDS[0], b"CMissileGun": MISSILES[0], b"CSuperMissileGun": SUPER, b"CGrappleBeamGun": GRAPPLE}.get(asked[0], 0), 0x1C895C: amount, 0x271014: lambda: 0, 0x18406C: lambda: called.append(guest.text_at(guest.arg(0)).decode().split(".")[-1]) or 0,
                0x20F0F0: tells, 0x1300C8: lambda: loading[0], 0x39992C: lambda: 0, 0x39983C: lambda: 0, 0x397EFC: lambda: 0, 0x6B2838: lambda: 0,
                0x51A7C0: lambda: 0, 0x51B248: lambda: 0, 0x3300CC: lambda: at_rest[0], 0x553F20: lambda: shown.__setitem__(guest.said(guest.arg(1)), guest.arg(2)) or 0, 0x163ACC: lambda: guest.arg(0),
                0x1A9FE0: lambda: change(), 0x1F452C: lambda: 0, 0x270C60: lambda: 0, 0x1E9878: lambda: shot[1] if guest.arg(0) == shot[0] else ball_part[0], 0x1C8540: lambda: shot[0], 0x2DC0A8: lambda: ends[0], 0x593378: lambda: 0, 0x1D71EC: lambda: called.append("deleted") or 0, 0x1ED38C: lambda: int(keeps[0] and guest.arg(1) == KEEPS), 0x26A488: lambda: 0, 0x19E630: lambda: 0, 0x1A4D30: lambda: guest.GAME + 0x2000 - 0x2400,
                0x2AC270: lambda: 0, 0x2A94F0: lambda: 0, 0x51A8AC: lambda: 0, 0x6AB71C: lambda: 0, 0x5CC460: lambda: int(guest.arg(1) == 1 and byte(guest.arg(0) + 0x40) and any(item == "ITEM_WEAPON_CHARGE_BEAM" and amount for (_, item), amount in amounts.items())), 0x1ED304: lambda: 0, NODES_CLASS: lambda: NODE,
                0x2AF76C: lambda: 0, 0x2AF958: lambda: 0, 0x57D830: lambda: 0, 0x6C0B78: lambda: uc.mem_write(guest.arg(2), bytes(said_shot)) or 1}.items():
    guest.CALLED[at] = its
    guest.HOOKS[at] = uc.hook_add(guest.UC_HOOK_CODE, guest.at_call, begin=at, end=at)
uc.hook_add(guest.UC_HOOK_CODE, lambda *_: called.append("listeners"), begin=0x2AB9FC, end=0x2AB9FC)   # who listens has been told, here nobody, and her script is next
tanks_noted.listen()


class Original:
    def __init__(self, has_inventory):
        guest.begin()
        for at in (0x7049F8,):
            guest.new_name(at, b"")
        for record, parent in zip(RECORDS, RECORDS[1:]):
            guest.put(record + 4, parent, CREATE if record == RECORDS[0] else 0)
        for record, parent in zip(MISSILES, MISSILES[1:]):
            guest.put(record + 4, parent, CREATE_MISSILE if record == MISSILES[0] else 0)
        guest.put(SUPER + 4, MISSILES[1], CREATE_SUPER)
        guest.put(GRAPPLE + 4, RECORDS[2], CREATE_GRAPPLE)
        guest.new_name(0x708428, b"grapplebeam")
        guest.new_name(0x7084FC, b"IceBeam")
        for at, each in zip((0x708718, 0x708724, 0x708730, 0x70873C, 0x708710), ("ITEM_WEAPON_ICE_BEAM", *BEAMS)):
            guest.new_name(at, each.encode())
        loading[0] = 0
        for at, each in zip((0x707F68, 0x707F6C, 0x707F70, 0x707F74), PARTS):
            guest.new_name(at, each.encode())
        uc.mem_write(guest.GAME, bytes(0x1C00))
        self.fade = room(0x118)
        guest.put(guest.GAME + 0x75C, self.fade)
        tanks_noted.begin()
        shown.update(dict.fromkeys(PARTS, 1))
        self.entity, other, self.inventory, self.others = room(0x200), room(0x200), room(0x64), room(0x64)
        for at, whose in ((0xF0, self.entity), (0xF4, other)):
            guest.put(guest.GAME + at, link := room(0xC))
            guest.put(link + 8, whose)
        guest.put(self.entity + 0x18C, self.inventory if has_inventory else 0)
        guest.put(other + 0x18C, self.others)
        guest.call(0x2A7EF0, 5)
        self.part = uc.reg_read(guest.R[0])
        guest.put(self.part + 8, self.entity)
        guest.put(self.part + 0x28, room(0x80))
        guest.put(self.entity + 0x1A4, self.part)
        guest.put(self.part + 0xB4, 3)                   # the original's constructor leaves it as it is
        guest.put(self.part + 0x30, link := room(0xC))
        guest.put(link + 8, fires := room(0x44))
        self.fires, self.beam = fires, room(0xC)
        guest.put(self.beam + 8, beam := room(0x320))    # the Grapple Beam at rest, its state 1
        guest.put(beam + 0x2B4, state := room(0xC))
        guest.put(state + 8, 1)
        self.input = room(0xC40)
        guest.put(self.entity + 0x13C, self.input)
        guest.put(self.entity + 0x15C, plays := room(0x140))
        guest.put(self.entity + 0x184, holds := room(0x100))
        self.holds = holds
        guest.put(plays + 0x30, tree := room(0x100))     # a tree with her upper half alone, which says where she aims
        guest.new_name(0x708EB0, b"Top")
        guest.put(self_table := room(0x100), *[NODES_CLASS] * 0x40)
        self.top = room(0x180)
        guest.put(self.top, self_table)
        guest.put(row := room(0x14), word(0x708EB0), self.top)
        guest.put(rows := room(4), row)
        guest.put(tree + 0x7C, rows, 1, 1)
        guest.put(self.entity + 0x1A8, aim := room(0x270))
        self.aim = aim
        guest.put(aim + 8, self.entity)
        guest.put(self.entity + 0x148, moves := room(0x200))
        self.moves = moves
        for record, parent in zip(FLYING, FLYING[1:]):
            guest.put(record + 4, parent)
        guest.put(SUPER_FLIES + 4, FLYING[0])
        guest.put(0x76F240, room(0x1D0))
        guest.put(updater := room(0x100), 0)
        guest.put(self.entity + 0x160, updater)
        guest.put(updater + 0x30, held := room(0x100))
        guest.put(held + 0xF0, item := room(0x100))
        guest.put(item + 0x44, room(4))
        guest.call(0x2A7EF0, 5)
        self.ball = ball_part[0] = uc.reg_read(guest.R[0])
        guest.put(self.ball + 8, other)
        guest.put(self.ball + 0x28, room(0x80))
        amounts.clear()

    def told(self, address, data):
        stream = room(0x24)
        guest.call(0x1D13D4, stream)
        uc.mem_write(filled := room(len(data) + 1), data)
        uc.mem_write(guest.STACK_TOP - 64, bytes(16))
        guest.call(0x1D1378, stream, filled, len(data), 1)
        guest.call(0x1D1240, stream, 0, 0)
        guest.call(address, self.part, stream)

    def fire(self, given):
        """The actor out of the store is one that the test makes, with the original's movement."""
        for i in range(3):
            guest.put(self.entity + 0x70 + 0x10 * i, given[i])
        guest.put(self.moves + 0x90, *given[3:6])
        guest.put(NUMBERS + 0x38, *given[6:8])
        guest.put(NUMBERS + 0x54, given[8])
        guest.put(SUPER_NUMBERS + 0x38, given[8], given[7] ^ 0x100)
        guest.put(SUPER_NUMBERS + 0x54, given[6])
        gun = word(self.part + 0xA0)
        uc.mem_write(self.top + 0xA9, bytes([given[9]]))
        guest.put(self.entity + 0xA4, 0, given[10], 0)
        guest.put(self.entity + 0xBC, 1)
        entity = shot[0] = room(0x1C8)
        guest.put(entity + 0xBC, 7)
        guest.call(0x3A0960 if word(gun) == SUPER_GUNS else 0x2F405C, 0)
        at = shot[1] = uc.reg_read(guest.R[0])
        guest.put(at + 8, entity)
        guest.put(entity + 0x148, at)
        guest.put(entity + 0x194, part := room(0x100))
        guest.put((trail := room(0x118)) + 8, 6 << 24)       # particles
        colors = []

        def its_trail():
            if guest.arg(0) != part:
                return 0
            if guest.arg(1) != at + 0x350:
                raise SystemExit("another effect than the trail")
            return trail

        def colored():
            if guest.arg(0) != trail:
                raise SystemExit("another effect gets a color")
            colors.append(" ".join(f"{each:x}" for each in (guest.arg(1), *words(guest.arg(2), 4))))
            return 1
        guest.CALLED[0x26A488], guest.CALLED[0x57D830] = its_trail, colored
        guest.call(0x2DC420, gun, room(8))
        left = uc.reg_read(guest.R[0])
        shooter = word(at + 0x178)
        found["trails that got a color"] += len(colors)
        return [f"fires {left}"] + [f"trail {each}" for each in colors] + [f"shot {int(shooter != 0 and word(shooter + 8) == self.entity)} " + " ".join(f"{each:x}" for each in (
            *(0 if ends[0] else word(entity + 0x70 + 0x10 * i) for i in range(3)), *words(entity + 0xA4, 3), *words(at + 0x30, 3), *words(at + 0x17C, 3), *words(at + 0x2E0, 3), word(at + 0x284), word(at + 0x208), word(at + 0x268), *words(at + 0x270, 2)))] * left

    def grapple(self):
        """The Grapple Beam's gun, or 0."""
        return next((gun for group in guest.rows(self.part + 0x6C, 0x18) for gun in map(word, guest.rows(group, 4)) if word(gun) == GRAPPLE_GUNS), 0)

    def step_first(self):
        gun = word(self.part + 0x9C)
        if gun and word(gun) == GRAPPLE_GUNS:
            guest.call(word(GRAPPLE_GUNS + 0x50), gun)

    def step_second(self):
        gun = word(self.part + 0xA0)
        guest.call(word(word(gun) + 0x50), gun)

    def has(self, whose, item, amount):
        amounts[self.inventory if whose == HERS else self.others, item] = amount

    def lines(self):
        part, in_use, out = self.part, "none", []
        for g, group in enumerate(guest.rows(part + 0x6C, 0x18)):
            for i, at in enumerate(guest.rows(group, 4)):
                gun = word(at)
                if gun == word(part + 0x9C):
                    in_use = f"{g} {i}"
                out.append(f"gun {g} {guest.said(gun + 0x10)} {guest.said(gun + 0x14) or '-'} {word(gun + 0x18):x} {word(gun + 0x20):x} {byte(gun + 0x40)} {byte(gun + 0x15A9)} {' '.join(map(str, words(gun + 0x15AC, 2)))} {' '.join(f'{each:x}' for each in words(gun + 0x158C, 4))}")
        seconds, last = [word(at) for at in guest.rows(part + 0x84, 4)], []
        for i, gun in enumerate(seconds):
            if gun == word(part + 0xA0):
                in_use += f" {i}"
            guest.call(0x5AA9A8, gun)
            can = uc.reg_read(guest.R[0])
            guest.call(0x2DB8A8, gun)
            left = uc.reg_read(guest.arm.UC_ARM_REG_S0)
            guest.call(0x2DB884, gun)
            last.append(f"second {guest.said(gun + 0x10)} {guest.said(gun + 8)} {guest.said(gun + 0x14) or '-'} {guest.said(gun + 0x15AC)} {word(gun + 0x18):x} {word(gun + 0x20):x} {byte(gun + 0x15A9)} {can} {left:x} {uc.reg_read(guest.arm.UC_ARM_REG_S0):x}")
        out += [*last, " ".join(("what is called:", *called)), "shown " + " ".join(str(shown[each]) for each in PARTS)]
        called.clear()
        out.append(tanks_noted.said())
        return [f"part {in_use} {byte(part + 0xA4)} {byte(part + 0xA5)} {word(part + 0xA8):x} {byte(part + 0xAC)} {word(part + 0xB0)} {byte(part + 0xC8)} {byte(part + 0xDA)} {byte(part + 0xAD)} {word(part + 0xCC):x} {byte(part + 0xD1)} {byte(part + 0xD9)} {byte(part + 0xD0)} {byte(part + 0xDD)} {byte(part + 0xDE)} {word(part + 0xB4)} {guest.said(part + 0xB8) or '-'} {guest.said(part + 0xBC) or '-'}", *out]


def main():
    rng, colors = random.Random("guns"), random.Random("their colors")
    ours = subprocess.Popen([os.environ["MSR_PROGRAM"]], stdin=subprocess.PIPE, stdout=subprocess.PIPE, text=True)

    def send(*line):
        print(*line, file=ours.stdin, flush=True)
        out = []
        while (its := ours.stdout.readline()) not in (".\n", ""):
            out.append(its.rstrip("\n"))
        return out

    for turn in range(40):
        has = turn % 4 != 0
        theirs, items = Original(has), ["", "one", "two"]
        at_rest[0] = 1
        send("new", int(has))
        send("there", 0, 1)
        said = theirs.lines()
        names = [f"beam{i}" for i in range(rng.choice((1, 3, 5, 8)))]
        steps = [("add", name, rng.choice(("CPowerBeamGun",) * 9 + ("CNoGun",)), rng.choice(items), rng.choice((0, 0, 0.25, 0.5)), 0 if i == 0 else rng.randrange(3), rng.randrange(4)) for i, name in enumerate(names)]
        steps[0] = steps[0][:2] + ("CPowerBeamGun",) + steps[0][3:]     # the original reads through null without one in the first group
        for g in (1, 2):
            steps.append(("add", f"last{g}", "CPowerBeamGun", "", 0, g, 0))      # and at a group without any
        seconds = [f"missile{i}" for i in range(rng.choice((1, 2, 3)))]
        steps += [("add2", name, rng.choice(("CMissileGun", "CSuperMissileGun")), rng.choice(items), rng.choice(("left", "left too")).replace(" ", "_"), rng.choice((0, 0.25, 0.5))) for name in seconds] + [("add2", "none", "CPowerBeamGun", "", "left", 0)]
        steps += [("reset",)] + [rng.choice((("use", 0, 1), ("use", 0, 1), ("use", 0, 0), ("use", 1, rng.randrange(2)), ("next", 0), ("next", 1), ("select2", rng.choice(seconds + ["nobody"])), ("count",), *[("fire", *(bits(rng.uniform(-900, 900)) for _ in range(2)), 0, bits(rng.choice((0, 300, -300))), bits(rng.choice((0, 200, -200))), 0, bits(rng.choice((30, 45))), rng.randrange(1, 512), bits(4), rng.randrange(7), bits(rng.choice((-1, 1)) * math.pi / 2)) for _ in range(6)], ("step",), ("step",),
                              *[("hear", int(rng.random() < 0.1), *[(rng.choice((0x10, 0x10, 4, 0x800)), rng.choice((1, 2, 2, 3))) for _ in range(rng.randrange(4))]) for _ in range(6)],
                              ("begin", rng.randrange(2), rng.randrange(2)), ("there", rng.choice((0, 0.25, 0.375, 9)), rng.choice((0, 1, 2, 2))), ("has", HERS, "left", rng.choice((0, 1, 2, 24))), ("has", HERS, "left_too", rng.choice((0, 1, 3))),
                              ("has", OTHERS, "left", 7), ("has", HERS, "one", 1),("select", rng.choice(names + ["last1", "last2", "nobody"])), ("select", rng.choice(names)), ("has", rng.choice((HERS, OTHERS)), rng.choice(items[1:]), rng.choice((0, 1, -1, 5))),
                              ("reset",), ("renew",), ("fields",), *[("charge", bits(rng.choice((0, 0.499, 0.5, 1.2, math.nan))), int(rng.random() < 0.2), int(rng.random() < 0.2))] * 6, ("charges", rng.choice(names + seconds + ["nobody"])))) for _ in range(90)]
        steps += [("has", HERS, item, 1) for item in ("one", "two")]
        for name in seconds[1:]:                         # and the last one of each that isn't the first
            steps += [("use", 0, 1), ("has", HERS, "left", 1), ("has", HERS, "left_too", 1), ("select2", name), ("count",)]
        extra, grapple = random.Random(f"grapple {turn}"), "grapplebeam"
        first = next(i for i, step in enumerate(steps) if step[0] == "reset")
        if extra.random() < 0.85:
            steps.insert(1, ("add", grapple, "CGrappleBeamGun", extra.choice(["", "", *items]), 0, 2, 9))   # the first of its group, which counts
            first += 1
        for _ in range(110):
            steps.insert(extra.randrange(first + 1, len(steps)), extra.choice((*[("choose", extra.choice((grapple, grapple, grapple, names[0])), extra.choice((1, 1, 2)), int(extra.random() < 0.2))] * 3, *[("no_more", extra.choice((grapple, grapple, names[0])))] * 2,
                         *[("step",)] * 2, *[("aims", *(int(extra.random() < 0.3) for _ in range(4)))] * 2, *[("charge", bits(extra.choice((0, 0, 0, 0.0099, 0.01, 1))), 0, 0)] * 3, *[("hear", 0, *[(extra.choice((0x10, 4, 0x800)), extra.choice((1, 2, 3))) for _ in range(extra.randrange(3))])] * 2,
                         ("use", 0, extra.randrange(2)), ("select", extra.choice((names[0], grapple))), ("stops",))))
        holds = random.Random(f"tanks {turn}")
        for i in reversed(range(first + 1, len(steps))):
            if steps[i][0] in ("count", "fire") and holds.random() < 0.5:   # the last one, mostly, or another
                steps[i:i] = [("tanks", *tanks_noted.drawn(holds, 0, 0, bits(holds.choice((1, 10, 24, 400))), bits(holds.choice((1, 5, 12, 400))))), ("has", HERS, holds.choice(("left", "left_too")), 1)]
        lets_go = random.Random(f"lets go {turn}")
        for _ in range(12):                                  # her action ends a charge, near a full one's 1.2 s or far from it
            at = lets_go.randrange(first + 1, len(steps))
            steps[at:at] = [("charge", bits(lets_go.choice((1.1985, 1.1995, 1.2, 1.2005, 1.2015, 0.6, 2, math.nan))), int(lets_go.random() < 0.2), int(lets_go.random() < 0.2))][: lets_go.random() < 0.9] + [("lets_go", int(lets_go.random() < 0.7))]
        grabs = random.Random(f"grabs {turn}")
        for _ in range(14 if has else 0):                    # she holds something, or is held, as she has a charge
            at = grabs.randrange(first + 1, len(steps))
            steps[at:at] = [("has", HERS, "ITEM_WEAPON_CHARGE_BEAM", 1), ("charges", grabs.choice(names)), ("charges", names[0]), ("select", names[0]), ("grabs", grabs.randrange(3), int(grabs.random() < 0.8), int(grabs.random() < 0.3)), ("charge", bits(grabs.choice((0.3, 1.2))), 0, 0), ("may_charge", int(grabs.random() < 0.8)), ("has", HERS, "ITEM_WEAPON_CHARGE_BEAM", 0), ("grabs", 0, 1, 1)]
        more = random.Random(f"more {turn}")
        for _ in range(16 if has else 0):                    # a charge as the other gun is taken
            at = more.randrange(first + 1, len(steps))
            steps[at:at] = [("has", HERS, "ITEM_WEAPON_CHARGE_BEAM", 1), ("charges", names[0]), ("select", names[0]), ("there", 9, 2),
                            ("has", HERS, "left", 9), ("has", HERS, "one", 1), ("has", HERS, "two", 1), ("use", 0, 0),
                            ("charge", bits(more.choice((0, 0.3, 0.6, 1.2, 2))), int(more.random() < 0.2), int(more.random() < 0.3)), ("puts_down", int(more.random() < 0.8), int(more.random() < 0.6))]
        for _ in range(10 if has else 0):                    # what is fired as she holds someone or is held, or at a wall
            at = more.randrange(first + 1, len(steps))
            where = [bits(more.uniform(-900, 900)) for _ in range(9)]
            where[7] = more.randrange(1 << 16)
            steps[at:at] = [("has", HERS, "left", 9), ("has", HERS, "left_too", 9), ("has", HERS, "two", 1), ("has", HERS, "one", 1), ("there", 9, 2), ("grabs", more.randrange(3), 0, 0),
                            ("fire", *where, more.randrange(6), bits(more.choice((-1.5, 1.5))), int(more.random() < 0.5)), ("grabs", 0, 0, 0)]
        gets, listening = random.Random(f"gets {turn}"), []
        if gets.random() < 0.8:                              # the Ice Beam, the first of its group or not
            steps.insert(gets.randrange(1, next(i for i, step in enumerate(steps) if step[:2] == ("add", "last1")) + 2), ("add", "IceBeam", "CPowerBeamGun", "ITEM_WEAPON_ICE_BEAM", 0, 1, 1))
        first = next(i for i, step in enumerate(steps) if step[0] == "reset")
        for _ in range(16 if has else 0):
            steps.insert(gets.randrange(first + 1, len(steps)), ("gets", gets.choice(BEAMS * 2 + ("ITEM_WEAPON_ICE_BEAM",) * 5 + ("ITEM_ADN",)), gets.choice((0, 1, 1, 1))))
        for step in steps:
            what, *given = step
            if what in ("count", "fire") and not has:              # the original reads through null without an inventory
                continue
            before = said
            if what == "add":
                name, kind, item, between, group, rank = given
                color = [bits(colors.choice((0, 1, 0.73, 1.5, -0.5))) for _ in range(3)] if colors.random() < 0.8 else []   # none: an old file
                texts = b"".join(each.encode() + b"\0" for each in (item, "burst", "charge", "", "", "sound"))
                theirs.told(0x2A874C, name.encode() + b"\0" + kind.encode() + b"\0third\0" + struct.pack("<f", between) + texts + struct.pack("<2i", group, rank) + b"".join(struct.pack("<I", each) for each in color))
                mine = send("add", name, kind, item or "-", f"{bits(between):x}", group, rank, *(f"{each:x}" for each in color))
                if kind == "CGrappleBeamGun":
                    guest.put(theirs.grapple() + 0x15B8, theirs.beam)
            elif what == "choose":
                guest.new_name(at := room(4), given[0].encode())
                guest.call(0x2A8A58, theirs.part, at, *given[1:])
                mine = send(what, *given)
            elif what == "no_more":
                guest.new_name(at := room(4), given[0].encode())
                guest.call(0x2A89AC, theirs.part, at)
                mine = send(what, *given)
            elif what == "aims":
                uc.mem_write(theirs.aim + 0x251, bytes(given[:1]))
                guest.put(theirs.aim + 0x254, theirs.beam if given[1] else 0)
                guest.put(theirs.fires + 0x30, theirs.grapple() if given[2] else 0)
                loading[0] = given[3]
                mine = send(what, *given)
            elif what == "select":
                theirs.told(0x2AD8C8, given[0].encode() + b"\0\1")
                mine = send("select", given[0])
            elif what == "add2":
                name, kind, item, left, between = given
                theirs.told(0x2A91D4, b"\0".join(each.encode() for each in (name, kind, "super" if kind == "CSuperMissileGun" else "shot")) + b"\0" + struct.pack("<f", between) + b"".join(each.encode() + b"\0" for each in (item, left, "burst", "told")))
                mine = send("add2", name, kind, item or "-", left, f"{bits(between):x}")
            elif what == "select2":
                theirs.told(0x2AD8C8, given[0].encode() + b"\0\0")
                mine = send("select2", given[0])
            elif what in ("use", "next"):
                part = theirs.ball if given[0] else theirs.part
                guest.call(*((0x2A8C14, part, given[1], 0) if what == "use" else (0x2AABEC, part)))
                mine = send(what, *given)
            elif what == "tanks":
                tanks_noted.take(*given)
                mine = send(what, *(f"{each:x}" for each in given))
            elif what == "count":
                gun = word(theirs.part + 0xA0)
                guest.call(word(word(gun) + 0xA8), gun)
                found["another gun after the last one"] += word(theirs.part + 0xA0) != gun
                mine = send(what)
            elif what == "fire":
                ends[0] = given[11] if len(given) > 11 else 0
                flew = theirs.fire(given[:11])
                mine = send(what, *(f"{each:x}" for each in given))
                found["a missile ends at a wall before the gun"] += "deleted" in called
                found["a missile leaves while she holds or is held"] += any(word(theirs.holds + at) for at in (0x38, 0x3C)) and len(flew) > 1
                found["missiles that leave", ("ahead", "up", "on a slant up", "ahead", "on a slant down", "down", "nowhere")[given[9]]] += len(flew) - 1
            elif what == "hear":
                deaf, *messages = given
                uc.mem_write(theirs.input + 0xC33, bytes([deaf]))
                heard[0] += 1
                uc.mem_write(guest.GAME + 0x20C2, bytes([heard[0] % 7 == 1]))       # +0x24C2 of what stands for the menu of play
                guest.put(theirs.part + 0x60, len(messages), at := room(0x18 * 8))
                for i, (action, event) in enumerate(messages):
                    uc.mem_write(at + 0x18 * i, struct.pack("<HB", action, event))
                guest.call(0x34CE40, theirs.part)        # first in her step
                guest.call(0x2A7FE0, theirs.part)
                if byte(theirs.part + 0xA4):
                    theirs.step_first()
                if not byte(theirs.part + 0xA4):         # as her step does next
                    theirs.step_second()
                uc.mem_write(theirs.fade + 0xE4, bytes([heard[0] % 5 == 2]))
                uc.mem_write(theirs.part + 0xAC, b"\0")
                uc.reg_write(guest.arm.UC_ARM_REG_R4, theirs.part)
                uc.reg_write(guest.arm.UC_ARM_REG_R5, 0)
                uc.reg_write(guest.arm.UC_ARM_REG_SP, guest.STACK_TOP - 64)
                uc.emu_start(0x2ACD88, 0x2ACDF4, count=1_000_000)   # the end of her step, which tells who listens
                mine = send(what, deaf, *(each for message in messages for each in message))
            elif what == "step":
                if not byte(theirs.part + 0xA4):
                    theirs.step_second()
                else:                                    # of a beam it does nothing, of the Grapple Beam's gun it does
                    theirs.step_first()
                mine = send(what)
            elif what == "begin":
                uc.mem_write(theirs.ball + 0xA5, bytes(given[:1]))
                uc.mem_write(theirs.ball + 0xDA, bytes(given[1:]))
                guest.call(0x2A9E9C, theirs.part, 1)
                mine = send(what, *given)
            elif what == "there":
                uc.mem_write(guest.GAME + 0x1860, struct.pack("<f", given[0]))
                at_rest[0] = given[1]
                mine = send(what, *given)
            elif what == "has":
                theirs.has(*given)
                mine = send("has", *given)
            elif what == "grabs":                        # whom it is with, 1: she holds it, 2: it holds her; whether that ends her shots, and which ability it leaves her
                for i, at in enumerate((0x38, 0x3C), 1):
                    guest.put(link := room(12), 0, 1, theirs.entity)
                    guest.put(theirs.holds + at, link if given[0] == i else 0)
                uc.mem_write(theirs.holds + 0x67, bytes(given[1:]))
                mine = send(what, *given)
            elif what == "charge":                       # she charges, for so long; whether it stays, and whether it was given her
                uc.mem_write(theirs.part + 0xC8, b"\1")
                guest.put(theirs.part + 0xCC, given[0])
                uc.mem_write(theirs.part + 0xD1, bytes(given[1:2]))
                uc.mem_write(theirs.part + 0xD9, bytes(given[2:]))
                mine = send(what, f"{given[0]:x}", *given[1:])
            elif what == "may_charge":
                guest.call(0x2A7E18, theirs.part, given[0])
                mine = send(what, *given)
            elif what == "charges":
                theirs.told(0x2AA934, given[0].encode() + b"\0one\0two\0three\0four\0")
                mine = send(what, given[0])
            elif what == "reset":
                guest.call(0x2A7CAC, theirs.part)
                mine = send("reset")
            elif what == "gets":                         # an item: its part is on the list of those who hear of it, and is told
                theirs.has(HERS, *given)
                if theirs.part not in listening:
                    guest.put(guest.GAME + 0x17A0, 0, 0, 0, 4, 0x0701, guest.ALLOCATOR)
                    guest.call(0x2AD290, theirs.part)
                    listening.append(theirs.part)
                uc.mem_write(change := room(8), struct.pack("<If", guest.hash_of(given[0].encode()), given[1]))
                for at in guest.rows(guest.GAME + 0x17A0, 4):
                    who, hears = words(word(at) + 4, 2)
                    guest.call(hears, who, change)
                mine = send(what, *given)
                beam = "ITEM_WEAPON_ICE_BEAM" == given[0]
                found["gets, " + ("the Ice Beam" if beam else "another thing" if given[0] == "ITEM_ADN" else "another beam") + (", and has it in hand" if "a beam" in called else "")] += 1
            elif what == "renew":
                guest.call(0x2A945C, theirs.part)
                mine = send("renew")
            elif what == "lets_go":                      # by its event 93, with the word "Shot"
                guest.put(callbacks := room(0x10) + 8, theirs.entity)
                uc.mem_write(event := room(0x10) + 4, struct.pack("<h", 93))
                said_shot[0] = given[0]
                guest.put(theirs.fires + 0x30, 0)
                guest.call(0x357854, callbacks - 8, event - 4, 0)
                asks = [f"asks {int(word(theirs.fires + 0x30) == word(theirs.part + 0x9C) != 0)} {byte(theirs.fires + 0x34)} {word(theirs.fires + 0x38)} {byte(theirs.fires + 0x3C)} {byte(theirs.fires + 0x3D)}" if word(theirs.fires + 0x30) else "asks nothing"]
                found["a full charge that her action lets go"] += asks != ["asks nothing"]
                mine = send(what, *given)
            elif what == "puts_down":                    # the second gun is taken, or put away; whether her action has the tag
                guest.put(theirs.fires + 0x30, 0)
                keeps[0] = given[1]
                shoots = guest.HOOKS.pop(0x2AC270)       # a charge that ends may fire
                uc.hook_del(shoots)
                guest.call(0x2A8C14, theirs.part, given[0], 0)
                guest.HOOKS[0x2AC270] = uc.hook_add(guest.UC_HOOK_CODE, guest.at_call, begin=0x2AC270, end=0x2AC270)
                keeps[0] = 0
                asks = [f"asks {int(word(theirs.fires + 0x30) == word(theirs.part + 0x9C) != 0)} {byte(theirs.fires + 0x34)} {word(theirs.fires + 0x38)} {byte(theirs.fires + 0x3C)} {byte(theirs.fires + 0x3D)}" if word(theirs.fires + 0x30) else "asks nothing"]
                found["a gun put down, " + ("her action ends the charge" if given[1] else "she fires it") + (": it leaves" if asks != ["asks nothing"] else "")] += 1
                mine = send(what, *given)
            elif what == "stops":
                guest.call(0x2AA8C8, theirs.part, 1)
                mine = send("stops")
            else:
                uc.mem_write(theirs.part + 0xA8, struct.pack("<f", 0.5))
                uc.mem_write(theirs.part + 0xDA, b"\1")
                mine = send("fields")
            said = theirs.lines()
            if what == "fire":                           # what the shot was comes before what the part is
                said = flew + said
            elif what in ("lets_go", "puts_down"):
                said = asks + said
            if mine != said:
                sys.exit(f"turn {turn}, {step}: differs\n  before " + "\n         ".join(before) + "\n  theirs " + "\n         ".join(said) + "\n  ours   " + "\n         ".join(mine))
            if what == "fire":
                said = said[len(flew):]
            elif what in ("lets_go", "puts_down"):
                said = said[1:]
            found[what] += 1
            if what not in ("has", "there"):
                found[what + " that changes something"] += said != before
            found["a gun that comes by itself, or goes back"] += "a beam by itself" in said[-3]
            found["it goes back in its own step"] += what in ("step", "hear") and "a beam by itself" in said[-3] and before[0].split()[-2] != "-" and said[0].split()[-2] == "-"
            found["one that waited comes in her step"] += what == "hear" and before[0].split()[-1] != "-" and "a beam by itself" in said[-3]
            found["it goes back as she stops playing"] += what == "stops" and before[0].split()[-2] != "-" and "a beam by itself" in said[-3]
            found["none waits then"] += what == "stops" and before[0].split()[-1] != "-"
            found["readied or put away while the picture fades"] += " listeners" in said[-3] and "OnMissile" not in said[-3]
            for each in ("OnMissileOpen", "OnMissileClose"):
                found[each] += each in said[-3]
            found["with a missile out"] += said[-2] == "shown 1 0 1 0"
            found["with a Super Missile out"] += said[-2] == "shown 0 0 1 1"
            found["with the cannon open and none in it"] += said[-2] == "shown 0 0 1 0"
            found["other guns made the first of their group"] += what == "reset" and [each.split()[2] for each in said[1:]] != [each.split()[2] for each in before[1:]]
    for each in ("missiles", "of missiles", "of Super Missiles"):
        found["a tank used, " + each] = tanks_noted.found[each]
    if min(found.values()) < 3:
        sys.exit(f"too few of a kind: {dict(found)}")
    print(", ".join(f"{count} {what}" for what, count in ((" ".join(each) if isinstance(each, tuple) else each, count) for each, count in found.items())))


if __name__ == "__main__":
    main()
