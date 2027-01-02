#!/usr/bin/env python3
"""The Spider Ball where its path is rare, ours (src/game/world/spider_ball.cpp, ball_movement.cpp) against the original's whole step, as in movements.py: round
rocks of oil to either side and over their corners to what is overhead; where several outlines or walls meet; over blocks that give way, in slow time and not;
against what only a smart object's is; put away from its surface; and jumping out of what it only leans on. movements.py has the rest, and what is stood in for.

Each condition of the original that only these cases take both ways is counted (WANTED), and the test fails when one hardly is.
Run by the test ledger (docs/testing.md), which sets MSR_PROGRAM."""
import collections
import math
import os
from pathlib import Path
import random
import struct
import subprocess
import sys

sys.path[:0] = [str(Path(__file__).resolve().parents[1]), str(Path(__file__).resolve().parents[1] / "collision"), str(Path(__file__).resolve().parent)]
import movements as m  # noqa: E402
from movements import a_box, a_circle, a_file, a_floor, a_level, byte, floats, guest, real, uc, word  # noqa: E402
from branches import CONDITIONS, HOLDS  # noqa: E402

MOVE, LOOK, JUMP, HOLD = 1, 2, 0x20, 0x40
PRESSED, HELD, RELEASED = 1, 2, 3
WAY_ROLLS = 1
OIL = 2                                                         # what an edge is made of
WANTED = {
    0x33D274: "at a corner it is lost already", 0x33D280: "from oil over a corner to what is overhead", 0x33D2A8: "lost at a corner", 0x33D34C: "lost there while it is in oil",
    0x33D3B0: "overhead on oil while it slides", 0x33DC48: "slides onto a floor without oil", 0x33DCD8: "slides to the left", 0x33DCF8: "slides on a wall without oil",
    0x34344C: "its drops of oil go against the edge's way", 0x3421C0: "lets go of oil that isn't overhead", 0x34075C: "meets other outlines than those it is on", 0x3407FC: "meets what it is on and something else",
    0x3408A4: "meets another outline of the same collider", 0x3381D8: "far from its edge", 0x3382AC: "far from the edge after",
    0x338678: "on what is no box", 0x3387D8: "the same, past its end", 0x3410E8: "rides along on what turns and isn't round", 0x337E14: "on a block that gives way while it holds on", 0x337FF4: "touches what it can't hold on to",
    0x343060: "would jump off what gives way", 0x341C38: "it ends on ground after a jump off", 0x341C60: "it ends on ground in the air", 0x341C80: "it ends on ground that the round didn't find",
    0x341CC0: "it ends on what gives way", 0x33B7F8: "comes onto oil with dust behind it", 0x33B344: "holds on again before a drop of oil was seen",
}
# The turns, of a few hundred, in which a condition comes up that hardly ever does.
RARE_ON_OIL = 107, 160, 184, 228, 268, 273, 283, 301
RARE_ON_BLOCKS = 133, 170, 172, 235, 274
taken = collections.Counter()


def count_ways():
    for at in WANTED:
        condition = word(at) >> 28

        def reached(_uc, where, _size, holds):
            flags = uc.reg_read(guest.arm.UC_ARM_REG_CPSR) >> 28
            taken[where, bool(holds(flags >> 3 & 1, flags >> 2 & 1, flags >> 1 & 1, flags & 1))] += 1
        uc.hook_add(guest.UC_HOOK_CODE, reached, HOLDS[condition], at, at)


class Ride:
    """One ball among walls. `sense`: to which side of what it stands on the stick is held, or a stick that stays."""
    def __init__(self, walls, place, radius=40, greatest=60, blocks=None):
        self.both, self.now, self.holds = m.Both(a_file(*walls), False), {MOVE: 0, LOOK: 0}, False
        self.both.make(a_file(a_circle(b"Character", radius, 0), a_circle(b"CharacterImpulse", radius, 0)), player=m.BALL, greatest=greatest, follows=1)
        if blocks:
            self.both.do("Q", len(blocks), more=blocks)
        m.start(self.both, None, (*place, 0))
        self.both.do("I", 8 | 32)
        self.both.do("3", 0, more=floats(0, -1, 0, 0, 0))
        self.moving = self.both.original.moving

    def way(self):
        return byte(self.moving + 0x284)

    def up(self):
        return (real(self.moving + 0x390), real(self.moving + 0x394)) if self.way() != WAY_ROLLS and word(self.moving + 0x358) else (0, 1)

    def step(self, sense=0.0, holds=True, jumps=False, stick=None, delta=1 / 30):
        up = self.up()
        said = []
        if holds or self.holds:
            said.append((HOLD, RELEASED if not holds else HELD if self.holds else PRESSED, float(holds)))
        self.holds = holds
        for action, much in zip((MOVE, LOOK), stick or (sense * up[1], -sense * up[0])):
            if much or self.now[action]:
                said.append((action, RELEASED if not much else HELD if self.now[action] else PRESSED, much))
            self.now[action] = much
        if jumps:
            said.append((JUMP, PRESSED, 1))
        if said:
            self.both.do("1", len(said), more=b"".join(struct.pack("<2If", *each) for each in said))
        self.both.step(delta)


def a_rock(rng, x, y, size, corners):
    """Round, clockwise as the others, and not quite even."""
    at = rng.uniform(0, 7)
    far = [size * (rng.uniform(0.75, 1.1) if corners < 10 else 1) for _ in range(corners)]
    return [(x + far[i] * math.cos(at - 2 * math.pi * i / corners), y + far[i] * math.sin(at - 2 * math.pi * i / corners)) for i in range(corners)]


def with_cut_corners(rock, by):
    """A short edge in place of each corner."""
    def toward(one, other):
        far = math.dist(one, other)
        return one[0] + (other[0] - one[0]) * by / far, one[1] + (other[1] - one[1]) * by / far
    return [each for i, corner in enumerate(rock) for each in (toward(corner, rock[i - 1]), toward(corner, rock[(i + 1) % len(rock)]))]


def oil(turns):
    ground = a_box(b"ground", b"GENERIC", 9000, 200, 0, -900)
    for turn in turns:
        rng = random.Random(f"oil {turn}")
        corners = rng.choice((5, 14, 20, 26) if turn % 3 == 1 else (3, 5, 7))
        rock = a_rock(rng, 0, 400, rng.choice((150, 250, 400)), corners) if turn % 3 else [(-200, 300), (-200, 500), (200, 500), (200, 300)]
        if turn % 3 == 2:
            rock = with_cut_corners(rock, rng.choice((3, 6, 12)))
        share = rng.choice((1, 0.7, 0.5))
        oily = [OIL if rng.random() < share else rng.choice((1, 3)) for _ in rock]
        if turn % 6 == 2:
            oily = [1, OIL] * (len(rock) // 2)                    # only what was cut, or only the rest
        elif turn % 6 == 5:
            oily = [OIL, 1] * (len(rock) // 2)
        walls = [a_floor(*rock, name=b"rock", surface=oily), ground]
        x = rng.uniform(-120, 120)
        ride = Ride(walls, (x, 880 if turn % 3 else 541))
        sense = rng.choice((-1, 1))
        for step in range(70):
            if rng.random() < 0.03:
                sense = rng.choice((-1, 1, 0, 0.5))
            if rng.random() < 0.01:
                ride.both.do("L", 0, 0x40)
                ride.both.do("L", 0, 1)
            ride.step(sense, delta=rng.choice((1 / 30, 1 / 30, 1 / 60)))
        m.found["rocks of oil"] += 1


def meets(rng):
    """Where two outlines or walls make a corner: of one collider, of two, and boxes."""
    for turn in range(60):
        kind = turn % 4
        slant = rng.choice((0, 60, -60, 150))
        low = [(-700, 0), (-700, 200), (700, 200), (700, 0)]
        block = [(100, 190), (100 + slant, 500), (400 + slant, 500), (400, 190)]
        other = [(-400, 195), (-400 - slant / 2, 420), (-250, 420), (-250, 195)]
        first = turn // 4 % 4                                     # the same number for an edge of each, now and then
        block, other = block[first:] + block[:first], other[-first:] + other[:-first]
        surface = rng.choice((1, 1, OIL))
        walls = ([a_level(b"walls", low, block, other)], [a_floor(*low, name=b"low", surface=surface), a_floor(*block, name=b"block", surface=surface), a_floor(*other, name=b"other")],
                 [a_level(b"walls", low, other), a_box(b"box", b"GENERIC", 200, 300, 200, 350)], [a_box(b"low", b"GENERIC", 1400, 200, 0, 100), a_box(b"box", b"GENERIC", 200, 300, 200, 350), a_level(b"walls", other)])[kind]
        ride = Ride(walls, (rng.uniform(-180, 40), 241), rng.choice((40, 40, 30)))
        sense = rng.choice((-1, 1))
        for step in range(70):
            if rng.random() < 0.05:
                sense = -sense
            ride.step(sense, delta=rng.choice((1 / 30, 1 / 30, 1 / 60)))
        m.found["corners between walls"] += 1


def of_pieces(rng):
    """A room whose floor and walls are of many pieces, so that it touches several at once."""
    for turn in range(40):
        boxes = turn % 2 == 0
        wide = rng.choice((60, 90, 100))
        at = [(wide * i, 0) for i in range(-5, 6)] + [(wide * i, wide * j) for i in (-5, 5, 2) for j in range(1, 6)]
        rng.shuffle(at)
        h = wide / 2
        piece = lambda i, x, y: a_box(b"piece_%d" % i, b"GENERIC", wide, wide, x, y) if boxes else a_floor((x - h, y - h), (x - h, y + h), (x + h, y + h), (x + h, y - h), name=b"piece_%d" % i)  # noqa: E731
        ride = Ride([piece(i, *each) for i, each in enumerate(at)], (rng.uniform(-2 * wide, 0), h + 41))
        sense = rng.choice((-1, 1))
        for step in range(70):
            if rng.random() < 0.04:
                sense = -sense
            ride.step(sense, delta=rng.choice((1 / 30, 1 / 30, 1 / 60, 1 / 20)))
        m.found["rooms of pieces"] += 1


def gives_way(turns, blocks):
    """Ground and walls with blocks in them that give way: it comes to them as it holds on, falls along a wall toward them, and rests on a corner of one while time is slow."""
    at_left = a_box(b"left", b"GENERIC", 500, 200, -250, 100)
    for turn in turns:
        rng = random.Random(f"gives way {turn}")
        kind = ("held", "falls", "slow", "slope", "slope", "slope", "roof", "slow")[turn % 8]
        cells = [((100.0 * i, 100.0), b"weight") for i in range(rng.choice((1, 2, 4)) if kind in ("held", "falls") else 4)]
        file = blocks.written([(len(cells), 1, [(kind_, [((*at, 0.0), 0, 0.0, b"", b"")]) for at, kind_ in cells])], [(b"bg_all", [0])])
        tilt = rng.choice((0.4, 0.7, 1))
        if kind == "falls":                                       # along a steep wall
            walls, place = [a_floor((-500, 0), (-500, 900), (-70, 900), (rng.choice((-20, 0, -45)), 0), name=b"steep")], (rng.uniform(-10, 60), rng.choice((400, 330, 270)))
        elif kind == "slope":                                     # off a ceiling or not, down a slope whose foot is beside the blocks
            walls = [a_floor((-700, 0), (-700, 200 + 700 * tilt), (0, 200), (0, 0), name=b"slope"), a_floor((-130, 470), (-130, 600), (1500, 600), (1500, 470), name=b"roof")]
            place = rng.uniform(-10, 16), rng.choice((429, 429, 429, 360))
        elif kind == "roof":                                      # along a ceiling that comes down to them
            walls, place = [at_left, a_floor((-500, 325), (-500, 500), (600, 500), (600, rng.choice((200, 240, 260))), name=b"roof")], (-60, 255)
        else:
            walls, place = [at_left], (rng.uniform(-150, -45), 241)
        ride = Ride([*walls, a_box(b"ground", b"GENERIC", 9000, 200, 0, -900)], place, blocks=file)
        slow = kind == "slow" or kind == "held" and rng.random() < 0.4
        ride.both.do("X", more=floats(0.1 if slow else 1))
        if kind in ("roof", "slope"):
            ride.both.do("v", more=floats(0, 900, 0))
        sense = -1 if kind in ("falls", "roof") else rng.choice((0, 0, 0.5, 1)) if kind == "slope" else 1
        again_held = rng.choice((6, 12, 99))
        again, lets_go, holds_at_all = rng.randrange(8, 45), rng.random() < 0.7, kind != "falls" or rng.random() < 0.5
        for step in range(50):
            if slow and step == again:
                ride.both.do("X", more=floats(1))
            holds = holds_at_all and not (lets_go and slow and step >= again) and not (kind == "slope" and 4 < step < again_held)
            ride.step(sense, holds=holds, jumps=slow and step == again or rng.random() < 0.03, delta=rng.choice((1 / 30, 1 / 30, 1 / 60)))
        ride.both.do("X", more=floats(1))
        m.found["runs over blocks that give way"] += 1


def leans(rng):
    """Thrown off what it holds on to, on what is a smart object's, turns or is no box, and with its place taken out of the level for a moment."""
    for turn in range(60):
        kind = 1 + turn % 5
        pill = rng.random() < 0.5
        walls = {1: [a_floor(*a_rock(rng, 0, 200, 250, 5), name=b"rock")], 2: [a_box(b"smart", b"GENERIC", 300, 300, 250, 250), a_box(b"ground", b"GENERIC", 9000, 200)],
                 3: [m.a_capsule(b"pill", 60, 300, 200, b"GENERIC") if pill else a_box(b"box", b"GENERIC", 300, 200, 0, 200)], 4: [a_box(b"ground", b"GENERIC", 9000, 200)], 5: [a_box(b"turns", b"GENERIC|ROTATING", 400, 400) if pill else m.a_wheel(b"turns", 200, 0, 0, b"GENERIC|ROTATING")]}[kind]
        ride = Ride([*walls, a_box(b"under", b"GENERIC", 9000, 200, 0, -900)], (rng.uniform(-60, 60) + 250 * (kind == 2 and turn % 8 > 3), {1: 520, 2: 480 if turn % 8 > 3 else 141, 3: 420, 4: 141, 5: 241}[kind]))
        if kind == 2:
            ride.both.do("L", 0, 0x40)
        sense = rng.choice((-1, 1))
        for step in range(50):
            if kind == 1 and step % 8 == 7 and ride.way() != WAY_ROLLS:
                up, by = ride.up(), rng.choice((700, 2500, 4000))
                ride.both.do("v", more=floats(up[0] * by, up[1] * by, 0))
                m.found["times it is thrown off its surface"] += 1
            jumps = False
            if kind == 4 and step % 7 == 6:
                ride.both.do("o", 0)
                ride.both.do("o", 1)
                jumps = True
            if kind == 5:
                c, s = math.cos(step * 0.02), math.sin(step * 0.02)
                ride.both.do("%", 0, more=floats(c, -s, 0, 0, s, c, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1))
            ride.step(1 if kind == 2 else sense, holds=kind != 4, jumps=jumps)
        m.found["other runs"] += 1


def runs(rng):
    m.samus_wanted()
    m.answers_nothing(*m.BALLS_LOOK)
    guest.CALLED.pop(0x1ED054)
    uc.hook_del(guest.HOOKS.pop(0x1ED054))
    guest.CALLED[0x1EB828], guest.CALLED[0x1EE840] = m.is_of_class, m.takes_sound
    blocks = m.with_blocks()
    count_ways()
    oil((*range(90), *RARE_ON_OIL))
    gives_way((*range(100), *RARE_ON_BLOCKS), blocks)
    for its in (meets, of_pieces, leans):
        its(random.Random(rng.random()))
    rare = [f"{at:#x} {CONDITIONS[word(at) >> 28]}, {what}: held {taken[at, True]} times, not {taken[at, False]} times" for at, what in WANTED.items() if min(taken[at, True], taken[at, False]) < 2]
    if rare:
        raise SystemExit("hardly any case of:\n  " + "\n  ".join(rare) + f"\n{m.summary()}")
    return m.summary()


if __name__ == "__main__":
    m.ours = subprocess.Popen([os.environ["MSR_PROGRAM"]], stdin=subprocess.PIPE, stdout=subprocess.PIPE)
    print(runs(random.Random("spider_corners")))
