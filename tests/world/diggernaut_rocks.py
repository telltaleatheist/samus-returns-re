#!/usr/bin/env python3
"""The Diggernaut's rocks, with and without the laser, ours (src/game/world/diggernaut_rocks.h and diggernaut_rock.h) against the original's. The attack: what is so as it begins and ends (0x435674, 0x434840), a wave of rocks
(0x4343F4 with 0x434454): where each begins, how it is turned, how fast it falls and down to where; what follows as an action has ended (0x433838); and a step (0x43498C with 0x4335FC, 0x4336F8, 0x433B04, 0x4341BC, 0x433D94, 0x3163C0): the
waves, where the laser aims, how it is laid, what it shows before it burns, whom it hurts, how its head turns, what is heard and how the camera shakes. One rock: what a hit does to it (0x3F3910), where it bursts (0x3F3AB4, 0x3F3BF8), how it
flashes (0x3F3CE4, 0x3F3850) and what it is as it is made, begins and comes back (0x3F3770, 0x3F3DA8, 0x3F3BB4). `diggernaut_drills` has the attack's settings and with which action it begins, `actor_files` the rock's.

Stood in for: what the actions say (0x1ED38C), an action's start (0x1E1FF8), who is told of its end (0x3519B4, 0x353148), where a joint is (0x19DFBC: drawn), effects by their names, their switches and what they are told (as in
`diggernaut_lasers`, and 0x57D384, 0x581568, 0x581A78), a material's colors (0x5E0E30, 0x5860A4, 0x5E0D98, 0x586048), effects that are fired (0x1A058C), sounds, the camera's shakes (0x26EFC0, 0x26F3C8, 0x27085C), the control of its head by
its name (0x59C0BC), the space that it fights in (0x259D48), random numbers, the attack that it goes over into (0x3DAFF0, 0x325124), her life, a rock as it is made, put and turned (0x1C8540, 0x1D73E0, 0x1D7200) and what is in its way
(0x36B2B0), and all that a rock does as any other shot (0x345E24, 0x36A820, 0x36AF6C, 0x36AA1C, 0x36A724, 0x36C9A8).
Run by the test ledger (docs/testing.md), which sets MSR_PROGRAM."""
import collections
import math
import os
from pathlib import Path
import random
import subprocess
import sys

sys.path.insert(0, str(Path(__file__).resolve().parent))
import diggernaut_lasers as lasers  # noqa: E402
import effects_noted  # noqa: E402
import sounds_noted  # noqa: E402
from diggernaut_lasers import LIFE_HIT, S0, bits, byte, diggernaut_ai, guest, now, out, real, room, uc, word  # noqa: E402

ROCKS, ROCK = 0x6DF374, 0x6DB944
ON, OFF, ENDS, SHOOTER, READY, SHOWS = (LIFE_HIT + 4 * i for i in range(1, 7))   # places that nothing here runs
MODELS, PARTICLES = ("laser00", "lasertarget", "innertarget"), ("laserblast", "eyecharge")
SHAKES = "MANIC_MINER_BOT_ROCK_THROWING_INIT", "MANIC_MINER_BOT_ROCK_THROWING"
MATERIAL, MATERIALS = "mp_hazbubblemtl00", 2
TAGS = "Manic Miner Bot Laser", "Manic Miner Bot Shake"
NAMES = {0x732BFC: "C02_HeadRing_SKN", 0x732C00: TAGS[0], 0x732C04: TAGS[1], 0x732C08: "manicminerbotrock", 0x732C0C: "fDamageManicMinerBotRock", 0x732C10: SHAKES[1], 0x732C14: SHAKES[0],
         0x732C18: "actors/weapons/manicminerbotlaser/fx/laserimpact.bcptl", 0x732C1C: "eyecharge", 0x732C20: MODELS[0], 0x732C24: MODELS[1], 0x732C28: MODELS[2], 0x732C2C: PARTICLES[0], 0x708918: "head", 0x70891C: "MOVEMENT",
         0x75339C: MATERIAL, 0x708230: "", 0x7049F8: ""}
FIELDS = (0x14, 4), (0x18, 4), (0x1C, 1), (0x20, 4), (0x24, 4), (0x40, 4), (0x44, 4), (0x48, 1), (0x5C, 4), (0x60, 4), (0x64, 1), (0x70, 1)
found = collections.Counter()
hexes = lambda values: "".join(f" {each:x}" for each in values)   # noqa: E731
unit = lambda value: bits(min(1.0, max(0.0, real(value))))        # noqa: E731


class Effect(lasers.Effect):
    def __init__(self, is_model):
        super().__init__(is_model)
        self.scale, self.seen = (bits(1),) * 3, 0
        guest.put(self.at + 0xF4, 0)
        self.turn((0, 0, 0))
        uc.mem_write(self.at + 0x78, b"\1")          # its angles are known
        if is_model:
            guest.put(self.at + 0x114, item := room(0x50))
            guest.put(item + 0x44, model := room(0x30))
            guest.put(model + 0x20, MATERIALS)
            self.item, self.colors = item, [[(0,) * 4, (0,) * 4] for _ in range(MATERIALS)]

    def turn(self, angles):
        self.angles = angles
        guest.put(self.at + 0x60, *angles)

    def says(self, name):
        said = f"{name} {self.on}{hexes(self.place)}{hexes(self.angles)}{hexes(self.scale)}"
        if self.is_model:
            return said + f" {word(self.at + 0xF4):x}" + ("" if name == MODELS[0] else "".join(hexes(color) for one in self.colors for color in one))
        said, self.seen = f"{said} {self.emits} {self.ends} {self.seen}", 0
        return said


def enable():
    lasers.enable()
    if (its := lasers.named()) and guest.arg(3) & 1:
        its.seen = 1
    return 0


def turned():
    if (its := lasers.of(guest.arg(0))):
        given = guest.words(guest.arg(1), 3)
        if any(lasers.is_off(real(one), real(other)) for one, other in zip(its.angles, given)):
            its.turn(given)
    return 0


def restarts():
    if (its := lasers.of(guest.arg(0) - 0x14)):
        its.emits = its.seen = 1
    return 0


def switched():
    lasers.of(guest.arg(0)).switch(guest.arg(1) & 1)
    return 0


def of_item():
    return next(each for each in now["shown"][now["fx"]].values() if each.is_model and each.item == guest.arg(0))


def has_color():
    guest.put(guest.arg(3), *of_item().colors[guest.arg(1)][guest.arg(2)])
    return 1


def color():
    of_item().colors[guest.arg(1)][guest.arg(2)] = tuple(unit(each) for each in guest.words(guest.arg(3), 4))
    return 0


def rocks_color(gives):
    def tells():
        if guest.said(guest.arg(1)) != MATERIAL or guest.arg(2) != 1:
            raise SystemExit("another color of the rock")
        if gives:
            now["color"] = tuple(unit(each) for each in guest.words(guest.arg(3), 4))
        else:
            guest.put(guest.arg(3), *now["color"])
        return 1
    return tells


def shakes():
    name = guest.said(guest.arg(1))
    now["shaken"].add(name)
    out.append(f"shakes {name}{hexes(guest.words(guest.arg(2), 3))}")
    return 0


def goes_over():
    out.append(f"attacks another {uc.reg_read(S0):x} {guest.arg(2):x}")
    if guest.arg(1) != now["next"]:
        raise SystemExit("another attack begins")
    return 0


def made():
    if guest.said(guest.arg(2)) != "manicminerbotrock" or byte(guest.arg(3)) != 0x1F:
        raise SystemExit("a rock is made otherwise")
    entity, moves = room(0x1C8), room(0x360)
    guest.put(moves, now["table"], 0, entity)
    guest.put(entity + 0x148, moves)
    now["is"][moves] = now["every"]
    now["rocks"].append({"entity": entity, "moves": moves, "going": 0, "shooter": 0})
    return entity


def one(key, offset=0):
    return next(each for each in now["rocks"] if each[key] == guest.arg(0) - offset)


def in_the_way():
    """The line from 90 above it to as much below. The wall is as high as is said, and that is never above where a line begins."""
    x, y, z = (real(each) for each in guest.words(guest.arg(2), 3))
    if [bits(each) for each in (x, real(bits(y + 90)), z)] != list(guest.words(guest.arg(1), 3)) or guest.arg(3) or word(uc.reg_read(guest.arm.UC_ARM_REG_SP)) != 1:
        raise SystemExit("it is looked for something else in the rock's way")
    there, middle, top = now["wall"]
    return int(there and abs(x - real(middle)) < 60 and y - 90 < real(top))


def note(key):
    def tells():
        one("entity")[key] = guest.words(guest.arg(1), 3)
        return 0
    return tells


def goes():
    if guest.arg(0) == now.get("flying"):
        uc.mem_write(guest.arg(0) + 0x40, b"\1")
    else:
        one("entity")["going"] = 1
    return 0


def shoots():
    one("moves")["shooter"] = int(guest.arg(1) == now["own"])
    return 0


def hits():
    """As any other shot it stands where it hit if it ends there."""
    if now["ends"]:
        for i, each in enumerate(now["at"]):
            guest.put(now["flying"] + 0x70 + 0x10 * i, each)
    return now["ends"]


def damage():
    guest.put(guest.arg(1) + 0x38, bits(real(word(guest.arg(1) + 0x38)) - real(uc.reg_read(S0))))
    return 0


def loses():
    now["lost"] = uc.reg_read(S0)
    life = guest.arg(0)
    guest.put(life + 0x38, bits(max(0.0, real(word(life + 0x38)) - real(uc.reg_read(S0)))))
    return 0


def shows():
    out.append(f"shows '{guest.said(word(uc.reg_read(guest.arm.UC_ARM_REG_SP)))}'" + "".join(hexes(guest.words(guest.arg(i), 3)) for i in (1, 2, 3)))
    return 0


def hurts():
    hit = guest.arg(1)
    out.append(f"hurts by {int(word(hit + 8) == now['own'])} with {word(hit + 4):x} {word(hit + 0x64):x} {guest.said(hit + 0x68)}")
    return 1


def turns(on):
    def tells():
        guest.put(word(guest.arg(0) + 0x14) + 4, bits(1.0 if on else 0.0))
        out.append(f"head turned {'on' if on else 'off'}")
        return 0
    return tells


def is_turned(on):
    """As the control does: nothing if it is so already."""
    def tells():
        return turns(on)() if (real(word(word(guest.arg(0) + 0x14) + 4)) > 0) != on else 0
    return tells


STANDS = {0x1ED38C: lambda: int(guest.arg(0) == now["tree"] and guest.said(guest.arg(1)) in now["says"]), 0x1E1FF8: lambda: out.append(f"plays {guest.said(guest.arg(1))} {uc.reg_read(S0):x} {guest.arg(2):x}") or 1,
          0x1C5C40: enable, 0x57D998: turned, 0x57D530: turned, 0x581A78: lasers.told("scale", 0x14), 0x5801CC: lasers.told("scale", 0x14), 0x581568: restarts, 0x57D384: switched, 0x5E0E30: has_color, 0x5860A4: color,
          0x5E0D98: rocks_color(False), 0x586048: rocks_color(True), 0x26EFC0: shakes, 0x26F3C8: lambda: now["shaken"].discard(guest.said(guest.arg(1))) or 0, 0x27085C: lambda: int(guest.said(guest.arg(1)) in now["shaken"]),
          0x59C0BC: lambda: now["head"] if guest.said(guest.arg(1)) == "head" else 0, 0x259D48: lambda: now["within"], 0x103580: lambda: now["random"].pop(0) if now["random"] else 0, 0x3DAFF0: lambda: now["next"] if now["over"] else 0,
          0x325124: goes_over, 0x1C8540: made, 0x1D73E0: note("at"), 0x1D7200: note("angles"), 0x36B2B0: in_the_way, 0x1D71EC: goes, 0x1E9878: lambda: word(guest.arg(0) + 0x148), 0x2C0F78: loses, 0x19E80C: lambda: now["target"],
          0x345E24: lambda: 0, 0x36A820: lambda: 0, 0x36AF6C: hits, 0x36AA1C: lambda: 0, 0x36A724: lambda: 1, 0x36C9A8: lambda: 0,
          ON: is_turned(True), OFF: is_turned(False), ENDS: lambda: out.append("ends") or 0, SHOOTER: shoots, READY: lambda: 0, SHOWS: shows, LIFE_HIT: hurts}
sounds_noted.listen()
effects_noted.listen()
for each, its in STANDS.items():
    if each in guest.HOOKS:
        uc.hook_del(guest.HOOKS.pop(each))
    guest.CALLED[each] = its
    guest.HOOKS[each] = uc.hook_add(guest.UC_HOOK_CODE, guest.at_call, begin=each, end=each)


class Original(diggernaut_ai.Original):
    def __init__(self):
        super().__init__()
        for at, text in NAMES.items():
            guest.new_name(at, text.encode())
        for at, value in ((0x787914, (0, 0, 0)), (0x787938, (0, -1, 0)), (0x787980, (1, 0.35, 0.1, 0.66)), (0x787990, (1, 0, 0, 0.66)), (0x793A08, (1, 1, 1))):   # made as the game starts
            guest.put(at, *(bits(each) for each in value))
        uc.mem_write(0x706AF0, b"\x1F")              # how what is shot is made. The same
        e = self.entity
        guest.call(0x5172BC, own := room(0xD0))      # its settings
        for i, text in enumerate(("throws", "ends", "begins", "throwsleft", "endsleft", "begins", "throwsright", "endsright")):
            guest.new_name(own + 0x84 + 4 * i, text.encode())
        guest.call(0x4358B8, its := room(0x74))
        if word(its) != ROCKS:
            raise SystemExit("another attack is made")
        guest.put(its + 8, e, own, own)
        self.its_own, self.rocks = own, its
        self.acts, self.tree, self.model, self.fx, self.within, self.head, self.control = room(0x40), room(4), room(4), room(4), room(0x10), room(0x80), room(0x58)
        guest.put(self.acts + 0x30, self.tree)
        guest.put(self.acts + 4, listened := room(0xC))
        guest.put(listened, 0, 1000, self.acts)
        guest.put(e + 0x15C, self.acts)
        guest.put(self.head, table := room(0x80))
        guest.put(table + 0x60, ON, OFF)
        guest.put(self.head + 0x14, self.control)
        guest.put(self.head + 0x28, *(0,) * 21)
        guest.put(self.head + 0x74, bits(10), bits(10))
        guest.put(self.control + 4, 0)
        guest.put(self.part, table := room(0x100))
        guest.put(table + 0x88, ENDS)
        guest.put(e + 0x190, self.part)
        guest.put(self.life_of_her, table := room(0x100))
        guest.put(table + 0x8C, LIFE_HIT)
        guest.put(self.target + 0x12C, self.life_of_her)
        guest.put(self.target + 0x148, moves := room(0x100))
        self.her_moves = moves
        guest.put(rocks := room(0x140), *guest.words(ROCK + 8, 0x4E))
        guest.put(rocks + 0xF0, SHOOTER)
        guest.put(rocks + 0x104, READY)
        guest.put(rocks + 0x124, SHOWS)
        self.arenas = room(8), room(0x90), room(0x90)
        guest.put(self.arenas[0], *self.arenas[1:])
        guest.put(self.within + 8, 0, self.arenas[0])
        every = diggernaut_ai.alpha_ai.Every()
        now["is"].update({self.head: every, own: every})
        now.update(joints={}, says=set(), shaken=set(), head=self.head, within=self.within, next=room(0x10), over=0, rocks=[], table=rocks, every=every, own=e, tree=self.tree, fx=self.fx, wall=(0, 0, 0), color=(0,) * 4, random=[], target=0)

    @staticmethod
    def stand_at(entity, place):
        for i, each in enumerate(place):
            guest.put(entity + 0x70 + 0x10 * i, each)

    def says(self):
        for each in sorted(now["rocks"], key=lambda each: -each["going"]):
            its = each["moves"]
            at = f" {each['at'][0]:x} stands there" if each["going"] else hexes(each["at"])   # what stops it puts it there
            out.append(f"rock{at}{hexes(each['angles'])}{hexes(guest.words(its + 0x30, 3))} {word(its + 0x60):x} {word(its + 0x2C8):x} {byte(its + 0x34C)} {word(its + 0x350):x} {each['shooter']} {word(each['entity'] + 0x11C):x} {each['going']}")
        now["rocks"].clear()
        out.extend(sounds_noted.said() + effects_noted.said())
        a, h = self.rocks, self.head
        w = lambda at: f"{word(a + at):x}"   # noqa: E731
        heard = word(a + 0x68)
        out.append(f"is {w(0x14)} {word(a + 0x18)} {byte(a + 0x1C)} {w(0x20)} {w(0x24)}{hexes(guest.words(a + 0x28, 6))} {w(0x40)} {w(0x44)} {byte(a + 0x48)} {w(0x5C)} {w(0x60)} {byte(a + 0x64)} {int(heard and word(heard + 4) != 0)} {byte(a + 0x70)} {int(word(a + 0x58) != 0)}")
        out.append(f"head {word(self.control + 4):x}{hexes(guest.words(h + 0x28, 2))}{hexes(guest.words(h + 0x40, 6))} {word(h + 0x58):x}")
        for name in (*MODELS, *PARTICLES):
            if name in now["shown"][self.fx]:
                out.append(now["shown"][self.fx][name].says(name))
        out.append(f"random left {len(now['random'])}, shaken {int(SHAKES[0] in now['shaken'])} {int(SHAKES[1] in now['shaken'])}")

    def says_rock(self):
        r = self.rock
        out.extend(effects_noted.said())
        out.append(f"rock {byte(r + 0x34C)} {word(r + 0x350):x} {word(r + 0x354):x} {word(r + 0x358):x} {byte(now['flying'] + 0x40)} color{hexes(now['color'])}")
        uc.mem_write(now["flying"] + 0x40, b"\0")

    def do(self, what, *given):
        its, e, own = self.rocks, self.entity, self.its_own
        if what == "new":
            guest.put(0x78E4AC + 0x19C, given[0])
            guest.put(0x77B080 + 0x6C, given[1])
            now["shown"] = {self.fx: {name: Effect(i < 3) for i, name in enumerate((*MODELS, *PARTICLES)) if i < 3 or not given[2] >> i - 3 & 1}}
        elif what == "settings":
            guest.put(own + 0xA4, given[0])
            uc.mem_write(own + 0xB4, bytes([given[1]]))
            for at, value in zip((0xA8, 0xAC, 0xB0, 0xB8, 0xBC, 0xC0), given[2:]):
                guest.put(own + at, value)
        elif what == "around":
            does, there, model, fx, left, right, now["over"] = given[:7]
            now["says"] = {each for i, each in enumerate(TAGS) if does >> i & 1}
            now["target"] = self.target if there else 0
            guest.put(e + 0x160, self.model if model else 0)
            guest.put(e + 0x194, self.fx if fx else 0)
            uc.mem_write(self.its + 0xB1C, bytes([left, right]))
            self.stand_at(e, given[7:10])
            guest.put(e + 0x11C, given[10])
            self.stand_at(self.target, given[11:14])
            guest.put(self.her_moves + 0x9C, given[14])
            now["joints"][self.model, "C02_HeadRing_SKN"] = (*given[15:], 0, 0, 0, bits(1))
        elif what == "arena":
            guest.put(self.within + 8, given[0])
            guest.put(self.arenas[1] + 0x78, *given[1:])
            uc.mem_write(self.arenas[1] + 0x8E, b"\0")
        elif what == "is":
            guest.put(its + 0x28, *given[len(FIELDS):])
            for (at, size), value in zip(FIELDS, given[:len(FIELDS)], strict=True):
                uc.mem_write(its + at, value.to_bytes(size, "little"))
        elif what == "shaken":
            now["shaken"] = {each for i, each in enumerate(SHAKES) if given[0] >> i & 1}
        elif what in ("begins", "ends", "throws", "step", "ended"):
            first, given = (given[0], given[1:]) if what in ("step", "ended") else (0, given)
            now["wall"], now["random"] = given[:3], list(given[3:])
            if what == "ended":
                action = room(0x28)
                guest.new_name(action + 0x20, first.encode())
                guest.put(ended := room(8), 1, action)
                guest.call(0x433838, its, ended)
                out.append(f"stays {uc.reg_read(guest.R[0]) & 0xFF}")
            elif what == "step":
                uc.reg_write(S0, first)
                guest.call(0x43498C, its)
            else:
                guest.call({"begins": 0x435674, "ends": 0x434840, "throws": 0x4343F4}[what], its)
            out[:] = [each for each in out if each not in ("listens", "no longer") and not each.startswith("faces")]   # `attack` says that, too
            self.says()
        elif what == "rock":
            effect, above, flash, has, *color, drift, life, can, floor, flashes, flashed = given
            entity, r, settings, lives, enemy, model, held = room(0x1C8), room(0x35C), room(0x7C), room(0xC8), room(0x100), room(0x40), room(0x100)
            guest.put(r, now["table"], 0, entity)
            guest.new_name(settings + 0x74, b"bursts" if effect else b"")
            guest.put(settings + 0x78, above)
            guest.put(r + 0x348, settings)
            guest.put(enemy + 0x28, one := room(0x70))
            guest.put(one + 0x64, flash)
            guest.put(model + 0x30, held)
            guest.put(held + 0xF0, room(4))
            for at, part, bit in ((0x12C, lives, 1), (0x138, enemy, 2), (0x160, model, 4)):
                guest.put(entity + at, part if has & bit else 0)
            guest.put(entity + 0x11C, drift)
            guest.put(lives + 0x38, life)
            uc.mem_write(r + 0x34C, bytes([can]))
            guest.put(r + 0x350, floor, flashes, flashed)
            uc.mem_write(entity + 0x40, b"\0")
            self.rock, self.rocks_life = r, lives
            now.update(flying=entity, color=tuple(color))
        elif what == "breaks":
            going, x, y, z, harm, says, *contact = given
            uc.mem_write(now["flying"] + 0x40, bytes([going]))
            self.stand_at(now["flying"], (x, y, z))
            hit = room(0x80)
            guest.put(hit + 4, harm)
            guest.put(hit + 0x28, *contact)
            guest.put(hit + 0x50, says)
            guest.call(0x3F3910, self.rock, hit)
            out.append(f"breaks {int(uc.reg_read(guest.R[0]) == 1)}, {word(self.rocks_life + 0x38):x}")
            self.says_rock()
        elif what == "goes":
            uc.mem_write(now["flying"] + 0x40, bytes([given[0]]))
            self.stand_at(now["flying"], given[1:])
            uc.reg_write(S0, bits(1 / 30))
            guest.call(0x3F3AB4, self.rock)
            self.says_rock()
        elif what == "flashes":
            uc.reg_write(S0, given[0])
            guest.call(0x3F3CE4, self.rock)
            self.says_rock()
        elif what == "hits":
            again, *at = given
            now["at"], now["ends"] = at[:3], 1
            self.stand_at(now["flying"], at[3:])
            for i in range(again + 1):
                now["ends"] = int(i == 0)
                guest.call(0x3F3BF8, self.rock, 0, 0)
                out.append(f"ends {uc.reg_read(guest.R[0])}")
                if i < again:
                    effects_noted.said()
            self.says_rock()
        elif what == "renewed":
            guest.call(0x3F3BB4, self.rock)
            self.says_rock()
        elif what == "made":
            guest.put(made := room(0x35C), ROCK + 8)
            uc.mem_write(made + 0x33D, b"\1")
            guest.call(0x3F3770, made)
            guest.call(0x3F3DA8, made)
            out.append(f"starts {byte(made + 0x33D)} begins {word(made + 0x340):x}")
        done = out[:]
        out.clear()
        return done


def requests(rng):
    a = rng.choice
    most = lambda yes=8: int(rng.random() * 100 < 100 - yes)   # noqa: E731
    u = lambda least, highest: bits(rng.uniform(least, highest))   # noqa: E731
    randoms = lambda: [rng.randrange(1 << 31) for _ in range(20)]   # noqa: E731

    def joint():
        angle, tilt = rng.uniform(-4, 4), a((0, 0, rng.uniform(-1, 1)))
        s, c, st, ct = math.sin(angle), math.cos(angle), math.sin(tilt), math.cos(tilt)
        rows = (c * ct, -s, c * st), (s * ct, c, s * st), (-st, 0, ct)
        return [bits(each) for row, middle in zip(rows, (rng.uniform(-300, 300), rng.uniform(-100, 400), a((0, 0, rng.uniform(-50, 50))))) for each in (*row, middle)]

    yield "new", u(1, 200), a((bits(1), u(0.2, 1))), a((0, 0, 0, 1, 2, 3))
    yield "shaken", 0
    for _ in range(12):
        waves, apart, hurts, prepares = rng.randrange(1, 5), a((125.0, 125.0, 40.0, rng.uniform(16, 200))), a((1.0, 0.1, rng.uniform(0.05, 1))), a((4.0, 0.5, 0.1, rng.uniform(0.05, 5)))
        yield "settings", waves, most(20), bits(a((2.7, 1.0, rng.uniform(0.1, 3)))), bits(apart), u(100, 900), bits(a((550, rng.uniform(100, 2000)))), bits(prepares), bits(hurts)
        left, right, top, floor = rng.uniform(-1500, -1000), rng.uniform(1000, 1500), rng.uniform(300, 900), rng.uniform(-900, -100)
        yield "arena", a((1, 1, 1, 1, 1, 1, 1, 0, 2)), *(bits(each) for each in (left, floor, right, top))
        lowest = real(bits(top + 160.715 + apart)) - apart
        wall = lambda: (int(rng.random() < 0.3), u(left, right), bits(lowest + rng.uniform(-80, 80)))   # noqa: E731, never above where a rock's line begins

        stands = [0.0] * 3

        def around(does, near=0.4):
            at = rng.uniform(-900, 900), rng.uniform(-300, 300), 0.0
            hers = [at[0] + rng.uniform(-900, 900), at[1] + rng.uniform(-300, 300), a((0.0, 0.0, 20.0))]
            if rng.random() < near:                  # about where it aims as it begins
                hers[:2] = at[0] + rng.uniform(-40, 40), at[1] + 100 + rng.uniform(-40, 40)
            stands[:] = hers
            lost = a((0, 0, 0, 0, 1, 2))
            return ("around", does, most(5), most(5), most(4), lost & 1, lost >> 1, a((0, 1)), *(bits(each) for each in at), a((bits(1), u(0.2, 1))), *(bits(each) for each in hers), a((0, 0, 0, bits(0.05), bits(0.1), bits(300), u(0, 1))), *joint())
        yield around(3)
        yield "begins", *wall()
        yield "shaken", a((0, 0, 1, 2, 3))
        if most(20):
            yield "throws", *wall(), *randoms()
        for _ in range(4):                           # as it goes on by itself
            yield around(a((3, 3, 3, 1, 2, 0)))
            for _ in range(rng.randrange(4, 14)):
                yield "step", a((bits(1 / 30), bits(1 / 60), u(0.001, 0.3))), *wall(), *randoms()
                if rng.random() < 0.1:
                    yield "shaken", a((0, 1, 2, 3))
            yield "ended", a(("throws", "throwsleft", "throwsright", "ends", "relax")), *wall(), *randoms()
        for _ in range(8):                           # and from whatever may be
            yield around(a((3, 3, 1, 2, 0)))
            burns, before = a(((0, 0), (0, 0), (0, u(0.001, prepares)), (0, u(0.001, 0.05)), (u(0.001, 1), 0), (u(0.001, 0.05), 0)))
            yield ("is", a((bits(-1), bits(-1), u(0.001, 0.06), u(0.1, 3))), rng.randrange(5), a((0, 1)), a((0, bits(0.5), u(0.4, 5), u(0.6, 5))), a((0, 0, bits(0.0005), u(0, 5))), burns, before, a((0, 0, 1)), a((0, u(0, 0.7))),
                   a((0, u(0, 5))), int(rng.random() < 0.15), a((0, 1)),
                   *(bits(each + rng.uniform(-how, how)) for how in (a((5, 20, 60, 400)),) for each in stands), *(bits(rng.uniform(-how, how)) for how in (a((0, 30, 400)),) for _ in range(3)))
            yield "shaken", a((0, 1, 2, 3))
            for _ in range(3):
                yield "step", a((bits(1 / 30), bits(1 / 60), u(0.001, 0.1))), *wall(), *randoms()
            yield "ended", a(("throws", "throws", "throwsleft", "throwsright", "ends", "relax")), *wall(), *randoms()
        as_before = rng.getstate()                   # so that what follows is drawn as without these
        for _ in range(3):                           # its laser burns down after the last wave, and the next would come soon or not
            yield around(3)
            yield ("is", bits(a((-1, 0.3, 0.499, 0.5, 0.51, 1, 2.5))), waves, 0, bits(1.0), 0, u(0.001, 0.03), 0, 0, 0, 0, 0, 0, *(bits(each + rng.uniform(-20, 20)) for each in stands), 0, 0, 0)
            yield "step", bits(1 / 30), *wall(), *randoms()
            yield "step", bits(1 / 30), *wall(), *randoms()
        rng.setstate(as_before)
        yield "ends", *wall()
        yield ("made",)
        for _ in range(12):
            floor = rng.uniform(-900, 900)
            above = a((30.0, rng.uniform(-50, 100)))
            yield ("rock", most(15), bits(above), bits(a((0.05, rng.uniform(0.01, 0.1)))), a((1, 5, 5, 5, 7, 7, 4, 0)), *(u(0, 1) for _ in range(4)), a((bits(1), u(0.2, 1))), bits(a((1, 20, rng.uniform(1, 100)))), most(20), bits(floor),
                   a((0, 0, u(0.001, 0.15))), a((0, u(0, 0.15))))
            place = lambda: (u(-900, 900), bits(floor + above + a((rng.uniform(-60, 60), 0.0))), a((0, u(-50, 50))))   # noqa: E731
            for _ in range(rng.randrange(1, 4)):
                yield ("breaks", int(rng.random() < 0.1), *place(), bits(a((1, 10, 30, 100))), a((0x20, 0x20, 0)), *(u(-900, 900) for _ in range(3)), *(u(-1, 1) for _ in range(3)))
                for _ in range(rng.randrange(5)):
                    yield "flashes", a((bits(1 / 30), bits(1 / 30), u(0.001, 0.1)))
            yield "goes", int(rng.random() < 0.1), *place()
            yield "hits", a((0, 1)), *(u(-900, 900) for _ in range(3)), *place()
            yield ("renewed",)


def main():
    rng = random.Random("diggernaut_rocks")
    lasers.ours = subprocess.Popen([os.environ["MSR_PROGRAM"]], stdin=subprocess.PIPE, stdout=subprocess.PIPE, text=True)
    count, before = 0, ""
    for _ in range(12):
        theirs = Original()
        for line in requests(rng):
            wanted, got = theirs.do(*line), lasers.send(*line)
            count += 1
            is_now = next((each.split() for each in wanted if each.startswith("is ")), None)
            found.update([line[0]] + [" ".join(each.split()[:2]) for each in wanted if each.split()[0] in ("shakes", "plays", "attacks", "head", "sound", "stops", "fired", "hurts", "breaks", "shows", "ends")]
                         + ["rock"] * any(each.startswith("rock ") and len(each.split()) > 14 for each in wanted) + ["rock gone"] * any(each.startswith("rock ") and len(each.split()) == 17 and each.endswith(" 1") for each in wanted)
                         + (["prepares"] * (is_now[13] != "0") + ["burns"] * (is_now[12] != "0") + ["over"] * (is_now[17] == "1") if is_now else []))
            if wanted != got:
                wrong = next((n for n, (one, two) in enumerate(zip(wanted, got)) if one != two), min(len(wanted), len(got)))
                raise SystemExit(f"request {count}: {line} after {before}, line {wrong}\n  original " + "\n           ".join(wanted[max(0, wrong - 2):wrong + 3]) + "\n  ours     " + "\n           ".join(got[max(0, wrong - 2):wrong + 3]))
            before = line
    print(dict(found)) if os.environ.get("MSR_SAY") else None
    for case in ("rock", "rock gone", "prepares", "burns", "over", *(f"shakes {each}" for each in SHAKES), *(f"plays {each}" for each in ("throws", "throwsleft", "throwsright", "ends", "endsleft", "endsright")), "attacks another", "head turned",
                 "hurts by", "breaks 0,", "breaks 1,", "shows ''", "ends 0", "ends 1", "fired bursts", f"fired {NAMES[0x732C18]}", "stops 3dcccccd"):
        if not found[case] >= 15:
            raise SystemExit(f"hardly any case of {case}: {found[case]}")
    print(f"{count} requests alike, {found['rock']} waves of rocks, {found['hurts by']} times burned")


if __name__ == "__main__":
    main()
