#!/usr/bin/env python3
"""The effects that an entity's actions set off (src/game/world/fx_component.h) against the original's: the burst as it dies (0x267B7C with 86, 0x266F50), and an effect that is shown once (with 114): where it is put
by its entity, its model or a joint (0x2648FC), on the floor below (0x269F7C), how it is turned and how large it is. On an entity with drawn places, among drawn shapes, and between them what turns it off, puts it away
or hides it (0x2651D8, 0x26B724, 0x265544), and how its actor file has it dissolve and be lit up (0x26A5E8). After each event the effects are compared bit by bit: the file, the place, the angles, the size, the speed, and whether it is on.

Stood in for in the original: the effects themselves and the pool they come from (0x6A3ED0), which tests/graphics/shared_effects.py has, the list of those that fly (0x1C534C), a joint's place (0x19E630), which
model_component.py's models have, the lookup of an entity (0x1C5E0C, 0x1A5654), and the material that a model dissolves with (0x17E190, 0x580EB4, 0x212BB4). Not drawn, as ours leaves them out: effects of another
kind than particles.

What is seen of Samus and her ball as a wave takes Aeion (0x266B14, 0x266580) and abilities (0x2668FC, 0x26656C) from her, at once and later in the step, and how it goes over to who plays next (0x267434).

The effect that a frozen one has (0x2EF5EC), which is kept by its name too.

And the flash of what was struck (0x26694C), at once and later, whether it is alive or not, and its end (0x202BA0).

Then effects that are kept by name: made, linked and switched by the calls of an actor file (0x26A5E8), by scripts (0x267388, 0x267580, 0x2690A0) and by events, and with their entity, which is turned on (0x26A49C), off, put away,
renewed (0x265604) and hidden. The part's step switches them too, by the tag "FX Control" of the action at play (0x1ED304, stood in for). Those that go along by themselves (0x24A9A8) do so in the part's step (0x2691B4). After each step all that are kept are compared, in their order, and which fly or are given back (0x142AA4, stood in for).

What hangs on a model or a joint (0x57DAA4, 0x194FC4, 0x1B608C) is compared again after what carries it has moved (0x1734CC), and once more when it has let go (0x57D7A4). Run by the test ledger (docs/testing.md), which sets MSR_PROGRAM."""
import collections
import math
import os
from pathlib import Path
import random
import struct
import subprocess
import sys

ROOT = Path(__file__).resolve().parents[2]
sys.path[:0] = [str(ROOT / "tests/collision")]
import shapes  # noqa: E402
import space  # noqa: E402
from branches import Branches  # noqa: E402
from space import byte, guest, uc, word, words  # noqa: E402

NAMES = 0x603B8C, 0x5FC884, 0x622264                # the start-up functions of the names that code compares with, of the part's own, and of the part's that freezes
PARTS = "C01_Body_Ch", "C01_Chest_Ch"
METHODS = guest.RETURN + 0x800                      # an effect's functions, a word each
OTHER, HER, JOINT, ICE_JOINT = b"other", b"_player_", b"DC_Joint", b"DC_Ice"
VISIBLE, MODEL, SHOWN, GOING, HAS_JOINT, LEVEL, FOR_ICE = (1 << i for i in range(7))
COLD = 0x2EF5EC
COUNT_OF_MATRICES = 9                               # of the entity, of her and of the other: where it is, its model and its joint
effects, covers, floors, went, found = [], [], [], [], collections.Counter()   # covers: materials to lay on a model, which stay to the end
BEFORE = 5.0                                        # what the clock of a material's animation says until it begins anew


def bits(value):
    return struct.unpack("<I", struct.pack("<f", value))[0]


def real(value):
    return struct.unpack("<f", struct.pack("<I", value))[0]


def room(count):
    at = guest.allocate(count)
    uc.mem_write(at, bytes(count))
    return at


def s(i):
    return uc.reg_read(guest.arm.UC_ARM_REG_S0 + i)


class Hanging(str):
    """What is said of a kept effect that hangs on something. Its size is compared within 0.001: the original gives it another one only when that is off by more
    (0x195264 in 0x194FC4, and 0x1B7138, both by the number at 0x6C85A0), so which of two that near it has depends on when it was last worked out."""
    __hash__ = str.__hash__

    def __eq__(self, other):
        mine, its = self.split(" "), other.split(" ")       # the last seven: the size, and four of how it fades
        return len(mine) == len(its) and mine[:-7] + mine[-4:] == its[:-7] + its[-4:] and all(
            a == b or abs(real(int(a, 16)) - real(int(b, 16))) <= 0.001 for a, b in zip(mine[-7:-4], its[-7:-4]))

    def __ne__(self, other):
        return not self == other


# --- the original's side: an effect that only keeps what it is told ------------------------------------------------------------

def taken():
    at, table, shown = room(0x200), room(0x100), room(0x100)
    for i in range(0, 0x100, 4):
        guest.put(table + i, METHODS + i)
    guest.put(at, table)
    for i, its in ((0x20, 0x57D7B4), (0x24, 0x57D7EC), (0x30, 0x5E053C), (0x34, 0x5E0544), (0x48, 0x581514), (0x60, 0x5E0564), (0xA4, 0x57D6E8), (0xA8, 0x57D71C), (0xAC, 0x57D7A4)):   # these are the original's own
        guest.put(table + i, its)
    uc.mem_write(at + 0xE4, b"\1\1")
    uc.mem_write(at + 0xE3, b"\1")                    # it can be out of view
    uc.mem_write(at + 0x110, b"\1\1")                 # it is hidden with its entity, and hasn't begun
    guest.put(at + 8, 0x0609F001)
    guest.put(at + 0x14, shown)
    guest.put(shown + 0x28, 0x1D440C)
    guest.put(at + 0xF4, bits(1))
    guest.put(at + 0x6C, *(bits(2),) * 3, 7)
    guest.put(at + 0x12C, at)
    guest.put(at + 0x114, item := room(0x48))
    guest.put(item + 0x44, at)
    guest.put(at + 0x128, 2)
    guest.put(at + 0x118 + 0xB4, 0xFFFFFFFF)
    uc.mem_write(at + 0x118 + 0xBD, b"\1")
    effects.append({"held": at, "name": guest.said(guest.arg(1)) + (" its own" if guest.arg(3) else ""), "place": tuple(map(bits, (1, 2, 3))), "angles": tuple(map(bits, (0.5, 0.25, 0.125))), "scale": (bits(2),) * 3, "with_scene": 1,
                    "speed": bits(-1), "emits": False, "begun": False, "along": False})
    return at


def modeled():
    """A model or a material as an effect is the original's own (0x57D564, 0x194F68) but for its file: this is where that is asked for."""
    if scene.pop("is a material"):
        cover(scene.pop("made"), guest.said(guest.arg(1)))
        return 1
    effects.append({"held": scene.pop("made"), "name": guest.said(guest.arg(1)) + " model", "model": True, "begun": False, "along": False})
    return 1


def model_made(*_):
    scene["made"], scene["is a material"] = guest.arg(0), False


def material_made(*_):
    scene["made"], scene["is a material"] = guest.arg(0), True


def cover(held, name):
    """Its file is one animation with a clock; what it lies on is only noted."""
    model, all_of_it, clock = room(0x40), room(4), room(0x10)
    guest.put(model + 0x24, 1)
    guest.put(model + 0x38, all_of_it)
    guest.put(all_of_it, clock)
    guest.put(clock + 0xC, bits(BEFORE))
    covers.append({"held": held, "name": name, "laid": [], "in": name == "hurt", "model": model, "clock": clock})


def shown_file():
    its = covers[-1]
    guest.put(guest.arg(0) + 0x44, its["model"])
    guest.put(guest.arg(0) + 0x74, bits(1))
    return 0


def laid():
    """On all of the model, or on those of the named parts that it has."""
    if not guest.arg(1):
        return 0                                    # without a model it reads through null, and ours lays it on nothing
    its, item = of(guest.arg(0)), word(guest.arg(0) + 0x110)
    parts = [guest.said(word(item + 0x78) + 4 * i) for i in range(word(item + 0x7C))] if guest.arg(2) else []
    its["laid"] += [(guest.arg(1), part) for part in parts if part in PARTS] if parts else [(guest.arg(1), "")]
    found["laid on parts"] += bool(parts)
    return 0


def taken_off():
    if not guest.arg(0):
        return 0                                    # another that all share, which ours leaves out
    its = of(guest.arg(0))
    its["laid"] = [each for each in its["laid"] if each[0] != guest.arg(1)]
    return 0


def all_taken_off():
    next(each for each in covers if word(each["held"] + 0x110) + 0x48 == guest.arg(0))["laid"].clear()
    return 0


def put_in(there):
    """In the world's pass, the first, or out of it."""
    def one():
        if guest.arg(2) == 0:
            for its in covers:
                if its["held"] == guest.arg(1) - 4:
                    its["in"] = there
        return 0
    return one


def cover_stands(at):
    """What it is told, how it fades, how often it lies on a model, whether it is in a pass, and whether it has begun anew since the last time."""
    if not at:
        return "none"
    its, numbers = of(at), (word(at + 0x100), word(at + 0xF4), word(at + 0xF8), word(at + 0xFC), word(at + 0xCC), word(word(at + 0x110) + 0x74))
    anew = word(its["clock"] + 0xC) == 0
    guest.put(its["clock"] + 0xC, bits(BEFORE))
    found["anew"] += anew
    found["laid"] += bool(its["laid"])
    flags = byte(at + 0xE5), byte(at + 0xE4), byte(at + 0xE3), byte(at + 0x109), byte(at + 0x10B), its["in"], anew
    return " ".join([its["name"], *(str(int(bool(flag))) for flag in flags), str(len(its["laid"])) + "".join("/" + part for _, part in its["laid"]), *(f"{n:x}" for n in numbers)])


def model_stands(held):
    """How it stands by what it keeps itself; its angles have been told, or worked out by the original (0x1B2740)."""
    guest.call(0x1D91D4, held + 0x20)
    matrix = words(held + 0x20, 16)
    return {"place": (matrix[3], matrix[7], matrix[11]), "angles": words(held + 0x60, 3), "scale": words(held + 0x6C, 3), "with_scene": byte(held + 0x10F), "speed": word(held + 0xCC)}


def let_emit(on, held):
    """By its object, or by its particles, which the stand-in has the address of itself for."""
    def one():
        of(guest.arg(0) - held)["emits"] = on() == 1
        return 0
    return one


def burst_restarted():
    uc.mem_write(guest.arg(0) - 0x14 + 0x111, b"\1")
    of(guest.arg(0) - 0x14)["emits"] = True
    return 0


def of(at):
    return next(each for each in effects + covers if each["held"] == at)


def told(what):
    """As the real ones do, nothing when no number is more than 0.001 off."""
    def one():
        its, new = of(guest.arg(0)), words(guest.arg(1), 3)
        if what == "scale":
            at = guest.arg(0) + 0x6C
            if any(abs(real(now) - real(was)) > 0.001 for was, now in zip(words(at, 3), new)):
                guest.put(at, *new, word(at + 0xC) & ~4 | 2)
        elif word(guest.arg(0) + 0x118):
            return 0                                # it hangs on something
        if any(abs(real(now) - real(was)) > 0.001 for was, now in zip(its[what], new)):
            its[what] = new
        return 0
    return one


def gives_place():
    for i, value in enumerate(of(guest.arg(0))["place"]):
        uc.reg_write(guest.arm.UC_ARM_REG_S0 + i, value)
    return guest.arg(0)


def keeps(what, value):
    def one():
        of(guest.arg(0))[what] = value()
        return 0
    return one


def switched():
    """As 0x1D440C: one that is switched on begins, and none is to go off after its last particle any more."""
    if guest.arg(1) and not byte(guest.arg(0) + 0xD1):
        uc.mem_write(guest.arg(0) + 0xFD, b"\1")
    uc.mem_write(guest.arg(0) + 0xD1, bytes([guest.arg(1)]))
    uc.mem_write(guest.arg(0) + 0xFE, b"\0")
    return 0


def restarted():
    uc.mem_write(guest.arg(0) + 0x111, b"\1")
    of(guest.arg(0))["emits"] = True
    return 0


def culled():
    uc.mem_write(guest.arg(0) + 0xE3, bytes([guest.arg(1)]))
    return 0


def given_back(*_):
    went.append("is given back " + of(guest.arg(1))["name"])


def is_joint():
    return scene["how"] & HAS_JOINT and guest.said(guest.arg(1)) == (ICE_JOINT if scene["how"] & FOR_ICE else JOINT).decode()


def joint_number():
    return 0 if is_joint() else 0xFFFFFFFF


def numbered_joint():
    whose = next(i for i, its in enumerate(scene["entities"]) if its["item"] == guest.arg(0))
    uc.mem_write(guest.arg(2), scene["matrices"][3 * whose + 2])
    return 1


def begins():
    of(guest.arg(1))["begun"] = True
    went.append("flies " + of(guest.arg(1))["name"])
    return 0


def joint():
    whose = next((i for i, its in enumerate(scene["entities"]) if its["item"] == guest.arg(0)), None)
    if whose is None or not is_joint():
        return 0
    uc.mem_write(guest.arg(2), scene["matrices"][3 * whose + 2])
    return 1


def entity_of_name():
    if guest.said(guest.arg(1)) not in (OTHER.decode(), "nobody"):
        raise SystemExit("the original looks for an entity that nobody named")
    return scene["entities"][2]["at"] if guest.said(guest.arg(1)) == OTHER.decode() else 0


def tag_of_action():
    if word(guest.arg(1)) != guest.hash_of(b"FX Control") and guest.said(guest.arg(1)) != "FX Control":
        raise SystemExit("the original asks for another tag")
    guest.put(guest.arg(2), scene["tag"], 0)
    return int(scene["tag"] != 0)


scene = {"tag": 0, "weak": 0}
SCRIPTS = {"SetAllEffectsActive": 0x2690A0, "SetEffectActive": 0x267388, "SetEffectEnabled": 0x267580}
nothing = (0x1D8124, 0x267A34, 0x16C8BC, 0x16C864, 0x18FDA0, 0x1A3BEC, 0x1B28E8)
for at, its in ({each: lambda: guest.arg(0) for each in nothing} | {0x1BEDB4: lambda: guest.allocate(guest.arg(0)), 0x6A3ED0: taken, 0x1C534C: begins, 0x1ED304: tag_of_action, 0x19E630: joint, 0x212C44: laid, 0x209B04: taken_off, 0x217874: all_taken_off, 0x588ABC: shown_file, 0x1C5E0C: entity_of_name,
                 0x1A5654: lambda: scene["entities"][1]["at"],
                 METHODS + 0x08: told("place"), METHODS + 0x0C: told("angles"), METHODS + 0x10: told("scale"), METHODS + 0x14: gives_place, 0x1D440C: switched, 0x5E0A50: joint_number, 0x1D9AA8: numbered_joint,
                 METHODS + 0x2C: keeps("emits", lambda: guest.arg(1) == 1), METHODS + 0x4C: keeps("with_scene", lambda: guest.arg(1)), METHODS + 0x50: keeps("speed", lambda: s(0)),
                 METHODS + 0x88: lambda: 0, METHODS + 0x84: restarted, METHODS + 0x44: culled, METHODS + 0x8C: lambda: 0, METHODS + 0x40: lambda: scene["alive"], 0x19B120: lambda: 0, 0x1B17B8: modeled, 0x57FA68: lambda: 0, 0x19B1B4: put_in(True), 0x19B27C: put_in(False), 0x2498D0: lambda: 0}).items():
    guest.CALLED[at] = its
    if at not in guest.HOOKS:
        guest.HOOKS[at] = uc.hook_add(guest.UC_HOOK_CODE, guest.at_call, begin=at, end=at)
guest.CALLED[0x1D8124] = lambda: int(guest.arg(1) == scene["entities"][0]["at"])      # is it Samus or the ball
for at, its in {0x270C60: lambda: scene["weak"], 0x18406C: lambda: went.append(f"script {guest.text_at(guest.arg(0)).decode()}") or 0, 0x581C04: let_emit(lambda: guest.arg(1), 0x14), 0x577320: let_emit(lambda: guest.arg(1), 0), 0x581568: burst_restarted}.items():
    guest.CALLED[at] = its
    if at not in guest.HOOKS:
        guest.HOOKS[at] = uc.hook_add(guest.UC_HOOK_CODE, guest.at_call, begin=at, end=at)
uc.hook_del(guest.HOOKS.pop(0x1D1318))                # a text out of a call: the original's own
uc.hook_add(guest.UC_HOOK_CODE, lambda *_: floors.append(1), begin=0x6B93CC, end=0x6B93CC)   # it is told of a floor
uc.hook_add(guest.UC_HOOK_CODE, model_made, begin=0x57D564, end=0x57D564)
uc.hook_add(guest.UC_HOOK_CODE, material_made, begin=0x194F68, end=0x194F68)
uc.hook_add(guest.UC_HOOK_CODE, given_back, begin=0x142AA4, end=0x142AA4)


class Original(shapes.Original):
    def __init__(self, walls, cameras):
        super().__init__(walls, cameras)
        for each in NAMES:
            guest.call(each)
        guest.put(0x7049F8, word(0x7049EC) + 4)          # the name that is none
        guest.put(0x76F218, room(0x200))
        guest.put(0x76F2D8, room(0x100))
        for each in (word(0x266148), 0x760C7C):          # two folders where a model's textures are looked for
            guest.put(each, room(0x20))
        guest.put(0x76F360, game := room(0x300))
        guest.put(game + 0x210, table := room(0x40))     # the table of models as effects
        guest.put(table + 0x10, room(4), 1, 1)
        self.part = 0

    def do(self, what, which, a, b, more):
        if what == "N":
            self.make(which, more)
            return None
        if what == "S":
            self.stand(which, a, more)
            return None
        if what == "C":
            self.call(which, more[:a], more[a:])
            return self.kept()
        if what == "H":
            self.happens(which, more, keeps=True)
            return self.kept()
        if what == "W":
            uc.mem_write(scene["entities"][0]["at"] + 0x1C4, bytes([a]))
            scene["alive"] = b
            if which == ord("S"):
                uc.reg_write(guest.arm.UC_ARM_REG_S0, bits(0.25))
                guest.call(0x2691B4, self.part)
                for its in covers:                       # as if each that is on had faded halfway by itself
                    if byte(its["held"] + 0xE5):
                        guest.put(word(its["held"] + 0x110) + 0x74, bits(0.5))
            if chr(which) == "Y":                        # another scenario
                guest.call(0x269150, self.part, 0)
            if chr(which) == "B":                        # it plays after the last of them, whose part is the same one
                guest.put(weak := room(0xA0), 0)
                guest.put(weak + 0x9C, bits(b - 1))
                scene["weak"] = weak
                guest.call(0x267434, self.part, scene["entities"][2]["at"])
            if chr(which) == "C":                        # it freezes, or is frozen anew
                guest.put((ice := room(0xA0)) + 8, scene["entities"][0]["at"])
                guest.call(COLD, ice)
            if chr(which) in "IOARV":
                guest.call({"I": 0x26A49C, "O": 0x2651D8, "A": 0x26B724, "R": 0x265604, "V": 0x265544}[chr(which)], self.part, b)
            return self.kept()
        if what == "F":                         # she loses Aeion: how soon it is seen, and to which side
            guest.put(away := room(0xC), b, bits(0.5), bits(0.25))
            uc.reg_write(guest.arm.UC_ARM_REG_S0, a)
            guest.call(0x266B14, self.part, which, away)
            return self.kept()
        if what == "K" and which == 2:          # and that is no longer seen
            guest.call(0x202BA0, self.part)
            return self.kept()
        if what == "K":                         # it was struck
            uc.reg_write(guest.arm.UC_ARM_REG_S0, a)
            uc.reg_write(guest.arm.UC_ARM_REG_S0 + 1, b)
            guest.call(0x26694C, self.part, which)
            return self.kept()
        if what == "Q":                         # her abilities are gone, or are back
            uc.reg_write(guest.arm.UC_ARM_REG_S0, a)
            guest.call(0x2668FC if which else 0x26656C, self.part)
            return self.kept()
        if what == "T":                         # another action, which may have the tag
            scene["tag"] = 0
            if which:
                values, _ = self.named(more)
                guest.put(tag := room(0xC), 0, 0, values)
                scene["tag"] = tag
            return None
        if what == "D":                         # its life part: none, in play, dead, or not in play
            guest.put(scene["life"] + 8, scene["entities"][0]["at"])
            uc.mem_write(scene["life"] + 0x18, bytes([which != 3]))
            uc.mem_write(scene["life"] + 0x51, bytes([2 if which == 2 else 1]))
            guest.put(scene["entities"][0]["at"] + 0x12C, scene["life"] if which else 0)
            return None
        if what in "OAV":                       # turned off, put away, shown or hidden
            guest.call({"O": 0x2651D8, "A": 0x26B724, "V": 0x265544}[what], self.part, a)
            return None
        if what == "E":
            self.happens(which, more)
            return self.said()
        if what in "GL":                        # all that hangs goes along; before that it lets go
            if what == "L":
                for each in effects:
                    guest.call(0x57D7A4, each["held"])
            for its in scene["entities"]:
                guest.call(0x1734CC, its["held"] + 0xF4)
            return self.said()
        return super().do(what, which, a, b, more)

    def make(self, given, texts):
        guest.call(0x26BA44, room(0x108))
        self.part = uc.reg_read(guest.R[0])
        scene["entities"], scene["life"], scene["tag"] = [], room(0x60), 0
        covers.clear()
        went.clear()
        for i in range(3):
            entity, updater, held, item = room(0x1C8), room(0x2E4), room(0x1B4), room(0x2C8)
            guest.put(updater + 0x30, held)
            guest.put(held + 0xF0, item)
            self.hangs(held + 0xF4, 1, held)
            guest.put(entity + 0x194, self.part)     # the others too: who takes an effect along is taken off the list of the part of whom it goes by
            scene["entities"].append({"at": entity, "updater": updater, "held": held, "item": item})
        guest.put(self.part + 8, scene["entities"][0]["at"])
        guest.put(scene["entities"][0]["at"] + 0x15C, room(0x40))   # its animations
        guest.call(0x18F964)
        guest.put(word(word(0x76F360) + 0x210) + 4, uc.reg_read(guest.R[0]))
        guest.put(word(0x76F218) + 4, 0, 0, 0, uc.reg_read(guest.R[0]))   # who takes effects along, and where the room for that comes from
        guest.call(0x194F68, shared := room(0x114))      # what all share who were hurt
        cover(shared, "hurt")
        guest.put(word(0x76F218) + 0x40, shared)
        uc.reg_write(guest.R[0], word(shared + 0x110))
        shown_file()
        for place, name in (0x50, "struck"), (0x54, "loss"), (0x58, "loss from the right"):
            guest.call(0x194F68, its := room(0x114))
            cover(its, name)
            covers[-1]["in"] = True
            guest.put(word(0x76F218) + place, its)
            uc.reg_write(guest.R[0], word(its + 0x110))
            shown_file()
        if given:
            call = room(0x34)
            guest.put(call + 4, word(0x708628))
            guest.call(0x1D13D4, call + 8)
            self.write(call + 8, texts)
            uc.mem_write(call + 0x30, b"\1")
            guest.call(0x26A5E8, self.part, call)

    @staticmethod
    def hangs(at, kind, whose):
        guest.call(0x1B6314, at)
        guest.put(at + 0x10, kind, whose)

    @staticmethod
    def write(stream, data):
        if data:
            uc.mem_write(at := guest.allocate(len(data)), data)
            guest.call(0x1D1378, stream, at, len(data), 1)
        guest.put(stream + 0xC, 0)

    def stand(self, how, drift, more):
        scene["how"], scene["matrices"] = how, [more[64 * i:64 * i + 64] for i in range(COUNT_OF_MATRICES)]
        guest.put(guest.GAME + 0x318, self.at if how & LEVEL else 0)
        for i, its in enumerate(scene["entities"]):
            uc.mem_write(its["at"] + 0x64, scene["matrices"][3 * i])
            uc.mem_write(its["at"] + 0x40, bytes([how & GOING != 0]))
            guest.put(its["at"] + 0xA4, 0, 0, 0)
            guest.put(its["at"] + 0xBC, 6)
            guest.put(its["at"] + 0x11C, drift)
            guest.put(its["at"] + 0x160, its["updater"])
            guest.put(its["updater"] + 0x30, its["held"] if how & MODEL else 0)
            uc.mem_write(its["held"] + 0x1C, scene["matrices"][3 * i + 1])
            guest.put(its["held"] + 0x5C, 0, 0, 0)
            guest.put(its["held"] + 0x74, 6)
            uc.mem_write(its["held"] + 0xE0, bytes([how & SHOWN != 0]))

    def named(self, given):
        """The values of an event or a call, and the bytes of those that come one after another."""
        values, entries, data = room(0x54), room(0x200), b""
        guest.call(0x1D13D4, values + 0x30)
        count, where = struct.unpack_from("<I", given)[0], 4
        for i in range(count):
            name, letter = struct.unpack_from("<IB", given, where)
            where += 5
            size = {ord("b"): 1, ord("s"): given.index(b"\0", where) + 1 - where if letter == ord("s") else 0}.get(letter, 4)
            guest.put(entries + 0xC * i, name, len(data), letter)
            data += given[where:where + size]
            where += size
        guest.put(values, entries, count)
        self.write(values + 0x30, data)
        return values, data

    def happens(self, kind, given, keeps=False):
        values, _ = self.named(given)
        if not keeps:
            effects.clear()
        guest.call(0x267B7C, self.part, kind, values)

    def call(self, how, function, given):
        values, data = self.named(given)
        call, owner, function = room(0x34), room(0x44), function[:-1].decode()
        guest.put(owner + 4, values)
        uc.mem_write(owner + 8, bytes([how & 2 != 0]))
        at = guest.allocate(len(function) + 1)
        uc.mem_write(at, function.encode() + b"\0")
        guest.call(0x1B2D94, call + 4, at)
        guest.call(0x1D13D4, call + 8)
        self.write(call + 8, data)
        guest.put(call + 0x2C, owner if how & 1 else 0)
        uc.mem_write(call + 0x30, b"\1")
        if function in SCRIPTS:
            guest.call(SCRIPTS[function], self.part, call + 8)
        else:
            guest.call(0x26A5E8, self.part, call)

    def kept(self):
        said, (rows, names, count) = went[:], words(self.part + 0x3C, 3)
        went.clear()
        for i in range(count):
            row, held = rows + 12 * i, word(rows + 12 * i)
            if any(each["held"] == held for each in covers):
                said.append(" ".join([guest.said(names + 4 * i), *(str(byte(row + n)) for n in range(4, 8)), cover_stands(held)]))
                continue
            its, hangs = of(held), word(held + 0x118) != 0
            if "model" in its and not hangs:
                its |= model_stands(held)
            flags = [*uc.mem_read(row + 4, 4), byte(held + 0xE5), byte(held + 0xE4), *((0, 0) if "model" in its else uc.mem_read(held + 0x111, 2)), byte(held + 0xE3), byte(held + 0x10D), its.get("emits"), hangs]
            numbers = [*words(held + 0x6C, 3), word(held + 0x104), word(held + 0xF8), word(held + 0xFC), word(held + 0x100), *(() if hangs else (*its["place"], *its["angles"]))]
            said.append((Hanging if hangs else str)(" ".join([guest.said(names + 4 * i), *(str(int(bool(flag))) for flag in flags), *(f"{n:x}" for n in numbers)])))
            if "model" not in its:
                uc.mem_write(held + 0x111, b"\0")
        return said + self.lit()

    def lit(self):
        """The two materials that it dissolves in, and whether it is lit up as one that was hurt."""
        return [f"dissolves {cover_stands(word(self.part + 0x8C))}", f"and {cover_stands(word(self.part + 0x90))}",
                f"hurt {word(self.part + 0x78):x} {int(word(self.part + 0xCC) != 0)} {cover_stands(word(word(0x76F218) + 0x40))}",
                f"loses {word(self.part + 0xB8):x} {int(word(self.part + 0xE4) != 0)} weak {word(self.part + 0xA0):x}", f"struck {word(self.part + 0x80):x} {word(self.part + 0x84):x} {word(self.part + 0x88):x} {int(word(self.part + 0xDC) != 0)}",
                *(f"in {cover_stands(word(word(0x76F218) + place))}" for place in (0x50, 0x54, 0x58))]

    def said(self):
        for each in effects:
            each["along"] |= word(each["held"] + 0x118) != 0
            if "model" in each and not each["along"]:
                each |= model_stands(each["held"])
            if not (byte(each["held"] + 0x10C) == 1 if "model" in each else each["emits"]) or not each["begun"]:
                raise SystemExit("the original takes an effect that it doesn't begin")
        return [" ".join([each["name"], "along", *(f"{n:x}" for n in (*words(each["held"] + 0x20, 16), *words(each["held"] + 0x6C, 3)))]) if each["along"] else " ".join([each["name"], *(f"{n:x}" for n in (*each["place"], *each["angles"], *each["scale"], each["with_scene"], each["speed"], byte(each["held"] + 0xE5)))]) for each in effects] + self.lit()


# --- what is asked --------------------------------------------------------------------------------------------------------------

def values(rows):
    data = struct.pack("<I", len(rows))
    for name, kind, value in rows:
        data += struct.pack("<IB", guest.hash_of(name.encode()), ord(kind)) + (value + b"\0" if kind == "s" else struct.pack("<" + {"b": "?"}.get(kind, kind), value))
    return data


def matrix(rng, spots):
    """Near one of the shapes, mostly somewhat above; turned about z, or about others too, and now and then larger."""
    x, y = rng.choice(spots)
    m = struct.pack("<16f", 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1)
    turns = [rng.choice((0, 0, math.pi / 2, rng.uniform(-3, 3))) for _ in range(3)]
    size = rng.choice((1, 1, 1, 0.5, 2))
    cx, cy, cz, sx, sy, sz = *map(math.cos, turns), *map(math.sin, turns)
    rows = [[cy * cz, sx * sy * cz - cx * sz, cx * sy * cz + sx * sz], [cy * sz, sx * sy * sz + cx * cz, cx * sy * sz - sx * cz], [-sy, sx * cy, cx * cy]]
    at = (x + rng.choice((0, rng.uniform(-9, 9))), y + rng.choice((0, 3, -3, rng.uniform(0, 520), rng.uniform(-40, 40))), rng.choice((0, 0, 35.5)))
    m = struct.pack("<16f", *(v * size + 0.0 for v in rows[0]), at[0], *(v * size + 0.0 for v in rows[1]), at[1], *(v * size + 0.0 for v in rows[2]), at[2], 0, 0, 0, 1)
    return m


def shown_once(rng, how):
    """On the floor also by links that go along elsewhere: 8 and 9 do so there too, when the joint is missing, so not then."""
    on_floor = rng.random() < 0.5
    link = rng.choice((0, 1, 2, 3, 3, *(range(4, 11) if on_floor else (4, 5, 6, 6, 6, 7, 8, 9))))
    if link in (8, 9) and (how & (MODEL | HAS_JOINT)) != MODEL | HAS_JOINT:
        link = 4
    rows = [("Type", "i", rng.choice((0, 0, 256, 3, 259, 0, 0, 256, 3, 259, 5, 2))), ("LinkType", "i", link + rng.choice((0, 0, 512))), ("DropToFloor", "b", on_floor), ("Path", "s", rng.choice((b"one", b"two")))]
    maybe = [(f"Position Offset {each}", rng.choice("fi"), rng.choice((0, 5, -40, 130))) for each in "XYZ"] + [(f"Angle Offset {each}", "f", rng.choice((0, 1.5, -0.7))) for each in "XYZ"]
    maybe += [(f"Scale {each}", "f", rng.choice((1, 1.0005, 0.5, 3))) for each in "XYZ"] + [("Name", "s", b"")]
    maybe += [("Target", "s", rng.choice((b"", b"", HER, OTHER, b"nobody" if link not in (4, 7, 8, 9) else OTHER))), ("Additional", "s", rng.choice((JOINT, JOINT, JOINT, b"", b"none")))]
    if link in (8, 9):
        maybe[-1:] = []
        rows.append(("Additional", "s", JOINT))
    rows += [row for row in maybe if rng.random() < 0.7]
    rng.shuffle(rows)
    return f"{'on the floor' if on_floor else 'put'} by {link if link < 4 or not on_floor else 'others'}", values(rows)


def asked(rng):
    """One step with effects that are kept by name: what it is called, and what `do` is given."""
    name = rng.choice((b"left", b"left", b"right", b"third", b"none"))
    flag, three = lambda: rng.random() < 0.5, lambda numbers: [("f", rng.choice(numbers)) for _ in range(3)]
    if rng.random() < 0.25:                         # what is seen of Samus as a wave takes Aeion and her abilities
        which = rng.choice("FFFQQKKKKB-Y")
        if which == "F":
            return "she loses Aeion", dict(what="F", which=int(rng.random() < 0.8), a=bits(rng.choice((0, 0, 0.1, 0.3))), b=bits(rng.choice((-1.5, 0, 0.25))))
        if which == "Q":
            return "her abilities", dict(what="Q", which=int(rng.random() < 0.7), a=bits(rng.choice((0, 0.2, 0.4))))
        if which == "K":
            return "struck", dict(what="K", which=rng.choice((0, 0, 0, 1, 2)), a=bits(rng.choice((0.15, 0.4, 0.4, 0.75, 0))), b=bits(rng.choice((0, 0, 0, -1, 0.1, 0.3))))
        return f"own {which}", dict(what="W", which=ord(which), a=1, b=rng.randrange(3))
    if rng.random() < 0.2:
        name = rng.choice((b"sedebufpart", b"sedisolvepartl", b"sedisolvepartr"))
    asks = rng.choice(("make", "make", "make", "cover", "link", "size", "view", "starts off", "event", "event", "event", "event", "event", "script", "script", "own", "own", "own", "lit parts"))
    if asks == "event":
        kind = rng.choice((114, 115, 116, 128, 128, 130, 130, 132, 62, 86))
        if kind == 114:
            rows = [("Type", "i", rng.choice((0, 0, 3, 4))), ("LinkType", "i", rng.randrange(10)), ("DropToFloor", "b", False), ("Path", "s", rng.choice((b"one", b"two"))), ("Name", "s", rng.choice((name, name, b""))),
                    ("Additional", "s", JOINT), ("Scale X", "f", 3)]
        else:
            maybe = {115: [("Time", "f", 1.5), ("IntensityDst", "f", 0.25), ("IntensitySrc", "f", rng.choice((0.75, -0.5))), ("EnableBefore", "b", flag()), ("DisableAfter", "b", flag())],
                     62: [("Time", "f", rng.choice((0.25, 0.4, 0.75)))], 86: [("Time", "f", 0.5)],
                     128: [("Enable", "b", flag()), ("Reset", "b", flag())], 130: [("Active", "b", flag()), ("DisableOnEmpty", "b", flag())]}.get(kind, [])
            rows = [("Name", "s", name), *(row for row in maybe if kind in (62, 86) or rng.random() < 0.8)]
            rng.shuffle(rows)
        data = values(rows)
        return f"event {kind}", dict(what="H", which=kind, a=len(data), more=data)
    if asks == "own":
        which = rng.choice("IIOOARVV-SSSSSSCCC")
        return f"own {which}", dict(what="W", which=ord(which), a=int(rng.random() < 0.7), b=int(flag()) if which == "V" else int(rng.random() < 0.8))
    how = 0
    if asks == "make":
        function, how = "FXCreateAndLink", rng.choice((0, 1, 3, 3))
        given = [("s", name), ("s", rng.choice((b"one", b"two"))), ("s", rng.choice((b"", b"", OTHER))), ("s", rng.choice((JOINT, JOINT, b"none"))), ("i", rng.choice((0, 0, 3, 259, 4, 260, 5, 1, 261))), ("i", rng.randrange(10)),
                 *three((0, 5, -40)), *three((0, 1.5)), ("b", flag()), ("b", flag()), *three((1, 1.0005, 3))]
        given = given[:rng.choice((6, 9, 12, 13, 14, 17, 17))]
    elif asks == "link":
        function, given = "FXLink", [("s", name), ("s", b""), ("s", JOINT), ("i", 0), ("i", rng.randrange(10)), *three((0, 5, -40)), *three((0, 1.5))][:rng.choice((5, 8, 11))]
    elif asks == "size":
        function, given = "FXSetScale", [("s", name), *three((1, 0.5, 2))]
    elif asks == "view":
        function, given = "FXEnableCulling", [("s", name), ("b", flag())]
    elif asks == "lit parts":
        names = [("s", rng.choice((*(part.encode() for part in PARTS), b"none"))) for _ in range(rng.randrange(4))]
        function, given = "InitDamageFX", [("i", len(names)), *names]
    elif asks == "cover":
        names = [("s", rng.choice((*(part.encode() for part in PARTS), b"none"))) for _ in range(rng.choice((0, 0, 1, 2)))]
        function, how, given = "FXCreateCustomMaterial", rng.choice((0, 1, 3, 3)), [("s", name), ("s", rng.choice((b"one", b"two"))), ("i", len(names)), *names, ("b", flag())]
    elif asks == "starts off":
        function, given = "FXDisableOnStart", [("s", name)]
    else:
        function = rng.choice(sorted(SCRIPTS))
        given = [*([] if "All" in function else [("s", name)]), ("b", flag()), ("b", flag())]
    data = values([(f"Param{i + 1}", *each) for i, each in enumerate(given)])
    return function, dict(what="C", which=how, a=len(function) + 1, b=len(data), more=function.encode() + b"\0" + data)


def kept(rng, both, spots):
    texts = rng.choice((None, b"", b"\0\0\0", b"dark\0glow\0\0", b"dark\0\0burst\0", b"\0glow\0"))
    both.do("N", int(texts is not None), len(texts or b""), more=texts or b"")
    effects.clear()
    both.do("S", MODEL | SHOWN | HAS_JOINT, bits(1), more=b"".join(matrix(rng, spots) for _ in range(COUNT_OF_MATRICES)))
    for _ in range(80):
        how = sum(bit for bit, chance in ((MODEL, 0.9), (SHOWN, 0.9), (HAS_JOINT, 0.8), (LEVEL, 0.9), (FOR_ICE, 0.3)) if rng.random() < chance)
        if rng.random() < 0.3:
            both.do("S", how | (GOING if rng.random() < 0.05 else 0), bits(rng.choice((1, 0.4))), more=b"".join(matrix(rng, spots) for _ in range(COUNT_OF_MATRICES)))
        if rng.random() < 0.1:
            both.do("D", rng.randrange(4))
        if rng.random() < 0.2:                      # another action: some names twice, some that it hasn't, an empty one
            rows = [(each, "s", b",".join(rng.choice((b"left", b"right", b"third", b"none", b"")) for _ in range(rng.randrange(5)))) for each in ("Enabled", "Active") if rng.random() < 0.7]
            data = values(rows)
            both.do("T", int(rng.random() < 0.8), len(data), more=data)
            found["another action"] += 1
        what, step = asked(rng)
        said = both.do(**step)
        found[what] += 1
        found["kept"] = max(found["kept"], sum(not each.startswith(("script ", "flies ", "is given back ", "dissolves ", "and ", "hurt ", "loses ", "struck ", "in ")) for each in said))
        for each in ("flies", "is given back"):
            found[each] += sum(line.startswith(each + " ") for line in said)


def drawn(rng):
    for turn in range(12):
        kinds = [shapes.POLYGONS if i % 2 else shapes.PLAIN[i // 2 % 3] for i in range(12)]
        made = [shapes.shape(rng, kind) for kind in kinds]
        layers = [rng.choice((b"GENERIC", b"GENERIC", b"PLAYER_COLLISIONS", b"HITTABLE_ENEMY")) for _ in kinds]
        file = b"MSCD" + bytes(4) + struct.pack("<I", 1) + b"layer\0" + struct.pack("<I", len(kinds)) + b"".join(
            b"thing_%d\0\0\0" % i + layer + b"\0\1" + kind + b"\0" + data for i, (kind, layer, (data, _)) in enumerate(zip(kinds, layers, made)))
        both, spots = space.Both(file, space.file_of([], [])), []
        for i, (_, points) in enumerate(made):
            x, y, size = rng.randrange(-400, 400), rng.randrange(-250, 250), rng.choice((4, 16))
            both.do("c", i, more=struct.pack("<f", size))
            both.do("p", i, more=shapes.at_place(x, y, rng.choice((0, 25))))
            both.do("t", i, rng.random() < 0.6)
            both.do("a", i, 0)
            spots += [(a * size + x, b * size + y) for a, b in points if math.isfinite(a) and math.isfinite(b) and abs(a) + abs(b) < 1e6]
        both.do("s")
        for _ in range(4):
            kept(rng, both, spots)
        for _ in range(8):
            given = rng.choice((0, 1, 2, 3))
            texts = {2: b"\0\0\0", 3: b"\0\0own_burst\0"}.get(given, b"")
            both.do("N", int(given > 0), len(texts), more=texts)
            for _ in range(25):
                how = sum(bit for bit, chance in ((MODEL, 0.9), (SHOWN, 0.9), (GOING, 0.05), (HAS_JOINT, 0.8), (LEVEL, 0.9)) if rng.random() < chance)
                both.do("S", how, bits(rng.choice((1, 1, 0.4, 0))), more=b"".join(matrix(rng, spots) for _ in range(COUNT_OF_MATRICES)))
                if rng.random() < 0.3:
                    both.do("V", 0, int(rng.random() < 0.7))
                if rng.random() < 0.2:
                    both.do(rng.choice("OA"))
                if rng.random() < 0.3:
                    what, kind, data = "burst", 86, values([("Time", "f", rng.choice((0.25, 0.3)))])
                else:
                    kind, (what, data) = 114, shown_once(rng, how)
                floors.clear()
                said = both.do("E", kind, len(data), more=data)[:-8]
                found["on a floor that is there"] += bool(floors)
                if len(said) > 1:
                    raise SystemExit("the original shows more than one")
                if said and " along " in said[0]:
                    for step in "GGL":              # what it hangs on goes elsewhere, and in the end alone
                        both.do("S", how, bits(1), more=b"".join(matrix(rng, spots) for _ in range(COUNT_OF_MATRICES)))
                        both.do(step)
                    found["on the floor, but going along"] += what.startswith("on")
                was_put = said and said[0].split()[1:4] != [f"{bits(v):x}" for v in (1, 2, 3)]
                found[f"{what}: {'none' if not said else 'an effect' if was_put else 'an effect that is put nowhere'}"] += 1
    least = {"on a floor that is there": 40, "burst: an effect": 40, "burst: none": 40, **{f"{how} by {link}: an effect": 25 for how in ("put", "on the floor") for link in range(4)}, **{f"put by {link}: an effect": 25 for link in range(4, 10)}, "on the floor, but going along": 5, "put by 3: an effect that is put nowhere": 10,
             "flies": 40, "is given back": 100, "kept": 4, **{each: 50 for each in ("FXCreateAndLink", "FXCreateCustomMaterial", "FXDisableOnStart", "FXEnableCulling", "FXLink", "FXSetScale", *SCRIPTS)},
             **{f"event {kind}": 50 for kind in (62, 86, 114, 115, 116, 128, 130, 132)}, "anew": 40, "laid": 400, "laid on parts": 10, "another action": 300, "InitDamageFX": 50, "struck": 200, **{f"own {each}": 20 for each in "IOARVS"}}
    if short := [each for each, count in least.items() if found[each] < count]:
        raise SystemExit(f"too few of {short}: {dict(found)}")
    return ", ".join(f"{count} {what}" for what, count in sorted(found.items()))


if __name__ == "__main__":
    space.Original = Original
    space.ours = subprocess.Popen([os.environ["MSR_PROGRAM"]], stdin=subprocess.PIPE, stdout=subprocess.PIPE)
    ways = Branches(uc, (COLD, COLD + 236))
    print(f"{drawn(random.Random('effects of an entity'))}; {ways.check(20, {0x2EF628: 'there is always room for one'})} conditions of the cold either way")
