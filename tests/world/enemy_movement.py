#!/usr/bin/env python3
"""How creatures move, ours (src/game/world/enemy_movement.h) against the original's: the three classes made (0x2BCD40, 0x34E318), told of their play (0x2B72A4, 0x2BC998, 0x34E150),
taken into use anew (0x2B7698), put away (0x2B7F28), asked to go (0x2B8B7C, 0x34DF3C, 0x34DE50, 0x2B951C), in the air or out of it (0x2B7C24), given another state (0x2BC8A0), and
their whole step in the air (0x2B7530 with 0x2BACF0, 0x2BA2B0, 0x3A12D8, 0x34E1E8, 0x34E1BC, 0x329E08 and what all movements share, 0x344EFC with 0x345384 among it). The settings,
who hears of its steps (0x2B90FC, 0x2BA5B8, 0x6ABFB8), what the action says of itself, what it left behind of its motion and all that is around the creature are drawn. All that ours keeps is compared after each call, bit by bit.

Stood in for: the action's tags (0x1ED38C, 0x5B33F8) the start of one (0x1E1FF8), whether there is one of a name (0x1BBCD4: no) and whether it plays (0x19E888). What `enemy_contacts` has, and is stood in for by what does nothing: the mover (0x2B80C4), where it may not go
(0x2BA748: it may) and that it turns round (0x2BC504). Stood in for in the same way: the action at the end of a fall (0x353AF8, which `movements` has).
One that is seen from the side shows what it does (0x371FBC), but on a path `side_steps` has it.
Not in it: a creature that follows the ground, which `ground_steps` has, one that walks on walls (0x2B71E4), an action whose motion the tree gives (0x5B4078, which `actions` has), the ground
far under one that flies (in 0x329E08: the entity here has no colliders). What it tells its part INTERPOLATION of its turn is compared; that part itself is in `interpolation`.
Run by the test ledger (docs/testing.md), which sets MSR_PROGRAM."""
import collections
import math
import os
from pathlib import Path
import random
import struct
import subprocess
import sys

sys.path.insert(0, str(Path(__file__).resolve().parent))
import sub_areas as guest  # noqa: E402
from sub_areas import uc, word  # noqa: E402

S0 = guest.arm.UC_ARM_REG_S0
bits = lambda value: struct.unpack("<I", struct.pack("<f", value))[0]          # noqa: E731
byte = lambda at: uc.mem_read(at, 1)[0]                                         # noqa: E731
said, found, now = [], collections.Counter(), {"tags": set()}
NAMES = {0x7082BC: "fall", 0x708570: "Ignore Gravity", 0x708304: "Flying", 0x708EF8: "Tweak Fall Action", 0x707D40: "Action", 0x708824: "Maintain Frame", 0x7085B0: "Ignore Rotate When Moving",
         0x7085A0: "Ignore Rail", 0x708594: "Ignore Movement", 0x7085C8: "Ignore Stopped", 0x708590: "Ignore Motion Speed", 0x708F08: "Tweak Motion Speed", 0x708294: "Factor",
         0x7083D4: "Ghost Time", 0x708544: "Ignore Collision", 0x708558: "Ignore Fall End", 0x7085B4: "Ignore Rotation", 0x708EFC: "Tweak Fall End Action", 0x708354: "FullBody", 0x708ECC: "Turn", 0x708EAC: "To Run", 0x708328: "Frame"}
CLOCK = 0x76F368
STREAM = 0x6E6E84                             # the table of functions of a stream in memory
MASK = 0x74D914                               # what a new matrix makes of a place's angles and scale: unknown
DOWN = 0x799E30                               # which way things fall, written as the game starts
KINDS = ((0x2BCD40, 0x6CD730, 0x799CD4), (0x34E318, 0x6D2968, 0x791754), (0x34E318, 0x6CF450, 0x786688))     # what makes one, its table, its class's record
AIS = (0x6D9178, 0x6D3AF8)                    # one that goes by its actions alone, and a gullugg's


def room(count):
    at = guest.allocate(count)
    uc.mem_write(at, bytes(count))
    return at


def has(tag):
    return tag.replace(" ", "_") in now["tags"]


def plays():
    flags, frame = guest.arg(2), guest.arg(3)
    said.append(f"plays '{guest.said(guest.arg(1))}' {uc.reg_read(S0):x} {flags >> 3 & 1} {flags & 1} {frame}")
    if flags & ~9:
        raise SystemExit("an action is started in another way")
    return int(not has("Refused"))


def tag_says():
    if not has(guest.said(guest.arg(1))):
        return 0
    values, rows, data = room(0x58), room(36), room(24)
    listed = [each for each in ((b"Factor", "Factor", 0, "f"), (b"Action", "Names Other", 4, "s"), (b"Maintain Frame", "Keeps", 12, "b")) if has(each[1])]
    uc.mem_write(data, struct.pack("<I8sI", now["factor"], b"other", 1))
    for i, (name, _, at, kind) in enumerate(listed):
        guest.put(rows + 12 * i, guest.hash_of(name), at, ord(kind))
    guest.put(values, rows, len(listed))
    guest.put(values + 0x30, STREAM)
    guest.put(values + 0x44, data, 16)
    return values


def may_go():
    uc.mem_write(guest.arg(3), bytes(uc.mem_read(guest.arg(2), 12)))
    return 1


NOTHING = (0x2B80C4, 0x2BC504, 0x353AF8, 0x1337E8, 0x1BBCD4)
for each in (0x1D1240, 0x1D1318, 0x1B3180, 0x1C5428):    # texts out of a stream, names that go: the original's own, or nothing
    uc.hook_del(guest.HOOKS.pop(each))
for at, its in {0x1B3180: lambda: guest.arg(0), 0x1ED38C: lambda: int(has(guest.said(guest.arg(1)))), 0x5B33F8: tag_says, 0x1E1FF8: plays, 0x2BA748: may_go,
                0x19E888: lambda: int(has("Plays " + guest.said(guest.arg(1)))),
                0x19E928: lambda: room(guest.arg(0)), 0x1BEDB4: lambda: room(guest.arg(0)), 0x30490C: lambda: 0, **{each: lambda: 0 for each in NOTHING}}.items():
    guest.CALLED[at] = its
    guest.HOOKS[at] = uc.hook_add(guest.UC_HOOK_CODE, guest.at_call, begin=at, end=at)


class Original:
    begin = staticmethod(guest.begin)

    def new(self, kind, own_speed, motion, friction, can_fall, state, relax, front, back, up, down, blend, up_from, down_from, turns, least, full, *angles):
        self.begin()
        for each, text in NAMES.items():
            guest.new_name(each, text.encode())
        for each in (0x708230, 0x7049F8):
            guest.new_name(each, b"")
        guest.put(DOWN, 0, bits(-1.0), 0)
        guest.put(MASK, 3)
        guest.put(CLOCK, clock := room(0x40))
        makes, table, _ = KINDS[kind]
        for (_, _, record), parent in zip(KINDS, (0x7915EC, 0x799CD4, 0x791754)):
            guest.put(record + 4, parent)
        self.kind, self.clock = kind, clock
        self.settings, self.its, self.entity, self.ai, self.ai_settings = room(0xEC), room(0x400), room(0x1C8), room(0x924), room(0x1A8)
        self.animation, self.tree, self.life, self.actor_class, self.floor = room(0x140), room(0x160), room(0xC0), room(0x100), room(0x100)
        guest.call(0x3B849C, seen := room(0x84))
        self.seen = seen
        s, m, e = self.settings, self.its, self.entity
        guest.call(0x3B57B8, s)
        for at, value in ((0x30, motion), (0x34, friction), (0x3C, state), (0x78, blend), (0x7C, up_from), (0x80, down_from), (0xA8, least), (0xAC, full), *zip((0xB0, 0xB4, 0xB8, 0xBC), angles)):
            guest.put(s + at, value)
        for at, name in zip((0x64, 0x68, 0x6C, 0x70, 0x74), (relax, front, back, up, down)):
            guest.new_name(s + at, name.encode() if name != "-" else b"")
        uc.mem_write(s + 0x38, bytes([can_fall]))
        uc.mem_write(s + 0xA4, bytes([turns]))
        guest.put(s + 0x40, 0)
        guest.put(s + 0x98, 1)                                                   # what the names of the two sides stand for
        guest.put(s + 0xA0, 2)
        guest.call(makes, m)
        guest.put(m, table)
        guest.put(m + 0x1F4, table + 0x158)
        guest.put(m + 0x144, s)
        guest.put(m + 0x28, s)
        guest.put(m + 0x3E0, s)
        if kind:
            guest.put(m + 0x3E4, s)
        guest.put(m + 8, e)
        uc.mem_write(m + 0x18, b"\1")
        guest.put(self.ai, AIS[own_speed])
        guest.put(self.ai + 0x28, self.ai_settings)
        guest.put(self.ai + 0x814, self.ai_settings)
        guest.put(self.ai + 0x7F0, bits(1.0))
        guest.put(self.animation + 8, e)
        guest.put(self.animation + 0x30, self.tree)
        for at, value in ((0x148, m), (0x158, m), (0x15C, self.animation), (0x16C, self.ai), (0x5C, self.actor_class), (0x168, self.seen), (0xBC, 7)):
            guest.put(e + at, value)
        for at in (0x64, 0x78, 0x8C, 0xA0, 0xB0, 0xB4, 0xB8):
            guest.put(e + at, bits(1.0))
        for at in (0xF8, 0x108, 0x1C4):
            uc.mem_write(e + at, b"\1")
        guest.put(self.floor + 0x74, shape := room(8))
        guest.put(shape, table := room(0x40))
        guest.put(table + 8, 0x3E0000)                    # which kind it is: no polygons
        guest.put(handle := room(12), 0, 1000, self.floor)
        self.handle = handle
        self.hear = [room(12), room(12)]
        for i, each in enumerate(self.hear):
            guest.put(each + 4, i, 0x3E0004)
        guest.put(m + 0x308, room(64), 0, 16)             # who hears of a step: with room for them
        now["tags"] = set()

    def do(self, what, *given):
        said.clear()
        if what == "new":
            self.new(*given)
            return list(self.state())
        m, e = self.its, self.entity
        if what == "there":
            on, enabled, waits, animated, ai, life, now["factor"], far, delta, scale = given[:10]
            now["tags"] = set(given[10:]) if animated else set()
            uc.mem_write(e + 0x1C4, bytes([on]))
            uc.mem_write(m + 0x18, bytes([enabled]))
            uc.mem_write(e + 0x120, bytes([waits]))
            uc.mem_write(self.life + 0x51, bytes([life]))
            guest.put(e + 0x15C, self.animation if animated else 0)
            guest.put(e + 0x16C, self.ai if ai else 0)
            guest.put(e + 0x12C, self.life if life else 0)
            guest.put(e + 0xC0, far)
            guest.put(self.clock + 0x28, delta)
            guest.put(self.actor_class + 0xF4, scale)
        elif what == "poke":
            for at, value in zip((0x81, 0x1B0, 0x21C, 0x301, 0x214, 0x215, 0x8C, 0x35D), given):
                uc.mem_write(m + at, bytes([value]))
            uc.mem_write(self.ai + 0x49, b"\0")
            if self.kind == 2:
                uc.mem_write(m + 0x3F4, bytes([given[8]]))
            for at, value in zip((0x128, 0x12C, 0x130, 0x30, 0x34, 0x38, 0x48, 0x4C, 0x50, 0x60, 0x84, 0x9C), given[9:]):
                guest.put(m + at, value)
            factor, x, y, z, ax, ay, az, floor, depth = given[21:]
            guest.put(self.ai + 0x7F0, factor)
            for at, value in zip((0x70, 0x80, 0x90), (x, y, z)):
                guest.put(e + at, value)
            guest.put(angles := room(12), ax, ay, az)
            guest.call(0x522320, e + 0x64, angles)
            guest.put(m + 0xD8, self.handle if floor else 0)
            guest.put(m + 0xE8, depth)
        elif what == "motion":
            cosine, sine, x, y, z = given
            guest.put(self.animation + 0x48, cosine, 0, sine, x, 0, bits(1.0), 0, y, sine ^ 1 << 31, 0, cosine, z, 0, 0, 0, bits(1.0))
            guest.put(self.animation + 0xA0, 4)                                 # its matrix is known
            guest.put(self.animation + 0xA8, 3)
        elif what == "turning":                                                  # its action turns it, and how fast it is seen to turn in the air
            uc.mem_write(self.tree + 0x149, bytes([given[0]]))
            uc.mem_write(self.settings + 0x84, bytes([given[1]]))
            guest.put(self.settings + 0x88, given[2])
        elif what == "push":
            guest.put(m + 0x15C, *given)
        elif what == "hears":
            guest.call(0x2B90FC if given[1] else 0x2BA5B8, m, self.hear[given[0]])
        elif what == "step":
            uc.reg_write(S0, given[0])
            guest.call(0x2B7530, m)
        elif what in ("ask_to_go", "ask_for"):
            which, *numbers = given
            guest.put(at := room(28), *numbers)
            guest.call(0x2B951C if what == "ask_for" else (0x2B8B7C, 0x34DF3C, 0x34DE50)[self.kind], m, *(at + 12 * i if which >> i & 1 else 0 for i in range(3)))
        elif what == "calls":
            at, text = room(0x24), given[0].encode() + b"\0"
            guest.call(0x1D13D4, at)
            uc.mem_write(filled := room(len(text)), text)
            uc.mem_write(guest.STACK_TOP - 64, bytes(16))
            guest.call(0x1D1378, at, filled, len(text), 1)
            guest.call(0x1D1240, at, 0, 0)
            guest.call(0x2BC8A0, m, at)
        else:
            guest.call({"pre_begin_play": 0x2B72A4, "begin_play": 0x34E150 if self.kind else 0x2BC998, "renew": 0x2B7698, "put_away": 0x2B7F28, "air_changed": 0x2B7C24}[what], m)
        return said + list(self.state())

    def state(self):
        m, e = self.its, self.entity
        x = lambda at, *all: " ".join(f"{word(at + each):x}" for each in all)      # noqa: E731
        three = lambda *all: [each + i for each in all for i in (0, 4, 8)]         # noqa: E731
        yield "numbers " + x(m, *three(0x30, 0x3C, 0x48, 0x54), 0x60, 0x64, *three(0x68, 0x74), 0x84, 0x88, *three(0x90), 0x9C, 0x120, *three(0x128, 0x134), 0x148, 0x14C,
                             *three(0x150, 0x1F8, 0x204), 0x210, 0x218, 0x354, 0x358, 0x174)
        state = word(m + 0x228)
        yield "flags " + " ".join(str(byte(m + at)) for at in (0x2D, 0x80, 0x81, 0x82, 0x8C, 0x11C, 0x1B0, 0x1B1, 0x1B2, 0x214, 0x215, 0x21C, 0x21D, 0x25C, 0x301, 0x35D)) + f" state {word(state + 8) if state else 5} turns {word(self.seen + 0x5C)} {word(self.seen + 0x64):x}"
        if self.kind:
            yield "side " + x(m, 0x3E8, 0x3EC, 0x3F0)
        known = word(e + 0xBC)
        yield " ".join([f"at {known:x}", x(e, 0x70, 0x80, 0x90), *([x(e, 0xA4, 0xA8, 0xAC)] if known & 1 else []), *([x(e, 0xB0, 0xB4, 0xB8)] if known & 2 else []),
                        *([x(e, *(0x64 + 16 * row + 4 * i for row in range(3) for i in range(3)))] if known & 4 else []), str(byte(e + 0xF8)), str(byte(e + 0x108)), f"again {byte(self.ai + 0x49)}"])


NAN = 0x7FC00000
guest.CALLED[0x3E0000] = lambda: 1
guest.HOOKS[0x3E0000] = uc.hook_add(guest.UC_HOOK_CODE, guest.at_call, begin=0x3E0000, end=0x3E0000)
guest.CALLED[0x3E0004] = lambda: said.append(f"{guest.arg(0)} hears {guest.arg(1)}") or 1
guest.HOOKS[0x3E0004] = uc.hook_add(guest.UC_HOOK_CODE, guest.at_call, begin=0x3E0004, end=0x3E0004)
TAGS = ("Ignore_Stopped", "Ignore_Gravity", "Flying", "Flying", "Flying", "Tweak_Fall_Action", "Ignore_Rotate_When_Moving", "Ignore_Rail", "Ignore_Movement", "Ignore_Motion_Speed", "Tweak_Motion_Speed", "Ghost_Time",
        "Ignore_Collision", "Ignore_Fall_End", "Ignore_Rotation", "Factor", "Names_Other", "Keeps", "Refused")     # the last four are the test's own
SMALL = tuple(map(bits, (0, 0, 1, 1, -1, 0.6, -0.8, 0.8, -0.0, 0.0009, 0.001, 0.0011, 1e-40)))
SPEEDS = tuple(map(bits, (0, 0, 0, 50, 49.9, 300, 301, 175, -120, 33.25, 0.001)))
DELTAS = tuple(map(bits, (1 / 60, 1 / 60, 1 / 30, 1 / 30, 0.05, 0)))
STATES = ("Idle", "Flying", "Flying", "Flying", "Walking", "Side", "Other")


turns = random.Random("how it is seen to turn")


def requests(rng):
    a = rng.choice
    angle = lambda: bits(rng.uniform(-math.pi, math.pi))                      # noqa: E731
    way = lambda: (lambda of: (bits(math.cos(of)), bits(math.sin(of)), 0))(rng.uniform(-math.pi, math.pi)) if rng.random() < 0.7 else (a(SMALL), a(SMALL), a(SMALL))     # noqa: E731
    odd = False                                                                 # NaNs are drawn too
    some = lambda all: NAN if odd and rng.random() < 0.15 else a(all)           # noqa: E731
    name = lambda text: a((text, text, "-", "relax"))                         # noqa: E731
    kind = a((0, 1, 2, 2))
    yield ("new", kind, a((0, 1, 1)), a((bits(300), bits(300), 0, bits(-10))), a((bits(1.5), 0, bits(70))), a((0, 1, 1)), a((0, 1, 2, 3, 3, 3, 4)), name("glide"), name("front"), name("back"),
           name("up"), name("down"), a((bits(-1), bits(0.25))), *(a((bits(0.5), bits(math.radians(28)), 0, NAN)) for _ in range(2)), a((0, 1, 1)), bits(50), a((bits(300), bits(300), bits(50))),
           *(a((bits(math.radians(60)), bits(math.radians(15)), 0)) for _ in range(4)))
    if rng.random() < 0.2:
        yield "calls", a(STATES)                                                # before it has any
    begun = False
    for turn in range(4):
        ai = a((0, 1, 1, 1)) if begun else 1
        yield ("there", *(a((1, 1, 1, 1, 0)) for _ in range(2)), a((0, 0, 0, 1)), a((1, 1, 1, 1, 0)) if begun else 1, ai, a((0, 1, 1, 2)), a(tuple(map(bits, (0.5, 2, 0)))), bits(a((0, 800, 12.5))),
               a(DELTAS), a(tuple(map(bits, (1, 1, 1.25, 0)))), *(tag for tag in dict.fromkeys(TAGS) if rng.random() < (0.6 if tag in ("Flying", "Tweak_Fall_Action", "Names_Other") else 0.2)))
        if not begun:
            yield ("pre_begin_play",)
            yield ("begin_play",)
            begun = True
        yield "turning", turns.choice((0, 0, 1)), turns.choice((0, 1)), bits(turns.choice((3, 1.5)))
        for who in (0, 1):
            if rng.random() < 0.5:
                yield "hears", who, a((0, 1, 1))
        for i in range(10):
            what = a(("step", "step", "step", "step", "poke", "poke", "motion", "push", "ask_to_go", "ask_to_go", "ask_for", "calls", "renew", "put_away", "air_changed", "begin_play"))
            # A NaN stays, and the original's sine never ends with one: so they are drawn for a creature's last step only.
            odd = turn == 3 and i > 7
            if odd:
                what = "poke" if i == 8 else "step"
            if what == "step":
                yield what, some(DELTAS)
            elif what == "poke":
                yield (what, *(a((0, 1)) for _ in range(2)), rng.randrange(7), a((0, 0, 1)), *(a((0, 1, 1)) for _ in range(4)), a((0, 1)), *(some(SPEEDS) for _ in range(3)), *(some((each,)) for each in way()), *way(), some(SMALL),
                       some(tuple(map(bits, (0, 0, 0.01, 1, -1)))), some(SPEEDS), some(tuple(map(bits, (1, 1, 0.6, -1)))), *(bits(rng.uniform(-3000, 3000)) for _ in range(3)), angle(), angle(), a((0, angle())),
                       a((0, 0, 1)), bits(rng.uniform(-50, 50)))
            elif what == "motion":
                turn = a((0, 0.1, math.pi, 1.0))
                yield what, bits(math.cos(turn)), bits(math.sin(turn)), *(bits(rng.uniform(-9, 9)) for _ in range(3))
            elif what == "push":                                                # how far in a second, what it leaves of the action's way, for how long
                yield what, *(bits(rng.uniform(-900, 900)) for _ in range(3)), *(bits(a((0, 0, 1, 0.5))) for _ in range(3)), a(tuple(map(bits, (0.03, 0.03, 0.2, 1e-8, 0))))
            elif what in ("ask_to_go", "ask_for"):
                given = rng.randrange(8)
                if kind == 2 and what == "ask_to_go" and given & 1:
                    given |= 2                                                  # a way without a look is read through null
                yield what, given, *way(), *way(), a(SMALL)
            elif what == "calls" and ai:                                        # without an AI a state is read through null
                yield what, a(STATES)
            elif ai or what not in ("begin_play", "calls"):
                yield (what,)


def main():
    rng = random.Random("enemy movement")
    ours = subprocess.Popen([os.environ["MSR_PROGRAM"]], stdin=subprocess.PIPE, stdout=subprocess.PIPE, text=True)

    def send(*line):
        print(*(each if isinstance(each, str) else f"{each:x}" for each in line), file=ours.stdin, flush=True)
        answer = []
        while (its := ours.stdout.readline()) not in (".\n", ""):
            answer.append(its.rstrip("\n"))
        return answer

    theirs, count = Original(), 0
    before = None
    for _ in range(2700):
        for line in requests(rng):
            wanted, got = theirs.do(*line), send(*line)
            count += 1
            found[line[0]] += 1
            if line[0] in ("step", "air_changed"):
                for each in wanted:
                    if each[2:7] == "hears":
                        found[each[2:]] += 1
                    if each[:5] == "plays":
                        found[f"{line[0]} {each.split()[1]}"] += 1
                if line[0] == "step":
                    found["seen to turn " + wanted[1 if wanted[0][0] == "n" else next(i for i, each in enumerate(wanted) if each[:5] == "flags")].split(" turns ")[1]] += 1
                if line[0] == "step" and before and wanted[-1] != before[-1]:
                    found["moved"] += 1
            if wanted != got:
                raise SystemExit(f"request {count}: {line}\n  original {wanted}\n  ours     {got}")
            before = wanted
            if "7fc00000" in wanted[-1]:            # a place with a NaN in it, which a look straight up can make: the original's sine never ends with it
                found["lost its place"] += 1
                break
    for case in (*(f"seen to turn {each}" for each in ("0 40400000", "0 40c00000", "0 3fc00000", "2 40400000")), "hears 1", "hears 2", "hears 3", "hears 6", "step", "moved", "push", "begin_play", "ask_to_go", "calls", "air_changed 'fall'", "air_changed 'other'", *(f"step '{each}'" for each in ("glide", "relax", "front", "back", "up", "down"))):
        if found[case] < 50:
            raise SystemExit(f"hardly any case of {case}: {found}")
    print(f"{count} requests alike, {found['step']} steps, {found['moved']} of them with a change of place")


if __name__ == "__main__":
    main()
