#!/usr/bin/env python3
"""Characters on the move, as ours have them (src/game/world/character_movement.h, player_movement.h, collision_component.h) and as the original does:
0x32BC60 and 0x2DEEF8 with 0x345E24, 0x344458, 0x32A0AC and 0x2DCF14; 0x344184, 0x32A6BC, the mover with 0x32B3FC and 0x32B740 as its listener, 0x32A9B4,
0x2CA688, 0x32B924, 0x32B4A0, 0x32A180 and 0x32A204; the colliders' 0x35E1A0, 0x361D10, 0x361D34, 0x35EF6C, 0x14B344, 0x19DEA4 and 0x203FCC. All that a
movement holds, its place and its colliders are compared after each step.

The original's three classes can't be made alone. Here their table's empty entries are filled: a step is taken apart into the functions above, in the
order in which Samus's (0x2C6478) calls them. No action has a tag. "drawn": boxes among boxes. "real": characters of the cartridge among the walls of
five of its levels. Run by the test ledger (docs/testing.md), which sets MSR_PROGRAM."""
import collections
import math
import os
from pathlib import Path
import random
import struct
import subprocess
import sys

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "collision"))
import finds  # noqa: E402
import moves  # noqa: E402
import shapes  # noqa: E402
import colliders  # noqa: E402
import space  # noqa: E402
from space import bits, byte, guest, uc, word, words  # noqa: E402

STAND_IN, LANDED = guest.RETURN + 0x900, guest.RETURN + 0x904
PURE, STEP_COUNT = 0x107CBB, 0x7049FC
TAGS = (0x1ED38C, 0x1ED304, 0x5B33F8, 0x353AF8, 0x35153C)      # of the action: no, none; and actions started
CALLS = {b"fSpeed": 0x34643C, b"GravityEnabled": 0x346444, b"IsOnAir": 0x346448, b"CurrentPos": 0x346450, b"LastValidZDepth": 0x34681C, b"InitialAng": 0x346820,
         b"SetSpecificNavigationParameters": 0x346828, b"DirX": 0x346838, b"ViewDirX": 0x34683C, b"PosX": 0x346840, b"AngY": 0x346844}     # where each name is
TOLD_ALONE, ASKED_ALONE = (b"fSpeed", b"InitialAng", b"SetSpecificNavigationParameters"), (b"IsOnAir", b"CurrentPos", b"PosX", b"AngY")
ZERO = (0.0, 0.0, 0.0)
LEVEL = (1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1)
found = collections.Counter()
landed = 0


def land():
    global landed
    landed += 1
    return 0


for at, its in ((STAND_IN, lambda: 0), (LANDED, land), (0x1D1534, lambda: 1), (0x1ED054, lambda: 0), *((each, lambda: 0) for each in TAGS)):
    guest.CALLED[at] = its
    uc.hook_add(guest.UC_HOOK_CODE, guest.at_call, begin=at, end=at)

# The table's +0xF4 as a class without exceptions would have it. It is told (this, touch, all touches, options, motion, step, state); 0x32B3FC wants
# (touch, ., options, motion, step, state, what crushed this).
TOLD = guest.RETURN + 0x910
guest.put(TOLD, 0xE92D4010, 0xE24DD010, 0xE59D401C, 0xE58D4000, 0xE59D4020, 0xE58D4004, 0xE2804F77, 0xE58D4008, 0xE1A00001, 0xE1A02003, 0xE59D3018, 0xE59FC008,
          0xE12FFF3C, 0xE28DD010, 0xE8BD8010, 0x32B3FC)
for each in (0x1D1318, 0x1D1240):          # a text out of a stream, and going to a place in it: here they are the original's own
    uc.hook_del(guest.HOOKS[each])
floats = lambda *values: struct.pack(f"<{len(values)}f", *values)


def put_floats(at, *values):
    uc.mem_write(at, floats(*values))


def real(at):
    return struct.unpack("<f", uc.mem_read(at, 4))[0]


def with_float(value):
    uc.reg_write(guest.arm.UC_ARM_REG_S0, struct.unpack("<I", floats(value))[0])


def name_of(collider):
    return space.said(collider + 0x28) if collider else "none"


def behind(handle):
    return word(handle + 8) if handle else 0


class Original(moves.Original):
    """A level with one character in it."""

    def __init__(self, walls, in_use):
        super().__init__(walls, space.file_of([], []))
        for at, text in ((0x708230, b""), (word(0x5AFDF8), b"Character"), (word(0x32B91C), b"smartobject"), (word(0x35FD30), b"Left"), (word(0x35FD34), b"Right")):
            guest.new_name(at, text)
        for i, text in enumerate((b"AABOX2D", b"SEGMENT2D", b"CIRCLE", b"CAPSULE2D", b"COMPOUND2D", b"OBOX2D", b"POLYCOLLECTION2D")):
            guest.new_name(word(0x35EA08 + 4 * i), text)
        for text, at in CALLS.items():
            guest.new_name(word(at), text)
        guest.put(0x799E0C, 0, 0, 0, *[0x3F800000] * 3)
        guest.put(0x791D04, 0, 0, 0)
        guest.put(word(0x32A9B0), 3)                              # what of a place isn't known any more, 0x634E24
        guest.put(word(0x344218) + 0x44, 0, 0xBF800000, 0)        # CMovementComponent's way down
        game = guest.allocate(0x1900)
        uc.mem_write(game, bytes(0x1900))
        guest.put(finds.THE_GAME, game)
        guest.put(game + 0x318, self.at)
        for collider in self.colliders if not in_use else ():
            guest.call(0x1B44D4, self.space(0), collider)
        if in_use:
            self.named(0x178FCC, b"collision")
        guest.call(0x1D2248, self.space(0))

    def tables(self, player):
        """The class's table, its empty entries filled."""
        at = 0x6CEA6C if player else 0x6D15E0
        entries = [STAND_IN if each & ~1 == PURE & ~1 else each for each in words(at, 0x168 // 4 if player else 0x118 // 4)]
        entries[0xF4 // 4], entries[0xF8 // 4] = TOLD, 0x32B740
        if player:
            entries[0x144 // 4] = LANDED
        its = guest.allocate(4 * len(entries))
        guest.put(its, *entries)
        return its

    def make(self, data, player, follows, in_tree, *numbers):
        global landed
        landed = 0
        friction, motion, interval, scale, greatest = numbers
        guest.put(STEP_COUNT, 1)
        sizes = dict(entity=0x1C8, action=0x40, kind=0x100, part=0x38, its_part=0x54, colliding=0x94, moving=0x244, frame=0x114, vector=0x40)
        for each, size in sizes.items():
            setattr(self, each, guest.allocate(size))
            uc.mem_write(getattr(self, each), bytes(size))
        guest.put(self.entity + 0x5C, self.kind)
        guest.put(self.entity + 0x148, self.moving)
        guest.put(self.entity + 0x15C, self.action)
        guest.put(self.entity + 0x1A0, self.colliding)
        put_floats(self.entity + 0x64, *LEVEL, 0, 0, 0, scale, scale, scale)
        guest.put(self.entity + 0xBC, 3)
        put_floats(self.entity + 0xC0, greatest)
        uc.mem_write(self.entity + 0x1C4, b"\1")
        put_floats(self.part + 0x30, motion, friction)
        guest.new_name(self.vector, b"its.bmscd")
        guest.call(0x1912A8, self.its_part + 0x30, word(self.vector))
        uc.mem_write(self.its_part + 0x44, bytes([follows, in_tree]))
        guest.call(0x361D58, self.colliding)
        guest.call(0x2DEF1C if player else 0x32BEC8, self.moving)
        guest.put(self.moving, self.tables(player))
        for at, part in ((self.colliding, self.its_part), (self.moving, self.part)):
            guest.put(at + 8, self.entity)
            guest.put(at + 0x28, part)
            uc.mem_write(at + 0x18, b"\1")
        put_floats(self.moving + 0x10, interval)
        guest.put(self.moving + 0x144, self.part)
        guest.load(data)
        guest.call(0x35E1A0, self.colliding)
        self.player = player
        self.its(0x18)

    def its(self, slot, *arguments):
        guest.call(word(word(self.moving) + slot), self.moving, *arguments)

    def do(self, what, a, b, more):
        numbers = struct.unpack(f"<{len(more) // 4}f", more) if what not in "cna" else ()
        if what == "c":
            player, follows, in_tree, *rest = struct.unpack("<3I5f", more[:32])
            self.make(more[32:], player, follows, in_tree, *rest)
        elif what == "b":
            guest.call(0x361D10, self.colliding)
            self.its(0x30)
        elif what == "o":
            guest.call(0x361D34 if a else 0x35EF6C, self.colliding)
        elif what in "pfv":
            put_floats(self.vector, *numbers)
            guest.call({"p": 0x1D73E0, "f": 0x1D7200, "v": 0x203F04}[what], self.moving if what == "v" else self.entity, self.vector, 0)
        elif what == "s":
            self.its(0xCC, 1)
        elif what == "x":
            self.its(0x48, 0)
        elif what == "w":
            put_floats(self.vector, *numbers[:7])
            self.its(0xD0, self.vector, self.vector + 12, self.vector + 24)
            put_floats(self.moving + 0x134, *numbers[7:10])
            put_floats(self.moving + 0x1B4, numbers[10])
            if self.player:
                put_floats(self.moving + 0x220, numbers[10])
            uc.mem_write(self.moving + 0x8C, bytes([a]))
        elif what == "t":
            guest.put(STEP_COUNT, word(STEP_COUNT) + 1)
            with_float(numbers[0])
            guest.call(0x14B344, self.colliding)
        elif what == "n":
            return self.lines_after(self.told(a, more[:b - 1], more[b:]))
        elif what == "a":
            created = self.create(more)
            return [*self.lines(), *created]
        elif what == "e":
            guest.call(0x1D2248, self.space(0))
        elif what == "m":
            self.go(a, b, *numbers[:2], numbers[2:5], numbers[5:])
        return self.lines()

    def lines_after(self, answer):
        return [*self.lines(), "answered" + bits(*answer)]

    def create(self, given):
        """One more collider, by 0x35EA28."""
        stream = guest.allocate(0x24)
        guest.call(0x1D13D4, stream)
        at = guest.allocate(len(given))
        uc.mem_write(at, given)
        guest.call(0x1D1378, stream, at, len(given), 1)
        guest.put(stream + 0xC, 0)
        guest.call(0x35EA28, self.colliding, stream)
        row = space.rows(self.colliding + 0x30, 0x1C)[-1]
        its, left = word(row + 0x18), word(stream + 0x18) - word(stream + 0xC)
        return ["created " + "|".join(space.said(row + each) for each in (0, 4, 8)) + bits(left, word(row + 0x14) & 0xFFFF, byte(its + 0x8A), int(byte(its + 0x8C) != 0)),
                *colliders.shape(word(its + 0x74))]

    def told(self, something, name, values):
        """A call by name, and what is in its values afterwards."""
        call = guest.allocate(0x34)
        uc.mem_write(call, bytes(0x34))
        guest.new_name(call + 4, name)
        guest.call(0x1D13D4, call + 8)
        guest.put(call + 0x30, something)
        if something:
            uc.mem_write(self.vector, values)
            guest.call(0x1D1378, call + 8, self.vector, 16, 1)
        self.its(0x6C, call)
        answered, stream = uc.reg_read(guest.R[0]), call + 8
        size = word(stream + 0x18)
        return answered, size, *struct.unpack("<4I", bytes(uc.mem_read(word(stream + 0x14), size) if size else b"").ljust(16, b"\0"))

    def go(self, crushing, rounds, delta, scale, carried, turn):
        moving, frame = self.moving, self.frame
        with_float(delta)
        self.its(0x54)
        guest.call(0x343FD4, moving)
        guest.call(0x344184, moving)
        place = bytes(uc.mem_read(self.entity + 0x64, 0x5C))
        uc.mem_write(frame, floats(delta) + place + bytes(12) + floats(*carried, *turn) + place)
        with_float(scale)
        guest.call(0x32A6BC, frame, moving + 0x128, moving + 0x150)
        guest.call(0x1EB9FC, moving)
        ground, its = 0, uc.reg_read(guest.R[0])
        uc.mem_write(self.state, bytes(0x78C))
        guest.call(0x1E527C, self.state + 0x754)
        if its:
            stops, stops_too = (word(moving + 0x1C4) >> each & 0xFFFF for each in (0, 16))
            put_floats(self.options + 8, 15)
            guest.put(self.options, rounds, 1 | 1 << 8)
            guest.put(self.options + 0xC, crushing, *words(moving + 0x1CC, 4), 0, 0, its, 0, 0, 0, 1 | stops_too << 16, stops_too | stops << 16, 0, 0xBF800000, 0)
            at = [real(frame + 4 + each) for each in (0xC, 0x1C, 0x2C)]
            uc.mem_write(self.motion, floats(delta, *at, *ZERO) + bytes(uc.mem_read(moving + 0x134, 12)) + bytes(uc.mem_read(moving + 0x128, 12)) +
                         bytes(uc.mem_read(moving + 0x150, 12)) + bytes(12) + floats(*carried, -0.3))
            guest.put(guest.STACK_TOP - 64, self.state)
            guest.call(0x5432A8, 0, self.options, self.motion, self.moved)
            for i, column in enumerate((0xC, 0x1C, 0x2C)):
                guest.put(frame + 0xB8 + column, word(self.moved + 4 * i))
            uc.mem_write(moving + 0x128, bytes(uc.mem_read(self.moved + 0xC, 12)))
            uc.mem_write(moving + 0x150, bytes(uc.mem_read(self.moved + 0x18, 12)))
            if not byte(moving + 0x1B0):
                guest.call(0x32B924, moving, self.state + 0x4C)
            ground = word(self.state + 0x754)
            found["with contacts"] += word(self.state + 0x4C) > 0
            found["on ground"] += ground != 0
        guest.call(0x32A9B4, frame, self.entity)
        with_float(delta)
        guest.call(0x2CA688, moving)
        if ground and real(moving + 0x12C) <= 0.0010000000474974513:
            uc.mem_write(moving + 0x1B0, b"\1")
            self.its(0x104)
            guest.call(0x3448D0, moving, self.state + 0x754)
        elif not byte(moving + 0x81):
            uc.mem_write(moving + 0x81, b"\1")
            self.its(0x88)
        guest.call(0x32A204, moving)
        found["steps"] += 1

    def touched(self, what, at):
        collider = behind(word(at))
        return f"{what} {name_of(collider)}" + bits(word(at + 0x30)) + (bits(*words(at + 8, 9), word(at + 0x2C)) if collider else "")

    def lines(self):
        at, entity = self.moving, self.entity
        lines = ["asked" + bits(*words(at + 0x30, 14)), "was" + bits(*words(at + 0x68, 6), *words(at + 0x90, 4), *words(at + 0x120, 2)),
                 "speed" + bits(*words(at + 0x128, 6), *words(at + 0x150, 3), *words(at + 0x148, 2)),
                 "is" + bits(*(byte(at + each) for each in (0x80, 0x81, 0x82, 0x8C, 0x1B0, 0x1B1, 0x1B2)), word(at + 0x1B4),
                             *(word(at + each) & 0xFFFF for each in (0x1C4, 0x1C6, 0x1C8))),
                 f"uses {name_of(word(at + 0x1BC))} {name_of(word(at + 0x1C0))}"]
        if self.player:
            lines.append(f"player {name_of(word(at + 0x240))}" + bits(byte(at + 0x214), *words(at + 0x218, 3), landed))
        lines += [self.touched("kept", at + 0xA0), self.touched("ground", at + 0xD8), self.touched("smart", at + 0x178)]
        crushed = [words(each, 2) for each in space.rows(at + 0x1DC, 8)]
        found["crushing"] += len(crushed)
        lines.append("crushed" + "".join(f" {name_of(behind(handle))}" + bits(seconds) for handle, seconds in crushed))
        known = word(entity + 0xBC)
        place = words(entity + 0x64, 16)
        lines.append("place" + bits(known, *(place if known & 4 else place[3:12:4]), *(words(entity + 0xA4, 3) if known & 1 else ())))
        colliding = self.colliding
        lines.append("colliders" + bits(byte(colliding + 0x48), byte(colliding + 0x49)))
        for row in space.rows(colliding + 0x30, 0x1C):
            its = word(row + 0x18)
            lines.append(f"collider {name_of(its)}" + bits(*words(its + 0x34, 16), word(row + 0x10), word(its + 0x88) & 0xFFFF, int(word(its + 0x2C) != 0), byte(its + 0x8E)))
        return lines


class Both:
    def __init__(self, walls, in_use):
        self.original, self.count = Original(walls, in_use), 0
        ours.stdin.write(struct.pack("<3I", ord("l"), len(walls), in_use) + walls)

    def do(self, what, a=0, b=0, more=b""):
        self.count += 1
        ours.stdin.write(struct.pack("<3I", ord(what), a, b) + more)
        ours.stdin.flush()
        wanted = self.original.do(what, a, b, more)
        length = ours.stdout.read(4)
        if len(length) != 4:
            raise SystemExit(f"our program stopped with {ours.wait()}")
        got = ours.stdout.read(struct.unpack("<I", length)[0]).decode("latin-1").split("\n")[:-1]
        if got != wanted:
            pair = next(((w, g) for w, g in zip(wanted, got) if w != g), (len(wanted), len(got)))
            raise SystemExit(f"step {self.count} ({what}):\n  the original: {pair[0]!s:.600}\n  ours:         {pair[1]!s:.600}")

    def make(self, data, **how):
        how = dict(player=1, follows=1, in_tree=0, friction=0, motion=0, interval=0, scale=1, greatest=0) | how
        self.scale = how["scale"]
        self.do("c", len(data), more=struct.pack("<3I5f", *how.values()) + data)

    def move(self, delta=1 / 30, crushing=2, rounds=2, carried=ZERO, turn=LEVEL, scale=None):
        self.do("t", more=floats(delta))
        self.do("m", crushing, rounds, floats(delta, self.scale if scale is None else scale, *carried, *turn))


def turned(rng, scale=1):
    x, y = rng.uniform(-4, 4), rng.uniform(-4, 4)
    a, b, c, s = math.cos(x), math.sin(x), math.cos(y), math.sin(y)
    rows = ((c, 0, s), (b * s, a, -b * c), (-a * s, b, a * c))
    return tuple(each * scale for row in rows for each in (*row, 0)) + (0, 0, 0, 1)


def start(both, rng, place, look=1):
    both.do("p", more=floats(*place))
    both.do("f", more=floats(0, look * math.pi / 2, 0))
    both.do("b")
    both.do("o", 1)
    both.do("e")


def a_while(both, rng, steps, speed):
    """On its way with some of everything."""
    both.do("v", more=floats(*speed))
    for step in range(steps):
        what = rng.random()
        if what < 0.05:
            both.do("v", more=floats(rng.uniform(-900, 900), rng.choice((0, 700, 0.0005)), 0))
        elif what < 0.1:
            both.do("w", rng.random() < 0.8, 0, floats(rng.choice((-1, 1)), 0, 0, rng.choice((-1, 1)), 0, 0, rng.random(), rng.uniform(-90, 90), 0, 0, rng.uniform(-0.1, 0.3)))
        elif what < 0.12:
            both.do("f", more=floats(0, rng.choice((-1, 1, 0)) * math.pi / 2, 0))
        elif what < 0.14:
            both.do("s")
        elif what < 0.16:
            both.do("o", 0)
            both.do("o", 1)
        elif what < 0.2:
            both.do("x")
        both.move(carried=(rng.uniform(-8, 8), 0, 0) if rng.random() < 0.2 else ZERO, crushing=rng.choice((2, 2, 1, 0)), rounds=rng.choice((2, 2, 1)),
                  turn=turned(rng, both.scale and rng.choice((1, 1, 1.3))) if rng.random() < 0.05 else LEVEL)


def a_box(name, layer, wide, high, x=0, y=0, bone=b""):
    return name + b"\0" + b"\0" + bone + b"\0" + layer + b"\0\1AABOX2D\0" + floats(x, y, 0, wide, high)


def a_file(*rows):
    return b"MSCD" + bytes(4) + struct.pack("<I", 1) + b"layer\0" + struct.pack("<I", len(rows)) + b"".join(rows)


def drawn(rng):
    floor = a_box(b"floor", b"GENERIC", 9000, 200)
    walls = [a_box(b"wall_%d" % i, b"GENERIC", rng.uniform(50, 200), rng.uniform(100, 900), rng.uniform(-3000, 3000), rng.uniform(-100, 500)) for i in range(8)]
    walls += [a_box(b"smartobject", b"GENERIC", 300, 300, 400, 100), a_box(b"beast", b"CHARACTER_ENEMY", 200, 60, -600, 400),
              a_box(b"frozen", b"CHARACTER_FROZEN|GENERIC", 200, 60, 900, 330)]
    character = a_file(a_box(b"Character", b"NONE", 90, 170, 0, 85), a_box(b"Left", b"HITTABLE_PLAYER", 40, 40, -60, 100), a_box(b"Right", b"HITTABLE_PLAYER", 40, 40, 60, 100),
                       a_box(b"on_a_bone", b"DAMAGE", 20, 20, bone=b"hand"))
    for turn in range(16):
        both = Both(a_file(floor, *walls), False)
        both.make(character, player=turn % 2, follows=turn % 3 > 0, in_tree=turn % 5 == 4, friction=rng.choice((0, 0, 0.5, 4, 40)), motion=rng.random(),
                  interval=rng.choice((0, 0.1, -1)), scale=rng.choice((1, 1, 1.25, 0.8)), greatest=rng.uniform(0, 900))
        start(both, rng, (rng.uniform(-900, 900), rng.uniform(100, 900), 0), rng.choice((-1, 1, 0)))
        a_while(both, rng, 60, (rng.uniform(-900, 900), 0, 0))
    crushed()
    odd(rng)
    called(rng)
    created(rng)
    return summary()


def crushed():
    """Between an enemy under it and what is above, for as long as it goes down and is carried up."""
    for player in (0, 1):
        both = Both(a_file(a_box(b"ceiling", b"GENERIC", 9000, 200, 0, 371), a_box(b"beast", b"CHARACTER_ENEMY|GENERIC", 200, 60, 0, 69),
                           a_box(b"frozen", b"CHARACTER_FROZEN|GENERIC", 200, 60, 40, 69)), False)
        both.make(a_file(a_box(b"Character", b"NONE", 90, 170, 0, 85)), player=player)
        start(both, None, (0, 100, 0))
        for i in range(12):
            both.do("v", more=floats(0, 300 if i % 3 == 2 else -300, 0))
            both.move(carried=(0, 5, 0) if i % 3 < 2 else ZERO)


def called(rng):
    both = Both(a_file(), False)
    both.make(a_file())
    for _ in range(3):
        for name in rng.sample(list(CALLS), len(CALLS)):
            for something in (0, 1):
                if name not in (TOLD_ALONE, ASKED_ALONE)[something]:
                    values = struct.pack("<I", rng.randrange(2)) + bytes(12) if name == b"GravityEnabled" else floats(*(rng.uniform(-3, 3) for _ in range(4)))
                    both.do("n", something, len(name) + 1, name + b"\0" + values)
        both.move(turn=turned(rng), carried=(1, 2, 3))


def created(rng):
    """Colliders that a call makes, before the character is in play and after."""
    after = dict(SEGMENT2D=4, CIRCLE=4, AABOX2D=5, CAPSULE2D=5, OBOX2D=6)
    both = Both(a_file(a_box(b"floor", b"GENERIC", 9000, 200)), False)
    for in_tree in (0, 1):
        both.make(a_file(), in_tree=in_tree)
        for in_play in (0, 1):
            for i, (kind, count) in enumerate(after.items()):
                its = b"".join(text + b"\0" for text in (b"Character" if kind == "AABOX2D" else b"its_%d" % i, b"damage", rng.choice((b"", b"hand")),
                                                         rng.choice((b"", b"DAMAGE|GENERIC", b"HITTABLE_PLAYER")), kind.encode()))
                both.do("a", len(its := its + floats(*(rng.uniform(1, 90) for _ in range(count))) + (b"" if in_play else rng.choice((b"", b"\0", b"\1", b"\1\7")))), more=its)
            if not in_play:
                start(both, rng, (0, 150, 0))
            both.move()
        both.do("o", 0)


def odd(rng):
    """Scales and turns that a frame has to set right, or leaves."""
    both = Both(a_file(), False)
    for scale in (1, 1.25, 0.5, 0, 1e-8, -1, 1.000001):
        both.make(a_file(), scale=scale)
        for grown in (1, 1.00001, 1.0001, 0.7, 1e-6, 0):
            for _ in range(3):
                both.move(turn=turned(rng, grown), carried=(1, 2, 3))
            both.do("b")                                 # which finds the angles in the matrix
            both.do("f", more=floats(rng.choice((0, rng.uniform(-9, 9))), rng.choice((math.pi / 2, -math.pi / 2, rng.uniform(-9, 9))), rng.uniform(-9, 9)))
            both.move(delta=rng.choice((0, 1 / 30, 1)))
            both.do("b")


def in_levels(rng):
    import colliders
    files = sorted(colliders.of_the_dump(), key=lambda data: (len(data), data))
    walls = [data for data in files if b"collision\0" in data and shapes.POLYGONS in data][-5:]
    # Those whose collider "Character" is a box. Most have a circle, and Samus a capsule: the mover can't take those along yet.
    ones = [data for data in files if (at := data.find(b"Character\0")) > 0 and data[at:].split(b"\0", 4)[4][1:8] == b"AABOX2D"]
    for data in walls:
        both = Both(data, True)
        found["levels"] += 1
        level = next(each for each in both.original.colliders if space.said(each + 0x28) == "collision")
        points = [struct.unpack("<2f", uc.mem_read(corner, 8)) for polygon in space.rows(word(level + 0x74) + 0x44, 0x30) for corner in space.rows(polygon, 0xC)]
        dx, dy = real(level + 0x40), real(level + 0x50)
        for turn, its in enumerate(ones + rng.sample(ones, 2)):
            both = Both(data, True)
            both.make(its, player=turn % 2, follows=turn % 3 > 0, friction=rng.choice((0, 0, 2)), scale=rng.choice((1, 1, 1.1)))
            x, y = rng.choice(points)
            start(both, rng, (x + dx + rng.uniform(-200, 200), y + dy + rng.uniform(50, 400), 0), rng.choice((-1, 1)))
            found["characters"] += 1
            a_while(both, rng, 60, (rng.uniform(-600, 600), 0, 0))
    return summary()


def summary():
    return ", ".join(f"{count} {what}" for what, count in found.items())


if __name__ == "__main__":
    ours = subprocess.Popen([os.environ["MSR_PROGRAM"]], stdin=subprocess.PIPE, stdout=subprocess.PIPE)
    print({"drawn": drawn, "real": in_levels}[sys.argv[1]](random.Random(sys.argv[1])))
