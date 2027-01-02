#!/usr/bin/env python3
"""The scene of a cutscene's take, ours (src/game/world/take_scene.cpp) against the original's: it begins (0x1BA3F4 with its cast, 0x1D78C0, 0x1EAE3C and 0x1EB080), steps (0x1BAB74 with 0x1EAFA0, 0x1D7B50 and
0x1D8048), puts whom an actor stands for where that one ends (0x1FA324), hands over (0x1D7EE0), shows an actor (0x59C930), is skipped (0x59CAC0) and ends (0x13FFB4). Takes with one to three actors, each with
other parts, that stand for someone, for nobody or for Samus; after each request every call that left the scene is compared in its order, with what the take, the camera and each actor keep.

Stood in for on both sides, and noted: the parts of an entity, the camera, the drawing, the scripts, who is found by a name and the change to Samus or the ball. An entity is shown, put and turned by stand-ins too;
that it is turned on or off runs (0x1B9B64), and so does a part's (0x17F5A0).
Never asked: a step or a skip with an actor that has no animation part, where the original reads through null, and a movement other than a character's, as no other stands in a take.
Run by the test ledger (docs/testing.md), which sets MSR_PROGRAM."""
import collections
import os
from pathlib import Path
import random
import struct
import subprocess
import sys

sys.path.insert(0, str(Path(__file__).resolve().parent))
import sub_areas as guest  # noqa: E402
from branches import Branches  # noqa: E402
from sub_areas import arg, put, uc, word  # noqa: E402

arm = guest.arm
CODE = {0x13FFB4: 1420, 0x1BA3F4: 1920, 0x1D78C0: 656, 0x1D7B50: 288, 0x1D7EE0: 140, 0x1D8048: 88, 0x1EAE3C: 356, 0x1EAFA0: 224, 0x1EB080: 880, 0x1FA324: 1556, 0x202B38: 104, 0x59C930: 368, 0x59CAC0: 520,
        0x59C140: 28}
NAMES = {0x708354: "FullBody", 0x708C48: "Samus", 0x708908: "morphball", 0x708900: "MODELUPDATER", 0x708D94: "Speed Multiplier", 0x707E28: "Anim Speed", 0x707E2C: "ANIMATED", 0x70882C: "ManuallyControlled",
         0x70827C: "ExitInterpTime", 0x708288: "ExitWantsToForceEntitiesInFOV", 0x708638: "InitInterpFactor", 0x70863C: "InitInterpTime", 0x708B5C: "RawChange", 0x707E3C: "AnimPosOffsetX", 0x707E40: "AnimPosOffsetY",
         0x707E44: "AnimPosOffsetZ", 0x708230: "EmbeddedSpritesSuffix", 0x707FA4: "Can Blend to Relax", 0x707D94: "AINAVIGATION", 0x708614: "IngameEntityName", 0x7049F8: ""}
WAYS = {"input": 0x13C, "movement": 0x148, "player": 0x14C, "samus": 0x150, "animation": 0x15C, "model": 0x160, "AI": 0x16C, "attack": 0x180, "effects": 0x194, "navigation": 0x19C}
METHODS = guest.RETURN + 0x800                          # a word of it for each function of a class that is stood in for
NO_TEXT = (0, 0, 0, 0, 0xFFFFFFFF)
found = collections.Counter()
now = None
bits = lambda value: struct.unpack("<I", struct.pack("<f", value))[0]            # noqa: E731
real = lambda value: struct.unpack("<f", struct.pack("<I", value))[0]            # noqa: E731
short = lambda value: real(bits(value))                                          # noqa: E731
byte = lambda at: uc.mem_read(at, 1)[0]                                          # noqa: E731
signed = lambda value: value - (value >> 31 << 32)                               # noqa: E731
s = lambda i: uc.reg_read(getattr(arm, f"UC_ARM_REG_S{i}"))                      # noqa: E731
give = lambda i, value: uc.reg_write(getattr(arm, f"UC_ARM_REG_S{i}"), value)    # noqa: E731
on_stack = lambda i: word(uc.reg_read(arm.UC_ARM_REG_SP) + 4 * i)                # noqa: E731
three = lambda at: "{:x} {:x} {:x}".format(*guest.words(at, 3))                  # noqa: E731
named = lambda at: guest.text_at(word(word(at))).decode()                        # noqa: E731
text = lambda at: guest.text_at(at).decode()                                     # noqa: E731


def room(count):
    at = guest.allocate(count)
    uc.mem_write(at, bytes(count))
    return at


def string(at, its):
    guest.name_text(at, its.encode()) if its else put(at, *NO_TEXT)


def say(line):
    now.said.append(line)
    return 0


def sees(entity, visible):
    say(f"entity {entity.id} {'seen' if visible else 'unseen'}")
    if entity.parts.get("model"):
        uc.mem_write(entity.parts["model"] + 0x41, bytes([visible]))
    return 0


entity_at = lambda at: now.entities[at]                                          # noqa: E731
owner = lambda part: entity_at(word(part + 8))                                   # noqa: E731
frame_of = lambda entity: int(entity.seconds * 30 + 0.01)                        # noqa: E731


def steps():
    its = entity_at(arg(0))
    say(f"steps {its.id} {s(0):x} told {word(its.tree + 0x100) if its.tree else 0:x}")
    its.seconds = short(its.seconds + real(s(0)))
    put(its.at + 0x1BC, word(its.at + 0x1BC) + 1)
    return 0


def timed(entity, seconds, since):
    say(f"time {entity.id} {seconds:x} {since}")
    entity.seconds = real(seconds)
    return 0


def back(value):
    give(0, value)
    return 0


def tag():
    speed = owner(arg(0)).speed
    if speed:
        put(arg(3), speed)
    return int(speed != 0)


def joint_in():
    its = owner(arg(0))
    say(f"joint {its.id} {s(0):x} {named(arg(1))} {named(arg(2))} {on_stack(0) & 0xFF}")
    found["a joint that isn't there"] += not its.joint_is_there
    if its.joint_is_there:
        put(arg(3), *its.joint)
    return int(its.joint_is_there)


def file():
    options = "" if not arg(1) else "".join(sorted(f" {name}={value:x}" for name, value in now.options))
    now.options.clear()
    return say(f"camera's file '{named(arg(3))}'{options}")


def finds(name):
    say(f"finds entity {name}")
    return now.named.get(name, 0)


def part():
    its, which = entity_at(arg(0)), named(arg(1))
    return its.parts.get("navigation", 0) if which == "AINAVIGATION" else 0


def option(value):
    now.options.append((named(arg(1)), value))
    return 0


def ordered():
    at = arg(1)
    if byte(at + 0x10) != 1:
        raise SystemExit("an order without a look")
    return say(f"order {owner(arg(0)).id} {three(at + 4)} kind {word(at + 0x28)} {arg(2)}")


def sounds_end():
    if arg(3) != 1 or on_stack(0) != 1:
        raise SystemExit("sounds end in another way")
    return say(f"sounds end {entity_at(arg(0)).id} {arg(1)} {arg(2)}")




STANDS = {
    0x19E928: lambda: room(arg(0)), 0x30490C: lambda: 0, 0x156A1C: lambda: 0, 0x1D08EC: lambda: 0, 0x1D13D4: lambda: 0, 0x194DDC: lambda: 0, 0x202C54: lambda: 0, 0x202CB8: lambda: 0, 0x1C715C: lambda: 0, 0x1ED108: lambda: 0,
    0x1D7C70: lambda: 0, 0x1802CC: lambda: now.camera, 0x1C6B10: lambda: say("camera's shaking stops"), 0x19CBA0: lambda: say(f"packs locked {arg(1)}"), 0x1ED170: lambda: word(now.scene),
    0x1B7478: lambda: put(now.scene, arg(1)) or 0, 0x1D9C68: lambda: back(now.slanted), 0x19B320: lambda: setattr(now, "slanted", s(0)) or 0, 0x1B972C: lambda: setattr(now, "in_cutscene", arg(1)) or 0,
    0x14322C: lambda: say("shared effects end"), 0x1B7A8C: lambda: say(f"thing {arg(1):x} {arg(2)}"), 0x18267C: lambda: now.steers, 0x185948: lambda: 0x1234, 0x163DB8: lambda: say("camera's file stops"),
    0x218A3C: lambda: option(arg(2) & 0xFF), 0x1DCE6C: lambda: option(s(0)), 0x185954: file, 0x1C6B84: lambda: say(f"camera plays {arg(2)}"), 0x18406C: lambda: say(f"script {text(arg(0))}"),
    0x15CF18: lambda: say("turns are chosen"), 0x1C8840: lambda: timed(owner(arg(0)), bits(arg(2) / 30), 0), 0x1C8804: lambda: timed(owner(arg(0)), s(0), arg(2)), 0x1A5654: lambda: now.player,
    0x1F2000: lambda: finds(named(arg(1))), 0x1C5E0C: lambda: finds(named(arg(1))), 0x1A52D8: lambda: say(f"asks for Samus {arg(1)} {arg(2)} {arg(3)} '{named(on_stack(0))}' {on_stack(1)}"),
    0x1F2074: lambda: say(f"asks for the ball {arg(1)} {arg(2)}"), 0x1D6480: lambda: sees(entity_at(arg(0)), arg(1)), 0x1D73E0: lambda: arg(2) and 1 / 0 or say(f"put {entity_at(arg(0)).id} {three(arg(1))}"),
    0x1D7200: lambda: say(f"faces {entity_at(arg(0)).id} {three(arg(1))}"), 0x1B6664: lambda: say(f"unseen {now.held[arg(0) - 0x10].id} {arg(1)}"), 0x1F827C: lambda: say(f"colors {now.held[arg(0)].id}"),
    0x1F823C: lambda: say(f"again {now.held[arg(0)].id}"), 0x1F1F4C: lambda: say(f"effects {owner(arg(0)).id} {arg(1)} {arg(2)}"), 0x19B834: sounds_end,
    0x1E1FF8: lambda: say(f"play {owner(arg(0)).id} {named(arg(1))} {s(0):x} {arg(2):x} {signed(arg(3))}") or 1, 0x1E1F48: lambda: say(f"hold {owner(arg(0)).id} {arg(1)}"),
    0x17607C: lambda: say(f"stop all {owner(arg(0)).id}"), 0x1E07F0: lambda: say(f"hurt ends {owner(arg(0)).id}"), 0x202BA0: lambda: say(f"struck ends {owner(arg(0)).id}"),
    0x1A6808: lambda: say(f"forgets {owner(arg(0)).id}"), 0x19B850: steps, 0x1D846C: lambda: owner(arg(0)).frames, 0x1D849C: tag, 0x1D83EC: lambda: owner(arg(0)).action, 0x1D8444: lambda: frame_of(owner(arg(0))),
    0x1D8414: lambda: back(bits(owner(arg(0)).seconds)), 0x203F64: lambda: say(f"has {owner(arg(0)).id} {named(arg(1))}") or owner(arg(0)).has, 0x20A35C: joint_in, 0x1D80B8: lambda: arg(0),
    0x1D97E4: lambda: say(f"finds {owner(arg(0)).id} {named(arg(1))}") or owner(arg(0)).action, 0x1E9878: part, 0x1C8ECC: lambda: 0, 0x1EB828: lambda: 1, 0x1E2360: ordered,
    0x1ED38C: lambda: now.trees[arg(0)].relaxes, 0x1D42CC: lambda: say(f"at once {now.held[arg(0)].id} {s(0):x} {arg(1)}"), 0x1B2090: lambda: say(f"ear {three(arg(1))}"),
    0x148C64: lambda: say("camera eases"), 0x148D50: lambda: say(f"camera looks again {arg(1)}"), 0x5AB424: lambda: 0x70816C, 0x164658: lambda: say(f"look {arg(2)} {arg(3)}"),
}
METHOD = {
    ("entity", 0x58): lambda: say(f"entity {owner(arg(0)).id} on"), ("entity", 0x5C): lambda: say(f"entity {owner(arg(0)).id} off"),
    ("AI", 0x58): lambda: say(f"AI {owner(arg(0)).id} on"), ("AI", 0x5C): lambda: say(f"AI {owner(arg(0)).id} off"),
    ("movement", 0x58): lambda: say(f"movement {owner(arg(0)).id} on"), ("movement", 0x5C): lambda: say(f"movement {owner(arg(0)).id} off"),
    ("movement", 0xA8): lambda: say(f"stands {owner(arg(0)).id} {three(arg(1))}"), ("movement", 0xCC): lambda: say(f"stops {owner(arg(0)).id} {arg(1)}"),
    ("movement", 0xD0): lambda: say("asks {} {}, {}, {:x}".format(owner(arg(0)).id, three(arg(1)), three(arg(2)), word(arg(3)))),
    ("animation", 0x54): lambda: say(f"animation {owner(arg(0)).id} {s(0):x}"), ("model", 0x54): lambda: say(f"model {owner(arg(0)).id} {s(0):x}"),
    ("model", 0x70): lambda: say(f"model {owner(arg(0)).id} {'seen' if arg(1) else 'unseen'}"), ("effects", 0x70): lambda: say(f"effects {owner(arg(0)).id} {'seen' if arg(1) else 'unseen'}"),
    ("player", 0x134): lambda: say(f"input ends {owner(arg(0)).id}"), ("player", 0x138): lambda: say(f"input begins {owner(arg(0)).id}"),
    ("attack", 0xA0): lambda: say(f"attack begins {owner(arg(0)).id}"), ("attack", 0xA4): lambda: say(f"attack ends {owner(arg(0)).id}"),
    ("camera", 0x54): lambda: say(f"camera steps {s(0):x}"), ("steers", 0x08): lambda: 0x1234, ("sound", 0x54): lambda: say(f"placed sound {s(0):x}"),
}
METHOD_AT = {key: METHODS + 4 * i for i, key in enumerate(METHOD)}
for at, its in [*STANDS.items(), *((METHOD_AT[key], does) for key, does in METHOD.items())]:
    if at in guest.HOOKS:
        uc.hook_del(guest.HOOKS[at])
    guest.CALLED[at] = its
    guest.HOOKS[at] = uc.hook_add(guest.UC_HOOK_CODE, guest.at_call, begin=at, end=at)


class Entity:
    """One of the original's with the parts that a row of the request names."""
    def __init__(self, its, name):
        self.id, self.at, self.parts, self.seconds, self.tree = name, room(0x1D0), {}, 0.0, 0
        now.entities[self.at] = self
        put(self.at + 0x3C, guest.name(its["name"].encode()))
        uc.mem_write(self.at + 0x1C4, bytes([its["on"]]))
        uc.mem_write(self.at + 0x120, bytes([its["waits"] > 0]))
        put(self.at + 0x60, int(its["waits"] == 2))
        witness = self.part("entity", 1)
        row = room(4)
        put(row, witness)
        put(self.at + 0x44, row, 1)
        if its["animation"]:
            self.__dict__.update({key: its["animation"][key] for key in ("frames", "speed", "has", "joint_is_there", "relaxes", "joint")})
            animation, self.tree, self.action = self.part("animation", 1), room(0x110), room(0x28)
            put(animation + 0x30, self.tree, guest.name(b"relax"))
            put(animation + 0x124, animation)
            uc.mem_write(animation + 0xB8, bytes([its["animation"]["back"]]))
            put(self.tree + 0x100, 0x1F)
            now.trees[self.tree] = self
            put(self.action + 4, its["animation"]["repeats"])
            put(self.action + 0xC, self.frames)
            put(self.action + 0x20, guest.name(b"walk"))
        if its["model"]:
            model = self.part("model", 1)
            uc.mem_write(model + 0x41, bytes([its["visible"]]))
            if its["model"] > 1:
                held, drawn, shape = room(0x100), room(0x50), room(0x30)
                put(model + 0x30, held)
                put(held + 0xF0, drawn)
                put(drawn + 0x44, shape)
                put(shape + 0x24, int(its["model"] > 2))
                now.held[held] = now.held[drawn] = self
        for which in ("effects", "AI", "movement", "input", "player", "samus", "attack", "navigation"):
            if its[which] is not None:
                self.part(which, its[which])

    def part(self, which, enabled):
        at = room(0x200)
        put(at, now.tables.get(which, 0))
        put(at + 8, self.at)
        uc.mem_write(at + 0x18, bytes([enabled]))
        if which in WAYS:
            put(self.at + WAYS[which], at)
            self.parts[which] = at
        return at


class Original:
    def new(self, its):
        guest.begin()
        self.said, self.options, self.entities, self.named, self.trees, self.held, self.tables = [], [], {}, {}, {}, {}, {}
        for which, at in METHOD:
            if which not in self.tables:
                self.tables[which] = room(0x140)
            put(self.tables[which] + at, METHOD_AT[which, at])
        for at, name in NAMES.items():
            guest.new_name(at, name.encode())
        put(0x705100, 6)
        put(0x7050E4, 1)
        put(0x7997F0, 0, 0, bits(1.0))
        self.manager, self.scene, self.fade, scenario = room(0xC80), room(4), guest.GAME + 0x75C, room(0x2E0)
        for at in (0x76F218, 0x76F228, 0x76F340, 0x76F360, 0x76F290, 0x76F2C8):
            put(at, room(0x10))
        put(0x76F320, self.manager)
        put(0x76F240, room(0x140))
        put(word(0x76F240) + 0x138, 1)
        put(guest.GAME + 0x318, scenario)
        rows = room(8)
        for i in range(its["placed sounds"]):
            put(rows + 4 * i, room(0x10))
            put(word(rows + 4 * i), self.tables["sound"])
        put(scenario + 0x2D0, rows, its["placed sounds"])
        uc.mem_write(self.fade, bytes(0x28))
        rectangle = room(0x118)
        put(self.fade, rectangle)
        uc.mem_write(self.fade + 0x24, bytes([its["out"]]))
        uc.mem_write(self.fade + 5, bytes([its["fade waits"]]))
        uc.mem_write(rectangle + 0xE4, bytes([its["fading"]]))
        self.camera, self.steers = room(0x200), room(0x400)
        put(self.camera, self.tables["camera"])
        put(self.camera + 0x30, room(0x100))
        put(word(self.camera + 0x30) + 0xEC, room(0x90))
        put(self.camera + 0xD4, *its["reach"])
        put(self.steers, self.tables["steers"])
        put(self.steers + 0x34, *its["from"])
        put(self.steers + 0x304, *its["to"])
        self.slanted, self.in_cutscene = its["slanted"], 0
        put(self.scene, its["light"])

        take = self.take = room(0x20C)
        put(take + 0x34, guest.name(its["camera file"].encode()))
        things = room(0xC * its["things"] + 4)
        for i in range(its["things"]):
            put(things + 0xC * i, guest.name(f"thing{its['things'] - i}".encode()))
        put(take + 0x50, things, its["things"])
        for at, key in (0x68, "next"), (0xA4, "starts"), (0xCC, "skips"):
            string(take + at, its[key])
        for at in (0x7C, 0x90, 0xB8, 0xE0):
            put(take + at, *NO_TEXT)
        uc.mem_write(take + 0x108, bytes([1, its["can be skipped"]]))
        uc.mem_write(take + 0x12C, bytes([its["effects off"], its["file colors"]]))
        uc.mem_write(take + 0x158, bytes([its["keeps slanted"]]))
        put(take + 0x10C, *its["at"])
        put(take + 0x130, *its["times"])
        put(take + 0x148, bits(200.0), bits(-1.0), bits(-1.0), bits(-1.0))
        self.actors, self.player, row = [], 0, take + 8
        for i, each in enumerate(its["actors"]):
            at = room(0x38)
            plays, other = Entity(each["plays"], f"a{i}"), Entity(each["other"], f"o{i}")
            put(at, plays.at, 0, *(guest.name(each[key].encode()) for key in ("name", "joint", "after", "action")), each["after frame"] & 0xFFFFFFFF)
            put(at + 0x28, each["from"] & 0xFFFFFFFF, each["until"] & 0xFFFFFFFF)
            uc.mem_write(at + 0x30, bytes([each["made"], each["other seen"]]))
            self.actors.append(at)
            if its["player"] == i:
                self.player = other.at
            if each["found"] == 1 and each["name"]:
                self.named[each["name"]] = other.at
            elif each["found"] == 2 and each["name"]:
                self.named[each["name"]] = 0
            if i == its["main"]:
                put(take + 0x100, at)
            else:
                chained = room(8)
                put(row, chained)
                put(chained, at)
                row = chained + 4

    def do(self, what, *given):
        global now
        now = self
        if what == "new":
            self.new(given[0])
        self.said.clear()
        if what == "begin":
            guest.call(0x1BA3F4, self.take)
        elif what == "step":
            give(0, given[0])
            guest.call(0x1BAB74, self.take)
        elif what == "end":
            guest.call(0x13FFB4, self.take)
        elif what == "skip":
            guest.call(0x59CAC0, self.take)
        elif what == "shows":
            like = room(0x14)
            string(like, given[0])
            guest.call(0x59C930, self.take, like, *given[1:])
        take = self.take
        self.said.append(f"take goes {byte(take + 0xF4)} over {byte(take + 0xF5)} whole {byte(take + 0xFC)} at {word(take + 0xF8):x} light {word(self.scene)} slanted {self.slanted:x} in {self.in_cutscene} "
                         f"fade {byte(self.fade + 5)} camera {word(self.camera + 0xD4):x} {word(self.camera + 0xD8):x} file {word(self.steers + 0x164):x} {word(self.steers + 0x168):x}")
        for at in self.actors:
            other = word(at + 4)
            self.said.append(f"actor {self.entities[word(at)].id} for {self.entities[other].id if other else '-'} until {signed(word(at + 0x2C))} over {byte(at + 0x32)} off {byte(at + 0x33)} {byte(at + 0x34)} "
                             f"steps {int(word(other + 0x1BC) == 1) if other else 0}")
            if other:
                put(other + 0x1BC, 7)
        return list(self.said)


def a_joint(rng):
    """A turn, with a place."""
    import math
    a, b, c = (rng.uniform(-3.2, 3.2) if rng.random() < 0.7 else 0.0 for _ in range(3))
    sa, ca, sb, cb, sc, cc = math.sin(a), math.cos(a), math.sin(b), math.cos(b), math.sin(c), math.cos(c)
    turn = [[cb * cc, sa * sb * cc - ca * sc, ca * sb * cc + sa * sc], [cb * sc, sa * sb * sc + ca * cc, ca * sb * sc - sa * cc], [-sb, sa * cb, ca * cb]]
    return [bits(value) for row in turn for value in (*row, rng.uniform(-900, 900))] + [0, 0, 0, bits(1.0)]


def an_entity(rng, name, plays):
    some = lambda often: rng.random() < often                                    # noqa: E731
    return {"name": name, "on": int(some(0.2 if plays else 0.9)), "waits": rng.choice((0,) * 8 + (1, 2)),
            "animation": {"frames": rng.randrange(5, 25), "repeats": int(some(0.15)), "back": int(some(0.1)), "speed": bits(rng.choice((0.5, 2.0, 1.5))) if some(0.3) else 0, "has": int(some(0.9)),
                          "joint_is_there": int(some(0.92)), "relaxes": int(some(0.5)), "joint": a_joint(rng)} if some(0.95) else None,
            "model": rng.choice((0, 1, 2, 2, 2, 3)), "visible": int(some(0.5)), "effects": 1 if some(0.6) else None,
            **{which: int(some(0.8)) if some(0.6) else None for which in ("AI", "movement", "input")}, **{which: 1 if some(often) else None for which, often in (("player", 0.4), ("samus", 0.2), ("attack", 0.5), ("navigation", 0.5))}}


def a_take(rng):
    a = rng.choice
    some = lambda often: rng.random() < often                                    # noqa: E731
    number = lambda far: bits(rng.uniform(-far, far))                            # noqa: E731
    actors, names = [], rng.sample(("Samus", "morphball", "drone", "gate"), 3)
    for i in range(rng.randrange(1, 4)):
        start = a((0, 0, 0, 1, 4, 9, -1))
        actors.append({"name": names[i] if some(0.85) else "", "made": int(some(0.2)), "found": a((1, 1, 1, 1, 1, 0, 2)), "joint": "root" if some(0.9) else "", "after": a(("relax", "run", "stand")) if some(0.9) else "",
                       "action": a(("walk", "walk", "0")), "after frame": a((0, 0, 3, 12)), "from": start, "until": a((-1, -1, 2, 5, 11)), "other seen": int(some(0.7)),
                       "plays": an_entity(rng, a(("rock", "rocky", "bat", "bat_rock")) + ("" if some(0.3) else f"_{i}"), True), "other": an_entity(rng, "other", False)})
        if not actors[-1]["made"] and actors[-1]["found"] == 2:
            actors[-1]["found"] = 0
    return {"reach": [number(900), number(900)], "from": [number(900) for _ in range(3)], "to": [number(900) for _ in range(3)], "slanted": number(3), "light": rng.randrange(2), "out": int(some(0.6)),
            "fade waits": int(some(0.2)), "fading": int(some(0.2)), "placed sounds": rng.randrange(3), "camera file": "camera", "things": rng.randrange(3), "next": "another" if some(0.5) else "",
            "starts": "Scenario.starts" if some(0.5) else "", "skips": "Scenario.skips" if some(0.5) else "", "can be skipped": int(some(0.8)), "effects off": rng.randrange(2), "file colors": rng.randrange(2),
            "keeps slanted": int(some(0.3)), "at": [number(900) for _ in range(3)], "times": [bits(a((-1.0, 0.5, 0.0, -2.0))), bits(a((-1.0, 0.5))), bits(a((-1.0, 0.25, 0.0)))], "main": rng.randrange(len(actors)),
            "actors": actors, "player": a((0, 0, 0, 1, 9))}


def words_of(entity):
    its = entity
    yield from (its["name"], its["on"], its["waits"], int(its["animation"] is not None))
    if its["animation"]:
        yield from (its["animation"][key] for key in ("frames", "repeats", "back", "speed", "has", "joint_is_there", "relaxes"))
        yield from its["animation"]["joint"]
    yield its["model"]
    if its["model"]:
        yield its["visible"]
    yield int(its["effects"] is not None)
    for which in ("AI", "movement", "input"):
        yield int(its[which] is not None)
        if its[which] is not None:
            yield its[which]
    yield from (int(its[which] is not None) for which in ("player", "samus", "attack", "navigation"))


def line_of(its):
    yield from (*its["reach"], *its["from"], *its["to"], its["slanted"], its["light"], its["out"], its["fade waits"], its["fading"], its["placed sounds"], its["camera file"], its["things"], its["next"], its["starts"], its["skips"],
                its["can be skipped"], its["effects off"], its["file colors"], its["keeps slanted"], *its["at"], *its["times"], its["main"], len(its["actors"]), its["player"])
    for each in its["actors"]:
        yield from (each["name"], each["made"], each["found"], each["joint"], each["after"], each["action"], *(each[key] & 0xFFFFFFFF for key in ("after frame", "from", "until")), each["other seen"])
        yield from words_of(each["plays"])
        yield from words_of(each["other"])


def requests(rng):
    its = a_take(rng)
    steps = all(each["plays"]["animation"] for each in its["actors"])
    yield "new", its
    shows = lambda: ("shows", rng.choice(("rock", "bat", "ock", "y", "nobody")), rng.randrange(2), rng.randrange(2))      # noqa: E731
    for _ in range(rng.choice((1, 1, 2))):
        yield ("begin",)
        if rng.random() < 0.1:
            yield ("begin",)
        for _ in range(rng.randrange(0, 12) if steps else 0):
            yield "step", bits(rng.choice((1 / 60, 1 / 30, 1 / 30, 0.1, 0.1, 0.2, 0.0)))
            if rng.random() < 0.1:
                yield shows()
        if steps and rng.random() < 0.4:
            yield ("skip",)
        if rng.random() < 0.3:
            yield shows()
        yield ("end",)


def main():
    ours = subprocess.Popen([os.environ["MSR_PROGRAM"]], stdin=subprocess.PIPE, stdout=subprocess.PIPE, text=True)

    def send(what, *given):
        line = line_of(given[0]) if what == "new" else given
        print(what, *(each or "-" if isinstance(each, str) else f"{each:x}" for each in line), file=ours.stdin, flush=True)
        said = []
        while (its := ours.stdout.readline()) not in (".\n", ""):
            said.append(its.rstrip("\n"))
        return said

    rng, original, ways, count, last = random.Random("take scene"), Original(), Branches(uc, *((at, at + size) for at, size in CODE.items())), 0, []
    for _ in range(2500):
        for line in requests(rng):
            last = [*last, line] if line[0] != "new" else []
            wanted, got = original.do(*line), send(*line)
            count += 1
            found[line[0]] += 1
            for each in wanted:
                found[each.split()[0]] += 1
            if wanted != got:
                differs = next(i for i, both in enumerate([*zip(wanted, got), (0, 1)]) if both[0] != both[1])
                raise SystemExit(f"request {count} {last}: line {differs}\n  original {wanted[max(differs - 4, 0):differs + 3]}\n  ours     {got[max(differs - 4, 0):differs + 3]}")
    print(dict(sorted(found.items())))
    print(f"{count} requests alike, {ways.check(20, NEVER)} conditions either way")


NEVER = {at: why for why, those in {
    "no take that is played has texts of its own, lights, an ear of its own or a level that isn't seen (docs/left-out.md)": ((0x13FFE4, 0x140004), 0x140084, 0x1400E0, 0x1400F4, 0x1404B4, 0x1BA5D4, 0x1BA5E4, (0x1BA5F4, 0x1BA614), 0x1BAAB0),
    "the camera and what steers it are there, and the take's handles of both": (
        (0x140118, 0x14017C), 0x14018C, 0x140190, 0x1401F8, 0x1401FC, 0x140224, 0x14022C, (0x1BA460, 0x1BA4F8), (0x1BA510, 0x1BA568), 0x1BA6E4, 0x1BA708, (0x1BA738, 0x1BA7D8), 0x1BA7F0, 0x1BA7F4, 0x1BA97C, 0x1BA984, 0x1BA9B0),
    "what is made once is there": (0x1BA64C, 0x1BA664, 0x1BAA04, 0x1BAA1C, (0x59CC2C, 0x59CC88)),
    "there is a main actor, and an actor has its entity with a name": (0x140284, 0x140288, 0x14028C, 0x140344, 0x1403A8, 0x140484, 0x14049C, 0x1BAA4C, 0x1D7908, 0x1D7AA4, 0x1D7EFC, 0x1D7F00, 0x1EAE54, 0x59C964, 0x59C99C, 0x59C9A0,
                                                                       0x59C9BC, 0x59CA30, 0x59CA48, 0x59CA80, 0x59CA84, 0x59CB3C, 0x59CB64, 0x59CB74, 0x59CC00),
    "a part that was turned off is still there": (0x140300, 0x140304, 0x140324, 0x140328, 0x140420, 0x140424, 0x140444, 0x140448),
    "left out: a start script isn't called while the intro's test runs, what an interpolation is told, and a name that begins with a =": (0x1BA9E0, 0x1EB024, 0x1EB044, 0x1EB0CC, (0x1EB17C, 0x1EB1D0)),
    "0x1D78C0 is for the others and 0x1EAE3C for the main one": (0x1D7A40, 0x1EAF84),
    "the empty name isn't counted, and a name is": (0x1EB0C0, 0x1EB278, 0x1FA4A4, 0x1FA5B4, 0x1FA618),
    "the part of that name is of its class, and who is placed has an animation": (0x1FA878, 0x202B50),
}.items() for at in those}

if __name__ == "__main__":
    main()
