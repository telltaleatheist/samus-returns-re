#!/usr/bin/env python3
"""The shots of the beams, ours (src/game/combat/shots.h) against the original's: a place among the fifty (0x273E44), how one begins (0x5485B8), how it leaves the
gun (0x594C6C, 0x5CC070), and the step of all (0x273E94, 0x548944, 0x548150) with what is in the way (0x547980, 0x54800C, 0x5482AC, the listener 0x6BA710) and the
screen (0x5DECBC, 0x1D9BD0, 0x1F8584). "hurts": what they do to creatures and things with drawn life parts (0x5471A0, 0x5476D4, 0x547368, 0x548ABC, 0x328900), one behind
the other. After each shot and each step all that is kept of a shot is compared bit by bit.

Stood in for: whose a collider is (0x1EB828), the action's tags (0x1ED38C), the gun's own functions, the pictures of shots and hits, and what a creature does
about a shot: it takes it, and in "hurts" gives a drawn answer, and what it was told is compared. "missiles", "missiles_into_blocks": what flies as an actor of its own (src/game/world/projectile_movement.h) and its way through the same shapes and
blocks: out of the gun (0x2DC0A8; an Alpha's electric mine as well, as it goes off: 0x3E5104, 0x3E5158, 0x3E516C, 0x3E5180; a spit, with where its burst is shown, but for one that her shield keeps off, as nobody has an ability here: 0x271DD4, 0x271F14, 0x271EFC, 0x27241C, 0x271F2C; and so the stronger drivel's bomb of nobody that has its AI: 0x41F6E0, 0x41F874; and a stalactite, that comes out, stops and falls: 0x370850, 0x370788, 0x3708C8, 0x370924, 0x37064C), then its steps with its own collider or without one (0x36B2B0, 0x36BC28, 0x36BA68, 0x36C320, 0x2E3234, 0x2F4738, 0x36C374), on each side; and a wallfire's ball of fire (0x324F04, 0x324C08, 0x324D48, 0x324C40, 0x324D18, 0x324CCC, 0x324D70, 0x324A58), with what scripts hear (0x20F0F0).
"bombs_hurt", "bombs_into_blocks": the blast of the Morph Ball's bomb (src/game/world/bomb_movement.h) as it grows (0x2A4C24, 0x2A5554, 0x6BA36C) into creatures and things
(0x2A58FC, 0x2A5100, 0x2E254C, 0x2E2980) and into blocks (0x2A57C0, 0x5B4364, 0x5A8538), and the power bomb's (0x347718, 0x347AF4, 0x347DA0, 0x33FFEC, 0x5B2858).
"drawn": shots among shapes, and the
cases by themselves; no block is there. "real": the same through the walls of the cartridge's levels. "blocks": into blocks of every kind, with the original's own (0x5B4B04, 0x15D7AC, 0x548410, 0x548528, 0x1BBE5C), under each of the rules that scripts set;
stood in for there is also what blocks.py names, but its pool: the blocks have no models. Run by the test ledger (docs/testing.md), which sets MSR_PROGRAM."""
import collections
import math
import os
from pathlib import Path
import random
import struct
import subprocess
import sys

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "collision"))
import lines  # noqa: E402
import shapes  # noqa: E402
import space  # noqa: E402
from space import bits, byte, guest, uc, word, words  # noqa: E402

STAND_IN, HEARS = guest.RETURN + 0x900, [guest.RETURN + 0x910 + 4 * i for i in range(4)]   # the gun hears of a wall, of one that is hurt, that isn't and that can't be
THE_GAME, SCREEN, NUMBERS = 0x76F314, 0x76F360, 0x78FAC4
CLASSES = (0, 0x790778, 0x79BF74, 0x798340)                     # whose a collider is, as ours numbers them
NOBODYS, ENTITYS, LEVELS, BLOCKS = range(4)
TAGS = (0, 0x749C44, 0x749C3C, 0x749C40)
SHOT, MOST = 0x1BC, 50
THREE, CHARGED, OTHER, B9, BEHIND = 1, 2, 4, 8, 16
THERE, MOVES, PLAYER = 1, 2, 4
CONSOLE = 0x1FF81000                                            # its page that all programs read: the 3D slider is at 0
tag_now = 0
found = collections.Counter()

uc.mem_map(CONSOLE, 0x1000)
for at, its in {STAND_IN: lambda: 0, 0x1EB828: lambda: int(word(guest.arg(0) + 0x80) == guest.arg(1)), 0x1ED38C: lambda: int(guest.arg(1) == TAGS[tag_now]),
                **{each: lambda: 0 for each in (0x5471A0, 0x1E9878, 0x5476D4, 0x548ABC, 0x547920, 0x5B4B04, 0x595DD0, 0x59613C, 0x117F34, 0x11B3CC)}, 0x1147C0: lambda: uc.mem_write(guest.arg(0), bytes(0x2C)) or 0}.items():
    guest.CALLED[at] = its
    guest.HOOKS[at] = uc.hook_add(guest.UC_HOOK_CODE, guest.at_call, begin=at, end=at)


def floats(*values):
    return struct.pack(f"<{len(values)}f", *values)


class Original(shapes.Original):
    def __init__(self, walls, cameras):
        super().__init__(walls, cameras)
        self.game, self.shots, self.gun, self.samus, self.hers, self.screen = (self.room(size) for size in (0x1900, 0x26C44, 0x40, 0x1C8, 0x100, 0x240))
        guest.put(THE_GAME, self.game)
        guest.put(self.game + 0x318, self.at)
        guest.call(0x10F86C, self.shots)
        guest.put(self.gun, table := self.room(0x100))
        guest.put(table, *[STAND_IN] * 0x40)
        guest.put(table + 0x74, *HEARS)
        uc.mem_write(NUMBERS + 0x38, floats(90, 120, 140, 125))
        creature = self.room(0x1C8)
        self.parts = {}
        for whose in (ENTITYS, LEVELS, BLOCKS):
            for only_so_far in (0, 1):
                part, settings = self.room(0x90), self.room(0x50)
                guest.put(part + 8, creature)
                guest.put(part + 0x28, settings)
                guest.put(part + 0x80, CLASSES[whose])
                uc.mem_write(settings + 0x45, bytes([only_so_far]))
                self.parts[whose, only_so_far] = part
        scene, passes, its_pass, self.camera, self.view, self.matrices = (self.room(size) for size in (0x4C, 4, 0x8C, 0xE0, 0x1F0, 0xA8))
        guest.put(SCREEN, self.screen)
        guest.put(self.screen + 0x214, scene)
        guest.put(scene, passes, 1)
        guest.put(passes, its_pass)
        self.its_pass = its_pass
        guest.put(its_pass + 0x34, 0, 0, 400, 240, 0, 0x3F800000)
        guest.put(self.camera + 0xD8, self.view)
        guest.put(self.view + 0x114, self.matrices)
        self.given = self.room(0x40)
        self.creatures = {}
        for at in (0x7CB6AC + 0xC, 0x7A09D4 + 0x48):              # the library's own numbers for the two eyes: any will do while 3D is off
            uc.mem_write(at, floats(1))

    @staticmethod
    def room(size):
        at = guest.allocate(size)
        uc.mem_write(at, bytes(size))
        return at

    def creature(self, i, how, name, open_to, answer):
        """One with a life part of a character or of a thing, or with none."""
        if i not in self.creatures:
            self.creatures[i] = [self.room(size) for size in (0x90, 0x50, 0x1C8, 0x120, 0xD0, 0xB8)]
            part, settings, entity, its_class, life, table = self.creatures[i]
            guest.put(part + 8, entity)
            guest.put(part + 0x28, settings)
            guest.put(part + 0x80, CLASSES[ENTITYS])
            guest.put(entity + 0x5C, its_class)
            guest.put(life, table)
            guest.put(life + 8, entity)
            guest.put(table + 0x8C, HURT)
        part, _, entity, its_class, life, table = self.creatures[i]
        guest.new_name(its_class + 0x38, NAMES[name])
        uc.mem_write(entity + 0x40, bytes([bool(how & GOING)]))
        guest.put(entity + 0x16C, part if how & HAS_AI else 0)        # any will do
        guest.put(entity + 0x12C, life if how & (CHARACTER | THING) else 0)
        uc.mem_write(life + 0x51, bytes([2 if how & DEAD else 1]))
        guest.put(life + 0x80, 0x790ED0 if how & THING else 0)
        guest.put(life + 0xB4, open_to, answer, i)
        guest.put(table + 0x90, UNMET if how & NOT_MET else 0x2C12F4 if how & THING else 0x3B6848)
        return part

    def flying(self):
        return [i for i in range(MOST) if byte(word(self.shots) + SHOT * i + 0xBA)]

    def shot(self, i):
        at = word(self.shots) + SHOT * i
        shooter = word(at + 0x5C)
        return f"shot {i}" + bits(byte(at + 4), byte(at + 5), word(at + 0x1C), *words(at + 0x28, 12), word(at + 0x60), *words(at + 0x64, 15), byte(at + 0xB8), byte(at + 0xB9),
                                  byte(at + 0xBA), *words(at + 0xBC, 2), int(shooter != 0 and word(shooter + 8) != 0))

    def do(self, what, which, a, b, more):
        global tag_now
        if what == "W":
            guest.put(self.colliders[which] + 8, self.parts[a, b] if a else 0)
        elif what == "S":
            if not a & THERE:
                if handle := word(self.samus + 0x124):
                    guest.put(handle + 8, 0)
                    guest.put(self.samus + 0x124, 0)
                self.shooter = 0
                return None
            self.shooter = self.samus
            tag_now = b
            for i in range(3):
                uc.mem_write(self.samus + 0x70 + 0x10 * i, more[4 * i:4 * i + 4])
            uc.mem_write(self.hers + 0x90, more[12:])
            guest.put(self.samus + 0x148, self.hers if a & MOVES else 0, self.hers if a & PLAYER else 0)
            guest.put(self.samus + 0x15C, self.hers)
        elif what == "F":
            guest.call(0x273E44, self.shots, a)
            if not (at := uc.reg_read(guest.R[0])):
                return ["none"]
            uc.mem_write(at + 0x94, more[:12])
            uc.mem_write(at + 0x88, more[12:24])
            uc.mem_write(at + 0x70, more[24:])
            guest.put(at + 0x1C, 0)
            uc.mem_write(self.given, struct.pack("<I2B2x", 2 if b & THREE else 0, bool(b & CHARGED), bool(b & OTHER)) + more[:24])
            guest.put(self.gun + 0xC, getattr(self, "shooter", 0))
            guest.put(guest.STACK_TOP - 64, bool(b & B9))
            guest.call(0x5485B8, at, self.given, self.gun, word(self.gun + 0xC))
            guest.put(guest.STACK_TOP - 64, bool(b & BEHIND))
            guest.call(0x594C6C, self.gun, self.given + 8, self.given + 20, at)
            if uc.reg_read(guest.R[0]):
                uc.mem_write(at + 0xBA, b"\0")
            i = (at - word(self.shots)) // SHOT
            found["begun", "flies" if byte(at + 0xBA) else "ends at once"] += 1
            said = [*told, self.shot(i)]
            told.clear()
            return said
        elif what == "T":
            flew = self.flying()
            uc.reg_write(guest.arm.UC_ARM_REG_S0, struct.unpack("<I", more)[0])
            guest.call(0x273E94, self.shots)
            for i in flew:
                found["step", "flies on" if i in self.flying() else "ends"] += 1
            said = [*told, *(self.shot(i) for i in flew)]
            told.clear()
            if self.creatures:
                said += [f"after {i}" + bits(*words(word(self.shots) + SHOT * i + 0xA4, 1), word(word(self.shots) + SHOT * i + 0x10)) for i in flew]
            return said
        elif what == "L":
            guest.put(self.colliders[which] + 8, self.creature(which, a, b, *struct.unpack("<2I", more)))
        elif what == "Q":
            at = word(self.shots) + SHOT * which
            guest.put(at + 0x1C, word(at + 0x1C) | a)
            uc.mem_write(at + 8, more)
        elif what == "E":
            guest.call(0x1A5664, self.shots)
        elif what == "V":
            guest.put(self.game + 0x318, self.at if a else self.room(0x600))
        elif what == "C":
            uc.mem_write(self.view + 0x50, more[:4])
            uc.mem_write(self.matrices + 0x14, more[4:])
            uc.mem_write(self.screen + 0x23C, bytes([a]))
            guest.put(self.its_pass + 4, self.camera if b else 0)
        elif what == "w":
            uc.mem_write(self.given, more)
            guest.put(self.given + 0x10, 0, 0)
            guest.put(guest.STACK_TOP - 64, 0)
            guest.call(0x1D9BD0, self.screen, self.given, self.given + 0x10, self.given + 0x14)
            return ["seen" + bits(1, *words(self.given + 0x10, 2))]
        else:
            return super().do(what, which, a, b, more)
        return None


NAMES = b"None", b"alpha", b"metroid", b"queen", b"zetaevolved", b"autoad", b"hornoad", b"", b"queendoor", b"alphaevolved", b"alphanewborn", b"gamma", b"gammaevolved", b"zeta", b"omega", b"omegaevolved"
METROIDS = [name for name in NAMES if name.startswith((b"alpha", b"gamma", b"zeta", b"omega")) or name in (b"queen", b"metroid")]      # a beam may do more to these
CHARACTER, THING, DEAD, GOING, NOT_MET, HAS_AI = 1, 2, 4, 8, 16, 32
HURT, UNMET = guest.RETURN + 0x904, guest.RETURN + 0x908
told = []


def hears(what):
    def its():
        told.append(f"gun {what}" + bits(guest.arg(1), *words(guest.arg(2), 3), int(what > 0 and guest.arg(3) != 0)))
        found["the gun hears", ("of a wall", "of a hurt one", "of no harm", "of nothing")[what]] += 1
        return 0
    return its


def as_with_none_met(*_):
    """FIX (A): while no block takes hits, the original goes by whatever its stack holds whether the gun hears of one; ours tells it."""
    if byte(word(THE_GAME) + 0x1594):
        guest.put(uc.reg_read(guest.arm.UC_ARM_REG_SP) + 0x29C, 0)


uc.hook_add(guest.UC_HOOK_CODE, as_with_none_met, begin=0x547F7C, end=0x547F7C)
for i, each in enumerate(HEARS):
    guest.CALLED[each] = hears(i)
    guest.HOOKS[each] = uc.hook_add(guest.UC_HOOK_CODE, guest.at_call, begin=each, end=each)


def hurt():
    """A life part is hit: it says by what, changes where that was, and gives its answer."""
    life, hit = guest.arg(0), guest.arg(1)
    here = space.now
    touched = here.colliders.index(word(hit + 0x20)) if word(hit + 0x20) else 99
    told.append(f"told {word(life + 0xBC)}" + bits(word(hit + 4), int(word(hit + 8) == getattr(here, "shooter", 0)), touched, *words(hit + 0x24, 12), word(hit + 0x64), *words(hit + 0x6C, 2)))
    guest.put(hit + 0x24, 7)
    uc.mem_write(hit + 0x2C, floats(struct.unpack("<f", uc.mem_read(hit + 0x2C, 4))[0] + 1))
    found["hurt", f"answers {word(life + 0xB8)}"] += 1
    found["one is hit", guest.said(word(word(life + 8) + 0x5C) + 0x38).encode()] += 1
    return word(life + 0xB8)


def boost():
    """The tunable numbers: only one of the names has another than 1 here."""
    if guest.text_at(guest.arg(1)) != b"fWeaponBoostDamageMult_autoad":
        return 0
    uc.mem_write(guest.arg(2), floats(1.5))
    return 1


def with_life():
    for at in (0x5471A0, 0x5476D4, 0x548ABC):
        uc.hook_del(guest.HOOKS.pop(at))
    for at, its in {HURT: hurt, UNMET: lambda: 2, 0x5A4CDC: boost, 0x125F30: lambda: 1}.items():
        guest.CALLED[at] = its
        guest.HOOKS[at] = uc.hook_add(guest.UC_HOOK_CODE, guest.at_call, begin=at, end=at)


def hurts(rng):
    with_life()
    for turn in range(60):
        both = walls(rng, *((150 + 120 * i, 0, 40, 200) for i in range(5)))
        space.now = both.original
        for at, text in {0x758358: b"None", 0x707DAC: b"alpha", 0x707DB0: b"alphaevolved", 0x707DB4: b"alphanewborn", 0x7083AC: b"gamma", 0x7083B0: b"gammaevolved", 0x708FC4: b"zeta",
                         0x708FC8: b"zetaevolved", 0x7089BC: b"omega", 0x7089C0: b"omegaevolved", 0x708B40: b"queen", 0x7088BC: b"metroid"}.items():
            guest.new_name(at, text)
        for i in range(4):
            both.do("l", i, 0x81)                                 # what every beam looks for
        shooter(both, (0, 0, 0))
        for _ in range(12):
            for i in range(4):
                how = rng.choice((CHARACTER, CHARACTER, THING, THING, THING, CHARACTER | NOT_MET, 0)) | rng.choice((0, 0, 0, 0, DEAD, GOING))
                answer = rng.choice((1, 1, 2, 7, 8, 9, 12, 12, 0))
                both.do("W", i, ENTITYS)
                name = rng.choice((0, 0, *range(len(NAMES)))) if how & (CHARACTER | THING) else 6   # "None" without a life part, met twice: the original reads through null
                both.do("L", i, how, name, struct.pack("<2I", rng.choice((0xFFFFFFFF, 0xFFFFFFFF, 0x2000, 4)), answer))
            beam = rng.randrange(5)
            for _ in range(2):
                both.do("F", 0, beam, rng.choice((0, THREE, CHARGED)), floats(0, rng.uniform(-90, 90), 0, 1, 0, 0, 0, 0, 0))
                both.do("Q", both.original.flying()[-1], (1, 2, 0x2000, 0x8000, 0x4000)[beam], more=floats(rng.choice((3, 1.7)), rng.choice((1, 2.5)), rng.choice((10, 33.3)), 4, 5))
            for _ in range(30):
                both.do("T", more=floats(1 / 60))
                if not both.original.flying():
                    break
            both.do("E")
    if min(found["hurt", f"answers {each}"] for each in (0, 1, 2, 7, 8, 9, 12)) < 50 or min(found["one is hit", each] for each in METROIDS) < 10:
        raise SystemExit(f"hardly any case of an answer: {found}")


space.Original = Original
STEPS = 1 / 60, 1 / 30, 0.02, 0.002
STRAIGHT = (1, 0, 0), (-1, 0, 0), (0, 1, 0), (0, -1, 0)


def direction(rng):
    if rng.random() < 0.6:
        return rng.choice(STRAIGHT)
    turn = rng.choice((math.pi / 4, 3 * math.pi / 4, -math.pi / 4, rng.uniform(-4, 4)))
    return math.cos(turn), math.sin(turn), 0


def camera(rng, both, x, y):
    turn = rng.choice((0, 0, rng.uniform(-0.3, 0.3)))
    c, s, away = math.cos(turn), math.sin(turn), rng.choice((1500, 2500))
    view = c, 0, s, -c * x, 0, 1, 0, -y, -s, 0, c, s * x - away, 0, 0, 0, 1
    both.do("C", a=1, b=1, more=floats(rng.choice((45, 34.5, 60)), *view))


def shooter(both, at, speed=(0, 0, 0), how=THERE | MOVES | PLAYER, tag=0):
    both.do("S", a=how, b=tag, more=floats(*at, *speed))


def among_shapes(rng):
    for turn in range(10):
        kinds = [shapes.POLYGONS if i % 2 else shapes.PLAIN[i // 2 % 3] for i in range(12)]
        made = [shapes.shape(rng, kind) for kind in kinds]
        layers = [rng.choice((b"GENERIC", b"GENERIC", b"HITTABLE_ENEMY", b"HITTABLE_PROP", b"PLAYER_COLLISIONS")) for _ in kinds]
        file = b"MSCD" + bytes(4) + struct.pack("<I", 1) + b"layer\0" + struct.pack("<I", len(kinds)) + b"".join(
            b"thing_%d\0\0\0" % i + layer + b"\0\1" + kind + b"\0" + data for i, (kind, layer, (data, _)) in enumerate(zip(kinds, layers, made)))
        both = space.Both(file, space.file_of([], []))
        spots = []
        for i, (_, points) in enumerate(made):
            x, y, size = rng.randrange(-400, 400), rng.randrange(-250, 250), rng.choice((1, 4, 16))
            both.do("c", i, more=floats(size))
            both.do("p", i, more=shapes.at_place(x, y, rng.choice((0, 25))))
            both.do("t", i, rng.random() < 0.6)
            both.do("W", i, rng.choice((NOBODYS, ENTITYS, ENTITYS, LEVELS, LEVELS, LEVELS, BLOCKS)), rng.random() < 0.5)
            both.do("a", i, 0)
            spots += [(a * size + x, b * size + y) for a, b in points]
        both.do("s")
        camera(rng, both, 0, 0)
        x, y, speed = 0, 0, (0, 0, 0)
        shooter(both, (x, y, 0))
        for _ in range(150):
            if rng.random() < 0.3:
                x, y = (v + rng.uniform(-60, 60) for v in rng.choice(spots))
                speed = rng.choice(((0, 0, 0), (600, 0, 0), (-600, 0, 0), (0, 500, 0), (300, -900, 40)))
            x, y = x + speed[0] / 60, y + speed[1] / 60
            shooter(both, (x, y, 0), speed, rng.choice((7, 7, 7, 7, 3, 1)), rng.choice((0, 0, 1, 2, 3)))
            if rng.random() < 0.7:
                along = direction(rng)
                added = tuple(v if v * d > 0 else 0 for v, d in zip(speed, along))
                both.do("F", 0, rng.choice((0, 0, 0, 1, 2, 3, 4)), rng.randrange(32), floats(x + rng.uniform(-9, 9), y + rng.uniform(-9, 9), rng.choice((0, 5)), *along, *added))
            both.do("T", more=floats(rng.choice(STEPS)))


def walls(rng, *rectangles):
    """A level of rectangles of rock, and circles (with one number less)."""
    file = b"MSCD" + bytes(4) + struct.pack("<I", 1) + b"layer\0" + struct.pack("<I", len(rectangles)) + b"".join(
        b"wall_%d\0\0\0GENERIC\0\1%s\0" % (i, b"AABOX2D" if len(size) == 2 else b"CIRCLE") + floats(x, y, 0, *size) for i, (x, y, *size) in enumerate(rectangles))
    both = space.Both(file, space.file_of([], []))
    for i in range(len(rectangles)):
        both.do("W", i, LEVELS, 0)
        both.do("a", i, 0)
    both.do("s")
    camera(rng, both, 0, 0)
    return both


def fire(both, at, along, how=BEHIND, added=(0, 0, 0)):
    return both.do("F", 0, 0, how, floats(*at, 0, *along, *added))


def cases(rng):
    # From inside a wall, before it, beyond it and through its corner, in each of her actions.
    both = walls(rng, (300, 0, 200, 400))
    for tag in range(4):
        for x in (60, 150, 199.5, 200, 200.5, 300, 399, 401, 450, 520, 550):
            shooter(both, (x - 60, 0, 0), tag=tag)
            for along in ((1, 0, 0), (-1, 0, 0), (math.sqrt(0.5), math.sqrt(0.5), 0)):
                for how in (0, BEHIND):
                    fire(both, (x, 10), along, how)
            both.do("T", more=floats(1 / 30))
            both.do("E")
    # No place among the fifty, and one again once a shot has ended.
    both = walls(rng, (1000, 0, 200, 400))
    shooter(both, (0, 0, 0))
    for i in range(MOST + 2):
        if (fire(both, (0, 0) if i else (800, 0), (1, 0, 0)) == ["none"]) != (i >= MOST):
            raise SystemExit("the fifty weren't full when they should be")
    both.do("T", more=floats(1 / 30))
    if fire(both, (0, 0), (0, 1, 0)) == ["none"]:
        raise SystemExit("no place came free")
    both.do("E")
    both.do("T", more=floats(1 / 30))
    # She runs with the shot, away from it, slower and faster than before, stops, and jumps beside it.
    for along in (*STRAIGHT, (0.8, 0.6, 0)):
        for vx, vy in ((700, 0), (-700, 0), (0, 700), (0, -700), (500, 500)):
            shooter(both, (0, 0, 0), (vx, vy, 0))
            fire(both, (0, 0), along, added=tuple(v if v * d > 0 else 0 for v, d in zip((vx, vy, 0), along)))
            x = y = 0
            for part in (1, 1, 1.5, 0.5, 0, -1):
                x, y = x + vx * part / 60, y + vy * part / 60
                shooter(both, (x, y, 0), (vx * part, vy * part, 0), rng.choice((7, 7, 7, 3)))
                both.do("T", more=floats(rng.choice((1 / 60, 1 / 60, 0))))
            both.do("E")
    # The distance's border, with the shot on the screen, off it, and without a screen: 1400 from her, a step of the numbers more and less.
    both = walls(rng, (9000, 0, 1, 1))
    up = lambda v, by: struct.unpack("<f", struct.pack("<i", struct.unpack("<i", struct.pack("<f", v))[0] + by))[0]   # noqa: E731
    for dx, dy in ((1400, 0), (-1400, 0), (0, 1400), (840, 1120)):
        for by in (-2, -1, 0, 1, 2, 5000):
            for eye in ((0, 0), (5000, 0)):
                camera(rng, both, *eye)
                shooter(both, (0, 0, 0))
                fire(both, (0, 0), (1, 0, 0))
                shooter(both, (up(dx, by) if dx else 0, up(dy, by) if dy else 0, 0))
                both.do("T", more=floats(1 / 60))
                both.do("E")
    # Its tail at the screen's edges.
    for x in range(-900, 900, 41):
        for along in STRAIGHT:
            camera(rng, both, 0, 0)
            shooter(both, (9e4, 0, 0))
            fire(both, (x, x * 0.6), along)
            both.do("w", more=floats(x, x * 0.6, 0))
            both.do("T", more=floats(1 / 60))
            both.do("E")
    # The level ends while shots fly: no walls, then nobody who shot.
    both = walls(rng, (500, 0, 200, 400))
    shooter(both, (0, 0, 0))
    for along in STRAIGHT:
        fire(both, (0, 0), along)
    both.do("V", a=0)
    both.do("T", more=floats(1 / 60))
    both.do("S", more=bytes(24))
    for _ in range(40):
        both.do("T", more=floats(1 / 20))
        if not both.original.flying():
            break
    else:
        raise SystemExit("a shot of a level that ended never ends")


def drawn(rng):
    among_shapes(rng)
    cases(rng)


def real(rng):
    import colliders
    files = sorted(colliders.of_the_dump(), key=lambda data: (len(data), data))
    for data in [data for data in files if b"collision\0" in data and shapes.POLYGONS in data][-5:]:
        both = space.Both(data, space.file_of([], []))
        level = next(i for i, each in enumerate(both.original.colliders) if space.said(each + 0x28) == "collision")
        both.do("W", level, LEVELS, 0)
        both.do("s")
        at = both.original.colliders[level]
        points = [struct.unpack("<2f", uc.mem_read(corner, 8)) for polygon in space.rows(word(at + 0x74) + 0x44, 0x30) for corner in space.rows(polygon, 0xC)]
        dx, dy = (struct.unpack("<f", uc.mem_read(at + 0x40 + each, 4))[0] for each in (0, 0x10))
        for _ in range(40):
            x, y = (v + d + rng.uniform(-300, 300) for v, d in zip(rng.choice(points), (dx, dy)))
            camera(rng, both, x, y)
            shooter(both, (x, y, 0), (rng.choice((0, 500, -500)), 0, 0), tag=rng.choice((0, 2)))
            for _ in range(3):
                fire(both, (x, y + 90), direction(rng))
            for _ in range(20):
                if not both.original.flying():
                    break
                both.do("T", more=floats(1 / 30))
            both.do("E")


def into_blocks(rng, missiles=False, bombs=False):
    import blocks
    tags = lambda: int(guest.arg(1) == TAGS[tag_now])  # noqa: E731
    whose = lambda: CLASSES[BLOCKS] if guest.arg(0) in blocks.groups() else word(guest.arg(0) + 0x80)  # noqa: E731
    guest.CALLED.update({0x1ED38C: tags, 0x1EB828: lambda: int(whose() == guest.arg(1))})
    for at in (0x5B4B04, 0x1ED38C, 0x1EB828):   # the original's own; and those that blocks.py hooks too
        uc.hook_del(guest.HOOKS.pop(at))

    class WithBlocks(Original):
        def do(self, what, which, a, b, more):
            manager = blocks.BLOCKS = self.game + 0x13D0
            if what == "B":
                blocks.names()
                guest.call(0x12195C, manager)
                guest.put(self.game + 0x145C, self.room(0x24))
                guest.load(more)
                guest.call(0x14B6DC, self.at, guest.new_name(guest.ARGUMENTS, b"level"), manager)
                for _ in range(2):   # the second turns what the first found
                    guest.call(0x188D74, manager, guest.new_name(guest.ARGUMENTS, b"bg_all"), 1)
            elif what == "H":   # every second is hidden behind something
                for group in blocks.groups():
                    for i in range(0, word(group + 0x38), 2):
                        uc.mem_write(word(group + 0x3C) + 0x50 * i + 0x38, b"\0")
            elif what == "R":
                guest.put(self.game + 0x1468, a)
                uc.mem_write(self.game + 0x1594, bytes([b]))
            elif what == "D":
                at = word(self.shots) + SHOT * which
                uc.mem_write(at + 0xB8, bytes([a]))
                guest.put(at + 0x1C, b)
            elif what == "b":
                found_now = []
                for group in blocks.groups():
                    every = [words(word(group + 0x3C) + 0x50 * i, 20) for i in range(word(group + 0x38))]
                    found_now += [f"group {word(group + 8)}" + bits(*(each for one in every for each in ((one[1] & 0x3FF) >> 5, one[14] & 0xFF, *one[4:9])))]
                    found_now += ["wall" + bits(*(each for corner in space.rows(at, 0xC) for each in words(corner, 3))) for at in space.rows(word(group + 0xA4) + 0x44, 0x30)]
                for i in self.flying():
                    found_now.append(f"hit by {i}" + bits(*(each for one in space.rows(word(self.shots) + SHOT * i + 0xA0, 0x10) for each in words(one + 4, 2))))
                return found_now
            else:
                return super().do(what, which, a, b, more)
            return None

    space.Original = WithBlocks
    if missiles:
        with_missiles()
    if bombs:
        with_bombs()
    states = collections.Counter()
    for turn in range(36 if bombs else 24):
        power = turn >= 24
        both = walls(rng, (9000, 0, 10, 10))
        some, cells = [], []
        for left in (-1000, 0, 1000):
            here = [(left + 100.0 * x, 100.0 * y, 0.0) for x in range(rng.randrange(1, 7)) for y in range(rng.randrange(1, 5)) if rng.random() < 0.8] or [(left, 0.0, 0.0)]
            cells += here
            kinds = rng.sample(blocks.KINDS, 3)
            some.append((len(here), 1, [(kind, [(at, 0, rng.choice((0.0, 5.0)), b"", b"") for at in here[i::3]]) for i, kind in enumerate(kinds)]))
        file = blocks.written(some, [(b"bg_all", [0, 1, 2])])
        both.do("B", a=len(file), more=file)
        both.do("H")
        both.do("s")
        rule, locked = turn % 3, rng.random() < 0.15
        both.do("R", a=rule, b=locked)
        for _ in range(30):
            x, y, _ = rng.choice(cells)
            x, y = x + rng.choice((50, 0, 100, rng.uniform(0, 100))), y + rng.choice((50, 0, 100, rng.uniform(0, 100)))
            along, away = direction(rng), rng.uniform(60, 400)
            x, y = x - along[0] * away, y - along[1] * away
            camera(rng, both, x, y)
            shooter(both, (x, y, 0))
            if bombs:
                width, (left, low, _) = rng.choice(WIDTHS), rng.choice(cells)
                beside = rng.choice(((left + 100 + width, low + rng.uniform(0, 100)), (left - width, low + rng.uniform(0, 100)), (left + rng.uniform(0, 100), low + 100 + width), (left + 50, low - width)))
                at = rng.choice(((x, y), (x, y), (left, low), beside))   # on a corner now and then, or just as far off as it reaches
                bomb(both, (*at, 0), width=width, steps=rng.choice((3, 14)), after=lambda: both.do("b"), how=POWER if power else 0)
                both.do("T", more=floats(1 / 30))
                continue
            if missiles:                                     # by a line, as here it has no collider
                breaks = rng.choice((1 << blocks.KINDS.index(b"missile"), 0, rng.getrandbits(9)))
                missile(both, NO_COLLIDER, (x, y, 0), along, weapon=rng.choice((8, 8, 1, 2, 0x4000, 0x400000)), breaks=breaks)
                for _ in range(20):
                    gone = both.do("M", more=floats(1 / 30))[0].split()[1] == "1"
                    both.do("b")
                    both.do("T", more=floats(rng.choice(STEPS)))
                    if gone:
                        break
                continue
            both.do("F", 0, rng.randrange(5), rng.choice((0, 0, CHARGED, BEHIND)), floats(x, y, 0, *along, 0, 0, 0))
            for each in both.original.flying():
                if rng.random() < 0.7:
                    both.do("D", each, rng.random() < 0.4, rng.choice((1, 2, 0x4000, 0x400000, 4, 8, 0x100)))
            for _ in range(rng.randrange(2, 9)):
                both.do("T", more=floats(rng.choice(STEPS)))
                for line in both.do("b"):
                    if line.startswith("hit by") and " " in line[7:]:
                        found["held by", "blocks"] += 1
        for group in blocks.groups():
            for i in range(word(group + 0x38)):
                _, kind, *_ = one = words(word(group + 0x3C) + 0x50 * i, 20)
                states[(b"for a power bomb " if power else b"") + blocks.KINDS[(kind & 0x3FF) >> 5], one[14] & 0xFF] += 1
        both.do("E")
        both.do("b")
    if bombs:                                                # with the first two, those of whatever breaks them; the others are uncovered
        for name, breaks in ((b"", blocks.KINDS[:3]), (b"for a power bomb ", (*blocks.KINDS[:3], b"power_bomb"))):
            if min(states[name + kind, 2] for kind in breaks) == 0 or any(states[name + kind, 2] for kind in blocks.KINDS[:9] if kind not in breaks) or not states[name + b"baby", 0]:
                raise SystemExit(f"others broke, or too few: {states}")
        return
    if missiles:
        if min(states[kind, 2] for kind in blocks.KINDS[:9]) == 0:
            raise SystemExit(f"a kind never broke: {states}")
        return
    if any(states[kind, 2] for kind in blocks.KINDS[2:9]):
        raise SystemExit(f"a block of another kind broke: {states}")
    if min(states[kind, 2] for kind in blocks.KINDS[:2]) == 0 or not found["held by", "blocks"]:
        raise SystemExit(f"too little happened: {states}")


MISSILE, FLIES_PLAIN, MINE_MADE, SPIT_MADE, LOSES = 0x2F405C, 0x36A780, 0x3E4F78, 0x271C94, guest.RETURN + 0x90C
FIRE_BALL_MADE, DRIVELS_BOMB_MADE, STALACTITE_MADE = 0x3249AC, 0x41F66C, 0x3705F8
MISSILES, SIDES, NO_COLLIDER, BOUNCES, TO_THE_LEFT, MINE, SPIT, FIRE_BALL, DRIVELS_BOMB, STALACTITE = 1, (0, 1, 2, 4), 9999, 32, 64, 128, 256, 512, 1024, 2048
started = [False, False]                                         # whether its action starts, and whether it did


def with_missiles():
    """The original's missile, in place of what its actor file gives it. Its collider is one of the walls' file that is in no space."""
    def deleted():
        uc.mem_write(guest.arg(0) + 0x40, b"\1")
        return 0

    def start():
        if guest.arg(1) != 0x707F3C:                             # "bounce", as 0x00607BC8 makes it
            raise SystemExit("the missile starts another action")
        started[1] = started[0]
        return int(started[0])

    def collider():
        """Found by its name, it is put where the missile is. With her blow's name it is that one's shape."""
        if guest.arg(1) == 0x708894:
            return space.now.colliders[space.now.blow]
        if at := space.now.its_collider:
            for i in range(3):
                guest.put(at + 0x40 + 0x10 * i, word(space.now.missile + 0x70 + 0x10 * i))
            uc.mem_write(at + 0x8E, b"\1")
        return at

    def shows():
        """The effect of a hit, which has none here; of a spit it is said where."""
        if space.now.is_spit or space.now.is_fire_ball or space.now.is_drivels_bomb or space.now.is_stalactite:
            told.append("shows" + "".join(bits(*words(guest.arg(i), 3)) for i in (1, 2, 3)).replace("  ", " "))
        return 0

    def script():
        """What a script is told: its own, or that of who shot it, which hears where. That it hit anything at all ("OnCollision") ours leaves out."""
        name = guest.text_at(guest.arg(1)).decode()
        if name != "OnCollision":
            told.append(("its own " if guest.arg(0) == space.now.missile + 0x140 else "the shooter's ") + name)
            if guest.arg(0) != space.now.missile + 0x140:
                told[-1] += bits(*struct.unpack("<3I", floats(*struct.unpack("<3d", uc.mem_read(uc.reg_read(guest.arm.UC_ARM_REG_SP), 24)))))
            found["a script hears", name] += 1
        return 1

    def sound():
        """Only a ball of fire's."""
        if not space.now.is_fire_ball:
            return guest.arg(0)
        stack = words(uc.reg_read(guest.arm.UC_ARM_REG_SP), 3)
        told.append(f"sound {guest.said(guest.arg(3))}" + bits(*(uc.reg_read(guest.arm.UC_ARM_REG_S0 + i) for i in range(6)), stack[2] & 0xFF))
        return guest.arg(0)

    def loses():
        left = uc.reg_read(guest.arm.UC_ARM_REG_S0)
        guest.put(guest.arg(0) + 0x38, 0 if left >> 31 else left)   # never below 0, as what sets it has it
        return 0
    for at, its in {0x36AD98: shows, 0x20F0F0: script, 0x2D12FC: sound, LOSES: loses, 0x302924: lambda: 0, 0x19DEA4: collider, 0x26A488: lambda: 0, 0x1C5C40: lambda: 0, 0x19E888: lambda: int(started[1]), 0x1E1FF8: start, 0x1D71EC: deleted,
                    0x1733B0: lambda: 0, 0x173384: lambda: 0, 0x163DE0: lambda: 0, 0x3F2DA4: lambda: 0}.items():   # the last: who shot it has no drivel's AI to count its bombs
        guest.CALLED[at] = its
        if at not in guest.HOOKS:
            guest.HOOKS[at] = uc.hook_add(guest.UC_HOOK_CODE, guest.at_call, begin=at, end=at)

    def met_without_life(*_):
        """FIX (A): of one without a life part, met before, the original reads its answer through null; ours takes it as met."""
        if not uc.reg_read(guest.R[0]):
            uc.reg_write(guest.arm.UC_ARM_REG_R7, 2)
            uc.reg_write(guest.arm.UC_ARM_REG_PC, 0x2E321C)
    uc.hook_add(guest.UC_HOOK_CODE, met_without_life, begin=0x2E308C, end=0x2E308C)

    class WithMissiles(space.Original):
        its_collider, is_spit, is_fire_ball, is_drivels_bomb, is_stalactite, blow = 0, False, False, False, False, 0

        def line(self):
            at, entity, hit = self.flies, self.missile, self.flies + 0x204
            return "missile" + bits(byte(entity + 0x40), *(word(entity + 0x70 + 0x10 * i) for i in range(3)), *words(at + 0x2D4, 3), *words(at + 0x17C, 3), word(hit + 0x24), *words(hit + 0x28, 11), *((byte(at + 0x35C), *words(entity + 0xA4, 3)) if self.is_missile else (word(at + 0x34C),) if self.is_fire_ball else (byte(at + 0x348), word(at + 0x2C8)) if self.is_stalactite else ()))

        def do(self, what, which, a, b, more):
            if what == "j":
                self.blow = which
                return None
            if what == "J":
                life, hit = self.room(0xD0), self.room(0x80)
                uc.mem_write(self.missile + 0x40, bytes([a & 1]))
                guest.put(self.missile + 0x12C, life if b else 0)
                guest.put(life, table := self.room(0x100))
                guest.put(table + 0x80, LOSES)
                uc.mem_write(life + 0x38, more[:4])
                uc.mem_write(hit + 4, more[4:8])
                guest.put(hit + 8, getattr(self, "shooter", 0))
                guest.put(hit + 0x20, self.colliders[which])
                guest.put(hit + 0x64, 0x40 if a & 2 else 0)
                uc.mem_write(hit + 0x28, more[8:20])
                uc.mem_write(hit + 0x40, more[20:32])
                uc.mem_write(hit + 0x50, more[32:])
                guest.call(0x324A58 if self.is_fire_ball else 0x37064C if self.is_stalactite else 0x271D5C, self.flies, hit)
                breaks = uc.reg_read(guest.R[0])
                found["spit", "breaks" if breaks == 1 else "stays"] += 1
                said = [*told, "breaks" + bits(int(breaks == 1), word(life + 0x38)), self.line()]
                told.clear()
                uc.mem_write(self.missile + 0x40, b"\0")
                guest.put(self.missile + 0x12C, 0)
                return said[:-1]
            if what not in "mM":
                return super().do(what, which, a, b, more)
            if what == "M":
                uc.reg_write(guest.arm.UC_ARM_REG_S0, struct.unpack("<I", more)[0])
                guest.call(word(word(self.flies) + 0x54), self.flies)
                now = self.line()
                found["missile", "flies on" if now.split()[1] == "0" else "ends"] += 1
                said = [*told, now]
                told.clear()
                return said
            space.now = self
            for its in (0x7937F0, 0x793CC4, 0x79447C, 0x793540, 0x794258):
                guest.put(its, *[0x3F800000] * 3)             # how large the burst is seen, which is made as the game starts
            self.its_collider = self.colliders[which] if which < len(self.colliders) else 0
            entity, settings, faction = self.room(0x1C8), self.room(0x78), self.room(0x48)
            started[:] = [bool(b & BOUNCES), False]
            self.is_missile, self.is_spit, self.is_fire_ball, self.is_drivels_bomb, self.is_stalactite = bool(b & 1), bool(b & SPIT), bool(b & FIRE_BALL), bool(b & DRIVELS_BOMB), bool(b & STALACTITE)
            guest.put(entity + 0xBC, 7)
            uc.mem_write(entity + 0xA8, floats(-math.pi / 2 if b & TO_THE_LEFT else 0))
            for i in range(3):
                guest.put(entity + 0x64 + 0x14 * i, 0x3F800000)
                guest.put(entity + 0xB0 + 4 * i, 0x3F800000)
            guest.call(MISSILE if b & 1 else MINE_MADE if b & MINE else SPIT_MADE if b & SPIT else FIRE_BALL_MADE if b & FIRE_BALL else DRIVELS_BOMB_MADE if b & DRIVELS_BOMB else STALACTITE_MADE if b & STALACTITE else FLIES_PLAIN, 0)
            at = uc.reg_read(guest.R[0])
            self.missile, self.flies = entity, at
            guest.call(0x2E3454, at, settings, 0)
            if b & MINE:
                guest.put(at + 0x348, settings)
                uc.mem_write(settings + 0x74, floats(100))
            guest.put(at + 8, entity)
            guest.put(at + 0x344, settings)
            guest.put(entity + 0x160, updater := self.room(0x100))
            guest.put(updater + 0x30, self.room(0x100))
            uc.mem_write(settings + 0x70, bytes([bool(b & 2)]))
            uc.mem_write(faction + 0x44, bytes([b >> 2 & 7]))
            guest.put(entity + 0x140, entity + 0x140)            # any will do; and so for who shot it
            guest.put(self.samus + 0x140, self.samus)
            guest.put(entity + 0x148, at)
            guest.put(entity + 0x188, faction)
            guest.put(entity + 0x15C, plays := self.room(0x140))
            guest.put(plays + 0x30, self.room(0x100))            # a tree: what it plays is said above
            guest.put(entity + 0x1A0, self.room(0x94))
            if self.its_collider:
                guest.new_name(at + 0x2CC, b"missile")
            guest.put(at + 0x60, *struct.unpack("<I", floats(300 if b & STALACTITE else 2750)))
            uc.mem_write(at + 0x2AC, floats(1400))
            if b & 1:
                uc.mem_write(at + 0x360, floats(1000))
            guest.put(at + 0x280, a)
            guest.put(at + 0x1EC, struct.unpack("<I", more[36:40])[0])
            guest.put(at + 0x284, struct.unpack("<I", more[40:])[0])
            uc.mem_write(self.given, more[:24])
            for i in range(3):
                uc.mem_write(entity + 0x70 + 0x10 * i, more[4 * i:4 * i + 4])
            guest.call(word(word(at) + 0x34), at)                 # renewed
            uc.mem_write(at + 0x30, more[12:24])
            uc.mem_write(at + 0x17C, more[24:36])
            guest.call(word(word(at) + 0xF0), at, getattr(self, "shooter", 0), 0)
            guest.put(at + 0x2EC, handle := self.room(0xC))
            guest.put(handle, 0, 1, self.gun)
            guest.put(0x76F300, self.room(0x20))                 # nothing rumbles
            guest.put(word(0x5A99A0), self.room(0xD00))          # nor does anything keep all from being hurt
            guest.new_name(0x754FD8, b"queendoor")
            guest.put(0x754DF8, 1)                               # and the name of the ball's sound is made
            guest.new_name(0x754DFC, b"generic/missile_fireloop.wav")
            guest.put(self.gun + 0xC, getattr(self, "shooter", 0))
            guest.put(guest.STACK_TOP - 64, at)
            guest.call(0x2DC0A8, self.gun, self.given, self.given + 12, entity)
            ends = uc.reg_read(guest.R[0])
            found["missile", "ends in the gun" if ends else "leaves the gun"] += 1
            guest.call(word(word(at) + 0x30), at)
            said = [*told, "ends" + bits(ends), self.line()]
            told.clear()
            return said

    space.Original = WithMissiles


def with_bombs():
    """The original's bomb with a fuse that is nearly burnt. Whether it is seen, its effects and what scripts hear are stood in for; what deletes it only says so."""
    def deleted():
        uc.mem_write(guest.arg(0) + 0x40, b"\1")
        return 0

    def shoots_off():
        space.now.boosts = 1
        return 0
    for at, its in {0x1C5C40: lambda: 0, 0x1A058C: lambda: 0, 0x1A3BEC: lambda: 0, 0x20F0F0: lambda: 0, 0x163ACC: lambda: guest.arg(0), 0x1D71EC: deleted,
                    0x14369C: lambda: 0, 0x15C8F8: lambda: 0, 0x26EFC0: lambda: 0, 0x33FFEC: shoots_off}.items():
        guest.CALLED[at] = its
        if at not in guest.HOOKS:
            guest.HOOKS[at] = uc.hook_add(guest.UC_HOOK_CODE, guest.at_call, begin=at, end=at)

    class WithBombs(space.Original):
        def line(self):
            at = self.bomb
            found["power bomb", "shoots the ball off"] += self.boosts and not self.boosted
            self.boosted = self.boosts
            return "bomb" + bits(byte(word(at + 8) + 0x40), byte(at + 0x2C4), word(at + 0x2C8), word(at + 0x28C), word(at + 0x2E4) if self.power else 0, self.boosts)

        def do(self, what, which, a, b, more):
            if what == "N":
                uc.reg_write(guest.arm.UC_ARM_REG_S0, struct.unpack("<I", more)[0])
                guest.call(word(word(self.bomb) + 0x54), self.bomb)
                said = [*told, self.line()]
                told.clear()
                return said
            if what != "n":
                return super().do(what, which, a, b, more)
            space.now = self
            entity, settings = self.room(0x1C8), self.room(0x74)
            for i in range(3):
                guest.put(entity + 0x64 + 0x14 * i, 0x3F800000)
                guest.put(entity + 0xB0 + 4 * i, 0x3F800000)
                uc.mem_write(entity + 0x70 + 0x10 * i, more[4 * i:4 * i + 4])
            guest.put(entity + 0xBC, 7)
            guest.put(entity + 0x160, updater := self.room(0x100))
            guest.put(updater, table := self.room(0x100))
            guest.put(table, *[STAND_IN] * 0x40)
            self.power, self.boosts, self.boosted = b & POWER, 0, 0
            guest.put(0x76F228, self.room(0x98))             # no boss
            guest.call(0x347A84 if self.power else 0x2A4A44, 0)
            at = self.bomb = uc.reg_read(guest.R[0])
            guest.call(0x2E3454, at, settings, 0)
            guest.put(at + 8, entity)
            guest.put(entity + 0x148, at)
            guest.call(word(word(at) + 0x34), at)
            guest.put(at + 0x268, a)
            guest.put(at + 0x20C, getattr(self, "shooter", 0))
            if self.power:
                uc.mem_write(at + 0x2EC, more[12:16] + floats(1500))
            else:
                uc.mem_write(at + 0x2B4, more[12:16])
            uc.mem_write(at + 0x2CC, floats(0.8))
            player = self.colliders[which] if which < len(self.colliders) else 0
            guest.put(self.game + 0xFC, handle := self.room(0xC))
            guest.put(handle, 0, 1, its := word(word(player + 8) + 8) if player else 0)
            if its:
                guest.put(its + 0x148, ball := self.room(0x4EC) if b & BALL else 0)
                if ball:
                    guest.put(ball + 0x80, 0x791458)
            return [self.line()]

    space.Original = WithBombs


NOBODY, WIDTHS = 9999, (100, 100, 60, 250, 0)
POWER, BALL = 1, 2                                               # a power bomb; the one who plays is the ball


def bomb(both, at, player=NOBODY, kinds=0x10, width=100, steps=14, after=lambda: None, how=0):
    both.do("n", player, kinds, how, more=floats(*at, width))
    for i in range(steps):
        said = both.do("N", more=floats(1 / 30))
        after()
        met = int(said[-1].split()[-3], 16)
    found["power bomb" if how & POWER else "bomb", "goes off"] += 1
    return met


def bombs_hurt(rng):
    """Into some that lie about the place where it goes off, with a life part of a character or a thing, or without one; now and then one of them plays."""
    with_life()
    with_bombs()
    met = collections.Counter()
    for turn in range(45):
        power = turn >= 30
        lie = [(rng.uniform(-260, 260), rng.uniform(-260, 260), rng.choice((20, 80, 300)), rng.choice((20, 80))) for _ in range(15 if turn % 5 == 0 else 5)]   # 15: more than it keeps
        if power:                                                 # as a ball is
            lie[:3] = [(x, y, 40) for x, y, *_ in lie[:3]]
        both = walls(rng, *lie)
        space.now = both.original
        for i in range(len(lie)):
            both.do("l", i, rng.choice((0x80, 0x80, 0x400, 0x1000, 0x20, 0x81, 1)))
        for _ in range(12):
            for i in range(len(lie)):
                how = rng.choice((CHARACTER, CHARACTER, THING, THING, CHARACTER | NOT_MET, 0)) | rng.choice((0, 0, 0, 0, DEAD, GOING))
                both.do("W", i, ENTITYS)
                both.do("L", i, how, 1, struct.pack("<2I", rng.choice((0xFFFFFFFF, 0x10, 4)), rng.choice((0, 1, 1, 1, 2, 7, 12))))
            shooter(both, (0, 0, 0))
            at = rng.uniform(-200, 200), rng.uniform(-200, 200), rng.choice((0, 0, 30))
            player, how = rng.choice((NOBODY, *range(len(lie)), *range(3 * power))), rng.choice((POWER, POWER | BALL)) if power else 0
            if power and player != NOBODY:
                both.do("l", player, rng.choice((0x20, 0x20, 0x80, 0xA0)))
                at = (*lie[player][:2], 0) if rng.random() < 0.7 else at
            count = bomb(both, at, player, rng.choice((0x20, 4) if power else (0x10, 4)), rng.choice(WIDTHS), how=how)
            met["power bombs of a ball that met someone" if how & BALL else "power bombs of another that did" if how else "bombs that did"] += count > 0
            met["none" if not count else "one" if count == 1 else "more"] += 1
    if min([found["hurt", f"answers {each}"] for each in (0, 1, 2, 7, 12)] + [found["power bomb", "shoots the ball off"]] + [met[each] for each in met]) < 20:
        raise SystemExit(f"hardly any case of an answer: {found}, {met}")


def missile(both, collider, at, along, added=(0, 0, 0), kind=MISSILES, side=1, layers=1, weapon=8, breaks=0):
    return both.do("m", collider, layers, kind | side << 2, floats(*at, *along, *added) + struct.pack("<2I", weapon, breaks))


def missiles_hurt(rng):
    """Into four in a row with a life part of a character or a thing, or without one."""
    with_life()
    with_missiles()
    for _ in range(40):
        both = walls(rng, *((150 + 120 * i, 0, 40, 200) for i in range(4)))
        space.now = both.original
        for i in range(4):
            both.do("l", i, 0x81)
        for _ in range(16):
            for i in range(4):
                how = rng.choice((CHARACTER, CHARACTER, THING, THING, CHARACTER | NOT_MET, 0)) | rng.choice((0, 0, 0, 0, DEAD, GOING)) | rng.choice((0, HAS_AI))
                both.do("W", i, ENTITYS)
                both.do("L", i, how, rng.choice((0, 1, 5, 6, 7, 8, 8)), struct.pack("<2I", rng.choice((0xFFFFFFFF, 0x2000, 4)), rng.choice((0, 1, 1, 2, 7, 8, 9, 12, 12, 12))))
            x = rng.choice((0, 0, 0, 100, 700))
            along = (1 if x < 700 else -1, 0, 0)
            shooter(both, (x, 0, 0), how=rng.choice((THERE | MOVES | PLAYER, 0)))
            kind = rng.choice((MISSILES, MISSILES, MISSILES, 0, MINE, MINE)) | rng.choice((0, BOUNCES)) | (TO_THE_LEFT if x == 700 else 0)
            said = missile(both, NO_COLLIDER, (x, rng.uniform(-90, 90), 0), along, kind=kind, side=rng.choice(SIDES), weapon=rng.choice((4, 4, 4, 8, 1, 2, 0x2000, 0x8000)))
            for _ in range(30):
                if said[-2] == "ends 1" or said[-1].split()[1] == "1":
                    break
                said = ["", *both.do("M", more=floats(1 / 30))]
            found["missile", "bounced" if started[1] else "didn't bounce"] += 1
    if min([found["hurt", f"answers {each}"] for each in (0, 1, 2, 7, 8, 9, 12)] + [found["missile", "bounced"]]) < 20:
        raise SystemExit(f"hardly any case of an answer: {found}")


def spits(rng, kind=SPIT):
    """Into some that lie about and have a life part or none: boxes, whose blow is a circle elsewhere, and circles. And it is hit itself."""
    with_life()
    with_missiles()
    far = 700 if kind == FIRE_BALL else 250                       # which goes through walls at first
    for _ in range({FIRE_BALL: 80, STALACTITE: 60}.get(kind, 40)):
        lie = [(rng.uniform(-200, 200), rng.uniform(-200, 200), rng.choice((20, 40, 80)), rng.choice((20, 80))) for _ in range(6)] + [(0, 0, 150, 0)]   # her blow's is where the creatures are: at 0
        file = b"MSCD" + bytes(4) + struct.pack("<I", 1) + b"layer\0" + struct.pack("<I", 8) + b"".join(
            b"wall_%d\0\0\0GENERIC\0\1" % i + (b"AABOX2D\0" + floats(x, y, 0, w, h) if i % 2 else b"CIRCLE\0" + floats(rng.choice((0, 3)), 0, 0, w)) for i, (x, y, w, h) in enumerate([*lie, (0, 0, 60, 0)]))
        both = space.Both(file, space.file_of([], []))
        for i in range(8):
            if i % 2 == 0:
                both.do("p", i, more=shapes.at_place(*(lie[i][:2] if i < 7 else (0, 0)), 0))
            if i < 6:
                both.do("a", i, 0)
                both.do("l", i, 0x81)
        both.do("s")
        camera(rng, both, 0, 0)
        both.do("j", 6)                                           # a circle in no space
        space.now = both.original
        for _ in range(16):
            for i in range(6):
                how = rng.choice((CHARACTER, CHARACTER, THING, THING, CHARACTER | NOT_MET, 0)) | rng.choice((0, 0, 0, 0, DEAD, GOING)) | rng.choice((0, HAS_AI))
                both.do("W", i, *((ENTITYS, 0) if i < 5 else (LEVELS, 0)))
                if i < 5:
                    both.do("L", i, how, rng.choice((0, 1, 5, 6)), struct.pack("<2I", rng.choice((0xFFFFFFFF, 4)), rng.choice((0, 1, 1, 2, 4, 4, 4, 7, 12))))
            shooter(both, (0, 0, 0), how=THERE | MOVES | PLAYER if kind == DRIVELS_BOMB else rng.choice((THERE | MOVES | PLAYER, 0)))   # the original needs who dropped a bomb
            to = rng.choice(lie[:6])
            x, y = rng.uniform(-far, far), rng.uniform(-far, far)
            away = math.hypot(to[0] - x, to[1] - y)
            said = missile(both, NO_COLLIDER, (x, y, 0), rng.choice((((to[0] - x) / away, (to[1] - y) / away, 0), direction(rng))), kind=kind, side=rng.choice(SIDES), weapon=4)
            if kind == STALACTITE:                                # mostly from above, as it is meant
                to = rng.choice((to, lie[5]))                     # the wall, which it may begin in too
                x, y = to[0] + rng.uniform(-60, 60), rng.choice((rng.uniform(100, 400), lie[5][1] + rng.uniform(-40, 125)))
                said = missile(both, rng.choice((NO_COLLIDER, 7)), (x, y, 0), rng.choice(((0, -1, 0), (0, -1, 0), (0, -1, 0), direction(rng))), kind=kind, side=rng.choice(SIDES), weapon=4)
            for _ in range(50 if kind == STALACTITE else 8):
                if said[-2] == "ends 1" or said[-1].split()[1] == "1":
                    break
                if kind != DRIVELS_BOMB and rng.random() < 0.3:
                    both.do("J", rng.randrange(5), (rng.random() < 0.2) | (kind == STALACTITE and rng.random() < 0.2) << 1, rng.random() < 0.9, floats(rng.choice((10, 30, 0)), rng.choice((10, 20, 30, 0)), *(x + rng.uniform(-40, 40) for x in lie[0][:2]), 5, *direction(rng)) + struct.pack("<I", rng.choice((0x18, 0x18, 8, 0x10))))
                said = ["", *both.do("M", more=floats(1 / 30))]
    if min([found["hurt", f"answers {each}"] for each in (0, 1, 2, 4, 7, 12)] + [found["spit", each] for each in {SPIT: ("breaks", "stays"), FIRE_BALL: ("breaks",), DRIVELS_BOMB: (), STALACTITE: ("breaks", "stays")}[kind]]) < 20:
        raise SystemExit(f"hardly any case of an answer: {found}")
    if kind in (FIRE_BALL, STALACTITE) and found["a script hears", "OnProjectileScenarioCollision"] < 20:
        raise SystemExit(f"hardly any wall: {found}")


def missiles(rng):
    with_missiles()
    for _ in range(16):
        own = [shapes.PLAIN[i % 3] for i in range(6)]            # the first are the missiles' own, in no space; the last are rock
        kinds = own + [shapes.POLYGONS if i % 2 else shapes.PLAIN[i // 2 % 3] for i in range(8)] + [b"AABOX2D"] * 6
        made = [shapes.shape(rng, kind) for kind in kinds[:-6]]
        for w, h in ((rng.randrange(4, 20), rng.randrange(4, 20)) for _ in range(6)):
            made.append((floats(0, 0, 0, w, h), [(x * w / 2, y * h / 2) for x in (-1, 0, 1) for y in (-1, 0, 1)]))
        layers = [rng.choice((b"GENERIC", b"GENERIC", b"HITTABLE_ENEMY", b"HITTABLE_PROP", b"HITTABLE_PLAYER", b"PLAYER_COLLISIONS")) for _ in kinds[:-6]] + [b"GENERIC"] * 6
        file = b"MSCD" + bytes(4) + struct.pack("<I", 1) + b"layer\0" + struct.pack("<I", len(kinds)) + b"".join(
            b"thing_%d\0\0\0" % i + layer + b"\0\1" + kind + b"\0" + data for i, (kind, layer, (data, _)) in enumerate(zip(kinds, layers, made)))
        both = space.Both(file, space.file_of([], []))
        spots = []
        for i, (_, points) in enumerate(made):
            if i < len(own):
                both.do("c", i, more=floats(rng.choice((0.5, 1, 3))))
                continue
            x, y, size = rng.randrange(-500, 500), rng.randrange(-300, 300), rng.choice((4, 16))
            both.do("c", i, more=floats(size))
            both.do("p", i, more=shapes.at_place(x, y, rng.choice((0, 25))))
            both.do("t", i, rng.random() < 0.6)
            both.do("W", i, rng.choice((ENTITYS, LEVELS, LEVELS, LEVELS, BLOCKS)), 0)
            both.do("a", i, 0)
            spots += [(a * size + x, b * size + y) for a, b in points if abs(a) + abs(b) < 1e6]
        both.do("s")
        camera(rng, both, 0, 0)
        for _ in range(60):
            to = rng.choice(spots)
            x, y = (v + rng.choice((rng.uniform(-150, 150), rng.uniform(-20, 20))) for v in to)
            speed = rng.choice(((0, 0, 0), (600, 0, 0), (-600, 0, 0), (300, -900, 40)))
            shooter(both, (x, y, 0), speed, rng.choice((7, 7, 7, 3, 1)), rng.choice((0, 0, 1, 2, 3)))
            away = math.hypot(to[0] - x, to[1] - y) or 1
            straight = ((to[0] - x) / away, (to[1] - y) / away, 0)      # mostly at that spot
            along = rng.choice((straight, straight, straight, direction(rng), direction(rng), (0, 0, 0)))
            added = tuple(v if v * d > 0 else 0 for v, d in zip(speed, along))
            missile(both, rng.choice((*range(6), *range(6), NO_COLLIDER)), (x, y, rng.choice((0, -36))), along, added,
                    rng.choice((MISSILES, MISSILES, 0, 2, 3, 3, MINE, MINE, SPIT, SPIT, FIRE_BALL, FIRE_BALL, FIRE_BALL)), rng.choice(SIDES), rng.choice((1, 1, 1, 0)))
            for _ in range(rng.randrange(1, 14)):
                x, y = x + speed[0] / 30, y + speed[1] / 30
                shooter(both, (x, y, 0), speed)
                if both.do("M", more=floats(rng.choice((1 / 30, 1 / 30, 1 / 60, 0))))[0].split()[1] == "1":
                    break
    if min(found["missile", each] for each in ("ends in the gun", "leaves the gun", "flies on", "ends")) < 50:
        raise SystemExit(f"too little happened: {found}")


if __name__ == "__main__":
    space.ours = subprocess.Popen([os.environ["MSR_PROGRAM"]], stdin=subprocess.PIPE, stdout=subprocess.PIPE)
    {"drawn": drawn, "real": real, "blocks": into_blocks, "hurts": hurts, "missiles": missiles, "missiles_hurt": missiles_hurt, "spits": spits, "fire_balls": lambda rng: spits(rng, FIRE_BALL), "acid_bombs": lambda rng: spits(rng, DRIVELS_BOMB), "stalactites": lambda rng: spits(rng, STALACTITE), "missiles_into_blocks": lambda rng: into_blocks(rng, True),
     "bombs_hurt": bombs_hurt, "bombs_into_blocks": lambda rng: into_blocks(rng, bombs=True)}[sys.argv[1]](random.Random(sys.argv[1]))
    print("; ".join(f"{a} {b}: {n}" for (a, b), n in sorted(found.items())))
