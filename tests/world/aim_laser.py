#!/usr/bin/env python3
"""The laser of Samus's free aim, ours (src/game/world/aim_laser.cpp) against the original's: a step of it (0x29F608, with 0x5A7CE8 as it asks that, 0x1BE718 and the listener 0x6BAFBC),
its end (0x29EB80), and its change as she begins or ends to be locked on something (0x2A0AB4, 0x2A0830). Over drawn aims, among the colliders of near_aims.py, it compares how long it still
waits, whether it is on and goes to one, and what its effects are told: the length, which says where it ends from where it starts, the width and the colors.

Stood in for in the original: the part for effects (0x26A488, 0x1E0858, 0x17FF4C, 0x1C5C40) and what an effect does with what it is told (0x5801C4, 0x585F5C, 0x57D8D0, 0x57D384), which
fx_component.py and model_effect_in_pass.py have; the joint of her muzzle (0x19DFBC) and where on the screen a place is (0x1D9BD0), which are drawn; what a class is (0x1EB828), and the
script that is told (0x20F0F0): how often, and whether there is one. The gun that fires (0x2A8AFC) is one that doesn't hold the laser back.
With it what the Grapple Beam makes of it: drawn points of each kind (0x3982C0, 0x5BBDAC, 0x5BBED4), how far the beam reaches (0x398430), its colors, and that it asks for its gun or no more (0x2A8A58,
0x2A89AC). She charges, so that the gun only waits; guns.py has the change itself. Stood in for there: whether the gun is hers (0x5CC004), the point of an entity (0x1E9878), and the joint that the reach
counts from (0x1BD000): there is none, so it counts from where she is.
Run by the test ledger (docs/testing.md), which sets MSR_PROGRAM."""
import math
import os
import random
import struct
import subprocess

import near_aims as near
import sounds_noted
from near_aims import actions, floats, found, guest, movements, real, walks, word

FOUND, FOUND_SOUND = 0x70F380, 0x70F36C
TABLES = 0x6E81D0, 0x6E8048                                            # of particles, of a model
LOOKS = 0x77B6B4
POINTS, GRAPPLE = 0x78F710, 0x78F9B8                                   # the classes of a point and of the gun
NAMES = {0x7084F0: b"Hit", 0x708460: b"GrapplePoint", 0x708048: b"CollisionHitLeft", 0x70804C: b"CollisionHitRight", 0x70845C: b"GRAPPLEPOINT"}
FITS = (0,), (0,), (0,), (2, 3), (0,), (1,)                            # the names that a point of each kind asks for
WHAT_IT_IS = guest.RETURN + 0xB00                                      # what says of which class a collider's part is
WORDS = 63                                                             # of what is asked: LaserAsked in movements_probe.cpp
# Which ways the original goes.
WAYS = {0x29F720: "it comes on", 0x29F764: "she can't fire", 0x29F900: "it starts at what is behind her muzzle", 0x29FE68: "it touches one far away", 0x29FE7C: "it goes to what it touches",
        0x29FD3C: "a point is asked", 0x29FD5C: "whether the beam reaches it is asked", 0x29FD98: "the gun is chosen", 0x29FDAC: "the gun is chosen no more", 0x29FE90: "she is locked", 0x29FF38: "it asks who is near", 0x2A0028: "it goes to one, or no more", 0x2A022C: "it is seen"}
has_muzzle = [False]


class Original(near.Original):
    def stand(self, count, rest):
        put, creatures = super().stand(count, rest)
        rows = [struct.unpack_from("<10I", rest, 40 * i) for i in range(count)]
        first = [row for i, row in enumerate(rows) if not row[2] & 16 or i == 0]
        for creature, row in zip(creatures, first):
            guest.put(creature + 0x80, row[4])
            guest.put(creature + 0xCC, *self.size[:2])
            guest.put(creature + 0xD8, self.size[2])
            view, drawn = self.room("view", 0x34), self.room("drawn", 0xF0)
            guest.put(creature + 0x160, view)
            guest.put(view + 0x30, drawn)
            guest.uc.mem_write(drawn + 0xEC, bytes([not row[2] & 4]))
        return put, creatures

    def kept_room(self, what, size):
        """One for all questions, as there are many."""
        self.kept = getattr(self, "kept", {})
        if what not in self.kept:
            self.kept[what] = self.room(what, size)
        return self.kept[what]

    def stand_points(self, put, creatures, kind, names, turned):
        """Each has a point of that kind, or none; the colliders have the names in turn."""
        self.points = {}
        for at, text in NAMES.items():
            guest.new_name(at, text)
        its_class = self.kept_room("collision class", 0x10)
        guest.put(its_class + 8, WHAT_IT_IS)
        self.lent = [part for part in (self.at, self.level_part) if part and not word(part)]   # of what else stands there
        for part in self.lent:
            guest.put(part, its_class)
        for i, collider in enumerate(put):
            name = (i + names) % 5
            guest.put(collider + 0x28, word(list(NAMES)[name]) if name < 4 else word(0x708230))
            guest.put(word(collider + 8), its_class)
        for creature in creatures:
            guest.put(creature + 0xA4, 0, turned, 0)
            guest.uc.mem_write(creature + 0xBC, b"\1")
            if kind:
                which = len(self.points)
                point, says = self.kept_room(f"point {which}", 0x58), self.kept_room(f"what it says {which}", 0x3C)
                guest.put(point + 8, creature)
                guest.put(point + 0x28, says)
                guest.put(says + 0x30, kind)
                self.points[creature] = point

    def give_guns(self):
        part, owns = self.real_gun, self.owns
        self.before_guns = guest.words(part + 0x6C, 2), word(part + 0x9C)
        guest.new_name(0x708428, b"grapplebeam")
        power, self.grapple, group, all_of_it = (self.kept_room(what, size) for what, size in (("power", 0x40), ("grapple", 0x40), ("group", 0x18), ("guns", 8)))
        guest.new_name(power + 0x10, b"PowerBeam")
        guest.put(self.grapple + 0x10, word(0x708428))
        guest.put(all_of_it, power, self.grapple)
        guest.put(group, all_of_it, 1 + (owns & 1))
        guest.put(part + 0x6C, group, 1)
        guest.put(part + 0x9C, self.grapple if owns & 5 == 5 else power)
        guest.put(part + 0xCC, 0x3F800000)
        guest.put(part + 0xB4, 3, word(0x7049F8), word(0x708428) if owns & 16 else word(0x7049F8))

    def do(self, what, a, b, more):
        if what != "&" or not b & 8:
            return super().do(what, a, b, more)
        aim, asked = self.real_aim, struct.unpack(f"<{WORDS}I", more[-4 * WORDS:])
        has, then, steps, finds, waits, delta = asked[:6]
        self.muzzle, colors, looks, self.corner, self.size = asked[6:22], asked[22:34], asked[34:38], struct.unpack("<2f", struct.pack("<2I", *asked[38:40])), asked[40:43]
        for at, value in ((0x38, colors[:3]), (0x44, looks[:1]), (0x48, colors[3:6]), (0x54, looks[1:2]), (0x58, colors[6:]), (0x70, looks[2:])):
            guest.put(LOOKS + at, *value)
        guest.new_name(FOUND_SOUND, b"weapons/gotcha.wav")
        self.owns, kind, names, most, turned, *its_colors = asked[46:]
        guest.put(LOOKS + 0x78, *its_colors)
        guest.put(0x78F640 + 0x40, most)
        put, creatures = self.given(a, b, more)
        self.stand_points(put, creatures, kind, names, turned)
        self.give_guns()
        self.held = []
        for i in range(3):
            its = self.room("effect", 0x1D8)
            guest.put(its, TABLES[has >> 5 + i & 1])
            guest.put(its + 8, (6, 5)[has >> 5 + i & 1] << 24)
            self.held.append(its)
        self.told = {its: [[0] * 3, [0] * 4, [0] * 4] for its in self.held}
        self.there = [has >> 2 + i & 1 for i in range(3)]
        guest.uc.mem_write(self.held[0] + 0xE5, bytes([has >> 1 & 1]))
        guest.put(self.entity + 0x194, 0 if has & 256 else self.held[0])
        guest.put(aim + 0x194, self.held[0] if has & 1 else 0)
        guest.put(aim + 0x120, waits)
        guest.put(aim + 0x24C, steps)
        guest.uc.mem_write(aim + 0x250, bytes([finds, self.owns >> 3 & 1]))
        guest.uc.mem_write(aim + 0x260, bytes([asked[43]]))
        guest.put(aim + 0x264, *asked[44:46])
        now = word(aim + 0x38)
        guest.put(aim + 0x38, aim + (0xB4 if has & 512 else 0x90))     # the state of one who is locked, or aims freely
        guest.uc.reg_write(guest.arm.UC_ARM_REG_S0, delta)
        put_back, before = [], {at: guest.CALLED.get(at) for at in STOOD_IN}
        for at in (0x1BE718, *(at for at in STOOD_IN if at in guest.HOOKS)):   # the first is the original's own here
            guest.uc.hook_del(guest.HOOKS.pop(at))
            put_back.append(at)
        guest.CALLED.update(STOOD_IN)
        hooks = [guest.uc.hook_add(guest.UC_HOOK_CODE, guest.at_call, begin=at, end=at) for at in STOOD_IN]
        with_them = word(self.entity + 0x1A8) == aim
        self.aims_with(True)
        before_guns = self.before_guns
        self.scripts, its_script = 0, word(self.entity + 0x140)
        guest.put(self.entity + 0x140, 0 if self.owns & 32 else self.room("script", 0x70))
        guest.call(0x29F608, aim)
        guest.put(self.entity + 0x140, its_script)
        found["her script hears that it comes"] += self.scripts
        for at, more_of_it in {1: ((0x29EB80, ()),), 2: ((0x2A0AB4, (2,)),), 3: ((0x2A0830, (2,)),)}.get(then, ()):
            guest.call(at, aim, *more_of_it)
        for hook in hooks:
            guest.uc.hook_del(hook)
        heard = sounds_noted.said()
        found["she hears that it finds one"] += len(heard)
        guest.CALLED.update({at: its for at, its in before.items() if its})
        guest.HOOKS.update({at: guest.uc.hook_add(guest.UC_HOOK_CODE, guest.at_call, begin=at, end=at) for at in put_back})
        guest.put(aim + 0x38, now)
        guest.put(self.entity + 0x194, 0)
        self.aims_with(with_them)
        laser = word(aim + 0x194)
        guns = f" takes {movements.byte(aim + 0x251)} waits for {guest.said(self.real_gun + 0xBC) or '-'} by {word(self.real_gun + 0xB4)}"
        found["a gun is in use that shows it takes hold"] += movements.byte(aim + 0x251) and self.owns & 5 == 5
        for part in self.lent:
            guest.put(part, 0)
        guest.put(self.real_gun + 0x9C, *before_guns[1:])
        guest.put(self.real_gun + 0x6C, *before_guns[0])
        guest.put(self.real_gun + 0xCC, 0)
        guest.uc.mem_write(aim + 0x251, b"\0")
        said = "laser" + movements.bits(word(aim + 0x120), word(aim + 0x24C), movements.byte(aim + 0x250), self.held.index(laser) + 1 if laser else 0,
                                        *(each for its in self.held for each in (movements.byte(its + 0xE5), *self.told[its][0], *self.told[its][1], *self.told[its][2])), word(aim + 0x264), word(aim + 0x268), self.scripts) + guns + "".join(f" {each}" for each in heard)
        self.gone(put)
        return [*self.lines(), said]


movements.Original = Original


def at_name():
    """Which effect has the name at that place, or 0."""
    its = movements.current
    of = {its.real_aim + 0x18C: 0, its.real_aim + 0x190: 1, FOUND: 2}[guest.arg(1)]
    return its.held[of] if its.there[of] else 0


def switched(its, on):
    if its:
        guest.uc.mem_write(its + 0xE5, bytes([on]))
    return 0


def kept(which):
    def its():
        told = movements.current.told[guest.arg(0)]
        if which is None:
            told[0] = guest.words(guest.arg(1), 3)
        else:
            told[1 + guest.arg(1) // 2] = guest.words(guest.arg(2), 4)
        return 0
    return its


def muzzle():
    if has_muzzle[0]:
        guest.put(guest.arg(2), *movements.current.muzzle)
    return int(has_muzzle[0])


def script_told():
    name = guest.uc.mem_read(guest.arg(1), 27)
    movements.current.scripts += name == b"OnAnalogAimingLaserCreated\0" and guest.arg(0) == word(movements.current.entity + 0x140)
    return 0


def on_screen():
    for i in range(2):
        value = struct.unpack("<f", struct.pack("<f", real(guest.arg(1) + 4 * i) - movements.current.corner[i]))[0]
        guest.put(guest.arg(2 + i), 0 if math.isnan(value) else max(-1 << 31, min(int(value), (1 << 31) - 1)) & 0xFFFFFFFF)
    return 1


def is_a():
    now, of, its = movements.current, guest.arg(0), guest.arg(1)
    return int(its == POINTS and of in now.points.values() or its == GRAPPLE and of == now.grapple) or near.is_a()


STOOD_IN = {0x5CC004: lambda: movements.current.owns >> 1 & 1, 0x1E9878: lambda: movements.current.points.get(guest.arg(0), 0) if guest.said(guest.arg(1)) == "GRAPPLEPOINT" else 0, 0x1BD000: lambda: 0,
            0x1D28A0: lambda: int(guest.arg(0) in movements.current.parts), WHAT_IT_IS: lambda: guest.arg(0),
            0x26A488: at_name, 0x1E0858: lambda: switched(guest.arg(1), guest.arg(2)), 0x17FF4C: lambda: switched(at_name(), 1) if guest.arg(2) else 0, 0x1C5C40: lambda: switched(at_name(), guest.arg(2)),
            0x57D384: lambda: switched(guest.arg(0), guest.arg(1)), 0x5801C4: kept(None), 0x585F5C: kept(0), 0x57D8D0: kept(0), 0x19DFBC: muzzle, 0x1D9BD0: on_screen, 0x20F0F0: script_told, 0x593378: sounds_noted.STANDS[0x593378]}


def ask(rng, both):
    original = both.original
    aim = original.real_aim
    angle = rng.choice((rng.uniform(-math.pi, math.pi), math.pi / 4 * rng.randrange(8)))
    strength = rng.choice((1, 1, 1, 0.5, 0.32, 0))
    pointed = strength * math.cos(angle), strength * math.sin(angle)
    length, width, cone = rng.choice(((2500, 50, 210), (1500, 30, 210), (800, 60, 100)))
    side = rng.choice((1, -1)) * math.pi / 2
    off = rng.choice((0, 0.3, -0.3, rng.uniform(-1, 1), math.nan))
    off_to = rng.choice((off, off + 0.3, off - 0.3, off + rng.uniform(-0.5, 0.5), rng.uniform(-3, 3), math.nan))
    came = [real(aim + 0x1F8 + 4 * i) for i in range(3)] if original.asked_once else [0.0] * 3
    at_point = rng.random() < 0.3                                        # a thing that the Grapple Beam may take hold of, right ahead
    if at_point:
        angle = rng.choice((0, 0, math.pi, math.pi, math.pi / 2, 0.15, 0.25, 0.3, math.pi - 0.25, math.pi / 4))
    points = angle if rng.random() < 0.7 else angle + rng.uniform(-0.4, 0.4)
    long = rng.choice((1, 1, 1.3, 0))
    at = [came[0] + rng.choice((0, 0, rng.uniform(-9, 9))), came[1], came[2]]
    if rng.random() < 0.02:
        at[rng.randrange(2)] = math.nan
    if rng.random() < 0.02:
        long = math.nan
    joint = [math.cos(points) * long, -math.sin(points), 0, at[0], math.sin(points) * long, math.cos(points), 0, at[1], 0, 0, 1, at[2], 0, 0, 0, 1]
    count = rng.choice((0, 0, 1, 1, 2, 3, 5))
    around = near.about_the_way(rng, count, came, points, cone, width)
    if rng.random() < 0.4:                                               # something behind her muzzle or before it
        far = rng.choice((-1, -1, 1)) * rng.uniform(5, 190)
        big = rng.choice((5, 20, 45))
        around += struct.pack("<3I", 0, rng.choice((1, 0x400, 0x401, 0x80, 8)), rng.choice((0, 8, 32))) + floats(came[0] + math.cos(points) * far, came[1] + math.sin(points) * far, rng.choice((0, 7)), -big, -big / 2, big, big)
        count += 1
    if rng.random() < 0.2:                                               # only one, far away
        far, count = rng.uniform(1300, 2900), 1
        around = struct.pack("<3I", 1, 0x80, rng.choice((3, 7, 7, 7)) | 32) + floats(came[0] + math.cos(points) * far, came[1] + math.sin(points) * far, 0, 0, 0, 45, 0)
    if at_point:
        far, big, count = rng.uniform(50, 1250), rng.choice((20, 45)), 1
        around = struct.pack("<3I", 0, rng.choice((1, 0x80, 0x400, 0x1000)), rng.choice((1, 3, 7)) | 32) + floats(came[0] + math.cos(points) * far, came[1] + math.sin(points) * far, 0, -big, -big, big, big)
        if rng.random() < 0.4:                                           # a round one, whose side may face any way
            aside = rng.uniform(-0.95, 0.95) * big
            around = struct.pack("<3I", 1, *struct.unpack_from("<2I", around, 4)) + floats(came[0] + math.cos(points) * far - math.sin(points) * aside, came[1] + math.sin(points) * far + math.cos(points) * aside, 0, 0, 0, big, 0)
    colors = [rng.choice((rng.uniform(0, 1), rng.uniform(0, 1), 0, 1, -0.5, 1.5, math.nan)) for _ in range(12)]
    has = sum(bit for bit, chance in ((1, 0.85), (2, 0.8), (4, 0.95), (8, 0.8), (16, 0.7), (32, 0.97), (64, 0.85), (128, 0.3), (256, 0.02), (512, 0.25)) if rng.random() < chance)
    corner = came[0] + rng.uniform(-900, 500), came[1] + rng.uniform(-500, 300)
    if count == 1 and rng.random() < 0.5:                                # the picture is about the one that there is
        corner = [at + rng.uniform(-450, 50) for at in struct.unpack_from("<2f", around, 12)]
    if has & 1:                                                          # one that was found is there, and is a model
        has |= 4 | 32
    waits, delta = rng.choice((0, 0, 0.001, 0.02, 0.05, math.nan)), rng.choice((1 / 30, 1 / 30, 1 / 60, 0.02, math.nan))
    asked = struct.pack("<4I", has, rng.choice((0, 0, 0, 1, 2, 3)), rng.choice((0, 1, 2, 2, 2, 3, 4, 5)), rng.randrange(2)) + floats(waits, delta, *joint, *colors, *(rng.choice((0.5, 1, 0.2, 2, -1, math.nan)) for _ in range(2)),
             rng.uniform(1, 9), rng.uniform(1, 9), *corner, rng.uniform(10, 200), rng.uniform(10, 200), rng.uniform(-20, 90)) + struct.pack("<I", int(rng.random() < 0.85)) + floats(rng.choice((0, 0.2)), rng.choice((0, 0.2, 0.42, 0.433, 0.5, 3, math.nan)))
    kind = rng.choice((0, 1, 2, 3, 3, 4, 5))
    guns = sum(bit for bit, chance in ((1, 0.92), (2, 0.93), (4, 0.5), (8, 0.4), (16, 0.4), (32, 0.1)) if rng.random() < chance)
    asked += struct.pack("<3I", guns, kind, rng.choice(FITS[kind]) if at_point and rng.random() < 0.8 else rng.randrange(5)) + floats(rng.choice((1100, 1100, 300, 2500)), rng.choice((0, 0, math.pi / 2, math.pi, -math.pi, rng.uniform(-3, 3))), *(rng.uniform(0, 1) for _ in range(12)))
    if rng.random() < 0.3:
        both.do("f", more=floats(0, rng.choice((1, -1)) * math.pi / 2, 0))
    both.do("&", count, 8 | rng.choice((2, 2, 2, 0)), floats(length, width, cone, side, -1, -1, *pointed, *pointed, off, off_to, 0, 0, 0, 0) + around + asked)
    original.asked_once = True
    told = original.told[original.held[0]] if has & 1 else None
    if told and any(told[0]):
        long = struct.unpack("<f", struct.pack("<I", told[0][0]))[0]
        found["it ends at something" if long < 2999 else "it ends nowhere"] += 1


def main(rng):
    walks.with_her_gun()
    guest.CALLED[0x1EB828] = is_a
    guest.uc.hook_del(guest.HOOKS.pop(0x29EB80))
    guest.CALLED[0x1BE718] = lambda: 0
    guest.HOOKS[0x1BE718] = guest.uc.hook_add(guest.UC_HOOK_CODE, guest.at_call, begin=0x1BE718, end=0x1BE718)

    def goes(_uc, at, *_):
        found[WAYS[at]] += 1
    for at in WAYS:
        guest.uc.hook_add(guest.UC_HOOK_CODE, goes, begin=at, end=at)
    actions.PLAYED[:] = [f"{each}.bcskla" for each in "abcdefghijklmn"]
    Original.asked_once = False
    drawn_model, with_joint = actions.drawn_model, walks.with_joint

    def without(*given, **more):
        has_muzzle[0] = False
        return drawn_model(*given, **more)

    def with_it(*given, **more):
        has_muzzle[0] = True
        return with_joint(*given, **more)
    actions.drawn_model, walks.with_joint = without, with_it

    def questions(rng, both, *_, **__):
        both.do("Y", more=floats(0.4, 1, 0.45, 0.45, 15.7))
        movements.start(both, None, (rng.uniform(-300, 200), 100, 0), rng.choice((1, -1)))
        for i in range(360):
            if i == 0 or rng.random() < 0.1:
                its = rng.choice(walks.FREELY[:4]).encode() + b"\0"
                both.do("P", 0, len(its), its)
            ask(rng, both)
    walks.shoots = lambda rng, both, *rest, **more: questions(rng, both) or (lambda *_: None)
    walks.walked = lambda *_, **__: None
    walks.drawn(rng, aimed=True, freely=True, fires=True)
    for each in (*WAYS.values(), "she hears that it finds one", "her script hears that it comes", "a gun is in use that shows it takes hold", "it ends at something", "it ends nowhere"):
        if found[each] < 40:
            raise SystemExit(f"hardly any time {each}: {movements.summary()}")
    return movements.summary()


if __name__ == "__main__":
    actions.classes_wanted()
    movements.ours = subprocess.Popen([os.environ["MSR_PROGRAM"]], stdin=subprocess.PIPE, stdout=subprocess.PIPE)
    print(main(random.Random("laser")))
