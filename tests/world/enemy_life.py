#!/usr/bin/env python3
"""The life part of an enemy, ours (src/game/world/enemy_life.h) against the original's (0x365634): a hit (0x3648F8, 0x5C4CE0), what it plays when it is hurt (0x3646FC) and when it
dies (0x363F30), the flash and its end (0x363230, 0x3635C4), its step (0x364690), and how much life it begins with (0x363584, 0x36394C, 0x5BABC8). Each request comes to a part
whose fields were drawn; after it all that the part keeps is compared, with the colors of a model of two materials.

Stood in for: the action's tags (0x1ED38C, 0x5B33F8), the start of an action (0x1E1FF8) and whether there is one (0x203F64), where someone is (0x1D9E7C), who plays (0x1A5654), the
look-up of a tunable number by its name (0x5A4DEC), the next random number (0x103580), the model's colors (0x5E0E30, 0x5860A4), the colliders going out (0x35EF70), whether its
movement keeps its angles, which only a tag says here, whether its AI's settings say that a hit does no harm, and the inventory's amounts. What its AI hears (0x25BC1C, 0x25BBA0) and the
values that it keeps are the original's own, as is how it turns (0x363B04, 0x1D7200, 0x1E2360). Left out, as in ours: its AI's next way to attack (0x257F68), its
target part and who holds it answer; effects (0x1A058C, 0x1EF544, 0x2657FC, 0x5B34D0, 0x18406C), and the flash that all share (0x26694C): for how long; that its ice flashes (0x2F019C), and for how long; Sound.BlockSound
(0x2C19B8); the list of targets (0x15D4F0, 0x180B24). Stood in for too: what its ice and its shield answer, which `frozen` and `wallfires` have, and whether its movement is a CSideEnemyMovement (0x1EB828). Run by the test ledger (docs/testing.md), which sets MSR_PROGRAM."""
import collections
import math
import os
from pathlib import Path
import random
import struct
import subprocess
import sys

sys.path.insert(0, str(Path(__file__).resolve().parent))
import effects_noted  # noqa: E402
import life as base  # noqa: E402
import sounds_noted  # noqa: E402
from life import bits, byte, guest, out, room, uc, word  # noqa: E402

S = [getattr(guest.arm, f"UC_ARM_REG_S{i}") for i in range(3)]
NAMES = {0x708578: b"Ignore Impact", 0x7080D4: b"Crazy", 0x708688: b"Invulnerability", 0x7085A4: b"Ignore Reaction", 0x7085AC: b"Ignore Rotate To Instigator", 0x708ED8: b"turn180",
         0x708ECC: b"Turn", 0x708304: b"Flying", 0x708F04: b"Tweak Impact Animation", 0x708EF0: b"Tweak Death Action", 0x707D40: b"Action", 0x708328: b"Frame", 0x708BB4: b"right",
         0x7087A0: b"Launch Block FX", 0x707F04: b"Block FX Relative To Player", 0x707F08: b"Block FX Relative To Player Radius", 0x7087C4: b"left", 0x707D2C: b"ABILITY", 0x708230: b"p", 0x707ECC: b"bImpacted", 0x707EB4: b"bDamaged", 0x70828C: b"fAccumulatedDamage", 0x708508: b"ID", 0x7085B4: b"Ignore Rotation"}
KEEPS, IGNORES, ICE, SHIELD, BURST = (guest.RETURN + 0x910 + 0x10 * i for i in range(5))
STREAM = 0x14                                 # of a stream: its data
now = {"abilities": 0, "ignores": 0, "player": 0, "random": 0, "hurt": 0, "death": 0, "actions": ()}
colors, found = [], collections.Counter()


def place_of():
    for i in range(3):
        uc.reg_write(S[i], word(guest.arg(0) + 0x70 + 0x10 * i))
    return word(guest.arg(0) + 0x70)


def starts():
    frame, = struct.unpack("<i", struct.pack("<I", guest.arg(3)))
    assert uc.reg_read(S[0]) == bits(-1)
    return base.say(f"starts {guest.said(guest.arg(1))} {guest.arg(2):x} {frame}", int(guest.said(guest.arg(1)) in now["actions"]))


def tag():
    its = guest.said(guest.arg(1))
    return now[{"Tweak Impact Animation": "hurt", "Invulnerability": "block"}.get(its, "death")] if its in base.tags else 0


def launches():
    """The tag's argument "Launch Block FX"."""
    assert guest.said(guest.arg(1)) == "Invulnerability" and guest.said(guest.arg(2)) == "Launch Block FX"
    uc.mem_write(guest.arg(3), bytes([now["launches"]]))
    return 0


def life_by_name():
    if guest.said(guest.arg(1)) == "fLifeHornoad":
        guest.put(guest.arg(2), bits(200))
    return 0


def color_of():
    uc.mem_write(guest.arg(3), struct.pack("<4I", *colors[guest.arg(1)]))
    return 1


def takes_color():
    assert guest.arg(2) == 0 and word(uc.reg_read(guest.arm.UC_ARM_REG_SP)) == 1
    colors[guest.arg(1)] = guest.words(guest.arg(3), 4)
    return 1


def ice_flashes():
    now["ice flashes"] = uc.reg_read(S[0])
    return 0


NOTHING = (0x257F68, 0x163DE0, 0x173384, 0x2657FC, 0x18406C, 0x2C19B8, 0x15D4F0, 0x180B24)


def struck():
    assert guest.arg(0) == now["effects"] and not guest.arg(1) and not uc.reg_read(S[1])
    guest.put(now["effects"] + 0x88, uc.reg_read(S[0]))
    return 0


STANDS = {each: lambda: 0 for each in NOTHING} | {
    0x26694C: struck,
    0x20F0F0: lambda: base.say(f"script {bytes(uc.mem_read(guest.arg(1), 32)).split(bytes(1))[0].decode()}", 1) if guest.arg(0) == now["script"] else 0,
    0x2F019C: ice_flashes,
    BURST: lambda: base.say(f"met the Beam Burst {guest.arg(2)}", 0), KEEPS: lambda: int("Ignore Rotation" in base.tags), IGNORES: lambda: now["ignores"], ICE: lambda: base.say("asks the ice", now["ice"]), SHIELD: lambda: base.say("asks the shield", now["shield"]), 0x5B34D0: launches, 0x1ED38C: lambda: int(guest.said(guest.arg(1)) in base.tags), 0x5B33F8: tag, 0x1E1FF8: starts,
    0x203F64: lambda: int(guest.said(guest.arg(1)) in now["actions"]), 0x1D9E7C: place_of, 0x1A5654: lambda: now["player"], 0x5A4DEC: life_by_name, 0x103580: lambda: now["random"],
    0x1EB828: lambda: int(guest.arg(0) == now["abilities"] or now["side"] and guest.arg(0) == now["moves"]), 0x1E9878: lambda: now["abilities"] if word(guest.arg(1)) == word(0x707D2C) and guest.arg(0) == now["player"] else 0, 0x5E0E30: color_of, 0x5860A4: takes_color}
uc.hook_del(guest.HOOKS.pop(0x1C5428))           # the sections of the values: the original's own
for at, its in STANDS.items():
    if at in guest.HOOKS:
        uc.hook_del(guest.HOOKS.pop(at))
    guest.CALLED[at] = its
    guest.HOOKS[at] = uc.hook_add(guest.UC_HOOK_CODE, guest.at_call, begin=at, end=at)


# At its end a hit of the Beam Burst tells the AI, without asking whether there is one: whether it was kept off.
for each in (0x365500, 0x365558):                       # the second with the shield
    uc.hook_add(guest.UC_HOOK_CODE, lambda *_: now["ai"] or uc.reg_write(guest.arm.UC_ARM_REG_PC, 0x365574), begin=each, end=each)
base.player = 0
effects_noted.listen()
sounds_noted.listen()


def said_died(*_):
    out[-1:] = [f"died {out[-1].split(' ')[1]}"]                  # life.py's hook has said more of it


uc.hook_add(guest.UC_HOOK_CODE, said_died, begin=0x2C1CA0, end=0x2C1CA0)


class Original:
    def __init__(self):
        guest.begin()
        for at, text in (base.NAMES | NAMES).items():
            guest.new_name(at, text)
        uc.mem_write(guest.GAME, bytes(0x1C00))
        self.part, self.entity, self.settings, self.moves = room(0xF4), room(0x1C8), room(0x74), room(0x200)
        self.hers, self.other, self.her_life, self.animation, self.effects, self.ai, self.ai_settings = (room(size) for size in (0x1C8, 0x1C8, 0xC0, 0x100, 0x100, 0x900, 0xA0))
        guest.call(0x365634, self.part)
        self.abilities, self.hers_are = room(0x30), room(0x40)      # hers, which name what is seen and heard as a charged shot stops one in its charge
        now["abilities"] = self.abilities
        guest.new_name(self.hers_are + 0x34, b"kill effect")
        guest.new_name(self.hers_are + 0x38, b"kill.wav")
        guest.put(self.part + 8, self.entity)
        guest.put(self.part + 0x28, self.settings)
        guest.put(self.part + 0xE8, self.settings)
        guest.put(self.entity + 0x15C, self.animation)
        guest.put(self.animation + 0x30, 1)
        guest.put(self.moves, room(0x200))
        guest.put(word(self.moves) + 0x94, KEEPS)
        guest.put(self.moves + 8, self.entity)
        guest.put(self.hers + 0x12C, self.her_life)
        for each in (self.hers + 0x3C, self.other + 0x3C):
            guest.new_name(each, b"")
        updater, model, drawn, object_ = room(0x40), room(0x100), room(0x48), room(0x30)
        guest.put(self.entity + 0x160, updater)
        guest.put(updater + 0x30, model)
        guest.put(model + 0xF0, drawn)
        guest.put(drawn + 0x44, object_)
        guest.put(object_ + 0x20, 2)
        self.unported, self.navigation, self.side, self.her_side = room(0x900), room(0x2438), room(0x48), room(0x48)
        guest.put(0x718D20, guest.hash_of(b"Params"))
        for each in (self.ai, self.unported):
            guest.put(each + 0x814, self.ai_settings)
            guest.put(each, table := room(0x170), 0, self.entity)
            guest.put(table + 0x9C, 0x25BC1C, 0, 0x25BBA0)
            guest.put(table + 0x148, BURST)
            guest.put(table + 0x160, 0x255EF4)
            guest.put(table + 0x118, 0x259564)            # in place of 0x25B5A8, which ends the effect of a crazy one
            guest.put(each + 0x1BC, room(0x40))
            guest.call(0x114D0C, each + 0x238)
        guest.put(self.ai + 0x1A8, bits(-1))
        guest.put(self.ai_settings, table := room(0x40))
        guest.put(table + 0x30, 0x5BABA4, IGNORES)
        guest.call(0x3A2070, self.navigation)
        guest.put(0x79AFE0 + 0x38, bits(0.4))
        guest.put(0x79B0A8, 0, 0, 0, bits(1), 0, 0, 0, 0)           # as the original begins them, at 0x63F744 and 0x63F768
        guest.new_name(0x75E5C0, b"system/fx/generic/block.bcptl"), guest.new_name(0x75E5C4, b"system/fx/generic/blood.bcptl")
        guest.put(0x7049F8, guest.name(b""))
        guest.put(self.entity + 0x11C, bits(1))
        colors[:] = [(0, 0, 0, 0)] * 2
        self.has_ai, self.how, now["script"] = 0, 0, room(0x70)
        self.ice, self.ice_link = room(0xA0), room(0x10)
        guest.put(self.ice, table := room(0x90))
        guest.put(table + 0x80, ICE)
        guest.put(self.ice_link + 8, self.ice)
        self.shield_link = room(0x10)
        guest.put(self.shield_link + 8, shield := room(0x54))
        guest.put(shield, table := room(0x90))
        guest.put(table + 0x80, SHIELD)

    def values(self, action, frame):
        at, rows, data = room(0x54), room(0x18), b""
        said = [("Action", "s", action.encode() + b"\0")] * (action != "-") + [("Frame", "i", struct.pack("<i", frame))] * (frame != 0)
        for i, (name, kind, each) in enumerate(said):
            guest.put(rows + 0xC * i, guest.hash_of(name.encode()), len(data), ord(kind))
            data += each
        guest.put(at, rows, len(said))
        uc.mem_write(at + 0x30, bytes(uc.mem_read(base.Original.stream(None, data), 0x24)))
        return at

    def block(self, how, radius, own_radius):
        """The tag "Invulnerability"'s other arguments: whether it asks for a place toward the player, and how far, as a float or an int."""
        at, rows, data = room(0x54), room(0x18), b""
        said = [("Block FX Relative To Player", "b", bytes([how >> 1 & 1]))] * (how >> 2 & 1)
        if how & 24:
            said.append(("Block FX Relative To Player Radius", "i" if how & 16 else "f", struct.pack("<I", radius)))
        for i, (name, kind, each) in enumerate(said):
            guest.put(rows + 0xC * i, guest.hash_of(name.encode()), len(data), ord(kind))
            data += each
        guest.put(at, rows, len(said))
        uc.mem_write(at + 0x30, bytes(uc.mem_read(base.Original.stream(None, data), 0x24)))
        guest.put(self.entity + 0xC0, own_radius)
        return at

    def slot(self, offset, *arguments):
        guest.call(word(word(self.part) + offset), self.part, *arguments)
        return uc.reg_read(guest.R[0])

    def begins(self, offset):
        guest.put(self.entity + 0x16C, self.ai if self.has_ai & 1 else self.unported if self.has_ai else 0)
        self.slot(offset)
        guest.put(self.entity + 0x16C, now["ai"])

    def kept(self):
        """What its AI has heard, and the values by name."""
        a = self.ai
        yield f"heard {byte(a + 0x48)} {word(a + 0x1A8):x} {byte(a + 0x21C)} {byte(self.entity + 0x1C5)}"
        sections, _, count = guest.words(a + 0x23C, 3)
        names = {guest.hash_of(each): each.decode() for each in (b"bImpacted", b"bDamaged", b"fAccumulatedDamage")}
        for i in range(count):
            its = word(sections + 4 * i)
            for at in guest.rows(its + 4, 12):
                name, offset, kind = guest.words(at, 3)
                if name in names:
                    value = word(its + 0x34 + STREAM) + offset
                    yield f"kept {names[name]} " + (str(byte(value)) if kind & 0xFF == ord("b") else f"{word(value):x}")

    def do(self, what, *given):
        part, entity = self.part, self.entity
        now["ice flashes"] = bits(-7)
        if what == "names":
            for offset, text in zip((0xB4, 0xB8, 0xC0, 0xC4, 0xC8, 0xCC), given):
                guest.new_name(part + offset, text.strip("-").encode())
        elif what == "settings":
            *factors, flash, least, most, how = given
            guest.put(self.settings + 0x30, *factors)
            uc.mem_write(self.settings + 0x60, bytes([how & 1]))
            guest.put(self.settings + 0x64, flash, least, most)
            uc.mem_write(self.settings + 0x70, bytes([how >> 1 & 1, how >> 2 & 1]))
        elif what == "around":
            how, x, angle, ai_life, *rest = given
            now["block"], now["launches"] = self.block(*rest[:3]), rest[0] & 1
            for i, value in enumerate(rest[3:5]):
                guest.put(self.hers + 0x80 + 0x10 * i, value)
            rest = rest[5:]
            tags, rest = rest[:rest.index(".")], rest[rest.index(".") + 1:]
            actions, (hurt, death, frame) = rest[:rest.index(".")], rest[rest.index(".") + 1:]
            base.tags.clear(), base.tags.update(each.replace("~", " ") for each in tags)
            now.update(actions=actions, hurt=self.values(hurt, 0), death=self.values(death, frame), player=self.hers if how & 8 else 0, side=how & 128, moves=self.moves)
            guest.put(self.abilities + 0x28, self.hers_are if how & 1024 else 0)
            guest.put(entity + 0x1A0, 1 if how & 1 else 0)
            guest.put(entity + 0x140, now["script"] if how & 2048 else 0)
            guest.put(entity + 0x148, self.moves if how & 2 else 0)
            uc.mem_write(self.moves + 0x81, bytes([how >> 2 & 1]))
            guest.put(self.moves + 0x128, bits(1), bits(2), bits(3))
            uc.mem_write(self.her_life + 0x51, bytes([1 + (how >> 4 & 1)]))
            guest.put(entity + 0x194, self.effects if how & 32 else 0)
            now["effects"] = self.effects
            guest.put(self.effects + 0x88, 0)
            guest.new_name(self.effects + 0x5C, b"")
            self.has_ai = 0 if not how & 64 else 2 if how & 256 else 1
            now["ai"] = self.ai if self.has_ai == 1 else 0
            guest.put(entity + 0x16C, now["ai"])
            guest.new_name(self.ai_settings + 0x90, ai_life.strip("-").encode())
            guest.put(entity + 0x11C, bits(0.4 if how & 512 else 1))
            guest.put(entity + 0xA4, 0, angle, 0)
            guest.put(entity + 0xBC, 1)
            guest.put(entity + 0x70, x)
        elif what == "minds":
            now["ignores"], boost, sleeps, navigates, own_side, her_side, *look = given
            uc.mem_write(self.ai_settings + 0x98, bytes([boost]))
            uc.mem_write(entity + 0x1C5, bytes([sleeps]))
            uc.mem_write(self.ai + 0x21C, b"\1")
            guest.put(entity + 0x19C, self.navigation if navigates else 0)
            guest.put(self.navigation + 0x48, *look)
            for part_of, its, side in ((entity, self.side, own_side), (self.hers, self.her_side, her_side)):
                uc.mem_write(its + 0x44, bytes([side]))
                guest.put(part_of + 0x188, its if side else 0)
            uc.mem_write(entity + 0x108, b"\0")
        elif what == "ice":
            there, state, now["ice"], first = given
            guest.put(part + 0xE0, self.ice_link if there else 0)
            guest.put(entity + 0x1B4, self.ice if there else 0)
            uc.mem_write(self.ice + 0x44, bytes([state]))
            uc.mem_write(guest.GAME + 0x155, bytes([first]))
        elif what == "shield":
            there, now["shield"] = given
            guest.put(part + 0xE4, self.shield_link if there else 0)
        elif what == "poke":
            for offset, value in zip((0x34, 0x38, 0x44, 0x48, 0x51, 0xD8, 0xDC, 0xF0), given):
                uc.mem_write(part + offset, bytes([value]) if offset in (0x48, 0x51) else struct.pack("<I", value))
        elif what == "hit":
            _, how, damage, kinds, x, action, says, at_x, toward = given
            hit = room(0x80)
            guest.put((self.hers if how & 1 else self.other) + 0x70, x)
            guest.put(hit + 4, damage, self.hers if how & 1 else self.other if how & 2 else 0)
            uc.mem_write(hit + 0x1C, bytes([how >> 2 & 1]))
            uc.mem_write(hit + 0xE, bytes([how >> 3 & 1, how >> 4 & 1]))
            guest.new_name(hit + 0x58, action.strip("-").encode())
            guest.put(hit + 0x28, at_x, bits(5), bits(6), toward, bits(7), bits(8))
            guest.put(hit + 0x50, says)
            guest.put(hit + 0x60, 3 if how & 32 else 0, kinds)
            answer = self.slot(0x8C, hit)
            out.extend(effects_noted.said())
            out.extend(sounds_noted.said())
            out.append(f"answers {answer} {word(hit + 4):x} {word(hit + 0x6C):x} {word(hit + 0x70):x} {byte(hit + 0x11)}")
        elif what == "step":
            uc.reg_write(S[0], given[0])
            self.slot(0x54)
        elif what == "renew":
            self.begins(0x34)
        elif what == "begins":
            self.begins(0x2C)
        elif what == "colors":
            colors[:] = [given[:4], given[4:]]
        w = lambda offset: f"{word(part + offset):x}"            # noqa: E731
        out.append(f"part {w(0x34)} {w(0x38)} {w(0x44)} {byte(part + 0x51)} {w(0x54)} {w(0x58)} {w(0xD0)} {byte(part + 0xD4)} {byte(part + 0xD5)} {w(0xD8)} {w(0xDC)} {w(0xF0)}")
        out.append(f"hit at {w(0x98)} {w(0x9C)} {w(0xA0)} toward {w(0xA4)} {w(0xA8)} {w(0xAC)}, drift {word(entity + 0x11C):x} speed {word(self.moves + 0x12C):x}")
        out.append(f"looks {word(entity + 0xA8):x} {byte(entity + 0x108)} {byte(self.navigation + 0x2D)} " + " ".join(f"{each:x}" for each in guest.words(self.navigation + 0x48, 3)))
        out.extend(sorted(self.kept()))
        out.append(f"ice {now['ice flashes']:x} struck {word(self.effects + 0x88):x}")
        out.append("colors " + " ".join(f"{each:x}" for color in colors for each in color))
        done = out[:]
        out.clear()
        return done


KINDS = (0x1, 0x1, 0x1, 0x2, 0x4, 0x8, 0x10, 0x20, 0x40, 0x80, 0x400, 0x400, 0x800, 0x2000, 0x4000, 0x8000, 0x1000000)
TAGS = ("Ignore~Impact", "Crazy", "Crazy", "Invulnerability", "Ignore~Reaction", "Ignore~Damage", "Ignore~Death", "Ignore~Death", "Flying", "Turn", "Tweak~Impact~Animation", "Tweak~Impact~Animation",
        "Tweak~Death~Action", "Tweak~Death~Action", "Ignore~Rotate~To~Instigator", "Ignore~Rotation", "Ignore~Rotation")
ACTIONS = ("turn180", "hurt", "hurtback", "death", "leftdeath", "rightdeath", "deathback", "air", "airback", "p")


def blocks(a, f):
    """How the tag "Invulnerability" asks for an effect, how far from it, its own radius, and where else her place is."""
    how = a((0, 1, 1, 1)) | a((0, 4, 6, 6)) | a((0, 8, 16))
    return how, a((120, 0, 0xFFFFFFFB)) if how & 16 else f(75, 120.5, 0, -1), f(100, 33.3), f(0, 40, -90.5), f(0, 10)


def requests(rng, fresh):
    a, f = rng.choice, lambda *values: bits(rng.choice(values))
    if fresh:
        yield "names", *(a((each, each, each, "-")) for each in ("hurt", "death", "hurtback", "deathback", "air", "airback"))
    yield ("settings", *(f(1, 1, 0, 2, 0.3, rng.random()) for _ in range(12)), f(0.15, 0.15, 0, 0.5, -1), f(0.1, 0), f(0.2, 0.1, 1), a((0, 1, 1, 2, 3)) | a((0, 0, 0, 4)))
    x, angle = f(0, -350, 1200.5), f(1.5, -1.5, 1.5, -1.5, 0, 0.001)
    tags = {a(TAGS) for _ in range(a((0, 0, 0, 1, 1, 2)))} | ({"Invulnerability"} if rng.random() < 0.15 else set())
    stopped = rng.random() < 0.12                                                          # in its charge, by a charged shot
    tags = {"Crazy"} if stopped else tags
    actions = {each for each in ACTIONS if rng.random() < 0.6}
    how = a((1, 1, 0)) | a((0, 2, 2, 6)) | a((8, 8, 8, 0, 24)) | a((32, 32, 32, 0)) | a((64, 64, 64, 0, 320)) | a((0, 0, 128)) | a((0, 0, 512)) | a((1024, 1024, 0)) | a((2048, 2048, 0))
    yield "around", how, x, angle, a(("fLifeHornoad", "fLifeHornoad", "fLifeNobody", "-")), *blocks(a, f), *sorted(tags), ".", *sorted(actions), ".", a(("other", "-")), a(("other", "-", "death")), a((0, 7))
    yield "minds", int(rng.random() < 0.1), a((0, 1, 1)), a((0, 0, 1)), a((0, 1, 1)), a((4, 4, 0)), a((1, 1, 1, 0, 4)), f(1, -1, 1, -1, 0.5, 0, math.nan), f(0, 0.25), f(0, -0.0)
    yield ("colors", *(f(0, 0.25, 0.5, 1) for _ in range(8)))
    yield "ice", a((0, 1)), a((0, 0, 2, 5)), a((0, 0, 0, 1, 7)), a((0, 0, 0, 1))
    yield "shield", a((0, 0, 1)), a((0, 2, 2))
    yield "poke", bits(200), f(200, 200, 25, 25, 10, 0.5, 0), f(0, 0, 0, 0.5, -1), a((0, 0, 0, 0, 1)), a((1, 1, 1, 1, 2)), f(-1, 0, 0.1, 0.15), f(0, 0.1, 0.15), f(0, 0.15, 0.01)
    if stopped:
        yield "hit", 1, 1, bits(1000), 0x401, x, "-", 0x38, x, f(1, -1)
    for _ in range(4):
        what = a(("hit", "hit", "hit", "hit", "step", "step", "renew", "begins"))
        if what == "hit":
            here = struct.unpack("<f", struct.pack("<I", x))[0]
            boosts = how & 320 == 64 and rng.random() < 0.15
            yield (what, rng.randrange(1, 9999), a((1, 1, 1, 1, 2, 0)) | a((0, 0, 0, 4)) | a((0, 0, 0, 8)) | a((0, 0, 0, 0, 16)) | a((0, 32)), f(25, 25, 25, 100, 200, 0, 1000), 0x1000 if boosts else sum({a(KINDS) for _ in range(a((1, 1, 1, 2)))}),
                   bits(here + a((-200, 200, 0))), a(("-", "-", "-", "other")), a((0x38, 0x38, 0x8, 0x20, 0)), bits(here + a((-50, 50, 0))), f(1, -1))
        elif what == "step":
            yield what, f(1 / 30, 1 / 60, 0.2)
        else:
            yield (what,)


def main():
    rng = random.Random("enemy life")
    ours = subprocess.Popen([os.environ["MSR_PROGRAM"]], stdin=subprocess.PIPE, stdout=subprocess.PIPE, text=True)

    def send(*line):
        print(*(each if isinstance(each, str) else f"{each:x}" for each in line), file=ours.stdin, flush=True)
        said = []
        while (its := ours.stdout.readline()) not in (".\n", ""):
            said.append(its.rstrip("\n"))
        return said

    count, own_radius, shielded = 0, False, False
    for _ in range(1150):
        theirs = Original()
        send("new")
        for line in (each for turn in range(4) for each in requests(rng, turn == 0)):
            if line[0] == "hit":
                now["random"] = int(send("random", line[1])[0], 16)
            wanted, got = theirs.do(*line), send(*line)
            count += 1
            found["turned"] += line[0] == "hit" and any(each[:7] == "answers" and each[-1] == "1" for each in wanted)
            found["looks back"] += line[0] == "hit" and wanted != [] and any(each[:5] == "looks" and each.split(" ")[2:4] == ["0", "1"] for each in wanted)
            if line[0] == "around":
                own_radius = line[5] & 7 == 7 and line[5] & 24 and line[6] >> 31
            found["blocks at its own radius"] += bool(own_radius) and any(each.startswith("fired system/fx/generic/block") for each in wanted)
            found["blocks"] += any(each.startswith("fired system/fx/generic/block") for each in wanted)
            found["bleeds"] += any(each.startswith("fired system/fx/generic/blood") for each in wanted)
            found["boost"] += line[0] == "hit" and line[4] == 0x1000 and "answers 1" in " ".join(wanted)
            found["harmless"] += line[0] == "hit" and "answers 2" in " ".join(wanted)
            shielded = line[1:] == (1, 2) if line[0] == "shield" else shielded
            found["kept off with a block"] += bool(shielded) and "asks the shield" in wanted and any(each.startswith("fired system/fx/generic/block") for each in wanted)
            found["kept off"] += bool(shielded) and "asks the shield" in wanted
            found["damage counted"] += line[0] == "hit" and "kept bDamaged 1" in wanted
            found.update([line[0]] + [each.split(" ")[0] for each in wanted if each[:4] not in ("part", "hit ", "look", "hear", "kept")] + [" ".join(each.split(" ")[:2]) for each in wanted if each[:6] in ("starts", "answer", "met th", "script")])
            if wanted != got:
                raise SystemExit(f"request {count}: {line}\n  original {wanted}\n  ours     {got}")
    for each in ("kept off", "kept off with a block", "died", "out", "starts hurtback", "starts other", "starts death", "starts leftdeath", "starts rightdeath", "starts deathback", "starts air", "starts airback", "answers 0", "answers 1", "answers 7", "turned", "looks back", "harmless", "asks", "damage counted", "boost", "met the", "blocks", "blocks at its own radius", "bleeds", "sound", "script LaunchDamageSound", "script OnDead"):
        if found[each] < 15:
            raise SystemExit(f"hardly any case of {each}: {found}")
    print(f"{count} requests alike, {found['hit']} hits, {found['died']} deaths")


if __name__ == "__main__":
    main()
