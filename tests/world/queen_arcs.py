#!/usr/bin/env python3
"""The Metroid Queen's arcs of plasma, ours (src/game/world/queen_plasma_arc.h, queen_attacks.h) against the original's: how her beam draws one along the shape that she stays within (0x39D0E0, with 0x39DB8C as an attack
begins and 0x39CD3C between its two parts), the flames of an arc from its first to its last (0x3CAD84, 0x3CA504, 0x3CA188 with 0x3CA2C8, 0x3C9FB8, 0x3CA63C with 0x3CA6AC and 0x3CAA08, 0x3CA550, 0x3CA238, 0x3CA880), when one
goes and for how long the Queen counts it (0x5BFA58, 0x3C9E78, 0x3C9E10, 0x319904, 0x31A7D4), and what its hit says (0x42D334, 0x42D2C8).

Stood in for: what an action has (0x1ED38C: drawn) and what begins one (0x1E1FF8), where her two joints are (0x19E630: drawn), what the beam touches (0x20B438: as ours found it, which `lines` and `spaces` compare), that an arc
is made and gets longer (0x274CB4, 0x275114: `tsumuri_trail`'s), random numbers (0x103580: drawn), where her effect is kept (0x26A488), the sound (0x593378, 0x5933E0), that the actor is deleted (0x1D71EC), and what the
parents of its parts do (0x275540, 0x361D10, 0x2E0924, 0x326564; 0x5AB490: drawn). How many flames are handed to the picture isn't compared, nor what the making of an arc's actor sets.
Run by the test ledger (docs/testing.md), which sets MSR_PROGRAM."""
import collections
import math
import os
import random
import subprocess

import queen_ai
from queen_ai import bits, byte, call, host, name_at, now, put, stand_in, text_in, uc, word
from queen_combos import PLACES

FLOOR, ROOMS_COLLIDER = 1, 0x90
NAMES_THERE = {0x70815C: b"DC_Shot", 0x708140: b"DC_FX", 0x738BCC: b"Queen Plasma Arc Attack", 0x75407C: b"plasmaarchit", 0x754060: b"actors/queen/queen_ultraplasma.wav", 0x708230: b""}
KIND, MAKES, EXTENDS, GONE = 0x2B951C, 0x2B9520, 0x2B9524, 0x2B9528   # functions that nothing here calls, in the place of those that are asked through a table
AWAY = 0x39C984                                      # hers for that, which begins with the parent's
TABLE = 0x6D6524
found = collections.Counter()
floats = lambda count: "".join(f" {uc.reg_read(host.S0 + i):x}" for i in range(count))   # noqa: E731
three = lambda at: "".join(f" {word(at + 4 * i):x}" for i in range(3))                    # noqa: E731
stack = lambda i: word(uc.reg_read(host.SP) + 4 * i)                                       # noqa: E731


def has():
    if (name := name_at(host.arg(1))) != "Queen Plasma Arc Attack":
        raise SystemExit(f"the original asks for the tag '{name}', which isn't drawn")
    return now["pours"]


def plays():
    host.out.append(f"plays {name_at(host.arg(1))} {host.arg(2):x}\n")
    return 1


def joint():
    which = ("DC_Shot", "DC_FX").index(name_at(host.arg(1)))
    for i, value in enumerate(now["joints"][which]):
        put(host.arg(2) + 16 * i + 12, value)
    return now["has_joints"]


def beam():
    if host.arg(1) != 2:
        raise SystemExit(f"the original asks for the layers {host.arg(1):x}")
    if now["touch"] is None:
        return 0
    edge, *numbers = now["touch"]
    link = room(12)
    put(link, 0, 1000, now["wall"])
    its = host.arg(3) + 4
    put(its, link, edge, *numbers[:3])
    put(its + 0x20, *numbers[3:])
    return 1


def makes():
    host.out.append(f"makes{three(host.arg(1))} lasts {word(host.arg(2)):x} goes at {word(host.arg(3)):x}\n")
    found["an arc begins"] += 1
    return 0


def extends():
    host.out.append(f"extends{three(host.arg(1))} {host.arg(2) & 0xFF}\n")
    found["around a corner" if host.arg(2) & 0xFF else "along an edge"] += 1
    return 0


def begins_sound():
    host.out.append(f"sound {name_at(host.arg(3))}{floats(5)}" + "".join(f" {stack(i) & 0xFF}" for i in range(1, 6)) + "\n")
    put(host.arg(0), now["heard"], 77)
    return host.arg(0)


def ends_sound():
    if word(host.arg(1)):
        host.out.append(f"stops{floats(2)}\n")
    return 0


def deleted():
    host.out.append("deleted\n")
    found["deleted"] += 1
    return 0


def hurts():
    hit = host.arg(2)
    put(hit + 0x100, 0, 0, 0)
    call(word(hit + 0x18), 0, 0, hit, hit + 0x100)
    host.out.append(f"hurts {word(hit + 0x64):x}{three(hit + 0x100)}\n")
    return 1


host.CALLED[0x1ED38C] = has
host.CALLED[0x1E1FF8] = plays
host.CALLED[0x326564] = hurts
for at, does in {0x19E630: joint, 0x20B438: beam, 0x593378: begins_sound, 0x5933E0: ends_sound, 0x1D71EC: deleted, 0x26A488: lambda: now["effect"], 0x5A4228: lambda: 1,
                 0x13E1FC: lambda: 0, 0x361D10: lambda: 0, 0x2E0924: lambda: 0, 0x275540: lambda: 0, 0x5AB490: lambda: now["over"], KIND: lambda: 0x10, MAKES: makes, EXTENDS: extends, GONE: lambda: 0,
                 0x307608: lambda: 0}.items():
    stand_in(at, does)
for at, name in NAMES_THERE.items():
    if not word(at):
        call(0x1B2D94, at, text_in(host.SCRATCH, name))
put(0x7540B0, bits(100), bits(50))                   # how wide and how high a flame is, which an initializer sets
host.START = host.keep()


def room(size):
    uc.mem_write(at := host.allocate(size), bytes(size))
    return at


def link_to(thing):
    put(at := room(12), 0, 1000, thing)
    return at


class Original:
    def __init__(self):
        self.queen = queen_ai.Original()
        self.ai, self.entity, self.combo = self.queen.ai, self.queen.entity, self.queen.combo
        self.attack, self.settings = self.ai + PLACES[FLOOR], room(0xA8)
        table = room(0x80)
        uc.mem_write(table, bytes(uc.mem_read(TABLE, 0x80)))
        put(table + 0x48, MAKES)
        put(table + 0x4C, EXTENDS)
        put(self.attack, table)
        put(self.attack + 0x5C, self.settings)
        put(self.attack + 0x60, 0)
        call(0x1B2D94, self.settings + 0xA0, text_in(host.SCRATCH, b"ends"))
        life, point, model, held = room(0x40), room(0x90), room(0x40), room(0x100)
        put(point + 0x80, room(0x100))
        put(life + 0x30, link_to(point))
        put(self.entity + 0x12C, life)
        put(self.entity + 0x15C, room(0x40))
        put(self.entity + 0x160, model)
        put(model + 0x30, held)
        put(held + 0xF0, room(0x40))
        # The arc's own.
        self.arc, self.seen, self.collision = room(0x200), room(0x3290), room(0x120)
        put(self.seen + 8, self.arc)
        put(self.seen + 0x60, bits(1.0))
        put(self.seen + 0x3284, link_to(self.entity))
        put(self.seen + 0x30, room(12 * 400), 0, 400)   # the points of its way
        for each in (0x74, 0xE88):
            put(self.seen + each, room(0x100))
        put(self.seen + 0x6C, 0xFFFFFFFF)
        put(self.entity + 0x194, room(0x40))
        now["effect"], now["heard"] = room(0x1D8), room(8)
        put(now["heard"], 1, 77)
        put(now["effect"] + 0x78, 1)
        shape_table = room(0x10)
        put(shape_table + 8, KIND)
        self.shape = room(0x90)
        put(self.shape, shape_table)
        self.wall = room(0x90)
        put(self.wall + 0x74, self.shape)
        put(self.collision + 0x114, 0)
        # The Queen's list of them holds each by a pointer that knows whether it is there.
        self.others = [room(0x120) for _ in range(4)]
        now.update(pours=0, joints=((0, 0, 0), (0, 0, 0)), has_joints=1, touch=None, wall=self.wall, over=0, random=[])
        self.first_part = 0

    def flames(self):
        seen = self.seen
        last = host.signed(word(seen + 0x6C))
        said = [f"seen {last} {word(seen + 0x64):x} {byte(seen + 0x68)} sound {int(word(seen + 0x3288) != 0)}\n", "end" + "".join(f" {word(now['effect'] + at):x}" for at in (0x2C, 0x3C, 0x4C, 0x60, 0x64, 0x68)) + "\n"]
        for i in range(last + 1):
            at, flame, glow = (seen + first + i * size for first, size in ((0x1C9C, 0x38), (0x78, 0x24), (0xE8C, 0x24)))
            said.append(f"{i}" + "".join(f" {word(at + each):x}" for each in (0, *range(8, 0x38, 4))) + f" {byte(at + 4)}" + "".join("".join(f" {word(its + 4 * k):x}" for k in range(7)) + "".join(f" {byte(its + 0x1C + k)}" for k in range(5)) for its in (flame, glow)) + "\n")
        host.out.extend(said)

    def do(self, what, ours, *given):
        host.out.clear()
        attack, seen, ai = self.attack, self.seen, self.ai
        if what == "room":
            count, *rest = given
            put(self.shape + 0x44, its := room(0x30 * count), count)
            for i in range(count):
                closed, corners, *rest = rest
                put(its + 0x30 * i, places := room(12 * corners), corners)
                uc.mem_write(its + 0x30 * i + 0x1C, bytes([closed, 1]))
                for k in range(corners):
                    put(places + 12 * k, *rest[2 * k:2 * k + 2])
                rest = rest[2 * corners:]
        elif what == "begins":
            goes, first_goes, has_seen = given
            uc.mem_write(self.settings + 0x9C, bytes([goes]))
            uc.mem_write(self.settings + 0xA5, bytes([first_goes]))
            call(0x39DB8C, attack)
            put(attack + 0x38, 0)
            put(attack + 0x60, link_to(seen) if has_seen else 0)
            put(attack + 0x14, 0, 0, 0)
        elif what == "part":
            put(attack + 0x38, link_to(self.arc) if given[0] else 0)
            call(0x39CD3C, attack)
            host.out.append(f"parts {int(word(attack + 0x38) != 0)} {int(word(attack + 0x94) != 0)} {int(word(attack + 0x60) != 0)}\n")
            found["a second part"] += word(attack + 0x94) != 0
        elif what == "pours":
            now["pours"], mine, seconds, since, leaves, now["has_joints"], *places = given
            now["joints"] = places[:3], places[3:6]
            put(attack + 0x14, *places[6:9])
            uc.mem_write(attack + 0x3D, bytes([leaves]))
            put(self.combo + 8, attack if mine else ai + PLACES[0])
            put(self.combo + 0x10, seconds)
            put(ai + 0x16AC, self.combo if mine < 2 else 0)
            put(ai + 0x16C4, since)
            touch = next((line.split() for line in ours if line.startswith("touch ")), None)
            now["touch"] = [int(each, 16) for each in touch[1:]] if touch else None
            if touch:
                host.out.append(" ".join(touch) + "\n")
            call(0x39D0E0, attack, floats=(bits(1 / 30),))
            wall = word(attack + 0x8C)
            host.out.append(f"attack {byte(attack + 0x64)} wall {int(wall != 0)} edge {word(attack + 0x90):x} last{three(attack + 0x20)}\n")
        elif what == "new":
            now["random"] = list(given)
            for i in range(100):
                call(0x3CAD84, seen + 0x1C9C + 0x38 * i)
            for i in range(100):
                for first in (0x78, 0xE8C):
                    uc.mem_write(seen + first + 0x24 * i, bytes(0x24))
            call(0x3CA550, seen)
        elif what == "first":
            put(at := host.allocate(12), *given)
            call(0x3CA504, seen, at)
        elif what == "extends":
            put(at := host.allocate(12), *given[:3])
            put(angles := host.allocate(12), *given[3:6])
            call(0x3CA188, seen, at, angles, given[6])
        elif what == "goes_out":
            now["random"] = list(given)
            call(0x3C9FB8, seen)
        elif what == "steps":
            for _ in range(given[0]):
                call(0x3CA63C, seen, floats=(given[1],))
            found["flames"] += host.signed(word(seen + 0x6C)) >= 0
            found["many flames"] += host.signed(word(seen + 0x6C)) > 40
        elif what == "plays":
            call(0x3CA880, seen)
        elif what == "away":
            call(0x3CA238, seen)
        elif what == "counts":
            which, does, combo, number, since, now["over"], has_queen, serial = given
            one = self.others[which]
            put(one + 0x110, link_to(ai) if has_queen else 0)
            put(one + 0x114, link_to(seen))
            put(ai + 0x16A8, self.combo if combo else 0)
            put(ai + 0x16B0, number)
            put(ai + 0x16C4, since)
            put(one + 0x11C, serial)
            if does == 0:
                call(0x3C9E78, one)
            elif does == 1:
                call(0x3C9E10, one)
            else:
                goes = call(0x5BFA58, one) & 0xFF
                host.out.append(f"goes {goes}\n")
                found[f"goes {goes}"] += 1
            listed, node = [], word(ai + 0x14D4 + 8) if word(ai + 0x14D4 + 4) else 0
            while node:
                its = word(node)
                listed.append(str(self.others.index(word(its + 8))))
                node = word(node + 4)
            found["two in the list"] += len(listed) > 1
            host.out.append(f"number {host.signed(word(one + 0x11C))} seen {int(word(one + 0x114) != 0)} list {' '.join(listed)}\n")
            put(ai + 0x16A8, 0)
        elif what == "hurts":
            hit = room(0x200)
            put(hit + 0x40, *given[:3])
            put(hit + 0x50, given[3])
            put(hit + 0x64, given[4])
            put(self.queen.part + 8, self.entity)
            call(0x42D334, self.queen.part, self.queen.samus, hit, 0)
        self.flames()
        done = "".join(host.out).splitlines()
        host.out.clear()
        return done


def requests(rng):
    a, u = rng.choice, rng.uniform
    chance = lambda: rng.randrange(1 << 31)                                             # noqa: E731
    for turn in range(220):
        # A room that is hers alone, now and then with a second one in it; its corners are in the order of the player's file or the other way round.
        wide, high = u(800, 2500), u(500, 1200)
        shapes, corners = [], [(-wide, high), (wide, high), (wide, 0), (-wide, 0)]
        if rng.random() < 0.4:
            corners = [(x + u(-150, 150), y + u(-150, 150)) for x, y in corners]
        if rng.random() < 0.3:
            corners.insert(2, (wide + u(0, 90), high / 2))
        if rng.random() < 0.5:
            corners.reverse()
        for shape in [corners] + ([[(x * 0.5 + 60, y * 0.5 + 80) for x, y in corners]] if rng.random() < 0.15 else []):
            shapes += [int(rng.random() < 0.85), len(shape), *(bits(each) for corner in shape for each in corner)]
        yield "room", 1 + (len(shapes) > 2 + 2 * len(corners)), *shapes
        yield "new", *(chance() for _ in range(200))
        if rng.random() < 0.7:
            yield ("plays",)
        goes = a((0, 1, 2, 3, 4, 5))
        yield "begins", goes, int(rng.random() < 0.4), int(rng.random() < 0.9)
        # The beam turns about her mouth, along the edges that this kind takes, or anywhere.
        x, y, angle = u(-wide * 0.9, -wide * 0.2), high * u(0.3, 0.7), {0: -2.2, 1: -2.0, 2: 2.4, 3: 2.2, 4: -0.5, 5: 0.5}[goes] + u(-0.3, 0.3)
        by = (1 if goes in (0, 1, 4) else -1) * u(0.01, 0.12) * a((1, 1, 1, 1, -1))
        began = [bits(u(-1000, 1000)), bits(u(-500, 500)), bits(a((0, 0, u(-20, 20))))]
        mine = a((1, 1, 1, 1, 1, 0, 2))
        for step in range(a((8, 25, 45))):
            if rng.random() < 0.02:
                angle = u(-math.pi, math.pi)
            angle += by
            far = u(20, 200)
            yield ("pours", int(rng.random() < 0.98), mine, bits(a((0, 2, 8))), bits(a((0, 0, 0, 0.3, 0.31))), int(rng.random() < 0.97), int(rng.random() < 0.99),
                   bits(x), bits(y), bits(0), bits(x + far * math.cos(angle)), bits(y + far * math.sin(angle)), bits(a((0, u(-5, 5)))), *began)
            if rng.random() < 0.5:
                yield "steps", a((1, 1, 2)), bits(a((1 / 30, 1 / 30, 1 / 60, 0.25)))
            if rng.random() < 0.05:
                yield "part", int(rng.random() < 0.9)
        # The same without the attack: a way of its own.
        if rng.random() < 0.5:
            at = [u(-1000, 1000), u(-500, 500), 0]
            yield "first", *(bits(each) for each in at)
            for _ in range(a((3, 20, 130))):
                way = u(-math.pi, math.pi)
                at = [at[0] + u(0, 130) * math.cos(way), at[1] + u(0, 130) * math.sin(way), a((0, 0, u(-30, 30)))]
                yield "extends", *(bits(each) for each in at), bits(0), bits(a((0, u(-3, 3)))), bits(a((u(-3.2, 3.2), 0, -1.57, 1.57, 3.14))), a((0, 1))
        yield "steps", a((1, 8)), bits(1 / 30)
        if rng.random() < 0.85:
            for _ in range(a((1, 2))):
                yield "goes_out", *(chance() for _ in range(100))
            for _ in range(a((4, 12))):
                yield "steps", a((1, 3)), bits(a((1 / 30, 1 / 30, 0.1)))
            yield "extends", *(bits(u(-1000, 1000)) for _ in range(3)), 0, 0, bits(1.0), 0
        if rng.random() < 0.5:
            yield ("away",)
        for _ in range(12):
            number = a((0, 1, 2))
            yield "counts", rng.randrange(4), a((0, 0, 1, 2, 2)), int(rng.random() < 0.8), number, bits(a((0, 0, 0.3, 0.31, 1))), int(rng.random() < 0.2), int(rng.random() < 0.9), a((number, number, 0xFFFFFFFF, 1))
        for _ in range(5):
            x = a((-1.0, 1.0, -0.95, -0.96, -0.94, 0.0, u(-1, 1)))
            yield "hurts", bits(x), bits(math.sqrt(1 - x * x) * a((1, -1))), bits(0), a((0x10, 0x18, 0, 8, 0x219)), rng.randrange(1 << 27)


def main():
    ours = subprocess.Popen([os.environ["MSR_PROGRAM"]], stdin=subprocess.PIPE, stdout=subprocess.PIPE, text=True)
    original, asked, before = Original(), collections.Counter(), []
    for what, *given in requests(random.Random("queen_arcs")):
        line = " ".join([what, *(f"{each:x}" for each in given)])
        print(line, file=ours.stdin, flush=True)
        said = []
        while (its := ours.stdout.readline()) not in (".\n", ""):
            said.append(its.rstrip("\n"))
        wanted = original.do(what, said, *given)
        before = [*before[-5:], line[:300]]
        if said != wanted:
            differs = next((pair for pair in zip(wanted, said) if pair[0] != pair[1]), (wanted[-1:], said[-1:]))
            raise SystemExit(f"{sum(asked.values())} requests agree, after {before}, {len(wanted)} and {len(said)} lines:\n  the original: {differs[0]}\n  ours:         {differs[1]}")
        asked[what] += 1
    ours.stdin.close()
    if ours.wait():
        raise SystemExit(f"our program stopped with {ours.returncode}")
    if rare := [each for each in ("an arc begins", "along an edge", "around a corner", "a second part", "flames", "many flames", "deleted", "goes 0", "goes 1", "two in the list") if found[each] < 20]:
        raise SystemExit(f"hardly any case of {rare}: {found}")
    print(", ".join(f"{n} {what}" for what, n in (*asked.items(), *found.items())))


if __name__ == "__main__":
    main()
