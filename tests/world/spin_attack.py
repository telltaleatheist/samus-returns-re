#!/usr/bin/env python3
"""What Samus does to creatures in a spin, with a full charge or the Screw Attack, ours (src/game/world/samus_gun_component.cpp) against the original's part of the class CSamusGunComponent: how a full charge begins to count
(0x34BD28 with 0x2A8B10), whom she strikes in a step (0x34D41C) with all that touches her in the level's space, the blow (0x34C200) with the damage and the kinds of each of her guns, how she is
thrown out of it (0x34BF3C), and that it is gone when she is made new (0x34C0AC) or a cutscene takes her input (0x34C198) or the ball plays (0x34CA88). A creature is struck through its own attack: that part's functions are the original's too (0x2E63F8, 0x2E58C4),
and so is the part by which she is hurt otherwise (0x2EDFC8). With the Screw Attack also
who throws her back, and what ends it (0x34CAF8), and its sound (0x34CFF4). Boxes and circles are drawn as in damage.py; numbers are NaN at times.

Stood in for: the action's tags (0x1ED38C), the start of an action (0x1E1FF8), what she has (0x1C895C), her effect but for its colors (0x26A488, 0x1C5C40, 0x1B6054), the life parts' hit and what they
let through, what a creature plays once it has hurt someone, her buttons (0x2A7FE0), the sounds, how she is thrown, what a robot does as she bounces off it and what one that flies at her does. Not run: the Beam Burst, which `beam_burst` has.
Run by the test ledger (docs/testing.md), which sets MSR_PROGRAM."""
import collections
import os
import random
import struct
import subprocess
import sys

import damage as base  # noqa: E402
from damage import NAN, bits, guest, out, room, uc, word  # noqa: E402

S0 = guest.arm.UC_ARM_REG_S0
HIT, LETS, HURT, THROWN, BUMPED, FLIES = (guest.RETURN + each for each in range(0xA00, 0xA18, 4))
SPINS, SCREWS = b"spinattack", b"screwattack"
# Of each gun its table, its tunable numbers, and where among them are the damage, the factor of a full charge (0: none) and the kinds.
GUNS = ((0x6CCD80, 0x79001C, 0x38, 0x3C, 0x4C), (0x6CBCD0, 0x78FC4C, 0x38, 0x3C, 0x40), (0x6CC7C4, 0x79066C, 0x38, 0x3C, 0x4C), (0x6CDBBC, 0x78FEE8, 0x40, 0x44, 0x54), (0x6CDDE4, 0x790438, 0x3C, 0x40, 0x50),
        (0x6E0918, 0x78F848, 0x38, 0, 0x3C), (0x6CCE38, 0x790130, 0x38, 0, 0x3C), (0x6CBDF4, 0x78FDE4, 0x38, 0, 0x3C), (0x6CFAFC, 0x790568, 0x38, 0, 0x3C))
LOOP = "actors/samus/screwattack_loop.wav"
found, now = collections.Counter(), {"tags": set(), "tree": 0, "amount": 0, "effect": 0, "on": 0, "screw": 0, "restarts": 0, "pitch": 0}
three = lambda at: " ".join(f"{each:x}" for each in guest.words(at, 3))   # noqa: E731
byte = lambda at: uc.mem_read(at, 1)[0]                                 # noqa: E731


def say(line, answer=0):
    out.append(line)
    return answer


def number_of(part):
    return word(part + 0xB4)


def hit():
    life, at = guest.arg(0), guest.arg(1)
    out.append(f"hit {number_of(life)} {word(at + 4):x} {int(word(at + 8) == Original.now.entities[0])} {''.join(str(byte(at + each)) for each in range(0xC, 0x11))} "
               f"{guest.said(word(at + 0x20) + 0x28) if word(at + 0x20) else '-'} {word(at + 0x24):x} {three(at + 0x28)} {three(at + 0x34)} {three(at + 0x40)} {word(at + 0x4C):x} {word(at + 0x50):x} "
               f"{word(at + 0x64):x}")
    guest.put(life + 0x38, word(life + 0xB8))
    return word(life + 0xBC)


def touched_by(touch):
    return guest.said(word(word(touch) + 8) + 0x28) if word(touch) else "-"


def starts():
    seconds = uc.reg_read(S0)
    return say(f"starts '{guest.said(guest.arg(1))}' {bits(0.12) if seconds == bits(-1) else seconds:x} {guest.arg(2):x} {guest.arg(3)}", 1)   # -1: the usual ones, which ours has put in by then


def enable():
    if guest.said(guest.arg(1)) == "spinattack" and not guest.arg(3):
        now["on"] = guest.arg(2)
    elif guest.said(guest.arg(1)) == "screwattack":
        now["screw"] = guest.arg(2)
        now["restarts"] += guest.arg(3)
    return 0


def begins():
    """A sound of an entity: which it is is written to where the caller says. The charge's isn't of this test."""
    if (file := guest.said(guest.arg(3))) != LOOP:
        return 0
    on_stack = guest.words(uc.reg_read(guest.arm.UC_ARM_REG_SP), 6)
    volume, near, far, pitch, fade_in = (uc.reg_read(S0 + each) for each in range(5))
    now["pitch"] = pitch
    say(f"begins {file} '{guest.said(on_stack[0])}' DEFAULT {volume:x} {near:x} {far:x} {pitch:x} {fade_in:x} 0 {''.join(map(str, on_stack[1:]))}")
    guest.put(sound := room(8), room(4), 7)
    guest.put(guest.arg(0), sound, 7)
    now["sound"] = sound
    return guest.arg(0)


def pitch_is():
    uc.reg_write(S0, now["pitch"])
    return 0


def pitch_becomes():
    now["pitch"] = uc.reg_read(S0)
    return say(f"pitch {now['pitch']:x}")


def ends():
    return say(f"ends {guest.said(guest.arg(1))} {uc.reg_read(S0):x} {uc.reg_read(S0 + 1):x}") if guest.said(guest.arg(1)) == LOOP else 0


def flies():
    touch, touched = guest.words(uc.reg_read(guest.arm.UC_ARM_REG_SP), 2)
    assert touched == (word(word(touch) + 8) if word(touch) else 0)
    return say(f"flies at {int(guest.arg(1) == Original.now.entities[0])} {touched_by(touch)}", word(guest.arg(0) + 0x3F0))


def goes():
    Original.now.deleted.add(guest.arg(0))               # for good
    uc.mem_write(guest.arg(0) + 0x40, b"\1")
    return 0


def switch():
    now["on"] = guest.arg(1)
    return 0


def color():
    material, which = guest.arg(1), guest.arg(2)
    uc.mem_write(word(word(word(guest.arg(0) + 0x2C) + 4 * material) + 0x24 + 4 * which), bytes(uc.mem_read(guest.arg(3), 16)))
    return 1


def amount():
    uc.reg_write(S0, now["amount"])
    return now["amount"]


for at, its in {0x1ED38C: lambda: int(guest.arg(0) == now["tree"] != 0 and guest.said(guest.arg(1)) in now["tags"]), 0x5B33F8: lambda: 0,
                0x1E1FF8: lambda: starts(), 0x1C895C: amount, 0x26A488: lambda: now["effect"],
                0x5A4228: lambda: 1, 0x5A4CDC: lambda: 1, 0x1D4054: color, 0x1B6054: switch, 0x1C5C40: enable, 0x20EEBC: ends, 0x2499C8: lambda: 0, 0x2A7FE0: lambda: 0, 0x593378: begins, 0x213E78: pitch_is, 0x19BC68: pitch_becomes, 0x18F964: lambda: guest.ALLOCATOR, 0x1D71EC: goes, 0x2498D0: lambda: 0,
                0x2A8E1C: lambda: 0, 0x51A8AC: lambda: 0, 0x523158: lambda: 0, 0x13C52C: lambda: guest.arg(0), HIT: hit, FLIES: flies,
                THROWN: lambda: say(f"thrown {three(guest.arg(1))}"), BUMPED: lambda: say(f"bumped by {int(guest.arg(1) == Original.now.entities[0])}"),
                LETS: lambda: say(f"lets {number_of(guest.arg(0))} {int(guest.arg(1) == Original.now.entities[0])} {guest.arg(2):x} {touched_by(guest.arg(3))}", word(guest.arg(0) + 0x60)),
                HURT: lambda: say(f"has hurt {number_of(guest.arg(0))}")}.items():
    if at in guest.HOOKS:
        uc.hook_del(guest.HOOKS.pop(at))
    guest.CALLED[at] = its
    guest.HOOKS[at] = uc.hook_add(guest.UC_HOOK_CODE, guest.at_call, begin=at, end=at)


class Original(base.Original):
    now = None

    def __init__(self):
        self.entities, self.lives, self.attacks, self.deleted = [], [], [], set()
        Original.now = self

    def begin(self, walls):
        base.Original.do(self, "level", walls)
        self.deleted = set()
        self.entities, self.lives, self.attacks, now["on"], now["screw"], now["restarts"], now["sound"] = [], [], [], 0, 0, 0, 0
        for at, text in ((0x7049F8, b""), (0x708230, b""), (0x7086E4, b"ITEM_SCREW_ATTACK"), (0x708D98, b"Spin Jump"), (0x708DA4, SPINS), (0x7082BC, b"fall"), (0x708B78, b"relax"), (0x75D530, b"Modify Damage"),
                         (0x75D53C, b"Ignore Melee Hit Reaction Damage"), (0x75D540, b"Melee Hit Reaction"), (0x708550, b"Ignore Damage"), (0x74AD54, LOOP.encode()), (0x708248, b"ENEMYSHIELD")):
            guest.new_name(at, text)
        guest.put(0x76F314, game := room(0x1C00))
        guest.put(game + 0x318, self.level.at)
        guest.put(0x790338, 0, bits(1), 0)               # as its initializer has it (0x63AE08)
        guest.put(0x76F300, room(0x20))
        self.gun = room(0x178)
        guest.put(self.gun, 0x6D28C0)
        guest.new_name(self.gun + 0x144, SPINS)
        guest.new_name(self.gun + 0x14C, SCREWS)
        uc.mem_write(self.gun + 0x18, b"\1")
        guest.put(self.gun + 0x164, 10, 0x0F01, guest.ALLOCATOR)
        self.in_use, self.animation, self.moves, now["tree"] = room(0x15B4), room(0x40), room(0x240), room(4)
        guest.put(self.moves, table := room(0x200))
        guest.put(table + 0x148, THROWN)
        guest.put(self.moves + 0x48, bits(1))
        guest.put(self.animation + 0x30, now["tree"])
        guest.put(self.gun + 0x9C, self.in_use)
        uc.mem_write(self.gun + 0xA4, b"\1")
        now["effect"], system, rows, self.colors = room(0x118), room(0x100), room(0xC), [room(16) for _ in range(3)]
        guest.put(now["effect"] + 0x114, held := room(0x48))
        guest.put(held + 0x44, system)
        guest.put(system + 0x18, len(self.colors))
        guest.put(system + 0x2C, rows)
        for i, at in enumerate(self.colors):
            guest.put(rows + 4 * i, material := room(0xC0))
            guest.put(material + 0x24, at)

    def thing(self, data, has, kinds, says):
        """One more, with its colliders, what else it has, what its attack is, and what its settings say. `has`: 1 a shield, 2 a boss's AI, 3 a robot's, 4 it flies at her, 5 so and with a shield, 6 it is a swarm."""
        base.Original.do(self, "thing", data, 3, 0)
        out.clear()
        entity = word(word(self.things[-1][0] + 8) + 8)
        attack, settings = room(0xC0), room(0xB8)            # their numbers are at +0xB4, which is past what is the original's
        number = len(self.entities)
        self.entities.append(entity)
        self.lives.append(life := room(0xC0))
        guest.put(entity + 0x12C, life)
        guest.put(life, table := room(0x200))
        guest.put(table + 0x8C, HIT, LETS)
        guest.put(life + 0xB4, number)
        guest.call(0x2E6900, attack)
        guest.call(0x3D22BC, settings)
        guest.put(settings + 0x58, kinds)
        guest.call(0x2E6808, attack, settings, 0)
        guest.put(attack + 8, entity)
        guest.put(copy := room(0x200), *guest.words(word(attack), 0x40))
        guest.put(attack, copy)
        guest.put(copy + 0x9C, HURT)
        guest.put(attack + 0xB4, number)
        self.attacks.append(attack)
        guest.put(entity + 0x180, attack if says else 0)
        uc.mem_write(life + 0x51, b"\1")

        def part(of, size, **more):                      # one of that class, by the function that says which
            guest.put(its := room(size), table := room(0x200))
            guest.put(table + 8, of)
            for at, function in more.items():
                guest.put(table + int(at[1:], 16), function)
            return its
        if has in (1, 5):
            guest.put(shield := part(0x121F90, 0x60), word(shield), 0)
            guest.put(shield + 0x28, of_shield := room(0x20))
            guest.new_name(of_shield + 8, b"ENEMYSHIELD")
            guest.put(entity + 0x44, parts := room(4), 1)
            guest.put(parts, shield)
        if has in (2, 3):
            guest.put(entity + 0x16C, part(0x1C6B04 if has == 2 else 0x1203D0, 0x20, _144=0x5A3050, _16C=BUMPED))
        if has in (4, 5):
            guest.put(entity + 0x148, projectile := part(0x121134, 0x400, _11C=FLIES))
            guest.put(projectile + 8, entity)
            guest.put(projectile + 0x3F0, int(has != 5))
        if has == 6:
            guest.put(copy := room(0x200), *guest.words(word(word(entity + 0x1A0)), 0x40))
            guest.put(copy + 8, 0x125F30)
            guest.put(0x78DAE0 + 4, 0x790778)                # which is derived from any such part
            guest.put(word(entity + 0x1A0), copy)
        if number == 0:
            for offset, thing in ((0x15C, self.animation), (0x148, self.moves), (0x194, room(0x20)), (0x150, self.moves), (0x1A4, self.gun)):
                guest.put(entity + offset, thing)
            guest.put(self.gun + 8, entity)
            guest.put(self.moves + 8, entity)
            self.inventory = room(0x64)

    def do(self, what, *given):
        gun, hers = self.gun if what != "level" else 0, self.entities[0] if self.entities else 0
        if what == "level":
            self.begin(*given)
        elif what == "thing":
            self.thing(*given)
        elif what == "at":
            base.Original.do(self, what, *given)
            out.clear()
        elif what == "life":
            which, state, life, after, answer, lets, going, x = given
            guest.put(self.entities[which] + 0x70, x)
            at = self.lives[which]
            uc.mem_write(at + 0x51, bytes([state]))
            uc.mem_write(self.entities[which] + 0x40, bytes([going or self.entities[which] in self.deleted]))
            guest.put(at + 0x38, life)
            guest.put(at + 0xB8, after, answer)
            guest.put(at + 0x60, lets)
        elif what == "gun":
            which, damage, factor, kinds, *color, of_screw = given
            guest.put(0x7902C0 + 0x38, of_screw)
            table, numbers, at_damage, at_factor, at_kinds = GUNS[which]
            guest.put(copy := room(0x100), *guest.words(table, 0x30))
            for offset in (0x50, 0x54):                  # what it does in each step: effects
                guest.put(copy + offset, 0x5CC458)
            guest.put(self.in_use, copy)
            guest.put(numbers + at_damage, damage)
            if at_factor:
                guest.put(numbers + at_factor, factor)
            guest.put(numbers + at_kinds, kinds)
            guest.put(self.in_use + 0x158C, *color, bits(1))
        elif what == "look":                             # of her effect: the first color of its materials
            for at in self.colors:
                guest.put(at, *given)
        elif what == "hers":
            has, spins, amount_, in_air, on, charges, charge, full, stays, screw, sounds, later = given
            self.waits(later)
            now["screw"] = screw
            uc.mem_write(gun + 0x150, bytes([screw]))
            if not sounds and now["sound"]:
                guest.put(now["sound"], 0)
            now["amount"], now["tags"], now["on"] = amount_, {"Spin Jump"} if spins else set(), on
            for bit, offset, thing in ((1, 0x150, self.moves), (2, 0x18C, self.inventory), (4, 0x148, self.moves)):
                guest.put(hers + offset, thing if has & bit else 0)
            uc.mem_write(self.moves + 0x81, bytes([in_air]))
            uc.mem_write(gun + 0x148, bytes([on]))
            uc.mem_write(gun + 0xC8, bytes([charges]))
            uc.mem_write(gun + 0xD1, bytes([stays]))
            guest.put(gun + 0xC0, bits(0.5), full)
            guest.put(gun + 0xCC, charge)
        elif what in ("step", "hurts"):
            found["held"] += what == "step" and bool(word(word(0x76F314) + 0x130))
            uc.reg_write(S0, given[0])
            guest.call(*((0x34D41C, gun) if what == "step" else (0x2EDFC8, self.part)))
        elif what == "touch":                            # one of a creature's colliders that touches her: with it none, one of hers or its own
            which, whose, *contact, whatever = given
            guest.put(at := room(0x38), handle := room(0xC), 0xFFFFFFFF, *contact)
            guest.put(handle + 4, 1, self.things[which][0])
            guest.put(guest.STACK_TOP - 64, whatever)
            guest.call(0x2E63F8, self.attacks[which], hers, at, (0, self.things[0][0], self.things[which][0])[whose])
            out.append(f"answers {uc.reg_read(guest.R[0])}")
        elif what == "renew":
            guest.call(0x34C0AC, gun)
        elif what == "cutscene":                         # one that takes her input
            guest.call(0x34C198, gun)
        elif what == "stops":                            # the ball plays from now on
            guest.put(gun + 0xB8, guest.name(b""))         # no gun comes back
            guest.call(0x34CA88, gun, 0)
        elif what == "holds":                            # whether a Metroid has hold of her
            guest.put(word(0x76F314) + 0x130, hers if given[0] else 0)
        elif what == "waits":
            self.waits(*given)
        if self.entities:
            out.append(f"gun {byte(gun + 0x148)} {now['on']} charge {byte(gun + 0xC8)} {word(gun + 0xCC):x} {byte(gun + 0xD0)} {byte(gun + 0xD1)} {byte(gun + 0xD9)}")
            out.append("colors" + "".join(f" {each:x}" for at in self.colors for each in guest.words(at, 4)))
            out.append(f"screw {byte(gun + 0x150)} {now['screw']} {now['restarts']} struck {word(gun + 0x15C)} {word(self.moves + 0x220):x} {three(self.moves + 0x48)} "
                       + " ".join(str(byte(each + 0x40)) for each in self.entities))
        done = out[:]
        out.clear()
        return done

    def waits(self, seconds):
        at = word(0x76F314) + 0x1860
        guest.put(at, bits(struct.unpack("<f", struct.pack("<I", word(at)))[0] + struct.unpack("<f", struct.pack("<I", seconds))[0]))


def box(name, kind, layer, wide, high, x, y):
    return name + b"\0" + kind + b"\0\0" + layer + b"\0\1AABOX2D\0" + struct.pack("<5f", x, y, 0, wide, high)


def circle(name, kind, layer, radius, x, y):
    return name + b"\0" + kind + b"\0\0" + layer + b"\0\1CIRCLE\0" + struct.pack("<4f", x, y, 0, radius)


def requests(rng):
    a = rng.choice
    near = lambda: a((0, 0, 10, -10, 40, -40, rng.uniform(-90, 90)))        # noqa: E731
    size = lambda: a((20, 60, 100, rng.uniform(5, 150)))                    # noqa: E731

    def one(name, kind, layer):
        return box(name, kind, layer, size(), size(), near(), near()) if rng.random() < 0.6 else circle(name, kind, layer, size() / 2, near(), near())

    yield "level", base.file_of(base.box(b"floor", b"GENERIC", 500, 50, 0, -400))
    yield "thing", base.file_of(one(b"hers", b"", b"HITTABLE_PLAYER"), circle(b"spin", SPINS, b"CHARACTER_PLAYER", a((60, 90)), 0, 0)), 0, 0, 0
    with_screw = rng.random() < 0.5
    counts = [2]
    for _ in range(rng.randrange(1, 5)):
        counts.append(rng.randrange(1, 3))
        layers = a(((b"HITTABLE_ENEMY",), (b"HITTABLE_ENEMY|DAMAGE", b"DAMAGE"), (b"HITTABLE_ENEMY_NO_AUTOAIM|DAMAGE",), (b"DAMAGE",)))
        yield ("thing", base.file_of(*(one(b"its%d" % i, b"", a(layers)) for i in range(counts[-1]))), a((0, 0, 0, 1, 2, 3, 3, 4, 5, 6)), a((0, 0, 0x200, 0x8000000)), int(rng.random() < 0.92))
    yield ("usual",)
    points = lambda: a((bits(20), bits(20), bits(35.5), bits(-3), NAN))      # noqa: E731
    where = lambda: a((bits(near()), bits(near()), bits(near()), NAN))       # noqa: E731
    for _ in range(8):
        yield "gun", rng.randrange(9), points(), a((bits(3), bits(1.7), NAN)), rng.getrandbits(8), *(a((0, bits(1), bits(0.25))) for _ in range(3)), a((bits(75), bits(40.5), NAN))
        yield "look", *(a((0, bits(1), bits(0.3))) for _ in range(3)), a((bits(1), bits(0.5), bits(1.5), bits(-1), 0))
        for which, count in enumerate(counts):
            for each in range(count):
                if rng.random() < 0.5:
                    yield "at", which, each, bits(near()), bits(near()), 0 if which == 0 else a((0, bits(-20)))
            yield ("life", which, a((1, 1, 1, 1, 1, 2)), points(), a((bits(5), bits(5), 0, bits(-1), NAN)), a((1, 1, 1, 0, 2, 4, 7)), a((0, 0, 1, 1, 2)), int(rng.random() < 0.06), a((0, bits(30), bits(-30), NAN)))
        yield "holds", int(rng.random() < 0.1)
        full, charges = bits(1.2), int(rng.random() < 0.9)
        yield ("hers", a((7, 7, 7, 7, 7, 6, 5, 3)), int(rng.random() < 0.85), a((bits(1), bits(1), bits(1), bits(2), 0, NAN) if with_screw else (0, 0, 0, bits(0.5), bits(-1))), rng.randrange(2), int(rng.random() < (0.1 if with_screw else 0.6)), charges,
               a((full, full, full, bits(1.199), bits(1.1985), bits(1.2015), bits(1.19), bits(0.7), NAN)), full, rng.randrange(2), int(rng.random() < (0.6 if with_screw else 0.03)), rng.randrange(2), a((0, 0, bits(0.1), bits(1))))
        for _ in range(5 if with_screw else 3):
            what = a(("step", "step", "step", "hurts", "hurts", "touch", "touch", "renew", "cutscene", "stops") if not with_screw or rng.random() < 0.8 else ("waits",))
            if what == "waits":
                yield what, a((bits(0.05), bits(0.1), bits(0.21)))
            elif what in ("step", "hurts"):
                yield what, a((bits(1 / 60), bits(1 / 30), 0))
            elif what == "touch":
                yield (what, rng.randrange(1, len(counts)), rng.randrange(3), *(where() for _ in range(9)), a((0, bits(0.5))), a((0x38, 0x38, 0x30, 0x18, 0x8, 0x20)), rng.randrange(2))
            else:
                yield (what,)


def main():
    rng = random.Random("spin attack")
    ours = subprocess.Popen([os.environ["MSR_PROGRAM"]], stdin=subprocess.PIPE, stdout=subprocess.PIPE, text=True)
    theirs, count = Original(), 0
    for _ in range(650):
        was = had = 0
        for line in requests(rng):
            print(*(each if isinstance(each, str) else f"{each:x}" for each in line), file=ours.stdin, flush=True)
            if line[0] == "usual":
                base.Original.do(theirs, "usual")
                out.clear()
                wanted = []
            else:
                wanted = theirs.do(*line)
            got = []
            while (its := ours.stdout.readline()) not in (".\n", ""):
                got.append(its.rstrip("\n"))
            count += 1
            if wanted != got:
                raise SystemExit(f"request {count}: {line}\n  original {wanted}\n  ours     {got}")
            state = [each for each in wanted if each.startswith("gun ")]
            on = int(state[0].split(" ")[1]) if state else 0
            hits = [each.split(" ") for each in wanted if each.startswith("hit ")]
            strikes, hurts = [each for each in hits if each[1] != "0"], [each for each in hits if each[1] == "0"]
            if line[0] in ("step", "hurts", "touch", "renew", "cutscene", "stops"):
                found.update({"begins": on and not was, "ends": was and not on, "strikes": len(strikes), "strikes with a full charge": sum(int(each[-1], 16) & 0x400 != 0 for each in strikes),
                              "hurts her": len(hurts), "strikes several": len(strikes) > 1, "strikes and is hurt": bool(strikes and hurts), "falls": any("'fall'" in each for each in wanted),
                              "stands": any("'relax'" in each for each in wanted), "lets by": any(each.startswith("lets") for each in wanted) and not strikes})
                screw = [each for each in wanted if each.startswith("screw ")][0].split(" ")
                found.update({"the Screw Attack begins": screw[1] == "1" and not had, "it ends": screw[1] == "0" and had, "strikes with it": sum(int(each[-1], 16) == 0x40 for each in strikes),
                              "is thrown": any(each.startswith("thrown") for each in wanted), "bounces off a robot": any(each.startswith("bumped") for each in wanted),
                              "is flown at": any(each.startswith("flies") for each in wanted), "its sound begins": any(each.startswith("begins") for each in wanted)})
                if line[0] == "cutscene":
                    found.update({"ended by a cutscene": screw[1] == "0" and had})
                if line[0] == "stops":
                    found.update({"ended as she stops playing": screw[1] == "0" and had})
            was, had = on, bool(state) and [each for each in wanted if each.startswith("screw ")][0].split(" ")[1] == "1"
    if min(found.values()) < 25:
        raise SystemExit(f"hardly any of something: {found}")
    print(f"{count} requests alike: " + ", ".join(f"{its} {each}" for each, its in found.items()))


if __name__ == "__main__":
    main()
