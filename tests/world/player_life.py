#!/usr/bin/env python3
"""Samus's life part, ours (src/game/world/player_life.h) against the original's (0x382AFC): a hit (0x384C94) with her suits, the game's modes, the time in which nothing can hurt
her and who it is from; how life is set and kept in her inventory with her tanks (0x3840C4, 0x382A84); her end at once (0x385CE0); her step, reset and what shots ask (0x38402C,
0x383424, 0x383624, 0x3832E4, 0x385D90); that she is turned to who hit her and thrown back, with the action for it (0x3B68D8, 0x38493C, 0x383648, 0x2DEB50, 0x3B6950, 0x203F04); how
she flashes (0x382CBC, 0x382CF0, 0x382BBC, 0x383114, 0x3831C4), by the two colors that her suit gets; and the harm that a trigger's condition does (0x202CF0), at once and growing, or killing. After each request all that the part keeps is
compared, with the inventory, the hit, her speed, where she looks, the colors of both players' models and whether a random number was drawn.
Of a ball in its Spider Boost whoever hits it is hit back: with what, and what becomes of the hit by the answer. And her death (0x383D14) and coming alive (0x384094): the action for it, what her movement and the scripts are told, and that nothing hurts her from then on in the game itself.

Stood in for: the action's tags (0x1ED38C), that she plays "crouch2mb" (0x19E888), that she is asked to become the ball (0x1F2074), the inventory's own work (0x1A9FE0, 0x1C895C, 0x368CD8), her movement's stop and its changes of ground, whether it
keeps her angles, the turning itself (0x1D7200), what the gun gives up (0x2AB1A0), the start of an action (0x1E1FF8), the materials that get the colors (0x404920), a script's call (0x18406C), whether the mode INGAME is there (0x1A5608) and what her movement does when she dies or lives again. Her
Reserve Tank of energy (0x382A18) is as tanks_noted.py has it: it fills her up within the hit, so that all that follows in it finds her alive. What a blow of hers keeps off is asked (0x3099DC), and that the blow answers then is only noted
(0x308D14): `melee_hits` has both. Left out, as in ours: her abilities (0x5A99A4, 0x270C60, 0x2711DC), the ball (0x19E888; and 0x1BECA4, which ours has and nothing here checks),
the camera's shaking (0x26EFC0), whoever else is told,
and of her death the gun's charge (0x2A7CE4), what is shown of it (0x24F68C) and a boss's lists (0x3A3984). Run by the test ledger (docs/testing.md), which sets MSR_PROGRAM."""
import collections
import os
from pathlib import Path
import random
import struct
import subprocess
import sys

sys.path.insert(0, str(Path(__file__).resolve().parent))
import effects_noted  # noqa: E402
import life as base  # noqa: E402
import panels_noted  # noqa: E402
import sounds_noted  # noqa: E402
import tanks_noted  # noqa: E402
from life import bits, byte, guest, out, room, uc, word  # noqa: E402

NAMES = {0x708428: b"grapplebeam", 0x708578: b"Ignore Impact", 0x7085A4: b"Ignore Reaction", 0x7085A8: b"Ignore Rotate To Damage", 0x708010: b"Climbing", 0x75E984: b"Convert To Mb On Damage",
         0x7086CC: b"ITEM_GRAVITY_SUIT", 0x708708: b"ITEM_VARIA_SUIT", 0x708120: b"CurrentTanks", 0x70889C: b"Melee Damage", 0x708894: b"Melee", 0x708494: b"Hang", 0x707E58: b"Attack",
         0x707F98: b"Cant Be Blocked With Melee", 0x70824C: b"EnergyShield", 0x7049F8: b"", 0x708230: b"", 0x75E790: b"levels/spikes_pain_01.wav", 0x75E794: b"levels/spikes_pain_02.wav"}
ITEMS = {guest.hash_of(name.encode()): name for name in ("ITEM_CURRENT_LIFE", "ITEM_MAX_LIFE")}
STOPS, GROUND, AIR, ALIVE, KEEPS, DEAD, HEARS, STRUCK, TOLD = (guest.RETURN + 0x920 + 4 * i for i in range(9))
GAME = {"fusion": 0x1859, "hard": 0x185B}
found = collections.Counter()


def keeps():
    base.amounts[ITEMS[guest.arg(1)]] = uc.reg_read(base.S0)
    return 0


def tells():
    return base.say(" ".join(["tells"] + [guest.text_at(guest.arg(i)).decode() for i in range(3)]))


BALLS = random.Random("balls")                # whether it is the ball, and to which sides it is deaf


def shown():
    seconds, updater, first, second = uc.reg_read(base.S0), guest.arg(0), guest.arg(1), guest.arg(2)
    assert seconds == bits(-1)
    colors[updater] = [min(max(each, 0), 1) for at in (first, second) for each in struct.unpack("<4f", uc.mem_read(at, 16))]
    return 0


def faces():
    uc.mem_write(guest.arg(0) + 0xA4, bytes(uc.mem_read(guest.arg(1), 12)))
    return 0


def starts():
    return base.say(f"plays {guest.said(guest.arg(1))} {uc.reg_read(base.S0):x} {guest.arg(2):x} {guest.arg(3)}")


def after(seed):
    guest.call(0x101000 | 1, seed)
    return [guest.call(0x103580 | 1) or uc.reg_read(guest.R[0]) for _ in range(9)]


drawn = [after(seed) for seed in (8, 1, 2, 3, 4, 5, 6, 7)]                # each time another, so that each of two sounds is asked for


def ignores():
    assert guest.arg(1) == 1 and guest.arg(2) == 0
    scene["ignores"] = 1
    return 0


def becomes_ball():
    scene["ball"] = 1 + guest.arg(1) + 2 * guest.arg(2)
    return 0


def draws():
    return base.say("draws", drawn[0][out.count("draws")])


colors, scene = {}, {"keeps": 0, "ingame": 0, "melee": 0}
NOTHING = (0x5A99A4, 0x5ACD34, 0x1C84BC, 0x2711DC, 0x1BECA4, 0x26EFC0, 0x125F0C, 0x307608, 0x6B2694, 0x6B29DC, 0x2A7CE4, 0x24F68C, 0x3A3984)
STANDS = {each: lambda: 0 for each in NOTHING} | {
    0x19E888: lambda: int(guest.arg(1) == 0x7080F8 and "crouch2mb" in base.tags), 0x1F2074: becomes_ball,
    0x1A9FE0: keeps, 0x18406C: tells, 0x1A5608: lambda: scene["ingame"], ALIVE: lambda: base.say("lives again"), DEAD: lambda: base.say("is dead"), HEARS: lambda: base.say(f"hears {guest.arg(0)}", 1),
    TOLD: lambda: base.say(f"told of the hit {byte(guest.arg(1))}", 1),
    STRUCK: lambda: struck(), 0x1A4D30: lambda: scene["menu"], 0x145164: ignores, 0x404920: shown, 0x1D7200: faces, 0x1E1FF8: starts, 0x1EB828: lambda: 1,
    0x2A89AC: lambda: scene.update(gun=f" no more {guest.said(guest.arg(1))}") or 0, 0x270C60: lambda: scene["melee"], 0x308D14: lambda: base.say("strikes back"),
    0x2AB1A0: lambda: 0, KEEPS: lambda: scene["keeps"], 0x103580: draws,
    STOPS: lambda: base.say(f"stops {guest.arg(1)}"), GROUND: lambda: base.say("ground"), AIR: lambda: base.say("air")}
for at, its in STANDS.items():
    if at in guest.HOOKS:
        uc.hook_del(guest.HOOKS.pop(at))
    guest.CALLED[at] = its
    guest.HOOKS[at] = uc.hook_add(guest.UC_HOOK_CODE, guest.at_call, begin=at, end=at)
base.player = 0


def struck():
    """0x8C of the other's life: what a ball in its Spider Boost gives back."""
    by = guest.arg(1)
    base.say(f"struck {word(by + 4):x} {word(by + 0x64):x} {word(by + 0x74)} {word(by + 0x50):x} " + " ".join(f"{each:x}" for each in guest.words(by + 0x28, 6)) + f" {int(word(by + 8) == scene['who'])} {int(word(by + 0x20) == scene['box'])} {word(by + 0x54)}")
    return scene["answers"]


effects_noted.listen()
sounds_noted.listen()
panels_noted.listen()
tanks_noted.listen()
uc.hook_add(guest.UC_HOOK_CODE, lambda *_: out.append(f"lost all of {uc.reg_read(base.S0):x}") and None, begin=0x382A18, end=0x382A18)   # and goes on


class Original:
    def __init__(self):
        guest.begin()
        panels_noted.begin()
        guest.call(0x648A90)                                          # the colors, among others
        for at, text in (base.NAMES | NAMES).items():
            guest.new_name(at, text)
        uc.mem_write(guest.GAME, bytes(0x1C00))
        tanks_noted.begin()
        listeners = room(8)                                           # two who hear of it when her energy changes
        for i in range(2):
            guest.put(listeners + 4 * i, room(12))
            guest.put(word(listeners + 4 * i), 0, i + 1, HEARS)
        guest.put(guest.GAME + 0x16B0, listeners, 2, 2)
        guest.put(guest.GAME + 0x1750, told := room(8), 1, 1)         # and one who hears of each hit that takes some
        guest.put(told, told_one := room(12))
        guest.put(told_one, 0, 3, TOLD)
        guest.put(0x79B174 + 0x38, bits(0.75), bits(0.5), bits(2), bits(1.5), bits(100))
        guest.put(0x76F320, room(0xC70))
        self.entity, self.moves, self.items, self.animation, self.other, self.other_life = (room(size) for size in (0x1C8, 0xC00, 0x64, 0x40, 0x1C8, 0xC0))
        guest.put(guest.GAME + 0xF0, first := room(12))               # by which her Varia Suit is found, where a tank helps in the heat only with it
        guest.put(first + 8, self.entity)
        self.part = guest.call(0x382AFC, 0) or uc.reg_read(guest.R[0])
        guest.put(self.part + 8, self.entity)
        guest.new_name(self.entity + 0x3C, b"Samus")
        guest.put(self.part + 0x28, room(0x60))
        table = room(0x200)
        guest.put(self.moves, table)
        for offset, at in ((0xCC, STOPS), (0x104, GROUND), (0x88, AIR), (0x14C, ALIVE), (0x150, DEAD), (0x164, 0x5A9AD4), (0x148, 0x203F04), (0x94, KEEPS)):
            guest.put(table + offset, at)
        guest.put(self.moves + 8, self.entity)
        guest.put(self.entity + 0x15C, self.animation)
        self.action, self.melee = room(0xD4), room(0xD4)
        guest.put(self.melee + 8, self.entity)
        self.held = room(12)
        guest.put(self.held, 0, 100, self.melee)
        self.ice = room(0xA0)
        self.gun, self.looks, self.others_looks, self.box = room(0x150), room(0x320), room(0x320), room(0x90)
        colors.clear()
        guest.put(self.animation + 0x30, room(0x100))
        guest.put(self.entity + 0xBC, 1)
        guest.put(self.other + 0xBC, 1)
        guest.put(self.other + 0x5C, room(0x40))
        uc.mem_write(0x799F68, bytes(uc.mem_read(guest.name(b"collidertrigger"), guest.NAME)))   # the text's own object
        base.amounts.clear()
        guest.put(self.other_life, calls := room(0x100))
        guest.put(calls + 0x8C, STRUCK)
        scene.update(who=self.entity, box=self.box, answers=0)
        self.input, scene["menu"] = room(0xC40), room(0x2990)

    slot = base.Original.slot
    stream = base.Original.stream

    def do(self, what, *given):
        part, entity, answer = self.part, self.entity, None
        if what in ("hit", "trigger"):
            drawn.append(drawn.pop(0))
        scene["melee"] = self.melee
        guest.put(part + 0xE0, self.held)
        if what == "around":
            how, *amounts, tags = given
            base.tags.clear(), base.tags.update(each for bit, each in enumerate(TAGS) if tags >> bit & 1)
            base.amounts.clear()
            base.amounts.update({name: value for bit, (name, value) in enumerate(zip(HAS, amounts)) if how >> bit & 1})
            guest.put(entity + 0x18C, self.items if how & 16 else 0)
            for offset in (0x148, 0x14C, 0x150, 0x154):
                guest.put(entity + offset, self.moves if how & 32 and offset != (0x150 if how & 4096 else 0x154) else 0)
            uc.mem_write(self.input + 0xC30, bytes([how >> 13 & 1, how >> 14 & 1]))
            guest.put(entity + 0x13C, self.input if how & 32 else 0)
            guest.put(self.moves + 0x128, bits(1), bits(2), bits(3))
            uc.mem_write(self.moves + 0x81, bytes([how >> 6 & 1]))
            uc.mem_write(self.moves + 0x1B0, bytes([how >> 7 & 1]))
            uc.mem_write(guest.GAME + 0x1859, bytes([how >> 8 & 1]))
            uc.mem_write(guest.GAME + 0x185B, bytes([how >> 9 & 1]))
            guest.put(self.other + 0x12C, self.other_life if how & 1024 else 0)
            uc.mem_write(self.other_life + 0x51, bytes([1 + (how >> 11 & 1)]))
        elif what == "scene":
            how, x, y, angle, left, right, *impacts = given
            guest.new_name(word(self.other + 0x5C) + 0x38, b"collidertrigger" if how & 1 else b"other")
            scene["keeps"], scene["ingame"] = how >> 1 & 1, how >> 7 & 1
            guest.put(entity + 0x1A8, self.gun if how & 4 else 0)            # her aim, of which only the entity is asked
            guest.put(self.gun + 8, entity)
            guest.put(entity + 0x1A4, self.gun if how & 4 else 0)
            uc.mem_write(self.gun + 0xAC, b"\1")
            guest.put(entity + 0x160, self.looks if how & 8 else 0)
            guest.put(self.other + 0x160, self.others_looks if how & 64 else 0)
            guest.new_name(part + 0xB4, b"hurt" if how & 16 else b"")
            guest.new_name(part + 0xC4, b"hard" if how & 32 else b"")
            guest.new_name(part + 0xB8, b"dead" if how & 256 else b"")
            guest.new_name(part + 0xDC, b"burst" if how & 512 else b"")
            guest.put(entity + 0x11C, bits(0.4 if how & 1024 else 1))
            guest.put(self.other + 0x70, x)
            guest.put(self.other + 0x80, y)
            guest.put(entity + 0xA4, 0, angle, 0)
            guest.put(self.box + 0x78, left, 0, right, 0)
            guest.put(self.moves + 0x224, *impacts)
        elif what == "hers":
            tanks_noted.take(*given)
        elif what == "boost":                                       # she is a ball that shoots off; the other's answer, and on what layers it is
            uc.mem_write(part + 0xE4, bytes([given[0]]))
            scene["answers"] = given[1]
            uc.mem_write(self.box + 0x88, struct.pack("<H", given[2]))
        elif what == "flash":
            guest.put(part + 0xE8, *given)
        elif what == "poke":
            for offset, value in zip((0x34, 0x38, 0x3C, 0x40, 0x44, 0x48, 0x4C, 0x50, 0x51, 0xC0, 0xD8), given):
                uc.mem_write(part + offset, bytes([value]) if offset in (0x40, 0x48, 0x50, 0x51) else struct.pack("<I", value))
        elif what == "hit":
            how, damage, kinds, says, x, impact = given
            hit = room(0x80)
            guest.put(hit + 0x34, bits(0.6), bits(-0.8), bits(0.25))
            guest.put(hit + 4, damage, self.other if how & 16 else 0)
            uc.mem_write(hit + 0xC, bytes(how >> bit & 1 for bit in range(4)))
            uc.mem_write(hit + 0x1C, bytes([how >> 5 & 1]))
            guest.put(hit + 0x28, x, bits(5), bits(6))
            guest.put(hit + 0x50, says)
            guest.put(hit + 0x58, guest.name(b"own" if how & 64 else b""), guest.name(b""))
            uc.mem_write(hit + 0x10, bytes([how >> 7 & 1]))
            guest.put(hit + 0x54, self.box if how & 256 else 0)
            guest.put(hit + 0x64, kinds)
            guest.put(hit + 0x74, impact)
            guest.put(self.other + 0x15C, self.animation)
            guest.put(self.other + 0x1B4, self.ice if how & 512 else 0)
            uc.mem_write(self.ice + 0x44, bytes([how >> 9 & 2]))
            scene["gun"] = ""
            answer = f"{self.slot(0x8C, hit)} {word(hit + 4):x} {byte(hit + 0x11)}" + scene["gun"]
            guest.put(self.other + 0x15C, 0)
            guest.put(self.other + 0x1B4, 0)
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
        elif what == "flashes":
            uc.reg_write(base.S0, given[0])
            guest.call(0x382CBC, part, given[1])
        elif what in ("life", "most", "step"):
            uc.reg_write(base.S0, given[0])
            self.slot({"life": 0x80, "most": 0x84, "step": 0x54}[what], *(given[1:2] if what == "life" else []))
        elif what == "die":
            self.slot(0x88, given[0], 0)
        elif what == "reset":
            had = word(entity + 0x15C), word(entity + 0x1A8)
            guest.put(entity + 0x15C, 0)
            guest.put(entity + 0x1A8, 0)
            self.slot(0x4C, 0)
            guest.put(entity + 0x15C, had[0])
            guest.put(entity + 0x1A8, had[1])
        elif what == "renew":
            self.slot(0x34)
        elif what in ("level", "ends", "plays"):
            self.slot({"level": 0x50, "ends": 0x60, "plays": 0x3C}[what], self.other if given and given[0] else 0)
        elif what == "lets":
            answer = self.slot(0x90, 0, given[0], 0)
        elif what == "tanks":
            call = room(0x34)
            guest.new_name(call + 4, b"CurrentTanks")
            uc.mem_write(call + 8, bytes(uc.mem_read(self.stream(b""), 0x24)))
            guest.call(0x1D1240, call + 8, 0, 0)
            answer = f"{self.slot(0x6C, call)} {bytes(uc.mem_read(word(call + 0x1C), 4)).hex()}"
        if draws := out.count("draws"):                          # ours says it at the end
            out[:] = [each for each in out if each != "draws"] + [f"draws {draws}"]
        out.extend(effects_noted.said())
        heard = sounds_noted.said()
        found.update(each.split()[1].split("/")[-1] for each in heard if each.startswith("sound "))
        out.extend(heard)
        if answer is not None:
            out.append(f"answers {answer}")
        w = lambda offset: f"{word(part + offset):x}"            # noqa: E731
        out.append(f"part {w(0x34)} {w(0x38)} {w(0x3C)} {byte(part + 0x40)} {w(0x44)} {byte(part + 0x48)} {w(0x4C)} {byte(part + 0x50)} {byte(part + 0x51)} {w(0x54)} {w(0x58)} "
                   f"{w(0x98)} {w(0x9C)} {w(0xA0)} {w(0xC0)} {w(0xCC)} {w(0xD0)} {w(0xD4)} {w(0xD8)} "
                   f"{w(0xE8)} {w(0xEC)} {w(0xF0)} {w(0xF4)}")
        out.append(f"looks {word(entity + 0xA8):x} {byte(self.moves + 0x81)} {byte(self.gun + 0xAC)}")
        for each in (self.looks, self.others_looks):
            out.append("colors " + " ".join(f"{bits(one):x}" for one in colors.get(each, [0] * 8)))
        out.append(" ".join(["speed"] + [f"{word(self.moves + 0x128 + 4 * i):x}" for i in range(3)] + [f"{base.amounts[name]:x}" if name in base.amounts else "-" for name in HAS[:2]]))
        found["becomes the ball"] += "ball" in scene
        done = [*out, f"ball {scene.pop('ball', 0)}", f"ignores {scene.pop('ignores', 0)}", panels_noted.said(), tanks_noted.said()]
        out.clear()
        return done


HAS = ("ITEM_CURRENT_LIFE", "ITEM_MAX_LIFE", "ITEM_VARIA_SUIT", "ITEM_GRAVITY_SUIT")
TAGS = ("Ignore Impact", "Ignore Reaction", "Ignore Rotate To Damage", "Climbing", "Ignore Damage", "Ignore Death", "Melee Damage", "Attack", "Convert To Mb On Damage", "crouch2mb")
SIDE = 0x3FC90FDB
NAN, LEAST = 0x7FC00000, 0x34000000
KINDS = [1 << i for i in (0, 11, 16, 16, 16, 17, 18, 19, 21, 23, 25)]


def requests(rng, others):
    a, f = rng.choice, lambda *values: bits(rng.choice(values))
    yield ("around", a((3, 3, 0, 2)) | a((0, 0, 4, 8, 12)) | a((16, 16, 0)) | a((32, 32, 32, 0)) | rng.randrange(4) << 6 | a((0, 0, 256, 512, 768)) | a((0, 1024, 3072)) | BALLS.choice((0, 0, 0x1000, 0x3000, 0x5000, 0x7000, 0x7000)),
           f(99, 45.5, 0, 250), f(99, 199, 299), f(1, 1, 0), f(1, 1, 0), (1 << rng.randrange(6) if rng.random() < 0.35 else 0) | a((0, 0, 192, 192, 64)) | (others.random() < 0.15) << 8 | (others.random() < 0.1) << 9)
    yield ("poke", f(99, 199, 299), a((bits(99), bits(99), bits(150.5), bits(20), bits(8), 0, NAN)), f(0, 0, 0, 0.5), a((0, 0, 0, 1)), f(0, 0, 0, 0.5), a((0, 0, 0, 0, 1)),
           f(0, 0, 0, 1.2, -1), a((0, 0, 0, 0, 0, 1)), a((1, 1, 1, 1, 1, 2, 0)), f(1.5, 1), f(0, 0.25, 0.01))
    yield ("scene", a((0, 1)) | a((0, 0, 2)) | a((0, 4)) | a((8, 8, 8, 0)) | a((16, 16, 0)) | a((0, 32)) | a((0, 64)) | a((0, 128)) | a((256, 256, 0)) | a((512, 512, 1536, 0)), f(100, -100, 0, 0.001), f(50, -50, 0),
           a((SIDE, SIDE | 1 << 31, 0, NAN)), f(-300, 20), f(290, 310, 50), f(700, 500), f(1700, 1500), f(1200, 0), f(2000, 333.3), f(3400, 2222.2), f(2400, 0.1))
    flies = others.choice((0, 0, 0, 1, 1))                        # then someone hits her: the original reads near null without
    yield "boost", flies, others.choice((1, 1, 0, 2, 4)), others.choice((0x80, 0x80, 0x1000, 0x40, 0x1080))
    yield "hers", *tanks_noted.drawn(rng, f(99, 99, 299, 0.5, 0, NAN), 0, 0, 0)
    if rng.random() < 0.5:
        yield "flash", f(0, 1.5, 1.2, 0.7, 0.01), f(0, 0.3, 0.1), f(0, 0.1, 0.35, 0.5, 1.4), a((0, 1, 2))
    if rng.random() < 0.2:                                        # lives on once, and dies the second time
        yield "hers", 0b11 | a((0, 0, 1)) << 9, bits(99), 0, 0, 0
        yield "life", f(8, 20, 99), 1
        for _ in range(2):
            yield "hit", 16 * flies | a((0, 16)) | a((0, 4, 32)), bits(500), a(KINDS), a((0, 8)), f(7, -7), a((0, 1, 2, 3))
            yield "step", bits(1.5)
    for _ in range(6):
        what = a(("hit", "hit", "hit", "hit", "trigger", "trigger", "trigger", "life", "most", "step", "step", "step", "step", "renew", "die", "reset", "level", "ends", "plays", "lets", "tanks", "flashes", "flashes"))
        damage = a((bits(15), bits(15), bits(14), bits(30), bits(500), bits(0.05), bits(0.1), 0, bits(-5), LEAST, LEAST + 1, NAN))
        kinds = sum({a(KINDS) for _ in range(a((1, 1, 1, 2)))})
        if what == "hit":
            yield (what, 16 * flies | 256 * (flies and others.random() < 0.7) | a((0, 0, 0, 1)) | a((0, 0, 0, 2)) | a((0, 0, 0, 4)) | a((0, 0, 8)) | a((16, 16, 0)) | a((0, 32)) | a((0, 0, 0, 64)) | a((0, 0, 128, 384)) | a((0, 0, 0, 512, 1536)), damage, kinds, a((0, 8, 0x38)),
                   f(7, -7), a((0, 0, 1, 2, 3)))
        elif what == "trigger":
            yield (what, f(10, 11, 12.5, 15), a((0, 0, 0, 1)) | a((0, 2)) | a((0, 4)) | a((0, 8)) | a((0, 0, 16)) | a((0, 32, 32)), damage, f(1, 0, 20), a((bits(5), bits(5), bits(0), NAN)), kinds,
                   a((0, 0, bits(-1), bits(10))))
        elif what in ("life", "most"):
            yield what, a((bits(99), bits(99.000005), bits(99.0001), bits(299), bits(20), bits(1000), 0, bits(-3), NAN)), *(a((0, 1)) for _ in range(what == "life"))
        elif what == "step":
            yield what, f(1 / 30, 1 / 60, 0.3, 1.2)
        elif what == "die":
            yield what, a((0, 1))
        elif what == "plays":
            yield what, a((0, 1))
        elif what == "lets":
            yield what, a((1, 0x8000))
        elif what == "flashes":
            yield what, f(-1, 0, 0.4, 2), a((0, 1, 2))
        else:
            yield (what,)


def main():
    rng, others = random.Random("player life"), random.Random("who is hit back")
    ours = subprocess.Popen([os.environ["MSR_PROGRAM"]], stdin=subprocess.PIPE, stdout=subprocess.PIPE, text=True)

    def send(*line):
        print(*(each if isinstance(each, str) else f"{each:x}" for each in line), file=ours.stdin, flush=True)
        said = []
        while (its := ours.stdout.readline()) not in (".\n", ""):
            said.append(its.rstrip("\n"))
        return said

    count, heat, before, flies = 0, False, 0, 0
    for _ in range(1500):
        theirs = Original()
        send("new")
        for line in (each for _ in range(4) for each in requests(rng, others)):
            wanted, got = theirs.do(*line), send(*line)
            count += 1
            if line[0] == "hers":
                heat, before = line[1] >> 9 & 3 and not line[1] >> 7 & 3 and line[1] & 3 == 3, tanks_noted.found["energy"]
            found["no more grapplebeam"] += any(each.endswith("no more grapplebeam") for each in wanted)
            if any(each.startswith("lost") for each in wanted) and heat:
                found["helps in the heat" if tanks_noted.found["energy"] > before else "doesn't in the heat"] += 1
                heat = False
            found.update([each for each in wanted if each.startswith("told of the hit")])
            found.update([line[0]] + [each.split(" ")[0] for each in wanted if each[:4] not in ("part", "spee", "look", "colo")] + [f"{line[0]} {each[:9]}" for each in wanted if each[:7] == "answers"] + ["plays dead" for each in wanted if each[:10] == "plays dead"])
            if line[0] == "boost":
                flies = line[1]
            elif line[0] == "hit" and flies:
                found["boost " + ("with" if any(each.startswith("struck") for each in wanted) else "without") + f" a blow {next(each[:9] for each in wanted if each.startswith('answers'))}"] += 1
            if wanted != got:
                raise SystemExit(f"request {count}: {line}\n  original {wanted}\n  ours     {got}")
    for each in ("becomes the ball", "told of the hit 0", "told of the hit 1", "hears", "died", "alive", "is", "lives", "tells", "plays dead", "lost", "plays", "draws", "stops", "ground", "air", "fired", "hit answers 0", "hit answers 1", "hit answers 4", "strikes", "hit answers 7", "sound", "spikes_pain_01.wav", "spikes_pain_02.wav", "struck", "boost with a blow answers 0", "boost with a blow answers 7", "boost without a blow answers 1"):
        if found[each] < 30:
            raise SystemExit(f"hardly any case of {each}: {found}")
    if min(found[f"boost with a blow answers {each}"] for each in (1, 4)) < 1:
        raise SystemExit(f"hardly any case of spikes that are hit back: {found}")
    if min(found["helps in the heat"], found["doesn't in the heat"]) < 10 or tanks_noted.found["energy"] < 100 or found["lost"] < tanks_noted.found["energy"] + 200:
        raise SystemExit(f"hardly any case with a tank or without: {tanks_noted.found}, {found}")
    if found["no more grapplebeam"] < 30:
        raise SystemExit("hardly any hit with an action of its own")
    if panels_noted.found[0, 0, 0, 0] < 30:
        raise SystemExit(f"hardly any case of the panels being locked: {panels_noted.found}")
    print(f"{count} requests alike, {found['hit']} hits, {found['trigger']} by triggers, {found['struck']} that a ball in its boost gave back, {found['died']} deaths, {found['plays']} actions of being hurt, {found['no more grapplebeam']} after which the Grapple Beam's gun goes")


if __name__ == "__main__":
    main()
