#!/usr/bin/env python3
"""Characters on the move, as ours have them (src/game/world/character_movement.h, player_movement.h, collision_component.h) and as the original does:
0x32BC60 and 0x2DEEF8 with 0x345E24, 0x344458, 0x32A0AC and 0x2DCF14; 0x344184, 0x32A6BC, the mover with 0x32B3FC and 0x32B740 as its listener, 0x32A9B4,
0x2CA688, 0x32B924, 0x32B4A0, 0x32A180 and 0x32A204; the colliders' 0x35E1A0, 0x361D10, 0x361D34, 0x35EF6C, 0x14B344, 0x19DEA4 and 0x203FCC. All that a
movement holds, its place and its colliders are compared after each step.

The original's three classes can't be made alone. Here their table's empty entries are filled: a step is taken apart into the functions above, in the
order in which Samus's (0x2C6478) calls them. No action has a tag. "drawn": boxes among boxes. "stands": they are put on the ground (0x329F50, 0x2C5660, 0x33C0CC, 0x345F14). "real": characters of the cartridge among the walls of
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
import sounds_noted  # noqa: E402
from space import bits, byte, guest, uc, word, words  # noqa: E402
from harness.uncounted import without_count  # noqa: E402

without_count(uc)
STAND_IN, LANDED, HIT = guest.RETURN + 0x900, guest.RETURN + 0x904, guest.RETURN + 0x908
PURE, STEP_COUNT = 0x107CBB, 0x7049FC
TAGS = (0x1ED38C, 0x1ED304, 0x5B33F8, 0x353AF8, 0x35153C)      # of the action: no, none; and actions started
CALLS = {b"fSpeed": 0x34643C, b"GravityEnabled": 0x346444, b"IsOnAir": 0x346448, b"CurrentPos": 0x346450, b"LastValidZDepth": 0x34681C, b"InitialAng": 0x346820,
         b"SetSpecificNavigationParameters": 0x346828, b"DirX": 0x346838, b"ViewDirX": 0x34683C, b"PosX": 0x346840, b"AngY": 0x346844}     # where each name is
TOLD_ALONE, ASKED_ALONE = (b"fSpeed", b"InitialAng", b"SetSpecificNavigationParameters"), (b"IsOnAir", b"CurrentPos", b"PosX", b"AngY")
PLAYERS_NUMBERS, BALLS_NUMBERS = 0x799E98, 0x791478
SAMUS, BALL = 2, 3                                              # which of the four a character is: 0 any, 1 a player's
# Left out of her step: jumping into a gap, for which she needs an aim (samus_walks.py has it), her aim and gun being told of a jump, turning, running and relaxing (samus_walks.py has them), walls, crouching; the way to a ledge and its hanging; what is under her;
# creatures that own a collider; her gun; the action she starts; at a start point, the camera that it names and the elevators' message.
NOT_HERS = (0x2C7B54, 0x2AC8B8, 0x2A1370, 0x2AB1A0, 0x2AD274, 0x2C4AD4, 0x2C89AC, 0x20F0F0, 0x1A3BEC, 0x1A058C, 0x5A9C7C, 0x2C8230, 0x36EAE8, 0x2DD420, 0x1E1FF8, 0x1BECA4, 0x1EB828,
            0x5B3750, 0x12091C, 0x1208D4, 0x2A8AFC, 0x1FA944, 0x1663E4)
ZERO = (0.0, 0.0, 0.0)
LEVEL = (1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1)
found = collections.Counter()
landed = 0
TURNS = 238                                                     # of the Spider Ball
wet = None                                                      # chance, for runs in which what is on the move is slowed now and then
heads = set()                                                   # the colliders of a Diggernaut
current = None                                                  # the original's level that is asked


def land():
    global landed
    landed += 1
    return 0


def as_she_looks():
    """0x344EFC without an animation: where she looks stays."""
    uc.mem_write(word(uc.reg_read(guest.arm.UC_ARM_REG_SP) + 4), bytes(uc.mem_read(guest.arg(0) + 0x48, 12)))
    return 0


for at, its in ((STAND_IN, lambda: 0), (LANDED, land), (0x344EFC, as_she_looks), (0x1BEDB4, lambda: guest.allocate(guest.arg(0))),
                 *((each, lambda: 0) for each in NOT_HERS), (0x1D1534, lambda: 1), (0x1ED054, lambda: 0), *((each, lambda: 0) for each in TAGS)):
    guest.CALLED[at] = its
    guest.HOOKS[at] = uc.hook_add(guest.UC_HOOK_CODE, guest.at_call, begin=at, end=at)

def amount_of():
    """0x186F58, of the item whose name is asked for."""
    asked = word(guest.arg(1))
    return sum(bit for bit, at in ((1, 0x7086D0), (2, 0x7086EC), (8, 0x708704)) if current.items & bit and asked == word(at))


def has_ball():
    """0x1C895C, asked for the ball, for the Gravity Suit, or by the ball for the Spider Ball."""
    asked = word(guest.arg(1))
    with_float(1 if current.items & {word(0x7086CC): 16, word(0x708700): 32}.get(asked, 4) else 0)
    return 0


def to_ball():
    """0x1F2074: she is to be the ball. Neither of the two is made so here."""
    current.wants_ball = 1 | guest.arg(1) << 1 | guest.arg(2) << 2
    found["times she was to be the ball"] += 1
    return 0


def to_samus():
    """0x1A52D8, asked for by the ball."""
    current.wants_samus = 1 | guest.arg(1) << 1 | guest.arg(2) << 2 | guest.arg(3) << 3 | word(uc.reg_read(guest.arm.UC_ARM_REG_SP) + 4) << 5
    found["times it was to be Samus"] += 1
    return 0


def ignores():
    """0x2D7D80, of the ball's input, which has nobody else that hears it."""
    seconds, actions, each = uc.reg_read(guest.arm.UC_ARM_REG_S0), 0, word(guest.arg(1) + 8)
    while each:
        actions, each = actions | word(each) & 0xFFFF, word(each + 4)
    if word(uc.reg_read(guest.arm.UC_ARM_REG_SP)):
        raise SystemExit("the ball's input would stop it")
    current.ignored = (seconds, actions, guest.arg(2), guest.arg(3)) if 0 < seconds < 0x80000000 else (0, 0, 0, 0)
    guest.put(current.moving + 0x2A4, 0)
    return 0


def ignores_nothing():
    """0x2D7F64."""
    current.ignored = (0, 0, 0, 0)
    return 0


def hears():
    """0x2D8FC0."""
    current.hearers = *(each for each in current.hearers if each != guest.arg(1)), guest.arg(1)
    return 1


def deaf_to():
    """0x2D906C."""
    current.hearers = tuple(each for each in current.hearers if each != guest.arg(1))
    return 0


def begins_ball(*_):
    """0x2CA734, the original's own: the action in which she turns into the ball."""
    found["times the ball was asked for"] += 1


for at, its in ((0x186F58, amount_of), (0x1C895C, has_ball), (0x5A46E4, lambda: 1), (0x1F2074, to_ball), (0x2AAA18, lambda: 0), (0x2A1A94, lambda: 0), (0x29EB7C, lambda: 0),
                (0x2D7D80, ignores), (0x2D7F64, ignores_nothing), (0x2D8FC0, hears), (0x2D906C, deaf_to), (0x5A9960, lambda: current.unhurt)):
    guest.CALLED[at] = its
    guest.HOOKS[at] = uc.hook_add(guest.UC_HOOK_CODE, guest.at_call, begin=at, end=at)
uc.hook_add(guest.UC_HOOK_CODE, begins_ball, begin=0x2CA734, end=0x2CA734)


sounds_noted.listen()


def to_movement(_uc, _address, _size, _data):
    """A call for one of the player's parts (0x1E9714) goes on in the movement."""
    moving = word(guest.arg(0) + 0x14C)
    uc.reg_write(guest.R[0], moving)
    uc.reg_write(guest.arm.UC_ARM_REG_PC, word(word(moving) + 0x6C))


uc.hook_add(guest.UC_HOOK_CODE, to_movement, begin=0x1E9714, end=0x1E9714)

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
    says_bounds = True                                          # whether a collider's are old: not where only ours looks for edges
    wants_samus = 0                                             # and 0x1A52D8
    has_actions = False
    ignored, hearers = (0, 0, 0, 0), ()                         # of the ball's input
    unhurt = 0                                                  # 0x5A9960
    effects, fired = (), []                                     # of the ball
    creatures = set()                                           # the parts that have a creature's colliders
    wants_ball = 0                                              # 0x1F2074 was called since the last answer, and with what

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
        global current
        current = self
        for at, text in ((0x7086D0, b"ITEM_HIGH_JUMP_BOOTS"), (0x7086E4, b"ITEM_SCREW_ATTACK"), (0x7086EC, b"ITEM_SPACE_JUMP"), (0x7086CC, b"ITEM_GRAVITY_SUIT"), (0x708704, b"ITEM_SPRING_BALL"), (0x708700, b"ITEM_SPIDER_BALL"), (0x708DB4, b"spinjumpinit"), (0x708780, b"jumpinit"),
                         (0x708D98, b"Spin Jump"), (0x7085BC, b"Ignore SpinJump"), (0x708580, b"Ignore Jump"), (0x708528, b"Ignore Air Movement"), (0x708010, b"Climbing"), (0x708DA8, b"spinfall"), (0x70854C, b"Ignore Crouch"), (0x74EDA0, b"spinfall2mb"), (0x74EDA4, b"Ignore Morphball"),
                         (0x74ED98, b"Need Smallest Hittable"), (0x74ED9C, b"To Morph Collider"),
                         (0x74EDA8, b"Ignore Crouch End"), (0x74EDAC, b"Instant Morphball Conversion"), (0x7086DC, b"ITEM_MORPH_BALL"), (0x7080E4, b"crouch2relax"), (0x7080E8, b"crouch2relaxshot"),
                         (0x708B7C, b"relax2crouch"), (0x708B80, b"relax2crouchshot"), (0x708BF8, b"runinit"), (0x708BE8, b"run"), (0x708ED4, b"Turn End"), (0x708ECC, b"Turn"), (0x7080F0, b"Crouch"), (0x708418, b"Grapple"), (0x708A4C, b"OnTeleport"), (0x70891C, b"MOVEMENT")):
            guest.new_name(at, text)
        guest.put(word(0x32A9B0), 3)                              # what of a place isn't known any more, 0x634E24
        guest.put(word(0x344218) + 0x44, 0, 0xBF800000, 0)        # CMovementComponent's way down
        guest.put(0x791D1C, 0, 0x3F800000, 0, 0, 0xBF800000, 0)   # and Samus's up and down (0x619780)
        guest.put(0x791500, 0, 0x3F800000, 0, 0, 0xBF800000, 0)   # the ball's, and in two dimensions up, down, right and left
        guest.put(0x74D584, 0, 0)
        guest.put(0x74D594, 0, 0x3F800000, 0, 0xBF800000, 0x3F800000, 0, 0xBF800000, 0)
        for at, text in ((0x74ED88, b"CharacterNotSupported"), (word(0x2CAD0C), b"Stand Collider"), (word(0x36EA84), b"fall")):   # 0x619908
            guest.new_name(at, text)
        guest.put(word(0x2CD098), word(word(0x2CD09C)) + 4)       # a sound's name that is none
        self.clock = guest.allocate(0x40)
        uc.mem_write(self.clock, bytes(0x40))
        guest.put(0x76F368, self.clock)
        game = guest.allocate(0x1900)
        uc.mem_write(game, bytes(0x1900))
        guest.put(finds.THE_GAME, game)
        self.game = game
        guest.put(game + 0x318, self.at)
        put_floats(game + 0x1860, 1)                              # the game has gone on for a while: her aim (+0x178) was long ago
        for collider in self.colliders if not in_use else ():
            guest.call(0x1B44D4, self.space(0), collider)
        if in_use:
            self.named(0x178FCC, b"collision")
        guest.call(0x1D2248, self.space(0))

    def tables(self, player):
        """The class's table, its empty entries filled."""
        if player >= SAMUS:
            return (0x6CDC74, 0x6D2208)[player == BALL]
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
        for at, size in ((0x74D4E0, 0x6C), (0x74ED00, 0x68), (0x74A790, 0x1C)):     # the files of her sounds, made as they are first asked for
            uc.mem_write(at, bytes(size))
        for at, text in ((0x74D560, b"actors/morphball/mball_jump_01.wav"), (0x74D564, b"actors/morphball/mball_jump_02.wav"), (0x708230, b""), (0x708170, b"DEFAULT"), (0x707FD8, b"CharacterImpulse"), (0x74D57C, b"actors/morphball/spiderballfly_pbomb.wav")):
            guest.new_name(at, text)
        sizes = dict(entity=0x1C8, action=0x40, kind=0x100, part=0x38, its_part=0x54, colliding=0x94, moving=(0x244, 0x244, 0xBE4, 0x4EC)[player], frame=0x114, vector=0x40, stick=0xC40, aim=0x200)
        sizes["moving"] = max(sizes["moving"], 0x4EC)            # the ball's is written to when Samus comes in its place
        sizes["vector"] = 0x80
        for each, size in sizes.items():
            setattr(self, each, self.room(each, size))
        guest.put(self.entity + 0x5C, self.kind, self.at)
        guest.put(self.entity + 0x148, self.moving)
        guest.put(self.entity + 0x15C, self.action)
        guest.put(self.entity + 0x1A0, self.colliding)
        if player == SAMUS:
            guest.put(self.entity + 0x13C, self.stick)
            guest.put(self.entity + 0x1A8, self.aim)
            guest.put(self.aim + 0x38, usual := guest.allocate(0x40))   # the state it is in
            guest.put(usual + 8, 1)
        put_floats(self.entity + 0x64, *LEVEL, 0, 0, 0, scale, scale, scale)
        guest.put(self.entity + 0xBC, 3)
        put_floats(self.entity + 0xC0, greatest)
        uc.mem_write(self.entity + 0x1C4, b"\1")
        put_floats(self.part + 0x30, motion, friction)
        guest.new_name(self.vector, b"its.bmscd")
        guest.call(0x1912A8, self.its_part + 0x30, word(self.vector))
        uc.mem_write(self.its_part + 0x44, bytes([follows, in_tree]))
        guest.call(0x361D58, self.colliding)
        if player == BALL:
            guest.put(0x7049F8, word(0x7049EC) + 4)              # a sound's name that is none
        guest.call((0x32BEC8, 0x2DEF1C, 0x2CCC88, 0x343508)[player], self.moving)
        put_floats(self.kind + 0xF4, scale)
        put_floats(self.entity + 0x11C, 1)                        # as fast as usual
        if player == BALL:
            guest.put(self.entity + 0x13C, self.stick)
            guest.put(self.entity + 0x12C, self.aim, self.aim)   # its life part
            self.ball, self.effects, self.fired, self.hits = self.moving, [Effect() for _ in EFFECTS], [], []
        if player == SAMUS:
            put_floats(self.moving + 0x28C, 600)     # its constructor doesn't set it; this is what the property is by default
        self.heard, self.items = self.room("heard", 0x18 * 20), 0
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
        if player == BALL:
            self.hearers, self.ignored = (), (0, 0, 0, 0)
            guest.call(0x33D17C, self.moving)
        self.its(0x18)

    def room(self, _what, size):
        at = guest.allocate(size)
        uc.mem_write(at, bytes(size))
        return at

    def its(self, slot, *arguments):
        guest.call(word(word(self.moving) + slot), self.moving, *arguments)

    def do(self, what, a, b, more):
        numbers = struct.unpack(f"<{len(more) // 4}f", more) if what not in "cnajJ" else ()
        if what == "c":
            player, follows, in_tree, *rest = struct.unpack("<3I5f", more[:32])
            guest.call(0x101000 | 1, b)                          # the random numbers, which choose its sounds
            self.make(more[32:], player, follows, in_tree, *rest)
        elif what == "b":
            guest.call(0x361D10, self.colliding)
            self.its(0x30)
        elif what == "o":
            guest.call(0x361D34 if a else 0x35EF6C, self.colliding)
            if self.player >= SAMUS and (a or self.player == BALL):
                self.its(0x58 if a else 0x5C)
        elif what in "pfv":
            put_floats(self.vector, *numbers)
            guest.call({"p": 0x1D73E0, "f": 0x1D7200, "v": 0x203F04}[what], self.moving if what == "v" else self.entity, self.vector, 0)
        elif what == "s":
            self.its(0xCC, 1)
        elif what in "jJ":
            return self.at_start(what, b, struct.unpack("<7f", more[:28]), more[28:])
        elif what == "k":              # as new, set back, or in another level
            self.its((0x34, 0x4C, 0x50)[a], 0)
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
        elif what == "u":
            guest.put(self.clock + 0x28, struct.unpack("<I", more)[0])
            with_float(numbers[0])
            self.its(0x54)
            found["steps"] += 1
            found["on ground"] += byte(self.moving + 0x1B0)
            found["in the air"] += byte(self.moving + 0x81)
        elif what == "S":
            put_floats(self.stick + 0xBA4, *numbers)
        elif what == "B":                # the jump button's messages since the last step, a: a digit of base 4 for each: pressed, held, let go
            count = 0
            while a:
                uc.mem_write(self.heard + 0x18 * count, struct.pack("<HBx5f", 0x20, a % 4, 0, 0, 0, 0, 1))
                a, count = a // 4, count + 1
            if b:                        # the event of the stick's up and down
                uc.mem_write(self.heard + 0x18 * count, struct.pack("<HBx4f4s", 2, b, 0, 0, 0, 0, more))
                count += 1
            guest.put(self.moving + 0x2B4, count, self.heard)
        elif what == "1":
            for i in range(a):
                action, event, value = struct.unpack_from("<2If", more, 12 * i)
                uc.mem_write(self.heard + 0x18 * i, struct.pack("<HBx5f", action, event, 0, 0, 0, 0, value))
            guest.put(self.moving + 0x2A4, a, self.heard)
        elif what == "2":
            uc.mem_write(self.moving + 0x214, bytes([a]))
            put_floats(self.moving + 0x218, *numbers)
        elif what == "3":
            uc.mem_write(self.moving + 0x4D0, bytes([a & 1]))
            uc.mem_write(self.moving + 0x140, bytes([a >> 1 & 1]))
            uc.mem_write(self.stick + 0xC33, bytes([a >> 2]))
            for at, number in zip((0x2F4, 0x300, 0x84, 0x220, 0x448), numbers):
                put_floats(self.moving + at, number)
        elif what == "4":
            self.its(0x138 if a else 0x134)
        elif what == "5":
            put_floats(self.vector, *numbers)
            hit, digger = self.room("a hit", 0x40), self.room("the Diggernaut", 0x1C8)
            guest.put(digger + 0x16C, digger)
            guest.put(hit + 8, digger if a else 0)
            guest.call(0x34093C, self.moving, self.vector, hit)
        elif what == "8":                # a bomb goes off beside it, 0x33C760. a: what holds it lies another way
            if a and behind(word(self.moving + 0xA0)):
                uc.mem_write(self.moving + 0xB4, more[12:])
            put_floats(self.vector, *(real(self.entity + 0x70 + 0x10 * i) + numbers[i] for i in range(3)))
            guest.put(word(0x76F314) + 0x134, 0x3F800000)
            up_before = real(self.moving + 0x12C)
            held = behind(word(self.moving + 0xA0)) if b and byte(self.moving + 0x284) == 2 else 0
            if held:                     # b: what holds it is the Diggernaut's stunned head
                digger, row, whose = self.room("its colliders", 0x40), self.room("one of them", 0x1C), word(held + 8)
                guest.put(digger + 0x30, row, 1)
                guest.put(row + 4, word(guest.new_name(0x74D55C, b"manicminerbotstunnedhead")))
                guest.put(row + 0x18, held)
                guest.put(held + 8, digger)
                heads.add(digger)
                found["bombs on the stunned head"] += 1
            guest.call(0x33C760, self.moving, self.vector)
            if held:
                guest.put(held + 8, whose)
            now = [real(self.moving + 0x128 + 4 * i) for i in range(2)]
            found["bombs that throw it " + ("up" if now[1] > up_before + 700 else "down" if now[1] < up_before - 700 else "not upward")] += 1
            found["bombs that throw it aside"] += abs(now[0]) >= 600
        elif what == "0":
            guest.call(0x33FFEC, self.moving)
        elif what == "$":                # a wall is of a creature, whom a hit hurts, b: or not
            life, entity, part = (self.room("a creature's", size) for size in (8, 0x1C8, 0x40))
            guest.put(life, table := self.room("its calls", 0x100), b)
            guest.put(table + 0x8C, HIT)
            guest.put(entity + 0x12C, life)
            guest.put(part + 8, entity)
            guest.put(self.colliders[a] + 8, part)
            self.creatures.add(part)
            put_floats(0x79B174 + 0x48, *numbers)
        elif what in "67":
            guest.call({"6": 0x342DF0, "7": 0x33D17C}[what], self.moving)
        elif what == "I":                # what she has, a: 1, the High Jump Boots, 2, the Space Jump, 4, the Morph Ball, 8, the Spring Ball, 16, the Gravity Suit, 32, the Spider Ball; b: nothing hurts it
            self.items, self.unhurt = a, b
            guest.put(self.entity + 0x18C, self.stick)
        elif what == "~":                # what slows whoever plays, a: how many places; b: 1, the chest is under, 2, in water, 4, this one plays; how much time, the impulse and five throws by bombs keep
            game = word(finds.THE_GAME)
            guest.put(game + 0x124, b >> 1 & 1, a)
            uc.mem_write(game + 0x12C, bytes([b & 1]))
            guest.put(handle := guest.allocate(12), 0, 100, self.entity)
            guest.put(game + 0xF0, handle)
            guest.put(game + 0xFC, handle if b & 4 else 0)
            with_float(numbers[0])
            guest.call(0x203D18)
            put_floats(PLAYERS_NUMBERS + 0x40, numbers[1])
            put_floats(BALLS_NUMBERS + 0x38, *numbers[2:])
            found["times " + ("another is slowed" if a and not b & 4 else "slowed" if a else "in the usual time")] += 1
        elif what == "!":                # the roar of the Metroid Queen blows, a: or no longer; for how long already
            uc.mem_write(self.game + 0x14C, bytes([a]))
            put_floats(self.game + 0x150, *numbers)
            found["winds"] += a
        elif what == "r":
            put_floats(self.moving + 0x264, *numbers[:5])
            put_floats(self.moving + 0x84, numbers[5])
        elif what == "O":
            put_floats(self.vector, *numbers)
            self.its(0xD4, self.vector, a, 0)
            has_room = uc.reg_read(guest.R[0])
            found[("no room", "room")[has_room] + (", moved" if has_room and bytes(uc.mem_read(self.vector, 12)) != more else "")] += 1
            return [*self.lines(), "room" + bits(has_room, *words(self.vector, 3))]
        elif what == "L":
            guest.call(0x1D2730, self.colliders[a], b)
        elif what == "%":
            uc.mem_write(self.colliders[a] + 0x34, more)
        elif what == "=":                # it is put on the ground there
            put_floats(self.vector, *numbers[:3])
            guest.put(self.entity + 0x160, model := self.room("model", 0x40))
            put_floats(model + 0x38, numbers[3])
            guest.put(self.entity + 0x38, 1)
            before, in_air = byte(self.moving + 0x1B0), byte(self.moving + 0x81)
            self.its(0xA8, self.vector)
            guest.put(self.entity + 0x160, 0)
            found["put on the ground"] += real(self.entity + 0x80) != numbers[1]
            found["stands then"] += byte(self.moving + 0x1B0) > before
            found["the ball lands"] += self.player == BALL and in_air > byte(self.moving + 0x81)
        elif what == "d":
            put_floats(self.vector, *numbers[:3])
            guest.call(0x1E527C, self.vector + 32)
            uc.mem_write(self.vector + 12, b"\0")
            with_float(numbers[3])
            self.its(0x9C, self.vector, self.vector + 12, self.vector + 32)
            at = [uc.reg_read(guest.arm.UC_ARM_REG_S0 + i) for i in range(3)]
            found["came down on something"] += byte(self.vector + 12)
            return [*self.lines(), bits(byte(self.vector + 12), *at) + self.touched("dropped", self.vector + 32)]
        elif what == "C":
            self.other, now = {each: getattr(self, each, None) for each in self.HALF}, self.other
            vars(self).update(now)
            if a:
                return None
        elif what == "z":
            return self.change(a, b, numbers)
        elif what == "m":
            self.go(a, b, *numbers[:2], numbers[2:5], numbers[5:])
        return self.lines()

    def at_start(self, what, layers, numbers, params):
        """At a start point: the parts of the loading that put a player there (0x131C94 to 0x131CC8, 0x12FBD0 to 0x12FEEC)."""
        start, point, model, stream, call = (guest.allocate(size) for size in (0x1C8, 0x5C, 0x2E4, 0x24, 0x34))
        for at, size in ((start, 0x1C8), (model, 0x2E4)):
            uc.mem_write(at, bytes(size))
        put_floats(start + 0x64, *LEVEL, *numbers[3:6], 1, 1, 1)
        guest.put(start + 0xBC, 3)
        for i in range(3):
            put_floats(start + 0x70 + 0x10 * i, numbers[i])
        guest.call(0x38BC24, point)
        guest.put(point + 8, start)
        guest.call(0x1D13D4, stream)
        given = guest.allocate(len(params) + 1)
        uc.mem_write(given, params)
        guest.call(0x1D1378, stream, given, len(params), 1)
        guest.call(0x38BAE0, point, stream)
        put_floats(model + 0x38, numbers[6])
        entity, r = self.entity, guest.arm
        guest.put(entity + 0x38, layers)
        ways = {0x14C: self.moving, 0x150: self.moving, 0x160: model if numbers[6] else 0}
        for at, part in ways.items() if what == "J" else ():
            guest.put(entity + at, part)
        first, last, registers = {
            "j": (0x131C94, 0x131CC8, {r.UC_ARM_REG_R6: entity, r.UC_ARM_REG_SB: start}),
            "J": (0x12FBD0, 0x12FEEC, {r.UC_ARM_REG_R4: word(finds.THE_GAME), r.UC_ARM_REG_R5: 0, r.UC_ARM_REG_R7: entity, r.UC_ARM_REG_R8: point,
                                       r.UC_ARM_REG_FP: start, r.UC_ARM_REG_S16: 0})}[what]
        for register, value in {**registers, r.UC_ARM_REG_SP: guest.STACK_TOP - 0x1000, r.UC_ARM_REG_FPSCR: guest.FPSCR}.items():
            uc.reg_write(register, value)
        uc.emu_start(first, last, count=50_000_000)
        if uc.reg_read(r.UC_ARM_REG_PC) != last:
            raise SystemExit("the original's start didn't come to its end")
        for at in ways:
            guest.put(entity + at, 0)
        text = lambda at: guest.text_at(word(at)).decode("latin-1")   # noqa: E731
        said = f"point {text(point + 0x30)}|{text(point + 0x44)}"
        uc.mem_write(call, bytes(0x34))
        guest.new_name(call + 4, b"OnTeleport")
        guest.call(0x1D13D4, call + 8)
        guest.call(0x1D1378, call + 8, given, len(params), 1)
        guest.put(call + 0x30, 1)
        guest.call(0x38BBAC, point, call)
        answered = uc.reg_read(guest.R[0])
        return [*self.lines(), said + bits(byte(point + 0x58), byte(point + 0x59), byte(point + 0x5A), answered) + f"|{text(point + 0x30)}"]

    HALF = ("entity", "action", "kind", "part", "its_part", "colliding", "moving", "stick", "aim", "player", "heard", "items")
    other = {}

    def change(self, wanted, bits_of, numbers):
        """Samus is the character now, the ball the other one: which plays, what is asked for, and what comes of it."""
        samus, ball = self.entity, self.other["entity"]
        for each, moving, colliding, values in ((samus, self.moving, self.colliding, numbers[:4]), (ball, self.other["moving"], self.other["colliding"], numbers[4:])):
            for at, value in zip((0xC0, 0xC8, 0xD0, 0xD8), values):
                put_floats(each + at, value)
            guest.put(parts := guest.allocate(8), colliding, moving)
            guest.put(each + 0x44, parts, 2)
            guest.put(each + 0x14C, moving)
        guest.put(samus + 0x150, self.moving)
        guest.put(ball + 0x154, self.other["moving"])
        game = self.game
        for at, each in ((0xF0, samus), (0xF4, ball), (0xFC, ball if bits_of & 1 else samus)):
            guest.put(handle := guest.allocate(12), 0, 100, each)
            guest.put(game + at, handle)
        guest.put(areas := self.room("areas", 0x1C8), 0, 0, 2 if bits_of & 2 else 0)
        guest.put(0x76F240, areas)
        uc.mem_write(game + 0x1848, bytes(0x10))
        guest.new_name(game + 0x1850, b"")
        guest.new_name(0x7049F8, b"")
        for at, text in ((0x708884, b"mb2fall"), (0x708880, b"mb2crouch"), (0x708888, b"mb2relax")):
            guest.new_name(at, text)
        uc.mem_write(game + 0x1858, bytes([bits_of >> 7 & 1]))
        if wanted & 4:
            guest.put(game + 0x1848, wanted & 3)
            uc.mem_write(game + 0x1855, b"\1")
        self.begun = ""
        if bits_of & 1:                                         # the glow of a change to the Spider Ball is still there
            for each in self.effects[3:5]:
                each.switch(1)
        guest.put(ball + 0x194, areas)                          # its part for effects, of which nothing is read
        uc.mem_write(self.vector, bytes(32))
        guest.put(guest.STACK_TOP - 64, bits_of >> 4 & 1)
        guest.call(0x1EB4AC, game, self.vector, self.vector + 12, self.vector + 16)
        has_room = uc.reg_read(guest.R[0]), *words(self.vector, 3), byte(self.vector + 12), byte(self.vector + 16)
        apart = []
        for at, *given in ((0x1FAA80, self.moving), (0x1FAB60, self.other["moving"], 0), (0x1FAB60, self.other["moving"], 1)):
            guest.call(at, *given)
            apart += [uc.reg_read(guest.arm.UC_ARM_REG_S0 + i) for i in range(3)]
        said = ()
        to_place, forced, how = bits_of >> 2 & 1, bits_of >> 3 & 1, bits_of >> 8
        if wanted & 3 == 1:
            guest.new_name(self.vector + 32, b"mb2climb" if bits_of & 32 else b"")
            guest.put(guest.STACK_TOP - 64, self.vector + 32, bits_of >> 4 & 1)
            guest.call(0x1A52D8, game, to_place, forced, how)
        else:
            guest.call(0x1F2074, game, to_place, forced)
        if bits_of & 128:
            said = *words(game + 0x1848, 2), byte(game + 0x1854), byte(game + 0x1855), byte(game + 0x1856)
            guest.call(0x1E12AC, game)
        ball_plays = behind(word(game + 0xFC)) == ball
        found["changes"] += ball_plays != (bits_of & 1)
        found["places with room for her"] += has_room[0]
        after = int(ball_plays), byte(samus + 0x1C4), byte(ball + 0x1C4), word(game + 0x1848), word(self.moving + 0xBBC)
        for at in (samus + 0x44, samus + 0x48, ball + 0x44, ball + 0x48, ball + 0x194, game + 0xF0, game + 0xF4, game + 0xFC, 0x76F240):      # none of it for the other steps
            guest.put(at, 0)
        self.ball_plays = ball_plays
        return [*self.lines(), "change" + bits(*said, *has_room, *apart, *after) + f" begins {self.begun}"]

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
            lines.append(f"player {name_of(word(at + 0x240))}" + bits(byte(at + 0x214), *words(at + 0x218, 3), landed, byte(at + 0x208), *words(at + 0x20C, 2)))
        if self.player == BALL:
            lines.append("ball" + bits(*words(at + 0x2B0, 4), *words(at + 0x1F4, 2), *words(at + 0x3C0, 4), *words(at + 0x3DC, 2), byte(at + 0x3AC), byte(at + 0x3BD), word(at + 0x2F4), word(at + 0x300),
                                       word(at + 0x444), word(at + 0x448), byte(at + 0x4D0), byte(at + 0x2E9), byte(at + 0x2EA), word(at + 0x4D8), *uc.mem_read(at + 0x306, 3), word(at + 0x84), byte(at + 0x11C), self.wants_samus, *self.ignored, len(self.hearers)))
            self.wants_samus = 0
            lines.append("spider" + bits(word(at + 0x284), byte(at + 0x304), byte(at + 0x305), byte(at + 0x3AD), byte(at + 0x3BC), *words(at + 0x3B0, 3), *words(at + 0x3E8, 3), *words(at + 0x3D0, 3), byte(at + 0x42C), word(at + 0x434),
                                         *uc.mem_read(at + 0x440, 1), *uc.mem_read(at + 0x44C, 3), word(at + 0x450), byte(at + 0x454), byte(at + 0x455), word(at + 0x458), byte(at + 0x460), byte(at + 0x470), word(at + 0x20C)))
            lines.append("boost" + bits(int(word(at + 0x2D0) != 0), word(at + 0x43C), byte(self.aim + 0xE4), *words(at + 0x464, 3)))
            lines.append("edges" + bits(*(int(each != 0) for each in words(at + 0x354, 2)), *words(at + 0x35C, 18), byte(at + 0x3A4)))
            lines.append(self.touched("meets", at + 0x3F4))
            lines += ["look" + bits(byte(at + 0x498), byte(at + 0x4A4)), *map(str, self.effects), *self.fired, *self.hits]
            self.fired, self.hits = [], []
        if self.player == SAMUS:
            lines.append("samus" + bits(*words(at + 0x264, 5), word(at + 0x84), byte(at + 0x11C), *words(at + 0x1F4, 2), byte(at + 0x30C)))
            lines.append("jump" + bits(byte(at + 0x2C3), *words(at + 0x2C4, 4), *words(at + 0x2EC, 2), *words(at + 0x2F4, 4), word(at + 0x324), word(at + 0x2D8), *words(at + 0xB94, 4)))
            lines.append("wall" + bits(byte(at + 0x2E8), byte(at + 0x2E9), byte(at + 0x3C4), byte(at + 0x30D), *words(at + 0x310, 4)))
            lines.append("crouch" + bits(*(byte(at + each) for each in (0x304, 0x305, 0x306, 0x307)), *words(at + 0x308, 1), word(at + 0xBA4), byte(at + 0xBAC), *words(at + 0xBB0, 2), byte(at + 0xBB8), word(at + 0xBBC), self.wants_ball))
            self.wants_ball = 0
            lines.append("holds" + bits(byte(at + 0x2D4), word(at + 0x2DC), byte(at + 0x2E0)))
            lines.append("low edge" + bits(byte(at + 0xBC0), *words(at + 0xBC4, 6)))
            lines.append(self.touched("beside", at + 0x350))
            if word(at + 0x754) and word(word(at + 0x754) + 8) == 3:
                hangs = word(at + 0x754)
                lines.append(f"hangs {name_of(behind(word(hangs + 0x34)))}" + bits(*words(hangs + 0x10, 9), byte(hangs + 0x38), *words(hangs + 0x3C, 3), byte(hangs + 0x48), byte(hangs + 0x49), *words(hangs + 0x4C, 2), *uc.mem_read(hangs + 0x54, 3)))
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
            lines.append(f"collider {name_of(its)}" + bits(*words(its + 0x34, 16), word(row + 0x10), word(its + 0x88) & 0xFFFF, int(word(its + 0x2C) != 0), byte(its + 0x8E) if self.says_bounds else 0))
        return lines


SEEDS = random.Random("seeds")


class Both:
    without = ()                                                # what lines that aren't compared begin with

    def __init__(self, walls, in_use):
        self.original, self.count = Original(walls, in_use), 0
        ours.stdin.write(struct.pack("<3I", ord("l"), len(walls), in_use) + walls)

    def do(self, what, a=0, b=0, more=b""):
        self.count += 1
        ours.stdin.write(struct.pack("<3I", ord(what), a, b) + more)
        ours.stdin.flush()
        wanted = self.original.do(what, a, b, more)
        heard = sounds_noted.said()
        if wanted is None:                                      # nothing is said
            return
        length = ours.stdout.read(4)
        if len(length) != 4:
            raise SystemExit(f"our program stopped with {ours.wait()}")
        got = ours.stdout.read(struct.unpack("<I", length)[0]).decode("latin-1").split("\n")[:-1]
        found.update(each.split(" ")[1] for each in heard)
        wanted = [*wanted, *heard]
        got, wanted = ([each for each in lines if not each.startswith((*self.without, *GOES_ON))] for lines in (got, wanted))
        if got != wanted:
            pair = next(((w, g) for w, g in zip(wanted, got) if w != g), (wanted[len(got):], got[len(wanted):]))
            raise SystemExit(f"step {self.count} ({what}):\n  the original: {pair[0]!s:.600}\n  ours:         {pair[1]!s:.600}")

    def make(self, data, **how):
        how = dict(player=1, follows=1, in_tree=0, friction=0, motion=0, interval=0, scale=1, greatest=0) | how
        self.scale = how["scale"]
        self.do("c", len(data), SEEDS.randrange(1, 1 << 30), more=struct.pack("<3I5f", *how.values()) + data)

    def move(self, delta=1 / 30, crushing=2, rounds=2, carried=ZERO, turn=LEVEL, scale=None):
        self.do("t", more=floats(delta))
        self.do("m", crushing, rounds, floats(delta, self.scale if scale is None else scale, *carried, *turn))


    def step(self, delta=1 / 30):
        """A whole one of Samus's."""
        if wet and wet.random() < 0.06:
            self.wade()
        self.do("t", more=floats(delta))
        self.do("u", more=floats(delta))


    def wade(self):
        """Something slows them from now on, or nothing."""
        self.do("~", wet.choice((0, 1, 1, 2)), wet.randrange(4) | (wet.random() < 0.9) << 2 | (self.original.has_actions and wet.choice((0, 8, 8, 16))),
                floats(wet.choice((0.6, 0.6, 0.8, 0.8, 0.3, 1, 0)), wet.choice((0.72, 0.72, 0.4)), *(wet.uniform(0.2, 1) for _ in range(5))))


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
            both.do(*rng.choice(("s", ("k", 0), ("k", 1), ("k", 2))))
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
        both.do("k", 0)                         # whatever it does by then, on the ground or in the air
    crushed()
    odd(rng)
    called(rng)
    created(rng)
    return summary()


def stands(rng):
    """Put down at a place: a little above ground, in it or over nothing."""
    walls = [a_box(b"floor", b"GENERIC", 9000, 200)] + [a_box(b"step_%d" % i, rng.choice((b"GENERIC", b"GENERIC", b"CHARACTER_ENEMY", b"PLAYER_COLLISIONS")), rng.uniform(100, 500), rng.uniform(30, 300), rng.uniform(-2000, 2000), rng.uniform(80, 500))
                                                        for i in range(24)]
    character = a_file(a_box(b"Character", b"NONE", 90, 170, 0, 5), a_box(b"CharacterNotSupported", b"NONE", 90, 120, 0, 20))
    for turn in range(75):
        both = Both(a_file(*walls), False)
        both.make(character, player=turn % 3, scale=rng.choice((1, 1, 1.25)))
        start(both, rng, (rng.uniform(-2000, 2000), rng.uniform(150, 700), 0), rng.choice((-1, 1)))
        for _ in range(12):
            both.do("=", more=floats(rng.uniform(-2300, 2300), rng.choice((rng.uniform(100, 800), rng.uniform(150, 230), 200)), rng.choice((0, 0, 12.5)), rng.choice((80, 85, 134, 0, 300))))
            for _ in range(rng.randrange(3)):
                both.do("k", rng.randrange(2)) if turn % 3 == SAMUS else both.move()       # her own step needs walls with edges
    samus_wanted()
    answers_nothing(*BALLS_LOOK)
    for turn in range(25):
        both = Both(a_file(*walls), False)
        both.make(a_file(a_circle(b"Character", *rng.choice(((40, 0), (35, 46))))), player=BALL, greatest=rng.choice((60, 90)))
        start(both, rng, (rng.uniform(-2000, 2000), rng.uniform(300, 900), 0), rng.choice((-1, 1)))
        for _ in range(12):
            for _ in range(rng.randrange(4)):
                both.step(1 / 30)
            both.do("=", more=floats(rng.uniform(-2300, 2300), rng.choice((rng.uniform(100, 800), rng.uniform(200, 260))), 0, rng.choice((0, 40, 80, 300))))
    for each in ("put on the ground", "stands then", "the ball lands"):
        if found[each] < 20:
            raise SystemExit(f"hardly any case of {each}: {found}")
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


def begins(*_):
    """0x1E1FF8: the action, over -1 second, with the flag 1 alone."""
    how = uc.reg_read(guest.arm.UC_ARM_REG_S0), guest.arg(2), guest.arg(3), word(uc.reg_read(guest.arm.UC_ARM_REG_SP))
    if how != (0xBF800000, 1, 0, 0):
        raise SystemExit(f"her action begins another way: {how}")
    current.begun = space.said(guest.arg(1))
    return 0


# 0x1E1470, the game and who plays from now on: that is players.py's. Here two parts are told alone, the one's before (table +0x40), then the next one's (+0x3C).
TOLD_TO_PLAY, PARTS_TOLD = guest.RETURN + 0x980, guest.RETURN + 0xA00
guest.put(TOLD_TO_PLAY, 0xE92D4010, 0xE59F4000 | 4 * 16, *(each for i in range(4) for each in (0xE594C000 + 12 * i, 0xE5940004 + 12 * i, 0xE5941008 + 12 * i, 0xE12FFF3C)), 0xE8BD8010, PARTS_TOLD)


def lets_play(_uc, _address, _size, _data):
    game, player = guest.arg(0), guest.arg(1)
    before = behind(word(game + 0xFC))
    guest.put(handle := guest.allocate(12), 0, 100, player)
    guest.put(game + 0xFC, handle)
    told = []
    for one, how, other in ((before, 0x40, player), (player, 0x3C, before)):
        for part in words(word(one + 0x44), 2):
            told += [word(word(part) + how), part, other]
    guest.put(PARTS_TOLD, *told)
    uc.reg_write(guest.arm.UC_ARM_REG_PC, TOLD_TO_PLAY)


BALLS_LOOK = 0x33F990, 0x1F2EC4, 0x1EE840, 0x5A47DC          # what it sounds like as it goes on; and the Energy Shield
GOES_ON = tuple(f"{does} actors/morphball/{each}" for does in ("sound", "ends") for each in ("loop_morphball", "loop_spiderball", "spiderball_oil_loop", "spiderball_oilmove_loop"))
GOES_ON += ("ends  ",)                                       # nor that her charge ends, whose sound has no name here
GOES_ON += ("sound of DEFAULT: generic/tile_", "sound of DEFAULT: generic/kaerb_elit_")   # nor what a block sounds like, whose change is stood in for (0x180FC4); `fired_effects` has it



class Effect:
    """One that the ball's part for effects keeps by a name, with what is told to it."""

    def __init__(self):
        self.on = self.ends = self.restarts = 0
        self.emits, self.at, self.angles, self.fade = 1, floats_of(0, 0, 0), floats_of(0, 0, 0), ()
        self.held, item, table = (guest.allocate(0x200) for _ in range(3))
        uc.mem_write(self.held, bytes(0x200)), uc.mem_write(item, bytes(0x200)), uc.mem_write(table, bytes(0x200))
        guest.put(self.held, table), guest.put(self.held + 0x114, item), guest.put(item + 0x44, self.held)
        guest.put(self.held + 8, 0x0609F001)
        guest.put(table + 0x84, 0x57D560), guest.put(table + 8, 0x57D9B0, 0x57D998)

    def switch(self, on):
        if self.on != on:
            self.on, self.ends = on, 0
            uc.mem_write(self.held + 0xE5, bytes([on]))

    def end(self):
        self.ends = self.on or self.ends

    def restart(self):
        self.restarts += 1

    def move(self, to):
        if any(abs(real_of(new) - real_of(old)) > 0.001 for new, old in zip(to, self.at)):
            self.at = to

    def __str__(self):
        return "effect" + bits(self.on, self.emits, self.ends, self.restarts, *self.at, *self.angles, *self.fade)


def floats_of(*values):
    return struct.unpack(f"<{len(values)}I", struct.pack(f"<{len(values)}f", *values))


def real_of(word_):
    return struct.unpack("<f", struct.pack("<I", word_))[0]


EFFECTS = 0x474, 0x478, 0x47C, 0x480, 0x484, 0x488              # where the ball has their names
SPLASH = 0x74D568


def named_effect():
    """The one whose name is asked for, by where the ball has that; null: none is kept."""
    offset = guest.arg(1) - current.ball
    return current.effects[EFFECTS.index(offset)] if current.effects else None


def enables():
    its = named_effect()
    if its:
        its.switch(int(guest.arg(2) != 0))
        if guest.arg(3):
            its.restart()
    return 0


def activates():
    its = named_effect()
    if its:
        if guest.arg(2):
            its.switch(1)
        its.emits = int(guest.arg(2) != 0)
        if guest.arg(3):
            its.end()
    return 0


def fades():
    its = named_effect()
    if its:
        seconds, start, end = (uc.reg_read(guest.arm.UC_ARM_REG_S0 + i) for i in range(3))
        its.fade = (seconds, start, end) if seconds else ()
        if guest.arg(2):
            its.switch(1)
    return 0


def effect_at(at):
    return next(each for each in current.effects if each.held == at)


def tells(do, off=0):
    def told():
        do(effect_at(guest.arg(0) - off))
        return 0
    return told


def fires_one():
    at = guest.arg(1)
    name = {SPLASH: "oilcontact", current.ball + 0x48C: "fall", current.ball + 0x490: "oilimpact"}[at]
    current.fired.append(name + bits(*(uc.reg_read(guest.arm.UC_ARM_REG_S0 + i) for i in range(10))))
    found[f"times of {name}"] += 1
    return 0


SEEN = {0x1C5C40: enables, 0x17FF4C: activates, 0x202C0C: fades, 0x26A488: lambda: its.held if (its := named_effect()) else 0, 0x1A058C: fires_one, 0x57D560: tells(Effect.restart),
        0x577320: tells(lambda its: setattr(its, "emits", int(guest.arg(1) != 0))), 0x581C04: tells(lambda its: setattr(its, "emits", int(guest.arg(1) != 0)), 0x14),
        0x1B6054: tells(lambda its: its.switch(guest.arg(1))), 0x1B7394: tells(Effect.end, 0x14), 0x57D9B0: tells(lambda its: its.move(words(guest.arg(1), 3))),
        0x57D998: tells(lambda its: setattr(its, "angles", words(guest.arg(1), 3)))}


def shows_no_part(*_):
    """0x343240 to 0x343270: its model is told to look like the ball."""
    uc.reg_write(guest.arm.UC_ARM_REG_PC, 0x343274)


def shows_part(*_):
    """0x33E8EC to 0x33E908: its model is told to look like the Spider Ball, or no longer."""
    found["changes of its look"] += 1
    uc.reg_write(guest.arm.UC_ARM_REG_PC, 0x33E90C)


def samus_wanted():
    guest.CALLED[0x1A52D8] = to_samus
    guest.HOOKS[0x1A52D8] = uc.hook_add(guest.UC_HOOK_CODE, guest.at_call, begin=0x1A52D8, end=0x1A52D8)


def answers_nothing(*functions):
    if 0x343240 not in guest.HOOKS:
        for at, its in {0x33E8EC: shows_part, 0x343240: shows_no_part}.items():
            guest.HOOKS[at] = uc.hook_add(guest.UC_HOOK_CODE, its, begin=at, end=at)
        for at, its in SEEN.items():
            if at in guest.HOOKS:
                uc.hook_del(guest.HOOKS.pop(at))
            guest.CALLED[at] = its
            guest.HOOKS[at] = uc.hook_add(guest.UC_HOOK_CODE, guest.at_call, begin=at, end=at)
    for at in functions:
        guest.CALLED[at] = lambda: 0
        guest.HOOKS[at] = uc.hook_add(guest.UC_HOOK_CODE, guest.at_call, begin=at, end=at)


def changes(rng):
    """The ball in place of Samus, and she in its place, among drawn walls and in tight ones: where there is room, how they lie to each other, and all that
    both hold afterwards. No action has a tag, so not when she spins or hangs; and nobody is in a trigger."""
    guest.CALLED[0x1E1FF8], guest.CALLED[0x1EB828] = begins, lambda: 1      # and both are of a player's class
    uc.hook_del(guest.HOOKS.pop(0x1F2074))                      # the other modes answer for it
    uc.hook_add(guest.UC_HOOK_CODE, lets_play, begin=0x1E1470, end=0x1E1470)
    answers_nothing(0x1F2A60, 0x15CF18, *BALLS_LOOK)            # whether edges hold her; creatures hear where the player was put
    put_floats(0x791644, 42)                                    # the tunable "BFix position default tolerance"
    level = a_box(b"floor", b"GENERIC|ROTATING", 9000, 200)     # of the layer of what turns (+0x208), though it lies still
    cave = a_floor((-600, -300), (-600, 700), (-500, 700), (-500, 100), (0, 100), (0, 130), (100, 130), (200, 100), (330, 180), (400, 180), (400, 420), (300, 420),
                   (300, 440), (900, 440), (900, 700), (1000, 700), (1000, -300))
    low = [a_box(b"ceiling_%d" % i, b"GENERIC", 300, 200, 300 * i - 1200, 200 + high) for i, high in enumerate((70, 95, 120, 150, 168, 171, 175, 190, 230))]
    for turn in range(45):
        walls = [a_box(b"wall_%d" % i, b"GENERIC", rng.uniform(50, 200), rng.uniform(100, 900), rng.uniform(-1200, 1200), rng.uniform(-100, 500)) for i in range(8)]
        shelves = [a_box(b"shelf_%d" % i, b"GENERIC", rng.uniform(30, 90), 20, rng.uniform(-300, 300), rng.uniform(150, 500)) for i in range(9)]
        both = Both(a_file(*((level, *walls), (cave,), (level, *low), (level, *shelves))[turn % 4]), False)
        ball = a_file(a_circle(b"Character", rng.choice((40, 40, 38, 35)), rng.choice((0, 0, 0, 40, 6))))
        both.make(ball, player=BALL, scale=1, greatest=60)
        start(both, rng, (0, 300, 0))
        both.do("o", 0)
        both.do("C", 1)
        both.make(made_up_samus(), player=SAMUS, greatest=90)
        start(both, None, (rng.uniform(-500, 500), 300, 0), rng.choice((-1, 1)))
        for _ in range(rng.choice((0, 5, 12))):
            both.step()
        ball_plays = False
        for _ in range(14):
            place = floats(rng.uniform(-1250, 1250) if turn % 4 % 2 == 0 else rng.uniform(-480, 480), rng.choice((101, 101, 102, 104, 107, 130, 180, rng.uniform(90, 600))), 0)
            speed = floats(rng.choice((0, 0.05, -0.05, 300, -300)), rng.choice((0, 0, -300, 900)), 0)
            if ball_plays:
                both.do("C")
            both.do("p", more=place)
            both.do("v", more=speed)
            if ball_plays:
                both.do("3", rng.randrange(2), more=floats(0, -1, 0, 0, 0.5))
            both.do("O", rng.choice((1, 9, 0x209)), more=place)
            both.do("d", more=place + floats(rng.choice((5, 90, 400))))
            if ball_plays:
                both.do("C")
            bits_of = ball_plays | (rng.random() < 0.1) << 1 | rng.randrange(2) << 2 | (rng.random() < 0.3) << 3 | rng.randrange(2) << 4 | (rng.random() < 0.2) << 5 | rng.randrange(2) << 7
            bits_of |= rng.randrange(3) << 8
            wanted = (1 if ball_plays else 2) if rng.random() < 0.9 else rng.choice((1, 2))
            both.do("z", wanted | (rng.random() < 0.1) << 2, bits_of, floats(*(rng.uniform(20, 200) for _ in range(8))))
            ball_plays = both.original.ball_plays
            both.do("C")
            if ball_plays:
                both.step()
                found["steps of the ball on what turns"] += byte(both.original.moving + 0x208)
            both.do("C")
            for _ in range(0 if ball_plays else rng.choice((0, 0, 3))):
                both.step()
    if min(found[each] for each in ("room", "room, moved", "no room", "changes", "places with room for her", "came down on something")) < 20:
        raise SystemExit(f"not what was meant: {summary()}")
    return summary()


def begins_jump(*_):
    found["jumps"] += 1


def roll_about(both, rng, steps, through, spider=False, often=1):
    """What the ball hears and what is done to it before each step. `through`: 2, nothing stops it. `spider`: it has the Spider Ball, and its button is held most of the time.
    `often`: how much of what isn't its stick or that button."""
    move, look, pressed, held, released = 1, 2, 1, 2, 3
    pushes = (-1, 1, 0.05, -0.1, 0.1001, 0.3, -0.31, 0.5, 0.7, -0.71, 0.75, -0.75, 0.9, 0)
    now, button = {move: 0, look: 0}, False
    has = rng.choice((8, 8, 9, 9, 1)) | spider * 32
    both.do("I", has)
    holds = False
    for step in range(steps):
        what = rng.random() / often
        said = []
        if rng.random() < 0.02 * often:
            both.do("5", more=floats(rng.choice((-1, 1)) * rng.uniform(100, 700), rng.uniform(0, 900), 0))
            found["throws"] += 1
        elif rng.random() < 0.01 * often:
            both.do(rng.choice("67"))
        if rng.random() < 0.05 * often:
            turn = rng.choice((0, math.pi / 4, math.pi / 2, math.pi, -math.pi / 2, rng.uniform(-4, 4)))   # how what holds it lies, now and then
            both.do("8", rng.random() < 0.5, found["bombs"] % 5 == 4, more=floats(rng.choice((0, 0, 20, -20, 21, -30, 60, -90)), rng.choice((-13, -13, -13, -90, 30, 0)), rng.choice((0, 50)), -math.sin(turn), -math.cos(turn), 0))
            found["bombs"] += 1
        for action in (move, look):
            if now[action] and rng.random() < 0.15:
                now[action] = 0
                said.append((action, released, 0))
            elif not now[action] and rng.random() < 0.3:
                now[action] = rng.choice(pushes)
                said += [(action, pressed, now[action])] * (rng.random() < 0.9) + [(action, held, now[action])] * (rng.random() < 0.9)
            elif now[action]:
                now[action] = rng.choice(pushes) if rng.random() < 0.2 else now[action]
                said.append((action, held, now[action]))
        if button and rng.random() < 0.15:
            button = False
            said.insert(rng.randrange(len(said) + 1), (0x20, released, 0))
        elif button:
            said.insert(rng.randrange(len(said) + 1), (0x20, held, 1))
        elif rng.random() < 0.12 * often:
            button = True
            said += [(0x20, pressed, 1)] + [(0x20, held, 1)] * (rng.random() < 0.9)
        if spider:
            if holds and rng.random() < 0.03:
                holds = False
                said.insert(rng.randrange(len(said) + 1), (0x40, released, 0))
            elif holds:
                said.insert(rng.randrange(len(said) + 1), (0x40, held, 1))
            elif rng.random() < 0.4:
                holds = True
                said += [(0x40, pressed, 1)] * (rng.random() < 0.9) + [(0x40, held, 1)] * (rng.random() < 0.9)
            if rng.random() < 0.02 * often:
                both.do("I", has ^ rng.choice((0, 0, 32)), rng.random() < 0.2)
        if rng.random() < 0.02:
            said.insert(rng.randrange(len(said) + 1), (0x4000, pressed, 0))
        if said and rng.random() < 0.95:
            both.do("1", len(said), more=b"".join(struct.pack("<2If", *each) for each in said))
        if what < 0.04:
            both.do("3", through | rng.randrange(2) | (rng.random() < 0.3) << 2, more=floats(*(rng.choice((0, 0.05, 0.2)) for _ in range(5))))
        elif what < 0.08:
            forced = rng.randrange(2)
            both.do("2", forced, more=floats(rng.choice(pushes), rng.choice(pushes)) if forced else floats(0, 0))
        elif what < 0.1:
            both.do("4", rng.randrange(2))
        elif what < 0.13:
            both.do("v", more=floats(rng.uniform(-900, 900), rng.choice((0, 0, 700, 2500, -12000)), 0))
        elif what < 0.15:
            both.do("o", 0)
            if not through or rng.random() < 0.8:   # out of the space, 0x338B0C, the Spider Ball's, would put the collider where the ball is as it lands
                both.do("o", 1)
        elif what < 0.16:
            both.do(*rng.choice(("s", ("k", 0), ("k", 1), ("k", 2))))
        elif what < 0.17:
            both.do("w", rng.random() < 0.8, 0, floats(rng.choice((-1, 1)), 0, 0, rng.choice((-1, 1)), 0, 0, rng.random(), rng.uniform(-90, 90), 0, 0, rng.uniform(-0.1, 0.3)))
        yield step


def in_water(rng):
    """The ball and Samus, slowed now and then."""
    global wet
    wet = random.Random("wet")
    answers_nothing(0x15CF18)                                   # creatures hear where the one who plays was put
    rolls(rng, 40)
    samus_falls(rng)
    for each in ("times slowed", "times another is slowed", "times in the usual time"):
        if found[each] < 20:
            raise SystemExit(f"hardly {each}: {summary()}")
    return summary()


def rolls(rng, turns=60):
    """The ball on floors and slopes and in the air, by all that its stick may say, where nothing stops it."""
    samus_wanted()
    answers_nothing(*BALLS_LOOK)
    uc.hook_add(guest.UC_HOOK_CODE, begins_jump, begin=0x342E78, end=0x342E78)
    for turn in range(turns):
        rise = rng.choice((0, 0, 20, -90, 300, -300, 900))
        ground = a_floor((-9000, -900), (-9000, 100 + abs(rise)), (-300, 100 + abs(rise)), (300, 100 + abs(rise) + rise), (9000, 100 + abs(rise) + rise), (9000, -900))
        both = Both(a_file(a_box(b"floor", b"GENERIC", 9000, 200)) if turn % 3 == 0 else a_file(ground), False)
        radius, middle = rng.choice(((40, 0), (40, 0), (40, 0), (35, 46), (45, 45)))
        ball = a_file(a_circle(b"Character", radius, middle))
        both.make(ball, player=BALL, greatest=rng.choice((60, 38, 90)), follows=turn % 5 > 0)
        x = rng.uniform(-280, 280)
        start(both, rng, (x, (100 if turn % 3 == 0 else 100 + abs(rise) + rise * (x + 300) / 600) + radius - middle + rng.choice((1, 1, 5, 200)), 0), rng.choice((-1, 1)))
        both.do("3", 2, more=floats(0, -1, 0, 0, 0))
        for step in roll_about(both, rng, 50, 2):
            if turn % 4 == 3 and step in (10, 35):
                both.do("!", int(step == 10), more=floats(turn / turns))
            both.step(rng.choice((1 / 30, 1 / 30, 1 / 60)))
            moving = both.original.moving
            found["steps with the stick to a side"] += real(moving + 0x2BC) > 0
            found["steps at full speed"] += abs(real(moving + 0x128)) >= 560
            found["steps on the way up without the button"] += byte(moving + 0x2E9) and not byte(moving + 0x2EA) and real(moving + 0x12C) > 0
            found["steps in which it rises off a wall"] += byte(moving + 0x4D0)
            found["balls on slopes"] += bool(step == 0 and byte(moving + 0x1B0) and rise and turn % 3)
    if min(found[each] for each in ("steps with the stick to a side", "steps at full speed", "steps in which it rises off a wall", "bombs that throw it up", "bombs that throw it not upward", "bombs that throw it down", "bombs that throw it aside", "on ground", "in the air", "balls on slopes", "throws", "jumps", "steps on the way up without the button", "times it was to be Samus")) < 5:
        raise SystemExit(f"not what was meant: {summary()}")
    return summary()


def rolls_in_level(rng):
    """The ball between walls, up and down steps and slopes, under low ceilings, through what only it fits through, along creatures, and over blocks that give way."""
    samus_wanted()
    answers_nothing(*BALLS_LOOK)
    uc.hook_add(guest.UC_HOOK_CODE, begins_jump, begin=0x342E78, end=0x342E78)
    blocks = with_blocks()

    def comes_by(what):
        def count(*_):
            found[what] += 1
        return count
    paths = {0x342974: "falls into gaps", 0x343150: "landings", 0x337A2C: "touches", 0x2B3654: "blocks under it", 0x34276C - 0x10: "edges rolled off"}
    for at, what in paths.items():
        uc.hook_add(guest.UC_HOOK_CODE, comes_by(what), begin=at, end=at)
    level = a_box(b"floor", b"GENERIC", 9000, 200)
    cave = a_floor((-600, -300), (-600, 700), (-500, 700), (-500, 100), (0, 100), (0, 130), (100, 130), (200, 100), (330, 180), (400, 180), (400, 420), (300, 420),
                   (300, 440), (900, 440), (900, 700), (1000, 700), (1000, -300))
    for turn in range(80):
        steps = [a_box(b"step_%d" % i, b"GENERIC", rng.uniform(40, 200), rng.choice((10, 20, 38, 60, 120)), rng.uniform(-400, 400), rng.uniform(95, 130)) for i in range(5)]
        low = [a_box(b"ceiling_%d" % i, b"GENERIC", 200, 100, 200 * i - 400, 150 + rng.choice((79, 81, 85, 100, 160))) for i in range(5)]
        shelves = [a_box(b"shelf_%d" % i, b"GENERIC", rng.uniform(30, 160), 20, rng.uniform(-300, 300), rng.uniform(150, 500)) for i in range(9)]
        crowd = [a_box(b"creature_%d" % i, b"CHARACTER_ENEMY", 80, 80, 250 * i - 300, 140) for i in range(3)]
        gaps = [a_box(b"part_%d" % i, b"GENERIC", 200, 60, (200 + wide) * i - 500, 300) for wide in (rng.choice((78, 82, 100, 130)),) for i in range(5)]
        both = Both(a_file(*((level, *steps), (cave,), (level, *low), (level, *shelves), (level, *crowd), (level, *gaps), (level, *gaps), (a_box(b"floor", b"GENERIC", 9000, 200, 0, -500),))[turn % 8]), False)
        radius, middle = rng.choice(((40, 0), (40, 0), (40, 0), (35, 46)))
        both.make(a_file(a_circle(b"Character", radius, middle)), player=BALL, greatest=rng.choice((60, 38, 90)), follows=turn % 5 > 0)
        x, y = rng.uniform(-280, 280), rng.choice((101, 101, 140, 300, 520))
        if turn % 8 in (5, 6):
            y = 331
        if turn % 8 == 7:                                         # blocks from -300 to 400, up to 200 high, some of which hold
            cells = [((100.0 * i - 300, 100.0), rng.choice((b"weight", b"weight", b"bomb"))) for i in range(7)]
            file = blocks.written([(len(cells), 1, [(kind, [((*at, 0.0), 0, 0.0, b"", b"")]) for at, kind in cells])], [(b"bg_all", [0])])
            both.do("Q", len(file), more=file)
            y = rng.choice((155, 180, 300))
        start(both, rng, (x, y + radius - middle, 0), rng.choice((-1, 1)))
        both.do("3", 0, more=floats(0, -1, 0, 0, 0))
        for step in roll_about(both, rng, 60, 0):
            if turn % 8 == 7 and rng.random() < 0.06:
                both.do("X", more=floats(rng.choice((1, 1, 0.1))))
            if turn % 8 == 7 and step % 17 == 16:
                both.do("R")
            both.step(rng.choice((1 / 30, 1 / 30, 1 / 60)))
    if min(found[each] for each in (*paths.values(), "on ground", "in the air", "crushing", "throws", "jumps", "times it was to be Samus")) < 5:
        raise SystemExit(f"not what was meant: {summary()}")
    return summary()


def in_levels(rng):
    import colliders
    files = sorted(colliders.of_the_dump(), key=lambda data: (len(data), data))
    walls = [data for data in files if b"collision\0" in data and shapes.POLYGONS in data][-5:]
    ones = [data for data in files if data.find(b"Character\0") > 0 and shapes.POLYGONS not in data]
    samus = [data for data in ones if b"CAPSULE2D" in data]
    for data in walls:
        both = Both(data, True)
        found["levels"] += 1
        level = next(each for each in both.original.colliders if space.said(each + 0x28) == "collision")
        points = [struct.unpack("<2f", uc.mem_read(corner, 8)) for polygon in space.rows(word(level + 0x74) + 0x44, 0x30) for corner in space.rows(polygon, 0xC)]
        dx, dy = real(level + 0x40), real(level + 0x50)
        for turn, its in enumerate(samus + rng.sample(ones, 6)):
            both = Both(data, True)
            both.make(its, player=turn % 2, follows=turn % 3 > 0, friction=rng.choice((0, 0, 2)), scale=rng.choice((1, 1, 1.1)))
            x, y = rng.choice(points)
            start(both, rng, (x + dx + rng.uniform(-200, 200), y + dy + rng.uniform(50, 400), 0), rng.choice((-1, 1)))
            found["characters"] += 1
            a_while(both, rng, 60, (rng.uniform(-600, 600), 0, 0))
    return summary()


HERS = 40, 90, 50                                               # made up: her capsule's radius, its length on the ground and in the air


def a_capsule(name, radius, length, y, layer=b"NONE"):
    return name + b"\0\0\0" + layer + b"\0\1CAPSULE2D\0" + floats(0, y, 0, radius, length)


def a_circle(name, radius, y):
    """The ball's shape, in the game's own file around its place: with any but a circle the original reads through null as it finds a floor of lines."""
    return name + b"\0\0\0NONE\0\1CIRCLE\0" + floats(0, y, 0, radius)


def a_wheel(name, radius, x, y, layer):
    return name + b"\0\0\0" + layer + b"\0\1CIRCLE\0" + floats(x, y, 0, radius)


def made_up_samus(*more):
    radius, length, short = HERS
    high = length / 2 + radius
    return a_file(a_capsule(b"Character", radius, length, high), a_capsule(b"CharacterNotSupported", radius, short, length + radius - short / 2),
                  a_box(b"Left", b"HITTABLE_PLAYER", 40, 40, -60, 100), a_box(b"Stand Collider", b"GENERIC", 40, 40, 60, 100), *more)


def a_floor(*corners, name=b"floor", layer=b"GENERIC", surface=0):
    """One of polygons, closed, its corners in the order that has the ground outside of it."""
    xs, ys = zip(*corners)
    box = floats(min(xs), min(ys), max(xs), max(ys))
    each_of = surface if isinstance(surface, list) else [surface] * len(corners)
    data = struct.pack("<IIf?", 1, len(corners), 7, True) + b"".join(struct.pack("<2fI", *each, its) for each, its in zip(corners, each_of)) + box + box + b"\0"
    return name + b"\0\0\0" + layer + b"\0\1POLYCOLLECTION2D\0" + floats(0, 0, 0) + data


def dropped(walls, place, steps=40, speed=ZERO, data=None, in_use=False, scale=1, change=None):
    """Samus let go there."""
    both = Both(walls, in_use)
    both.make(data or made_up_samus(), player=SAMUS, scale=scale, greatest=90, follows=1)
    start(both, None, place)
    both.do("v", more=floats(*speed))
    for step in range(steps):
        if change:
            change(both, step)
        both.step()
    found["drops"] += 1
    return both


def stick(x, length=1, y=0):
    return floats(x, y, length)


def jumps(rng):
    def change(both, step):
        if step % 9 == 2:
            both.do("v", more=floats(rng.choice((0, 300, -500, 900, -900)), rng.choice((400, 900, 1500, 2085)), 0))
    return change


def samus_falls(rng):
    level = a_box(b"floor", b"GENERIC", 9000, 200)
    for high in (100, 100.5, 101, 130, 400, 2500):
        dropped(a_file(level), (3, high, 0), 45 if high > 1000 else 25)
    for speed in ((400, 0, 0), (-250, 900, 0), (0, 2500, 0), (30, -3000, 0)):
        dropped(a_file(level), (0, 300, 0), 50, speed)
    for rise in (-300, -90, -20, 20, 90, 300, 900):                      # slopes, from nearly level to too steep to stand on
        slope = a_floor((-500, 0), (-500, 100 + abs(rise)), (0, 100 + abs(rise)), (300, 100 + abs(rise) + rise), (900, 100 + abs(rise) + rise), (900, 0))
        for x in (-20, 5, 150, 290):
            dropped(a_file(slope), (x, 500 + abs(rise) + rng.uniform(0, 90), 0), 30, (rng.choice((0, 0, 300, -300)), 0, 0))
    ledge = a_box(b"ledge", b"GENERIC", 400, 200)
    for x in (150, 185, 195, 205, 225, 239, 241):
        dropped(a_file(ledge, a_box(b"floor", b"GENERIC", 9000, 100, 0, -400)), (x, 180, 0), 30)
    for wide in (50, 70, 100, 139, 150, 200):                            # a little push toward the other side of a gap, for as long as she is on the ground
        gap = a_file(a_box(b"one", b"GENERIC", 1800, 200, -900 - wide / 2), a_box(b"other", b"GENERIC", 1800, 200, 900 + wide / 2, rng.choice((0, 3, -3, 6))))
        for speed in (90, -300, 600):
            def pushed(both, step):
                if byte(both.original.moving + 0x1B0):
                    both.do("S", more=stick(1, 0.5))
                    both.do("w", 1, 0, floats(1, 0, 0, 1, 0, 0, 0, 0, 0, 0, rng.choice((0.1, 0.5))))
                    both.do("v", more=floats(speed, 1, 0))
            dropped(gap, (-math.copysign(wide / 2 + 60, speed), 100, 0), 30, change=pushed)
    for wide in (85, 100, 125, 139, 160):                                 # as if she had walked over the edge: put past it from where she stands
        gap = a_file(a_box(b"one", b"GENERIC", 1800, 200, -900 - wide / 2), a_box(b"other", b"GENERIC", 1800, 200, 900 + wide / 2))
        for past in (10, 30, 41):
            def walked(both, step):
                if step == 3:
                    both.do("v", more=floats(600, 0, 0))
                    both.do("p", more=floats(past - wide / 2, 100, 0))
            dropped(gap, (-wide / 2 - 2, 100, 0), 12, change=walked)
    for high in (131, 140, 150, 167, 169, 171, 200):                     # under a ceiling that low, where in the air she is short enough
        for up in (0.5, 8):
            def under(both, step):
                if step == 2:                                            # only once she left the ground is she shorter
                    both.do("v", more=floats(0, 400, 0))
                if step == 4:
                    both.do("p", more=floats(rng.choice((0, 420)), 60 + up, 0))
            dropped(a_file(level, a_box(b"ceiling", b"GENERIC", 900, 200, 0, 200 + high)), (-900, 100, 0), 12, change=under)
            # The same on a creature, alive or frozen: then it may be that she can't stand.
            its_layer = (b"CHARACTER_ENEMY|GENERIC", b"CHARACTER_FROZEN|GENERIC")[up > 1]
            dropped(a_file(a_box(b"floor", b"GENERIC", 1000, 200, -950), a_box(b"beast", its_layer, 900, 200, 0, 0), a_box(b"ceiling", b"GENERIC", 900, 200, 0, 200 + high)),
                    (-900, 100, 0), 16, change=under)

    for side in (1, -1):                                                 # down a wall with gaps, pressed against it, to the floor
        def presses(both, step):
            both.do("v", more=floats(300 * side, -200, 0))
        blocks = [a_box(b"block_%d" % i, b"GENERIC", 100, 28, 100 * side, 100 + 30 * i) for i in range(12)]
        dropped(a_file(level, *blocks), (0, 180, 0), 18, change=presses)

    steps = [a_box(b"step_%d" % i, b"GENERIC", 90, 200, 45 + 90 * i, (0, 0, 20, 20, 60, 60)[i]) for i in range(6)]
    cave = a_floor((-600, -300), (-600, 700), (-500, 700), (-500, 100), (0, 100), (0, 130), (100, 130), (200, 100), (330, 180), (400, 180), (400, 420), (300, 420),
                   (300, 440), (900, 440), (900, 700), (1000, 700), (1000, -300))
    for turn in range(6):
        dropped(a_file(a_box(b"floor", b"GENERIC", 900, 200, -450), *steps, a_box(b"ceiling", b"GENERIC", 3000, 100, 0, 480), a_box(b"block", b"GENERIC", 60, 60, 200, 340),
                       a_box(b"wall", b"GENERIC", 100, 300, 640), a_box(b"upper", b"GENERIC", 100, 300, 640, 310)), (rng.uniform(-90, 500), 180, 0), 60, change=jumps(rng))
        dropped(a_file(cave), (rng.uniform(-450, 200), 180, 0), 60, change=jumps(rng))
        shelves = [a_box(b"shelf_%d" % i, b"GENERIC", 60, 10, rng.uniform(-300, 300), rng.uniform(250, 500)) for i in range(5)]
        dropped(a_file(level, *shelves), (rng.uniform(-300, 300), 600, 0), 60, change=jumps(rng))

    def with_all(both, step):
        if step % 5 == 0:
            both.do("r", more=floats(*(rng.uniform(0, 4) for _ in range(2)), rng.choice((-1, 0.1, 0.5)), rng.choice((-1, 0, 9)), rng.choice((-1, 0, 9)), rng.choice((0, 0.2))))
            both.do("v", more=floats(rng.uniform(-900, 900), rng.choice((0, 900, 1700)), 0))
        if step % 7 == 6:
            both.do("S", more=stick(rng.choice((-1, 0.0005, 0, 0.7, 1)), rng.choice((1, 1, 0.99))))
            both.do("w", rng.random() < 0.8, 0, floats(rng.choice((-1, 1)), 0, 0, 1, 0, 0, rng.choice((0, 1)), 0, 0, 0, rng.choice((0, 0.3))))
    walls = [a_box(b"wall_%d" % i, b"GENERIC", rng.uniform(50, 200), rng.uniform(100, 900), rng.uniform(-1500, 1500), rng.uniform(-100, 500)) for i in range(8)]
    for scale in (1, 1.25, 1, 1):
        dropped(a_file(level, *walls), (rng.uniform(-900, 900), 900, 0), 60, change=with_all, scale=scale)

    def in_wind(both, step):
        with_all(both, step)
        if step % 20 == 5 or step == 69:
            both.do("!", int(step not in (45, 69)), more=floats(rng.uniform(0, 3)))   # and no longer, for the next one
    for slope in (0, 0, 60, -60):
        hill = a_floor((-9000, -900), (-9000, 200), (-300, 200), (300, 200 + slope), (9000, 200 + slope), (9000, -900))
        dropped(a_file(hill, *walls), (rng.uniform(-900, 900), 400, 0), 70, change=in_wind)
    return summary()


def starts(rng):
    """At start points above a floor, in it, far above it and over nothing, by the flags of the point; then she falls from there."""
    ground = a_file(a_box(b"floor", b"GENERIC", 900, 200), a_box(b"step", b"PLAYER_COLLISIONS", 200, 100, 300, 150), a_box(b"low", b"CHARACTER_ENEMY", 200, 20, -300, 110),
                    a_floor((1000, 0), (1000, 300), (1200, 400), (1500, 300), (1500, 0), name=b"hill"))
    for turn in range(60):
        both = Both(ground, False)
        both.make(made_up_samus(), player=SAMUS, greatest=90, follows=turn % 4 > 0)
        start(both, None, (0, 101, 0), rng.choice((-1, 1)))
        for _ in range(turn % 3):
            both.step()
        texts = b"".join(rng.choice((b"", b"Current.OnStart", b"x")) + b"\0" for _ in range(rng.choice((1, 2, 2, 2))))
        params = texts + bytes(rng.randrange(2) for _ in range(rng.choice((0, 1, 2, 3, 3)) if texts.count(b"\0") > 1 else 0))
        x = rng.choice((0, 0, 300, 300, -300, 449.5, 460, 1200, rng.uniform(-900, 1600)))
        place = (x, rng.choice((100, 130, 260, 900, 1099, 1101, 5000, 50)), rng.choice((0, 0, 40)))
        angles = (0, rng.choice((math.pi / 2, -math.pi / 2, 0, -0.0, 1e-9, math.nan if turn == 7 else 1)), 0)
        both.do("j" if turn % 5 == 4 else "J", len(params), rng.choice((1, 9, 9, 0x41, 0)), floats(*place, *angles, rng.choice((0, 0, 72.5, -3))) + params)
        for _ in range(8):
            both.step()
        found["starts"] += 1
    return summary()


def samus_in_levels(rng):
    files = sorted(colliders.of_the_dump(), key=lambda data: (len(data), data))
    walls = [data for data in files if b"collision\0" in data and shapes.POLYGONS in data][-4:]
    hers = [data for data in files if b"CharacterNotSupported\0" in data and b"CAPSULE2D" in data]
    found["of her files"] = len(hers)
    for data in walls:
        both = Both(data, True)
        found["levels"] += 1
        level = next(each for each in both.original.colliders if space.said(each + 0x28) == "collision")
        points = [struct.unpack("<2f", uc.mem_read(corner, 8)) for polygon in space.rows(word(level + 0x74) + 0x44, 0x30) for corner in space.rows(polygon, 0xC)]
        dx, dy = real(level + 0x40), real(level + 0x50)
        for turn in range(12):
            x, y = rng.choice(points)
            dropped(data, (x + dx + rng.uniform(-150, 150), y + dy + rng.choice((1, 30, 200, 600)), 0), 35, (rng.choice((0, 0, 200, -400)), 0, 0), hers[turn % len(hers)], True,
                    change=jumps(rng) if turn % 2 else None)
    return summary()


def with_blocks():
    """From now on the original has the blocks of a level, too."""
    before, breaks_with = guest.CALLED[0x1EB828], set()
    import blocks

    def of_blocks():
        return int(guest.arg(1) == 0x798340 and guest.arg(0) in blocks.groups() or guest.arg(0) in breaks_with or before())
    for at in {*blocks.HOOKED, 0x12091C} & {*guest.HOOKS}:         # blocks.py hooks them once more; and one that is the original's own here
        uc.hook_del(guest.HOOKS.pop(at))
    guest.CALLED[0x1EB828], guest.CALLED[0x1ED38C] = of_blocks, lambda: 0

    def changes(*_):
        """Of what is seen and heard of a change only that a number is drawn for its sound."""
        was, now, quiet = (guest.arg(i) for i in (1, 2, 3))
        if now and not quiet and not (was == 2 and now != 1):         # 0 covered, 1 standing, 2 broken
            uc.reg_write(guest.arm.UC_ARM_REG_PC, 0x103580 | 1)

    guest.CALLED[0x180FC4] = lambda: 0                              # whose hook is the first of the two
    uc.hook_add(guest.UC_HOOK_CODE, changes, begin=0x180FC4, end=0x180FC4)

    class WithBlocks(Original):
        blocks = 0

        def do(self, what, a, b, more):
            if what == "Q":
                self.blocks = blocks.BLOCKS = self.game + 0x13D0
                blocks.names()
                guest.call(0x12195C, self.blocks)
                guest.put(self.game + 0x145C, self.room("models", 0x24))
                guest.load(more)
                guest.call(0x14B6DC, self.at, guest.new_name(guest.ARGUMENTS, b"level"), self.blocks)
                for _ in range(2):                                # the second turns what the first found
                    guest.call(0x188D74, self.blocks, guest.new_name(guest.ARGUMENTS, b"bg_all"), 1)
            elif what == "X":
                uc.mem_write(blocks.SPEED, more)
            elif what == "}":                                     # her gun part, which is asked what she breaks (0x5B3048)
                gun = word(self.entity + 0x1A4) or self.room("gun", 0x178)
                guest.put(self.entity + 0x1A4, gun)
                guest.put(gun, 0x6D28C0)
                uc.mem_write(gun + 0x150, bytes([a]))
                breaks_with.clear()
                breaks_with.add(gun)
            elif what == "T":                                     # it wants a player who lives
                handle, life = self.room("handle", 0x10), self.room("life", 0x60)
                guest.put(handle + 8, self.entity)
                guest.put(self.entity + 0x12C, life)
                guest.put(self.game + 0xFC, handle)
                uc.reg_write(guest.arm.UC_ARM_REG_S0, struct.unpack("<I", more)[0])
                guest.call(0x1218EC, self.blocks)
                guest.put(self.game + 0xFC, 0)
                guest.put(self.entity + 0x12C, 0)
            elif what == "R":
                for group in blocks.groups():
                    for i in range(word(group + 0x38)):
                        if byte(word(group + 0x3C) + 0x50 * i + 0x38) == 2:
                            guest.call(0x15D7AC, word(group + 0x3C) + 0x50 * i, 1, 0)
            else:
                return super().do(what, a, b, more)
            return self.lines()

        def lines(self):
            lines = [*super().lines()]
            last = next((i for i, each in enumerate(lines) if each.startswith("actions ")), len(lines))
            lines, after = lines[:last], lines[last:]
            for group in blocks.groups() if self.blocks else ():
                every = [words(word(group + 0x3C) + 0x50 * i, 20) for i in range(word(group + 0x38))]
                lines.append(f"blocks {word(group + 8)}" + bits(*(each for one in every for each in ((one[1] & 0x3FF) >> 5, one[14] & 0xFF, one[4], one[15], one[16])))
                             + f" walls {len(space.rows(word(group + 0xA4) + 0x44, 0x30))}")
            return lines + after

    globals()["Original"] = WithBlocks
    return blocks


def samus_on_blocks(rng):
    """She falls on blocks of every kind, stands, walks, runs and is thrown over them, at any speed of time, and the broken ones are put back (0x15D7AC).
    The blocks are the original's own, less what blocks.py names, and they have no models. That they come back by themselves is blocks.py's."""
    blocks = with_blocks()

    def comes_by(at, what):
        def count(*_):
            found[what] += at != 0x2C54A8 or uc.reg_read(guest.R[0]) == 1
        return count
    paths = {0x2CA250: "stood on", 0x2DEAD4: "stood on at a gap", 0x2CA28C: "drops", 0x2CB42C: "times no ground", 0x2C942C: "touches that don't slow her", 0x2C54A8: "jumps refused"}
    for at, what in paths.items():
        uc.hook_add(guest.UC_HOOK_CODE, comes_by(at, what), begin=at, end=at)

    level = a_box(b"floor", b"GENERIC", 9000, 200, 0, -500)
    ledges = [a_box(b"left", b"GENERIC", 900, 200, -450, 0), a_box(b"right", b"GENERIC", 900, 200, 850, 0)]   # up to 100 high, and from 0 to 400 the blocks

    def on(cells, place, steps, how, speed=ZERO, walls=(level, *ledges)):
        both = Both(a_file(*walls), False)
        both.make(made_up_samus(), player=SAMUS, greatest=90, follows=1)
        file = blocks.written([(len(cells), 1, [(kind, [((*at, 0.0), 0, 0.0, b"", b"")]) for at, kind in cells])], [(b"bg_all", [0])])
        both.do("Q", len(file), more=file)
        start(both, None, place)
        both.do("v", more=floats(*speed))
        states = set()
        for step in range(steps):
            how(both, step)
            if step % 17 == 16:
                both.do("R")
            both.do("T", more=floats(1 / 30))
            both.step()
            group, = blocks.groups()
            now = [word(word(group + 0x3C) + 0x50 * i + 0x38) & 0xFF for i in range(len(cells))]
            for (_, kind), state in zip(cells, now):
                found[f"steps with a {kind.decode()} block broken"] += state == 2
            states.add(tuple(now))
            found["steps on slow blocks"] += name_of(behind(word(both.original.moving + 0xA0))) not in ("none", "floor", "left", "right")
        found["runs"] += 1
        return states

    row = lambda kinds, y=0.0: [((100.0 * i, y), kind) for i, kind in enumerate(kinds)]  # noqa: E731
    weight, held = b"weight", b"bomb"
    nothing = lambda both, step: None  # noqa: E731

    def goes(x, by=600):
        def how(both, _):
            if byte(both.original.moving + 0x1B0):
                both.do("S", more=stick(x))
                both.do("w", 1, 0, floats(x, 0, 0, x, 0, 0, 1, 0, 0, 0, 0))
                both.do("v", more=floats(x * by, 0, 0))
        return how

    for x in (50, 99, 100, 101, 140, 200, 0.5):                       # falling on one, on the line between two, and on one that holds beside it
        for kinds in ((weight,) * 4, (weight, held, weight, held)):
            on(row(kinds), (x, 160, 0), 30, nothing)
    on(row((weight,) * 4), (250, 400, 0), 30, nothing, (0, -900, 0))
    on(row((weight,) * 4) + row((weight,) * 4, y=-100.0), (150, 300, 0), 30, nothing)
    for x, side in ((-60, 1), (460, -1)):                             # over them from a ledge, slow and fast
        for by in (90, 300, 900):
            on(row((weight,) * 4), (x, 101, 0), 40, goes(side, by))
            on(row((held, weight, held, weight)), (x, 101, 0), 40, goes(side, by))

    def slowly(both, step):                                           # they hold for a while, and then time is itself again
        if step in (0, 14, 22):
            both.do("X", more=floats((0.1, 1, 0.25)[(0, 14, 22).index(step)]))
    for x in (50, 100, 230):
        on(row((weight,) * 4), (x, 130, 0), 40, slowly)
        on(row((weight, held) * 2), (x, 130, 0), 40, slowly)

    def slow_and_long(both, step):
        if step in (0, 60):
            both.do("X", more=floats(0.1 if step == 0 else 1))
    on(row((weight,) * 4), (50, 110, 0), 80, slow_and_long)           # until they break by themselves

    def jumps_off(both, step):                                        # with the button just as it no longer holds: she doesn't
        slowly(both, step)
        both.do("B", step == 14)
    for x in (50, 100, 180):
        on(row((weight,) * 4), (x, 101, 0), 40, jumps_off)

    for wide in (1, 2):                                               # as wide as a gap that pulls her in, with hers beside it
        cells = [((100.0 * i, 0.0), weight) for i in range(wide)]
        near = [a_box(b"left", b"GENERIC", 900, 200, -450, 0), a_box(b"right", b"GENERIC", 900, 200, 450 + 100 * wide, 0)]
        for speed in (90, 600):
            for turn in (slowly, nothing):
                def both_of(both, step, turn=turn, speed=speed):
                    turn(both, step)
                    goes(1, speed)(both, step)
                on(cells, (-30, 101, 0), 40, both_of, walls=(level, *near))
                on(cells, (50, 130, 0), 40, turn, walls=(level, *near))

    for turn in range(10):                                            # anyhow
        cells = [((100.0 * x, 100.0 * y), rng.choice((weight, weight, held))) for x in range(5) for y in range(3) if rng.random() < 0.7]
        def anyhow(both, step):
            if step % 9 == 2:
                both.do("v", more=floats(rng.choice((0, 300, -500, 900, -900)), rng.choice((400, 900, 1500, -900)), 0))
            if step % 13 == 5:
                both.do("X", more=floats(rng.choice((1, 1, 0.1))))
        on(cells or row((weight,)), (rng.uniform(-50, 550), 420, 0), 60, anyhow, walls=(level, a_box(b"left", b"GENERIC", 100, 900, -100, 0), a_box(b"right", b"GENERIC", 100, 900, 600, 0)))
    if found["steps with a bomb block broken"] or not all(found[what] for what in ("steps with a weight block broken", "steps on slow blocks", *paths.values())):
        raise SystemExit(f"not what was meant: {summary()}")
    return summary()


def breaks_blocks(rng):
    """The Screw Attack goes on and off as she falls, walks, runs and is thrown into blocks of every kind, from above, below and the sides (0x34CEB4, 0x5B3070)."""
    blocks = with_blocks()
    broken, whole = collections.Counter(), collections.Counter()

    def one(what):
        return lambda *_: found.update([what])
    for at, what in {0x34CF1C: "blocks that she broke", 0x2C9430: "touches that might not slow her"}.items():
        uc.hook_add(guest.UC_HOOK_CODE, one(what), begin=at, end=at)
    level = a_box(b"floor", b"GENERIC", 9000, 200, 0, -500)
    sides = [a_box(b"left", b"GENERIC", 100, 1400, -200, 200), a_box(b"right", b"GENERIC", 100, 1400, 800, 200)]
    for turn in range(60):
        both = Both(a_file(level, *sides), False)
        both.make(made_up_samus(), player=SAMUS, greatest=90, follows=1)
        some = blocks.KINDS[:9] if turn % 3 else [b"screw_attack", b"power_beam", b"undefined", b"weight"]
        cells = [((100.0 * x, 100.0 * y), rng.choice(some)) for x in range(6) for y in range(6) if (y == 0 or rng.random() < 0.35)]
        file = blocks.written([(len(cells), 1, [(kind, [((*at, 0.0), 0, 0.0, b"", b"")]) for at, kind in cells])], [(b"bg_all", [0])])
        both.do("Q", len(file), more=file)
        start(both, rng, (rng.uniform(-50, 650), rng.choice((720, 720, -250)), 0), rng.choice((-1, 1)))
        both.do("}", 1)
        on = True
        for step in range(70):
            if rng.random() < 0.08:
                on = not on
                both.do("}", int(on))
            if step % 9 == 2:
                both.do("v", more=floats(rng.choice((0, 300, -500, 900, -900)), rng.choice((0, 400, 900, 1500, -900)), 0))
            if step % 11 == 5:
                x = rng.choice((-1, 0, 1))
                both.do("S", more=stick(x))
            if step % 13 == 5:
                both.do("X", more=floats(rng.choice((1, 1, 0.1))))
            if step % 23 == 22:
                both.do("R")
            group, = blocks.groups()
            state = lambda: [word(word(group + 0x3C) + 0x50 * i + 0x38) & 0xFF for i in range(len(cells))]  # noqa: E731
            before = state()
            both.do("T", more=floats(1 / 30))
            then = found["blocks that she broke"]
            both.step()
            now = state()
            if found["blocks that she broke"] > then:
                broken.update(kind for (_, kind), was, is_now in zip(cells, before, now) if was != 2 and is_now == 2)
            elif not on:
                whole.update(kind for (_, kind), was, is_now in zip(cells, before, now) if was != 2 and is_now == 2)
        found["runs"] += 1
    found.update({f"{kind.decode()} broken": count for kind, count in broken.items()})
    if not all(broken[kind] for kind in (b"screw_attack", b"power_beam", b"undefined")) or {*broken} - {b"screw_attack", b"power_beam", b"undefined", b"weight"} or {*whole} - {b"weight"}:
        raise SystemExit(f"not what was meant: {broken} {whole} {summary()}")
    return summary()


def is_hit():
    """0x8C of a creature's life."""
    by = guest.arg(1)
    current.hits.append("hit" + bits(word(by + 4), *words(by + 0x28, 6)) + f" {word(by + 0x64)} {word(by + 0x74)} {word(by + 0x50)} {name_of(word(by + 0x20))}")
    hurts = word(guest.arg(0) + 4)
    found["creatures " + ("hurt" if hurts else "not hurt")] += 1
    return hurts


def is_of_class():
    """0x1EB828: only a creature's part is asked for here."""
    return int(guest.arg(1) == 0x787C74 or (guest.arg(0) in current.creatures or guest.arg(0) in heads) and guest.arg(1) == word(0x1A9708))


def takes_sound():
    """0x1EE840: of what is heard only the boost's sound is kept."""
    if guest.arg(0) == current.moving + 0x2D0:
        guest.put(guest.arg(0), *words(guest.arg(1), 2))
    return 0


def is_in(what):
    def counts(*_):
        found[what] += 1
    return counts


def a_level(name, *outlines):
    """One collider of several outlines, as a level's own walls are. Each as for a_floor. Not named "collision": the original has one of that name twice here."""
    def around(corners):
        xs, ys = zip(*corners)
        return floats(min(xs), min(ys), max(xs), max(ys))
    data = b"".join(struct.pack("<If?", len(each), 7, True) + b"".join(struct.pack("<2fI", *corner, 1) for corner in each) + around(each) for each in outlines)
    return name + b"\0\0\0GENERIC\0\1POLYCOLLECTION2D\0" + floats(0, 0, 0) + struct.pack("<I", len(outlines)) + data + around([corner for each in outlines for corner in each]) + b"\0"


def in_pocket():
    """The Spider Ball up a shaft a little wider than itself, that a block closes, as Area 3's is under LE_GrappleDest_005. The stick is held one way, or it turns with the edge
    of the walls that the ball was on last: under the block, which is no such edge, that turns it round at each side, and the ball goes to and fro."""
    move, look, pressed, held, released = 1, 2, 1, 2, 3
    rock = (15100, 8000), (14400, 8000), (14400, 8200), (14800, 8200), (14800, 8900), (14700, 8900), (14700, 9000), (15100, 9000)
    ledge = (14400, 8400), (14400, 8500), (14600, 8500), (14600, 8623.92), (14700, 8623.92), (14700, 8400)
    walls = a_file(a_level(b"walls", rock, ledge), a_box(b"block", b"GENERIC", 100, 100, 100, 0))
    c, s = math.cos(-1.5708), math.sin(-1.5708)
    for x, y in ((14650, 8242.5), (14757.9, 8430), (14742.1, 8430)):
        for stick_first in (0, 1, 3):
            for stick in ((1, 0), (-1, 0), (0, 1), (0, -1), (0.7, 0.7), (-0.7, 0.7), None):
                both = Both(walls, False)
                both.make(a_file(a_circle(b"Character", 42, 0), a_circle(b"CharacterImpulse", 42, 0)), player=BALL, greatest=60, follows=1)
                both.do("%", 1, more=floats(c, -s, 0, 14750, s, c, 0, 8650, 0, 0, 1, 0, 0, 0, 0, 1))    # the block lies on its side
                start(both, None, (x, y, 0))
                both.do("I", 8 | 32)
                both.do("3", 0, more=floats(0, -1, 0, 0, 0))
                moving, before, turns, now = both.original.moving, 0, 0, {move: 0, look: 0}
                for step in range(90):
                    normal = (real(moving + 0x390), real(moving + 0x394)) if word(moving + 0x284) != 1 else (0, 1)
                    said = [(0x40, held if step > stick_first else pressed, 1)] * (step >= stick_first)
                    for action, much in zip((move, look), stick or (normal[1], -normal[0])):
                        if much or now[action]:
                            said.append((action, released if not much else held if now[action] else pressed, much))
                        now[action] = much
                    both.do("1", len(said), more=b"".join(struct.pack("<2If", *each) for each in said))
                    both.step(1 / 30)
                    way = real(moving + 0x2B0)
                    turns += way * before < 0
                    before = way or before
                found["times in the pocket"] += 1
                found["times it went to and fro there"] += turns > 3
                if stick and turns > 1:
                    raise SystemExit(f"the ball turns round {turns} times though the stick doesn't")


def spiders(rng):
    """As the Spider Ball, with its button (0x40): over floors, walls, ceilings and round corners, of polygons, boxes and circles, on oil, on what turns and what goes away; and shot off by the Spider Boost, to walls, into creatures and blocks."""
    samus_wanted()
    answers_nothing(*BALLS_LOOK)
    guest.CALLED.pop(0x1ED054)
    uc.hook_del(guest.HOOKS.pop(0x1ED054))
    guest.CALLED[0x1EB828], guest.CALLED[0x1EE840] = is_of_class, takes_sound
    for at, its in {HIT: is_hit, 0x26EFC0: lambda: 0, 0x213E78: lambda: 0, 0x19BC68: lambda: 0}.items():
        guest.CALLED[at] = its
        guest.HOOKS[at] = uc.hook_add(guest.UC_HOOK_CODE, guest.at_call, begin=at, end=at)
    blocks = with_blocks()
    ends = {0x33F458: "times a wall ends the boost", 0x34145C: "times it makes room", 0x337C5C: "blocks that give way to a boost"}
    for at, what in ends.items():
        uc.hook_add(guest.UC_HOOK_CODE, is_in(what), begin=at, end=at)
    ground = a_box(b"ground", b"GENERIC", 9000, 200)
    for turn in range(TURNS):
        bumpy = [rng.choice((0, 0, 0, 30, -40, 120)) for _ in range(8)]
        rock = [(-300, 200 + bumpy[0]), (-300, 500), (-150 + bumpy[1], 600), (0, 600 + bumpy[2]), (200, 600), (300, 450 + bumpy[3]), (300, 200), (100, 200 + bumpy[4]), (0, 260), (-100, 200)]
        cave = [(-700, -300), (-700, 1000), (700, 1000), (700, -300), (400, -300), (400, 100), (500, 200 + bumpy[5]), (500, 600), (300, 800), (-300, 800 + bumpy[6]), (-500, 600), (-500, 300), (-350, 100), (-350, -300)][::-1]
        oily = [rng.choice((1, 2, 2, 3)) for _ in range(14)] if turn % 12 >= 6 else [1] * 14
        boxes = [a_box(b"box_%d" % i, b"GENERIC", rng.uniform(60, 400), rng.uniform(60, 400), rng.uniform(-500, 500), rng.uniform(150, 700)) for i in range(4)]
        wheels = [a_wheel(b"wheel_%d" % i, rng.uniform(50, 200), 500 * i - 500, rng.uniform(250, 420), b"GENERIC|ROTATING" if i < 2 else b"GENERIC") for i in range(3)]
        kind = turn % 7
        walls = ((a_floor(*rock, name=b"rock", surface=oily), ground), (a_floor(*cave, name=b"cave", surface=oily), a_floor(*rock[::1], name=b"rock", surface=oily)), (*boxes, ground), (*wheels, ground),
                 (a_floor(*cave, name=b"cave", surface=oily), *boxes[:2]), (a_floor(*rock, name=b"rock", surface=oily), a_box(b"wall", b"GENERIC", 100, 1000, 330, 500), ground),
                 (ground, a_box(b"ceiling", b"GENERIC", 9000, 200, 0, 900), a_box(b"left", b"GENERIC", 200, 1200, -700, 500), a_box(b"right", b"GENERIC", 200, 1200, 700, 500)))[kind]
        both = Both(a_file(*walls), False)
        both.make(a_file(a_circle(b"Character", 40, 0), a_circle(b"CharacterImpulse", rng.choice((40, 40, 30, 50)), 0)), player=BALL, greatest=rng.choice((60, 38)), follows=1)
        if kind == 6:                                             # blocks, some of which give way
            cells = [((100.0 * i - 300, y), rng.choice((b"weight", b"weight", b"bomb"))) for y, share in ((200.0, 0.3), (500.0, 0.8)) for i in range(-2, 9) if rng.random() < share]
            file = blocks.written([(len(cells), 1, [(kind_, [((*at, 0.0), 0, 0.0, b"", b"")]) for at, kind_ in cells])], [(b"bg_all", [0])])
            both.do("Q", len(file), more=file)
        start(both, rng, (rng.uniform(-450, 450), rng.choice((141, 141, 150, 700, 750, rng.uniform(141, 750))), 0) if kind < 6 else rng.choice(((-559, 550, 0), (559, 560, 0), (rng.uniform(-450, 450), 759, 0))), rng.choice((-1, 1)))
        both.do("3", 0, more=floats(0, -1, 0, 0, 0))
        if kind == 6:
            both.do("v", more=floats(0, 900, 0))
        angle = 0
        for i in range(2):
            if rng.random() < 0.4:                                # some of it is a creature
                which = rng.randrange(len(walls))
                both.do("$", which, rng.random() < 0.6, floats(rng.choice((100, 40))))
                both.do("L", which, rng.choice((0x200, 0x201)))
        for step in roll_about(both, rng, 90, 0, spider=True, often=(1, 0.15, 0.15)[turn // 6 % 3]):
            before = word(both.original.moving + 0x284)
            if rng.random() < (0.01 if before != 2 else 0.4 if kind == 6 else 0.12):
                up = -real(both.original.moving + 0xB8)
                both.do("0")
                if before == 2:
                    found["boosts from " + ("a floor" if up > 0.7 else "a ceiling" if up < -0.7 else "a wall")] += 1
            elif before == 3 and rng.random() < 0.06:
                both.do("5", more=floats(rng.uniform(-700, 700), rng.uniform(0, 900), 0))
                found["throws in a boost"] += 1
            elif before == 2 and rng.random() < 0.03:
                by_digger = rng.randrange(2)
                if by_digger and real(both.original.moving + 0xB8) > -0.7:
                    found["throws off a wall or a ceiling by the Diggernaut"] += 1
                both.do("5", by_digger, more=floats(rng.uniform(-700, 700), rng.uniform(0, 900), 0))
            if kind == 3:
                angle += rng.choice((0.02, 0.02, 0.05))
                c, s = math.cos(angle), math.sin(angle)
                for i in (0, 1):
                    x, y = struct.unpack("<2f", wheels[i][-16:-8])
                    both.do("%", i, more=floats(c, -s, 0, x - c * x + s * y, s, c, 0, y - s * x - c * y, 0, 0, 1, 0, 0, 0, 0, 1))
            if kind == 6 and step % 17 == 16:
                both.do("R")
            if kind == 6 and rng.random() < 0.04:
                both.do("X", more=floats(rng.choice((1, 1, 0.1))))
            if rng.random() < 0.01:
                which = rng.randrange(len(walls))
                both.do("L", which, rng.choice((0x40, 9)))
                both.do("L", which, 1)
            if turn % 4 == 3 and step in (10, 60):
                both.do("!", int(step == 10), more=floats(turn / TURNS))
            both.step(rng.choice((1 / 30, 1 / 30, 1 / 60)))
            moving = both.original.moving
            way = word(moving + 0x284)
            found[f"steps, way {way}"] += 1
            if way != 1:
                up = -real(moving + 0xB8)
                found["steps on " + ("a floor" if up > 0.7 else "a ceiling" if up < -0.7 else "a wall")] += 1
                found["steps round a corner"] += byte(moving + 0x455)
                found["steps that slide back"] += byte(moving + 0x460)
                found["steps with dust"] += byte(moving + 0x498)
                found["steps with drops of oil"] += byte(moving + 0x4A4)
    in_pocket()
    if found["times it went to and fro there"] < 5:
        raise SystemExit(f"not what was meant of the pocket: {summary()}")
    if min(found[each] for each in ("steps, way 2", "steps, way 4", "steps, way 5", "steps on a wall", "steps on a ceiling", "steps round a corner", "steps that slide back", "steps with dust", "steps with drops of oil", "changes of its look", "times of fall", "times of oilimpact", "times of oilcontact")) < 20:
        raise SystemExit(f"not what was meant: {summary()}")
    if min(found[each] for each in ("steps, way 3", *(f"boosts from a {each}" for each in ("floor", "wall", "ceiling")), *ends.values(), "throws in a boost", "throws off a wall or a ceiling by the Diggernaut", "creatures hurt", "creatures not hurt")) < 5:
        raise SystemExit(f"not what was meant of the boost: {summary()}")
    return summary()


def on_turning_ground(rng):
    """Samus and the ball on wheels that turn with them, to either side, at any speed and not always alike; on a turning box, which takes nobody along; and on what
    begins to turn and ends under them (+0x208). By 0x2DDD08 and 0x2DD7F4."""
    samus_wanted()
    answers_nothing(*BALLS_LOOK)
    ground = a_box(b"ground", b"GENERIC", 9000, 200, 0, -900)

    def brought(*_):
        found["times round ground takes it along"] += 1

    uc.hook_add(guest.UC_HOOK_CODE, brought, begin=0x2DD8B0, end=0x2DD8B0)
    for turn in range(80):
        as_ball, wide, off = turn % 2, rng.choice((120, 200, 200, 350, 700)), rng.choice((0, 0, 3, -20))
        round_ground = turn % 10 < 8
        wheel = a_wheel(b"wheel", wide, off, -wide, b"GENERIC|ROTATING") if round_ground else a_box(b"wheel", b"GENERIC|ROTATING", 2 * wide, 2 * wide, 0, -wide)
        both = Both(a_file(wheel, ground), False)
        both.make(a_file(a_circle(b"Character", 40, 0)) if as_ball else made_up_samus(), player=BALL if as_ball else SAMUS, greatest=60 if as_ball else 90, follows=turn % 7 > 0)
        start(both, rng if as_ball else None, (rng.uniform(-wide / 4, wide / 4), (40 if as_ball else 0) + rng.choice((1, 5, 60)), 0), rng.choice((-1, 1)))
        if as_ball:
            both.do("3", 0, more=floats(0, -1, 0, 0, 0))
        angle, by, rotates, lies_at = rng.uniform(-3, 3), 0, True, (off if round_ground else 0, -wide)
        for step in roll_about(both, rng, 50, 0, often=0.3) if as_ball else range(50):
            if step % 12 == 0:
                by = rng.choice((0, 0.004, -0.01, 0.02, -0.03, 0.06))
            angle += by
            c, s = math.cos(angle), math.sin(angle)
            x, y = lies_at
            both.do("%", 0, more=floats(c, -s, 0, x - c * x + s * y, s, c, 0, y - s * x - c * y, 0, 0, 1, 0, 0, 0, 0, 1))
            if rng.random() < 0.03:
                rotates = not rotates
                both.do("L", 0, 0x8001 if rotates else 1)
            if not as_ball and step % 9 == 5:
                both.do("S", more=stick(rng.choice((-1, 0, 0, 0.7, 1))))
                both.do("v", more=floats(rng.choice((0, 0, 200, -300, 600)), rng.choice((0, 0, 0, 900)), 0))
            before = both.original
            turns, at = byte(before.moving + 0x208), real(before.entity + 0x70)
            both.step(rng.choice((1 / 30, 1 / 30, 1 / 60)))
            who = "the ball" if as_ball else "Samus"
            found[f"steps of {who} on what turns"] += turns
            found[f"steps of {who} on what turns, with a way of its own"] += bool(turns and by and abs(real(before.entity + 0x70) - at) > 0.01)
        found["runs"] += 1
    if min(found[each] for each in ("times round ground takes it along", *(f"steps of {who} on what turns" for who in ("Samus", "the ball")))) < 200:
        raise SystemExit(f"not what was meant: {summary()}")
    return summary()


def summary():
    return ", ".join(f"{count} {what}" for what, count in found.items())


if __name__ == "__main__":
    ours = subprocess.Popen([os.environ["MSR_PROGRAM"]], stdin=subprocess.PIPE, stdout=subprocess.PIPE)
    print({"drawn": drawn, "stands": stands, "real": in_levels, "samus": samus_falls, "samus_real": samus_in_levels, "starts": starts, "blocks": samus_on_blocks, "breaks": breaks_blocks, "changes": changes, "ball": rolls, "ball_level": rolls_in_level, "water": in_water, "spider": spiders, "turning": on_turning_ground}[sys.argv[1]](random.Random(sys.argv[1])))
