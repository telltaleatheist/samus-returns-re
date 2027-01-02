#!/usr/bin/env python3
"""The Grapple Beam as it flies, ours (src/game/world/grapple_beam.h) against the original's: its steps (0x39A760) in all of its states, with what it meets on its line (0x3988D0, 0x397FD4, 0x399BB8), where it
swings (0x5BB468), how it takes hold (0x399D94, 0x3982C0, 0x3A5ECC, 0x3A615C, 0x5BBDAC), when a wall is between (0x399F74) and when it lets go (0x399A7C); the places of its pieces (0x39A8C8); and all that its gun
does with it (0x2D6764, 0x2D5F04, 0x2D5E80, 0x2D5F28, 0x2D6974, 0x2D6870, 0x2D5DDC, 0x2D63F4, 0x2D6388, 0x2D68B4, 0x5AA6F0, 0x5AA798, 0x34C9F8, by a script 0x2C832C, 0x39A834).

Drawn places about her muzzle: walls of boxes and polygons, blocks, creatures, and points of each kind with one or two colliders. She aims to one of eight sides and moves on, and from step to step something is asked of
the gun. After each the beam, its place, its gun and what is told to effects are compared bit by bit.

Stood in for in the original: the way that she aims (0x399994), her muzzle (0x1BD000), the tags of her action (0x1ED38C), how a creature takes it and whom it hurts (its life part's, and 0x2E3348), what happens to a
block (0x2E3234), the effects (0x1C5C40, 0x26A488, 0x1A058C), the pool of pieces (0x1E96A8, 0x1E9680, 0x58D968), the scripts (0x20F0F0), what is on and in the scenario (0x1B9B64, 0x20A154, 0x1D7F6C, 0x157370), a movement's own step
(0x345E24), and the change of guns itself (0x2AD648), which guns.py has. Run by the test ledger (docs/testing.md), which sets MSR_PROGRAM."""
import collections
import math
import os
from pathlib import Path
import random
import struct
import subprocess
import sys

sys.path[:0] = [str(Path(__file__).resolve().parent), str(Path(__file__).resolve().parents[1] / "collision")]
import finds  # noqa: E402,F401
import lines  # noqa: E402
import moves  # noqa: E402
import space  # noqa: E402
from space import guest, uc, word  # noqa: E402
from harness.uncounted import without_count  # noqa: E402

without_count(uc)

S0 = guest.arm.UC_ARM_REG_S0
MUZZLE, SHOWN_MUZZLE = 0x70815C, 0x708148
LEVEL, BLOCK, ENTITY, POINT, GUN, SAMUS_GUN = 1, 2, 3, 4, 5, 6                                         # classes
CLASS_OF, LIFE, ITEM_PLACED, TELLS_NOTHING = (guest.RETURN + 0x900 + 0x10 * i for i in range(4))
NAMES = {0x7084F0: b"Hit", 0x708460: b"GrapplePoint", 0x708048: b"CollisionHitLeft", 0x70804C: b"CollisionHitRight", 0x70845C: b"GRAPPLEPOINT", 0x708E38: b"swingpointhelper",
         0x7049F8: b"", 0x708230: b"", 0x749150: b"grapple impact"}
COLLIDERS = "Hit", "GrapplePoint", "CollisionHitLeft", "CollisionHitRight", "other"
SPIN, KEEPS, CANT, FAR_1, FAR_2, FAR_3 = 1, 2, 4, 8, 16, 32
TAGS = {0x708D98: SPIN, 0x70856C: KEEPS, 0x707FAC: CANT, 0x749C44: FAR_1, 0x749C3C: FAR_2, 0x749C40: FAR_3}
TUNED = 0x78FAC4 + 0x38                                                                                # how far from her muzzle it looks behind it
WAYS = {0x398614: "it is asked whether she falls", 0x3986E8: "it lets go by itself", 0x399B68: "it lets go for the button", 0x398FF0: "it swings to a point", 0x39906C: "it turns to a point beside its line",
        0x39A290: "a wall is between", 0x39A270: "a point is between"}
KINDS = {"swing": 1, "hang": 2, "movable": 3, "pull": 4, "creature": 5}
SIDES = {0: (1.0, 0), 1: (0.0, 1), 2: (0.7071067690849304,) * 2, 3: (1.0, 0), 4: (0.7071067690849304, -0.7071067690849304), 5: (0.0, -1)}
found = collections.Counter()
now = None


def bits(value):
    return struct.unpack("<I", struct.pack("<f", value))[0]


def number(value):
    return struct.unpack("<f", struct.pack("<I", value))[0]


def byte(at):
    return uc.mem_read(at, 1)[0]


def room(count):
    uc.mem_write(at := guest.allocate(count), bytes(count))
    return at


def link(to):
    guest.put(at := room(0xC), 0, 1000, to)                     # never given back
    return at


def matrix(at):
    return " ".join(f"{each:x}" for each in guest.words(at, 12))


def tag():
    return int(bool(now.tags & TAGS[guest.arg(1)]))


def joint():
    at = {MUZZLE: now.muzzle, SHOWN_MUZZLE: now.shown_muzzle}[guest.arg(1)]
    guest.put(guest.arg(2), *at)
    return 1


def way():
    for i, each in enumerate(now.way):
        uc.reg_write(S0 + i, each)
    return 0


def fired():
    now.out.append(f"fired {guest.said(guest.arg(1))} " + " ".join(f"{uc.reg_read(S0 + i):x}" for i in range(7)))
    return 0


def enabled():
    now.effects[guest.arg(0), guest.said(guest.arg(1))] = guest.arg(2) & 0xFF
    return 0


def goes_back():
    now.went_back = True
    return 1


def turned():
    now.on = guest.arg(1) & 0xFF
    return 0


def part():
    return now.points.get(guest.arg(0), 0) if guest.said(guest.arg(1)) == "GRAPPLEPOINT" else 0


def collider():
    return next((each for each in now.colliders_of.get(guest.arg(0), ()) if guest.said(each + 0x28) == guest.said(guest.arg(1))), 0)


def kind_of():
    guest.new_name(at := room(4), b"swingpointhelper" if guest.arg(1) in now.helpers else b"other")
    return at


def asked_at_once():                                    # what the script says
    uc.mem_write(guest.arg(2), bytes([now.at_once]))
    return guest.text_at(guest.arg(1)) == b"b"


def struck():
    now.out.append(f"hurts {now.creatures.index(guest.arg(1))}")
    return now.answers[guest.arg(1)][1]


for each, does in {CLASS_OF: lambda: now.classes.get(guest.arg(0), 0), LIFE: lambda: now.answers[word(guest.arg(0) + 8)][0], 0x2E3348: struck, 0x1ED38C: tag, 0x1BD000: joint, 0x399994: way,
                   0x1D28A0: lambda: int(guest.arg(0) == guest.arg(1)), 0x1EB828: lambda: int(now.classes.get(guest.arg(0)) == guest.arg(1)), 0x1FA938: lambda: LEVEL, 0x12091C: lambda: BLOCK, 0x1A9700: lambda: ENTITY,
                   0x122FD0: lambda: POINT, 0x11F080: lambda: GUN, 0x1E9878: part, 0x19DEA4: collider, 0x1208D4: lambda: SAMUS_GUN, 0x1D0E40: asked_at_once, 0x5B4BCC: kind_of, 0x2E3234: lambda: 0, 0x1C5C40: enabled, 0x1A058C: fired,
                   0x26A488: lambda: now.end_item, ITEM_PLACED: lambda: now.end.__setitem__(slice(None), guest.words(guest.arg(1), 3)) or 0, 0x1E96A8: lambda: now.out.append("piece " + matrix(guest.arg(2))) or 0,
                   0x1E9680: lambda: 0, 0x58D968: lambda: 0, 0x20F0F0: lambda: 0, 0x1B9B64: turned, 0x20A154: lambda: 0, 0x1D7F6C: lambda: 0, 0x157370: lambda: 0, 0x345E24: lambda: 0, 0x2AD648: goes_back, 0x51AE08: lambda: 0, 0x39932C: lambda: 0,
                   0x2A8AFC: lambda: now.gun, TELLS_NOTHING: lambda: 0, 0x1D1534: lambda: 1, 0x1ED054: lambda: 0}.items():
    if each in guest.HOOKS:
        uc.hook_del(guest.HOOKS.pop(each))
    guest.CALLED[each] = does
    guest.HOOKS[each] = uc.hook_add(guest.UC_HOOK_CODE, guest.at_call, begin=each, end=each)


for each in WAYS:
    uc.hook_add(guest.UC_HOOK_CODE, lambda _uc, at, *_: found.update([WAYS[at]] if at != 0x39A290 or uc.reg_read(guest.arm.UC_ARM_REG_R4) else []), begin=each, end=each)


class Original:
    def __init__(self, walls, numbers, body):
        global now
        now = self
        self.classes, self.points, self.colliders_of, self.helpers, self.creatures, self.answers, self.effects = {}, {}, {}, set(), [], {}, {}
        self.level = moves.Original(walls, space.file_of([], []))
        guest.put(0x76F314, game := room(0x1C00))
        guest.put(game + 0x318, self.level.at)
        for at, text in NAMES.items():
            guest.new_name(at, text)
        for at, text in ((0x708148, b"DC_FXMuzzle"), (0x70815C, b"DC_Shot"), (0x708D98, b"Spin Jump"), (0x70856C, b"Ignore Grapple Abort")):
            guest.new_name(at, text)
        table = room(0x100)
        guest.put(table, *[CLASS_OF] * 0x40)
        for each in self.level.colliders:
            its = word(each + 8)
            guest.put(its, table)
            self.classes[its] = LEVEL
            guest.call(0x1B44D4, self.level.space(0), each)
        self.table = table
        guest.put(0x76FF80, 1, 0x3F)
        guest.put(0x76F218, room(4))                             # the shared effects
        guest.put(0x78F640 + 0x38, numbers[1], numbers[2], numbers[0])
        self.tags, self.muzzle, self.shown_muzzle, self.way, self.on, self.went_back, self.out, self.end = 0, [0] * 3, [0] * 3, [0] * 3, 0, False, [], [0] * 3
        self.samus, self.beam_actor = room(0x1C8), room(0x1C8)
        for entity in (self.samus, self.beam_actor):
            guest.put(entity + 0x60, self.level.at)
            guest.put(entity + 0x11C, 0x3F800000)
            guest.put(entity + 0x124, link(entity))
        self.end_item = room(0x100)
        guest.put(self.end_item, room(0x40))
        guest.put(word(self.end_item) + 8, ITEM_PLACED)
        self.moves, self.input, self.aim, self.guns = room(0xBE4), room(0xC40), room(0x280), room(0x100)
        guest.put(self.samus + 0x13C, self.input)
        guest.put(self.samus + 0x148, self.moves, 0, self.moves)
        guest.put(self.samus + 0x15C, plays := room(0x140), room(0x40))
        guest.put(plays + 0x30, room(0x100))
        guest.put(self.samus + 0x194, room(0x40))
        self.own_effects, self.fires = room(0x40), room(0x44)
        guest.put(self.beam_actor + 0x194, self.own_effects)
        guest.put(self.samus + 0x1A4, self.guns, self.aim)
        guest.put(self.moves + 8, self.samus)
        self.body = body_collider = room(0x90)
        guest.call(0x1D279C, body_collider)
        guest.call(0x1D1A40, shape := room(0x54))
        guest.put(shape + 0x44, *body)
        guest.put(body_collider + 0x74, shape)
        guest.put(self.moves + 0x1BC, body_collider)
        uc.mem_write(self.moves + 0x1C4, b"\1\0")
        guest.call(0x39AB8C, room(0x3AC))
        self.beam = beam = uc.reg_read(guest.R[0])
        guest.put(beam + 8, self.beam_actor)
        self.gun = gun = room(0x15C4)
        self.classes[gun], self.classes[self.guns] = GUN, SAMUS_GUN
        guest.put(gun, 0x6CE498)
        guest.put(gun + 0xC, self.samus)
        guest.put(gun + 0x3C, room(4))
        guest.put(gun + 0x15B4, link(self.beam_actor), link(beam))
        guest.put(beam + 0x2E8, gun, link(self.samus))
        guest.new_name(beam + 0x398, b"inigrapplebeam")
        guest.new_name(beam + 0x39C, b"end")
        self.pieces = room(4 * word(beam + 0x3A8))
        guest.put(beam + 0x3A4, self.pieces)
        guest.put(self.guns + 0xB4, 3, word(0x7049F8), word(0x7049F8))
        guest.put(self.guns + 0x30, link(self.fires))
        guest.call(0x399608, beam)

    def thing(self, what, kind, passes, hurts, at, colliders):
        """A creature, a block or a point, with its colliders: name, whether it is a swing's helper, layers, shape, four numbers, place."""
        entity, body = room(0x1C8), room(0x94)
        for i in range(3):
            guest.put(entity + 0x70 + 0x10 * i, at[i])
        guest.put(entity + 0x124, link(entity))
        guest.put(entity + 0x1A0, body)
        guest.put(body, self.table)
        guest.put(body + 8, entity)
        self.classes[body] = BLOCK if what == "block" else ENTITY
        self.creatures.append(entity)
        self.answers[entity] = passes, hurts
        self.colliders_of[body] = []
        if what == "point":
            self.points[entity] = point = room(0x58)
            self.classes[point] = POINT
            guest.put(point + 8, entity)
            guest.put(point + 0x28, says := room(0x3C))
            guest.put(says + 0x30, kind)
        else:
            guest.put(entity + 0x12C, life := room(0x40))
            guest.put(life, lives := room(0x100))
            guest.put(life + 8, entity)
            guest.put(lives + 0x90, LIFE)
        for name, helper, layers, shape_kind, *its in colliders:
            guest.call(0x1D279C, one := room(0x90))
            guest.call((0x1D1A40, 0x1D1AD0)[shape_kind], shape := room(0x54))
            guest.put(shape + 0x44, *its[:(4, 3)[shape_kind]])
            guest.new_name(one + 0x28, name.encode())
            guest.put(one + 0x74, shape)
            guest.put(one + 0x88, layers)
            for i in range(3):
                guest.put(one + 0x34 + 0x10 * i + 12, its[4 + i])
            uc.mem_write(one + 0x8A, b"\1")
            uc.mem_write(one + 0x8E, b"\1")
            guest.put(one + 8, body)
            self.colliders_of[body].append(one)
            if helper:
                self.helpers.add(one)
            guest.call(0x1B44D4, self.level.space(0), one)
        guest.call(0x1D2248, self.level.space(0))

    def do(self, what, *given):
        beam, gun, self.out, self.went_back = self.beam, self.gun, [], False
        answer = ""
        if what == "her":                                        # where she is, her muzzle and where its end is seen, which way she aims, her speeds, the stick, what her action says
            at, self.muzzle, self.shown_muzzle, self.way = given[:3], given[3:6], given[6:9], given[9:12]
            for i in range(3):
                guest.put(self.samus + 0x70 + 0x10 * i, at[i])
            guest.put(self.moves + 0x90, *given[12:15])
            guest.put(self.moves + 0x128, *given[15:18])
            guest.put(self.input + 0xBA4, *given[18:20])
            self.tags = given[20]
            uc.mem_write(self.moves + 0x81, bytes([given[21]]))
        elif what == "gun":                                      # whether one waits, by whom this one was chosen, who is locked on, whether the aim takes hold, whether it fires, and when it did
            guest.new_name(self.guns + 0xB8, b"PowerBeam" if given[0] else b"")
            guest.put(self.guns + 0xB4, given[1])
            guest.put(self.aim + 0x254, link(self.samus) if given[2] else 0)
            uc.mem_write(self.aim + 0x251, bytes([given[3]]))
            guest.put(self.fires + 0x30, 0)
            guest.put(gun + 0x18, given[4])
            guest.put(gun + 0x20, given[5])
            guest.put(word(0x76F314) + 0x1860, given[6])
        elif what == "seed":
            guest.call(0x101000 | 1, given[0])
        elif what == "step":
            self.end[:] = [0] * 3                                # ours passes over a place hardly beside the last
            uc.reg_write(S0, given[0])
            guest.call(0x39A760, beam)
            self.out = [each for each in self.out if not each.startswith("piece")]
        elif what == "pieces":
            guest.put(self.pieces, *[0] * word(beam + 0x3A8))
            end = self.end[:]                                    # which ours isn't asked to place here
            if number(word(beam + 0x2F4)) > 0:
                guest.call(0x39A8C8, beam)
            self.end = end
        elif what == "fire":
            guest.put(how := room(8), 0, 0)
            guest.call(0x2D6764, gun, how)
        elif what in ("let_go_of_grapple", "come_back"):
            self.at_once = given[0] if given else 0
            guest.call(*((0x39A834, beam) if what[0] == "c" else (0x2C832C, self.moves, room(4)) if given[1] else (0x34C9F8, self.guns, given[0])))
        elif what in ASKED:
            guest.call(ASKED[what], gun)
            if self.went_back:
                guest.call(0x2D5DDC, gun)
        for at in (0x5AA6F0, 0x5AA798, 0x5AA764):
            guest.call(at, gun)
            answer += f" {uc.reg_read(guest.R[0]) & 0xFF}"
        its = lambda *offsets: " ".join(f"{word(beam + each):x}" for each in offsets)                           # noqa: E731
        state = word(beam + 0x2B4)
        held = word(beam + 0x2F8) and word(word(beam + 0x2F8) + 8)
        points = list(self.points.values())
        lines_ = [f"beam {word(state + 8) if state else 0} {word(beam + 0x2E0)} {byte(beam + 0x2E4)} {byte(beam + 0x390)} {byte(beam + 0x391)} {points.index(held) + 1 if held else 0} "
                  + its(0x2F0, 0x2F4, 0x38C, 0x30, 0x34, 0x38), "at " + " ".join(f"{word(self.beam_actor + 0x70 + 0x10 * i):x}" for i in range(3)),
                  "held by" + "".join(f" {int(word(each + 0x30) != 0)}" for each in points), f"gun {byte(gun + 0x15BC)} {int(self.went_back)} may{answer}",
                  f"effects {self.effects.get((word(self.samus + 0x194), 'inigrapplebeam'), 0)} {self.effects.get((self.own_effects, 'end'), 0)} " + " ".join(f"{each:x}" for each in self.end)]
        return [*sorted(self.out, key=lambda each: each.startswith("fired")), *lines_]   # ours says the effects last


ASKED = {"pressed": 0x2D5F04, "let_go": 0x2D5E80, "jump": 0x2D5F28, "landed": 0x2D6974, "turns": 0x2D6870, "put_away": 0x2D5DDC, "in_use": 0x2D68B4}


def polygon(rng, x, y, size):
    """One closed polygon of a wall, with a z of its own and no tree of edges."""
    corners = [(x - size, y - size / 2), (x + size, y - size / 2), (x + size * rng.uniform(0.5, 1), y + size / 2), (x - size * rng.uniform(0.5, 1), y + size / 2)][::-1]
    data = struct.pack("<I", 1) + struct.pack("<If?", 4, rng.choice((0, 40, -30)), True) + b"".join(struct.pack("<2fI", *each, 0) for each in corners) + lines.box_of(corners)
    return data + lines.box_of(corners) + b"\0"


def draw(rng):
    """A place: the walls, and what else is there. Her muzzle is near 0, 200, and what it meets lies on the way that she aims."""
    aims, faces = rng.choice((0, 0, 0, 0, 1, 1, 2, 2, 4, 5)), rng.choice((1, -1))
    way = SIDES[aims][0] * faces, SIDES[aims][1]
    high = rng.choice((200, 200, 200, 30, -400))
    along = lambda far, aside: (way[0] * far - way[1] * aside, high + way[1] * far + way[0] * aside)              # noqa: E731
    walls = [b"far\0\0\0GENERIC\0\1AABOX2D\0" + struct.pack("<5f", 0, -3000, 0, 50, 50)]
    for i in range(rng.choice((0, 0, 0, 1, 1, 2))):
        x, y = along(rng.choice((rng.uniform(60, 1200), rng.uniform(200, 700), rng.uniform(-60, 60))), rng.uniform(-60, 60))
        size = rng.choice((20, 60, 150))
        walls.append(b"wall_%d\0\0\0" % i + rng.choice((b"GENERIC", b"GENERIC", b"PLAYERCOLLISION")) + b"\0\1" + (b"AABOX2D\0" + struct.pack("<5f", x, y, 0, size, size) if rng.random() < 0.5 else b"POLYCOLLECTION2D\0" + bytes(12) + polygon(rng, x, y, size)))
    far = rng.uniform(130, 900)
    if rng.random() < 0.4:                                       # one beside the way, that comes between as she moves on
        walls.append(b"beside\0\0\0GENERIC\0\1AABOX2D\0" + struct.pack("<5f", *along(far * 0.4, rng.choice((26, -26, 20, -20))), 0, 20, 20))
    if aims == 1 and rng.random() < 0.5:                         # a ceiling before it, about as near as a point may still count behind it
        walls.append(b"ceiling\0\0\0GENERIC\0\1AABOX2D\0" + struct.pack("<5f", 0, high + (far - 50 - rng.uniform(0, 60)) / 2 + 5, 0, 60, 5))
    file = b"MSCD" + bytes(4) + struct.pack("<I", 1) + b"collision\0" + struct.pack("<I", len(walls)) + b"".join(walls)
    things = []
    for i in range(rng.choice((1, 1, 1, 1, 2, 2, 3))):
        what = "point" if i == 0 else rng.choice(("point", "creature", "creature", "block"))
        x, y = along(far * rng.choice((1, 1, 0.6, 1.1, 1.03)) if i else far, rng.choice((0, 0, rng.uniform(-45, 45))))
        kind = 0
        layers = rng.choice((0x80, 0x400, 0x1000, 0x400, 0x400))
        if what == "point":
            kind = rng.choice((1, 1, 1, *((2, 2, 2, 3, 3, 3, 4, 4, 4, 4, 4) if aims == 0 else ()), 5))
            names = {1: (("other", 0),), 2: (("other", 0),), 3: (("CollisionHitLeft", 0), ("CollisionHitRight", 0)), 4: (("Hit", 0),), 5: (("GrapplePoint", 0),)}[kind]
            if kind == 1 and rng.random() < 0.6:
                names = (*names, ("other", 1))
            if rng.random() < 0.1:
                names = tuple((rng.choice(COLLIDERS), helper) for _, helper in names)
        else:
            names = (("other", 0),)
        colliders = []
        for name, helper in names:
            big = rng.choice((70, 120)) if helper else rng.choice((20, 40, 50))
            aside = {"CollisionHitLeft": -big, "CollisionHitRight": big}.get(name, 0)
            shape = rng.choice((0, 0, 1))
            numbers = [bits(each) for each in ((-big, -big, big, big), (0, 0, big, 0))[shape]]
            colliders.append((name, helper, layers, shape, *numbers, *(bits(each) for each in (x + aside, y, 0))))
        things.append((what, kind, rng.choice((0, 0, 1, 2)), rng.choice((0, 0, 0xC, 1)), [bits(each) for each in (x, y + rng.choice((0, 0, 30)), 0)], colliders))
    return aims, faces, way, high, file, things


def told(text):
    return " ".join(str(each) for each in text)


def main():
    rng = random.Random("grapple beam")
    ours = subprocess.Popen([os.environ["MSR_PROGRAM"]], stdin=subprocess.PIPE, stdout=subprocess.PIPE, text=True)

    def send(line, answers=True):
        print(line, file=ours.stdin, flush=True)
        out = []
        while answers and (its := ours.stdout.readline()) not in (".\n", ""):
            out.append(its.rstrip("\n"))
        return out

    for turn in range(int(os.environ.get("TURNS", 1000))):
        aims, faces, way, high, walls, things = draw(rng)
        numbers = [bits(each) for each in (rng.choice((1100, 1100, 1100, 400)), rng.choice((3500, 3500, 900)), rng.choice((8000, 2000)), *rng.choice(((60, 60, 60, 60), (30, 80, 100, 140), (150, 90, 120, 40))))]
        size = rng.choice((10, 30))
        body = [bits(each) for each in (-size, 0, size, 4 * size)]
        theirs = Original(walls, numbers, body)
        guest.put(TUNED, *numbers[3:])
        send(f"level {walls.hex()} {told(f'{each:x}' for each in (*numbers, *body))}", answers=False)
        for what, kind, passes, hurts, at, colliders in things:
            theirs.thing(what, kind, passes, hurts, at, colliders)
            send(f"thing {what} {kind:x} {passes:x} {hurts:x} {told(f'{each:x}' for each in at)} {len(colliders)} " + told(told([one[0], *(f"{each:x}" for each in one[1:])]) for one in colliders), answers=False)
        her = [rng.uniform(-40, 40), high - 90 + rng.uniform(-3, 3), 0]
        speed = rng.choice(((0, 0), (400, 0), (-400, 0), (0, -500), (300, 600), (5, 3), (-300, -200)))
        time, said = 10.0, []
        way = [bits(each) for each in (*way, 0)]
        steps = ["gun", "her", "seed", "fire", "step"]
        for i in range(rng.choice((14, 24))):
            steps += ["her"] if rng.random() < 0.5 else []
            steps += [rng.choice(("fire", "pressed", "let_go", "let_go", "let_go", "jump", "landed", "turns", "put_away", "in_use", "let_go_of_grapple", "come_back", "gun"))] if rng.random() < 0.15 else []
            steps += ["aims"] if rng.random() < 0.02 else []
            steps += ["fire"] if rng.random() < 0.2 else []
            steps += ["seed", "step"] + (["seed", "pieces"] if rng.random() < 0.3 else [])
        for step in steps:
            given = []
            if step == "aims":
                aims, faces = rng.choice((0, 1, 2, 4, 5)), rng.choice((1, -1))
                way, step = [bits(each) for each in (SIDES[aims][0] * faces, SIDES[aims][1], 0)], "her"
            if step == "her":
                her = [her[0] + speed[0] / 30, her[1] + speed[1] / 30, 0]
                muzzle = [her[0] + 40 * number(way[0]), her[1] + 90 + rng.choice((0, 2)), rng.choice((0, 0, 5))]
                tags = sum(bit for bit, chance in ((SPIN, 0.3), (KEEPS, 0.15), (CANT, 0.02), (FAR_1, 0.1), (FAR_2, 0.1), (FAR_3, 0.1)) if rng.random() < chance)
                given = [*(bits(each) for each in (*her, *muzzle, muzzle[0] + rng.uniform(-5, 5), muzzle[1] + rng.uniform(-5, 5), muzzle[2])), *way,
                         *(bits(each) for each in (*speed, 0, 0, rng.choice((0, -40, 30, -0.0005)), 0, *rng.choice(((0, 0), (1, 0), (-1, 0), (0, 1), (0.6, -0.7))))), tags, rng.randrange(2)]
            elif step == "gun":
                given = [int(rng.random() < 0.7), rng.choice((0, 1, 2, 2, 3)), rng.randrange(2), int(rng.random() < 0.4), bits(rng.choice((0, 0, 0.2))), bits(time - rng.choice((0, 0.1, 0.2, 1))), bits(time)]
            elif step == "seed":
                given = [rng.randrange(1 << 31)]
            elif step == "step":
                given = [bits(rng.choice((1 / 30, 1 / 30, 1 / 60)))]
            elif step == "let_go_of_grapple":
                given = [rng.randrange(2), rng.randrange(2)]
            before, said = said, theirs.do(step, *given)
            extra = [f"{aims:x}", f"{faces & 0xFF:x}"] if step == "her" else []
            if (mine := send(f"{step} {told([f'{each:x}' for each in given] + extra)}")) != said:
                if len(mine) == len(said) > 9:
                    said, mine = ([each for each, other in zip(some, others) if each != other] for some, others in ((said, mine), (mine, said)))
                sys.exit(f"turn {turn}, {step} {[number(each) if each > 99 else each for each in given]}: differs\n  things {things}\n  before " + "\n         ".join(before) + "\n  theirs " + "\n         ".join(said) + "\n  ours   " + "\n         ".join(mine))
            count(step, before, said)
    ours.stdin.close()
    wanted = ("fire", "it holds", "it comes back from one that it held", "it comes back from what it met", "it comes back with nothing met", "it is off again", "it is off at once", "it is stopped short", "it meets someone who takes no harm", "pieces are seen",
              "the gun is kept", "her gun of before is back", *(f"it holds one for {each}" for each in KINDS), *WAYS.values())
    for each in wanted:
        if found[each] < (2 if each == "a point is between" else 10):
            sys.exit(f"hardly any time {each}: {dict(found)}")
    print(", ".join(f"{many} {what}" for what, many in found.items()))


def count(step, before, said):
    found[step] += 1
    of = lambda lines_: next((each.split() for each in lines_ if each.startswith("beam ")), ["", "0"] + ["0"] * 12)             # noqa: E731
    was, its = of(before), of(said)
    if was[1] != its[1]:
        if its[1] == "3":
            found["it holds"] += 1
            kind = word(word(list(now.points.values())[int(its[6]) - 1] + 0x28) + 0x30)
            found["it holds one for " + next(name for name, each in KINDS.items() if each == kind)] += 1
        if its[1] == "4":
            found["it comes back from one that it held" if was[1] == "3" else "it comes back from what it met" if was[4] == "1" and was[7] != its[7] or was[8] != was[7] else "it comes back with nothing met"] += 1
        if its[1] == "1":
            found["it is off again" if was[1] == "4" else "it is off at once"] += 1
    if its[1] == "2":
        found["it is stopped short"] += its[7] != its[8]
    found["it meets someone who takes no harm"] += any(each.startswith("hurts") for each in said)
    found["pieces are seen"] += any(each.startswith("piece") for each in said)
    found["the gun is kept"] += any(each.startswith("gun 1") for each in said)
    found["her gun of before is back"] += any(each.startswith("gun") and each.split()[2] == "1" for each in said)


if __name__ == "__main__":
    main()
