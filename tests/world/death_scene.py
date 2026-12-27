#!/usr/bin/env python3
"""Where a Metroid and Samus are for its death and the camera of it, ours (src/game/world/death_scene.h) against the original's: 0x3BE2E0 whole, with the distances (0x3C1274), what is wrong with
a place (0x3BFA68), the room ahead (0x5BE52C), the floor (0x5BDC30) and what harms on it (0x5BE634), the best landmark (0x5BE8D4), then 0x3BF8FC, which puts them there (0x3C05C0) and plays the
camera (0x3C201C, by the names of 0x3E5CD8). The score of a landmark (0x5BE6C8) is asked alone, too.

Stood in for, the same on both sides: what a collider's box is, that somebody drops to the ground (table +0x9C), stands somewhere (+0xA8) or is asked to go (+0xD0), what a trigger holds (+0x94), the
script's answer (0x1E1E04), and for the original alone the classes, the way of a shape through the level (0x5DE638: here a wall is well in the way or well out of it, in ours a real one), an entity's
place and angles set (0x1D73E0, 0x1D7200) and got (0x5E3190), and the list of a camera's options. A camera whose first frame is -1 ("as far as its action is") is given to a Metroid without
actions only. Run by the test ledger (docs/testing.md), which sets MSR_PROGRAM."""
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

uc, word, put, arg, arm = guest.uc, guest.word, guest.put, guest.arg, guest.arm
S = [getattr(arm, f"UC_ARM_REG_S{i}") for i in range(3)]
now, out, found = {}, [], collections.Counter()
QUARTER, USUAL = math.pi / 2, b"LM_ADNScanner_Samus"
NAMES = {0x70820C: "Duration", 0x708244: "EndCallback", 0x708278: "ExitInterpStoringValues", 0x70827C: "ExitInterpTime", 0x708288: "ExitWantsToForceEntitiesInFOV", 0x7084EC: "HideGUI",
         0x708618: "IniFrame", 0x708638: "InitInterpFactor", 0x70863C: "InitInterpTime", 0x708680: "InvertAng", 0x708684: "InvertSide", 0x708B5C: "RawChange", 0x708BA4: "ReplaceCurrentCameraAnimation",
         0x708BAC: "ResetInterpOnPossess", 0x708DD0: "StartCallback", 0x708F30: "UpdateGoalParamsOnExitInterpolation"}


def bits(value):
    return struct.unpack("<I", struct.pack("<f", value))[0]


def real(value):
    return struct.unpack("<f", struct.pack("<I", value))[0]


def room(count):
    at = guest.allocate(count)
    uc.mem_write(at, bytes(count))
    return at


def reals(at, count=3):
    return " ".join(f"{each:x}" for each in guest.words(at, count))


def byte(at):
    return uc.mem_read(at, 1)[0]


def stack(i):
    return word(uc.reg_read(arm.UC_ARM_REG_SP) + 4 * i)


def text(at):
    return guest.text_at(word(at)).decode()


def gives(*three):
    for register, value in zip(S, three):
        uc.reg_write(register, value)
    return 0


def is_a():
    return int(arg(1) in now["kinds"].get(arg(0), ()))


def boxed():
    uc.mem_write(arg(0), struct.pack("<6I", *now["boxes"][arg(1)]))
    return arg(0)


def drops():
    below = uc.reg_read(S[0])
    if real(below) == 2000:                                      # what it doesn't use
        return gives(0, 0, 0)
    out.append(f"drops {reals(arg(1))} {below:x}")
    if not real(below) == 1000:
        uc.mem_write(arg(2), bytes([now["lands"]]))
        hers = now["touch"]
        put(arg(3), word(hers))
        if word(hers):
            put(word(hers) + 4, word(word(hers) + 4) + 1)
        uc.mem_write(arg(3) + 4, bytes(uc.mem_read(hers + 4, 0x30)))
    x, y, z = guest.words(arg(1), 3)
    return gives(x, bits(real(y) - now["drops"]), z)


def ways():
    if (arg(0), arg(1), arg(2), arg(3)) != (now["space"], now["layers"], now["round"], now["collider"] + 0x34) or stack(1):
        raise SystemExit("another way is tried")
    now["way"] = [real(each) for each in guest.words(stack(0), 2)]
    return int(now["walled"])


def script():
    if guest.text_at(arg(1)) != b"ADN.GetCurrentScenarioSpawnGroupDNAScanLandmarks" or guest.text_at(arg(2)) != b"s":
        raise SystemExit("another function of a script is asked")
    out.append("the script is asked about " + guest.text_at(arg(3)).decode())
    rows = room(12 * len(now["order"]) + 4)
    for i, each in enumerate(now["order"]):
        put(rows + 12 * i, guest.hash_of(each.encode()))
    put(arg(0), rows, len(now["order"]))
    return 1


def option(say):
    return lambda: now["options"].append(say()) or 0


def plays():
    if (arg(0), arg(2)) != (now["camera"], now["creature"]) or any(word(stack(i)) for i in (0, 1)):
        raise SystemExit("a camera's file is played otherwise")
    out.append(f"plays {text(word(arg(3)))} " + " ".join(now["options"]))
    return 0


def goes():
    out.append(f"asks {reals(arg(1))} {reals(arg(2))} {reals(arg(3), 1)}")
    return 0


def turned():
    now["angles"][arg(0)] = list(guest.words(arg(1), 3))
    return 0


def is_put():
    uc.mem_write(arg(0) + 0x64, bytes(0))
    for i, each in enumerate(guest.words(arg(1), 3)):
        put(arg(0) + 0x70 + 16 * i, each)
    return 0


def callback():
    put(arg(0), guest.word(guest.name(guest.text_at(word(arg(1))))))
    return arg(0)


def longer():
    put(arg(0), guest.word(guest.name(guest.text_at(word(arg(0))) + guest.text_at(arg(1)))))
    return arg(0)


def yes(value):
    return "yes" if value & 0xFF else "no"


BOX, KIND, USED, DROPS, STANDS, ASKS, HOLDS, SETTINGS, CLASS = 0x7000, 0x7004, 0x7008, 0x700C, 0x7010, 0x7014, 0x7018, 0x701C, 0x7020
MOVES, SAMUS, BOSS, TRIGGER, BOSS_CAMERA, FILE_CAMERA = 0x120468, 0x1C68AC, 0x1257C0, 0x12582C, 0x1C68B8, 0x185948
STANDS_IN = {
    BOX: boxed, KIND: lambda: now["shapes"][arg(0)], USED: lambda: now["usual"][arg(0)], DROPS: drops, STANDS: lambda: out.append("stands " + reals(arg(1))) or 0, ASKS: goes,
    HOLDS: lambda: now["holds"][arg(0)], SETTINGS: lambda: arg(0) + 0x124, CLASS: lambda: now["class"], **{each: lambda each=each: each for each in (MOVES, SAMUS, BOSS, TRIGGER, BOSS_CAMERA, FILE_CAMERA)},
    0x1EB828: is_a, 0x307608: lambda: 1, 0x1A5654: lambda: now["player"], 0x5E3190: lambda: gives(*now["angles"][arg(0)]), 0x1D7200: turned, 0x1D73E0: is_put,
    0x163DE0: lambda: now.update(forgot=arg(0)) or 0, 0x1EB9D4: lambda: now["hangs"], 0x1EB9FC: lambda: now["used"][arg(0)], 0x5DE638: ways, 0x1802CC: lambda: now["camera"], 0x1826E8: lambda: now["first"],
    0x1E1E04: script, 0x18F964: lambda: guest.ALLOCATOR, 0x1D13D4: lambda: 0,
    0x194DDC: lambda: 0, 0x1DB920: lambda: 0, 0x1D1240: lambda: 0, 0x1D412C: lambda: 0, 0x1913C0: callback, 0x1B2950: longer, 0x1B28E8: lambda: 0, 0x2EA308: plays,
    0x1DCE6C: option(lambda: f"{text(word(arg(1)))} {uc.reg_read(S[0]):x}"), 0x218A3C: option(lambda: f"{text(word(arg(1)))} {yes(arg(2))}"),
    0x1F7B8C: option(lambda: f"{text(word(arg(1)))} '{guest.text_at(arg(2)).decode()}'"), 0x1D1378: option(lambda: f"IniFrame {struct.unpack('<i', uc.mem_read(arg(1), 4))[0]}"),
}
uc.mem_map(0x7000, 0x1000)
for address, its in STANDS_IN.items():
    if address in guest.HOOKS:
        uc.hook_del(guest.HOOKS.pop(address))
    guest.CALLED[address] = its
    guest.HOOKS[address] = uc.hook_add(guest.UC_HOOK_CODE, guest.at_call, begin=address, end=address)


def table(**ways):
    at = room(0x110)
    for offset, function in ways.items():
        put(at + int(offset[1:], 16), function)
    return at


def handle(what):
    at = room(16)
    put(at + 4, 100, what)
    return at


class Case:
    """One death, as the original has it. `its` is what `drawn` made."""
    def __init__(self, its, order):
        guest.begin()
        for at, each in NAMES.items():
            guest.new_name(at, each.encode())
        guest.new_name(0x7049F8, b"")
        guest.new_name(0x7087F4, USUAL)
        guest.new_name(0x708164, b"death")
        guest.new_name(0x707F34, b"Bottom")
        self.its = its
        self.level, samus, ball, creature, dna = room(0x600), room(0x200), room(0x200), room(0x200), room(0x240)
        player = ball if its["ball"] else samus
        now.update(kinds={}, boxes={}, shapes={}, usual={}, used={}, holds={}, angles={}, options=[], player=player, creature=creature, hangs=its["hangs"], order=order, lands=its["lands"],
                   drops=its["drops"], walled=its["walled"], layers=its["layers"], forgot=None)
        moving = table(x9C=DROPS, xA8=STANDS, xD0=ASKS, xFC=USED)
        shaped = table(x08=KIND, x10=BOX)

        def shape(kind, box=None):
            at = room(0x60)
            put(at, shaped)
            now["shapes"][at] = kind
            if box:
                now["boxes"][at] = [bits(each) for each in box]
            return at

        def collider(its_shape):
            at = room(0x90)
            put(at + 0x74, its_shape)
            return at
        floors = shape(0x10 if its["ground"] == 2 else 2)
        if its["ground"] == 2:
            polygons, corners = room(0x60), room(12 * len(its["floor"]) + 4)
            put(floors + 0x44, polygons, 2, 2)
            put(polygons + 0x30, corners, len(its["floor"]))
            uc.mem_write(polygons + 0x4C, bytes([its["closed"]]))
            for i, (x, y) in enumerate(its["floor"]):
                put(corners + 12 * i, bits(x), bits(y))
        self.moves = {}
        now["touch"] = touch = room(0x40)
        put(touch, handle(collider(floors)) if its["ground"] else 0, its["edge"], bits(its["at"]))
        for who, box, place, angle in ((samus, "samus box", "samus", its["her angle"]), (ball, "ball box", "ball at", its["her angle"]), (creature, "its box", "its", its["angle"])):
            moves = self.moves[who] = room(0x200)
            put(moves, moving)
            put(moves + 8, who)
            now["kinds"][moves] = {MOVES, *([SAMUS] if who == samus else [])}
            its_own = collider(shape(2, its[box]))
            now["usual"][moves] = its_own
            now["used"][moves] = its_own
            put(moves + 0x1BC, its_own)
            uc.mem_write(moves + 0x18, b"\1")
            uc.mem_write(moves + 0x81, bytes([its["in air"]]))
            uc.mem_write(moves + 0xA0, bytes(uc.mem_read(touch, 0x38)))
            put(who + 0x148, moves)
            uc.mem_write(who + 0x1C4, bytes([its["on"] if who == player else 1]))
            put(who + 0x60, self.level)
            for i, each in enumerate(its[place]):
                put(who + 0x70 + 16 * i, bits(each))
            now["angles"][who] = [0, bits(angle), 0]
        put(samus + 0x14C, self.moves[samus], self.moves[samus])
        put(samus + 0x15C, plays := room(0x80))
        put(ball + 0x14C, self.moves[ball], 0, self.moves[ball])
        put(samus + 0xC0, bits(its["samus low"]))
        put(ball + 0xC0, bits(its["ball low"]))
        its_moves = self.moves[creature]
        now["collider"] = now["used"][its_moves] = collider(shape(2))
        now["round"] = word(now["collider"] + 0x74)
        put(creature + 0x158, its_moves)
        put(creature + 0x15C, room(0x80))
        put(its_moves + 0x48, *(bits(each) for each in its["look"]))
        uc.mem_write(its_moves + 0x1C6, struct.pack("<H", its["layers"]))
        put(creature + 0x140, script_part := room(0x80))
        put(script_part + 0x5C, guest.word(guest.name(b"AI_Alpha")))
        settings, ai = room(0x220), room(0x820)
        put(settings, table(x58=SETTINGS))
        now["kinds"][settings] = {BOSS}
        put(ai + 0x814, settings)
        put(creature + 0x16C, ai)
        put(settings + 0x16C, its["frame"] & 0xFFFFFFFF, bits(its["comes for"]), bits(its["goes for"]))
        put(settings + 0x1EC, guest.name(b"far"), guest.name(b"close"))
        guest.call(0x3E5CD8, settings)

        put(guest.GAME + 0xF4, handle(ball))
        put(guest.GAME + 0x318, self.level)
        now["space"], now["camera"] = room(0x40), room(0x40)
        put(self.level + 0x4D8, now["space"])
        after = 0
        for each in reversed(its["points"]):
            point, entity, link = room(0x20), room(0x40), 0
            its_name = guest.name(each[0].encode())
            put(entity, *guest.words(its_name, 2))
            put(entity + 0x14, *(bits(x) for x in each[1:]))
            put(point + 0x10, guest.hash_of(each[0].encode()), entity, after)
            after = point
        put(self.level + 0xDC, after)
        after = 0
        for harms, holds in reversed(its["traps"]):
            link, entity, trigger = room(8), room(0x200), room(0x1A0)
            put(link, entity, after)
            put(entity + 0x144, trigger)
            put(trigger, table(x94=HOLDS))
            uc.mem_write(trigger + 0x18C, bytes([harms]))
            now["kinds"][trigger], now["holds"][trigger], after = {TRIGGER}, holds, link
        put(self.level + 0x1B0, after)
        after = 0
        for side in reversed(its["shots"]):
            shot, entity, faction = room(0x2B0), room(0x200), room(0x60)
            put(shot + 8, entity)
            put(shot + 0x2A4, after)
            put(entity + 0x188, faction)
            uc.mem_write(faction + 0x44, bytes([side]))
            after = shot
        put(self.level + 0x544, after)
        put(0x77B58C + 0x58, bits(its["least"]), bits(its["most"]))
        first = now["first"] = room(0x200) if its["first"] else 0
        now["class"] = {1: BOSS_CAMERA, 2: FILE_CAMERA}.get(its["first"], 0)
        if first:
            put(first, table(x08=CLASS))
            put(first + 0x15C, guest.name(its["file"].encode()))
        put(dna + 8, samus)
        put(dna + 0x1C8, handle(creature))
        put(dna + 0x1D4, guest.name(b"") if its["group"] == "-" else guest.name(its["group"].encode()))
        self.dna, self.player, self.creature, self.plays = dna, player, creature, plays

    def run(self):
        put(0x7049EC, guest.name(b"") - 4)
        before = now["angles"][self.player][1]
        guest.call(0x3BE2E0, self.dna)
        flag = [byte(self.dna + at) for at in (0x1D8, 0x1D9, 0x1F4)]
        after = now["angles"][self.player][1]
        moved = [self.creature + at for at in (0x70, 0x80, 0x90)]
        return [*out, f"places {flag[0]} {flag[1]} {flag[2]} {reals(self.dna + 0x1DC)} {reals(self.dna + 0x1E8)}", f"fit {word(self.dna + 0x1FC):x} {reals(self.dna + 0x200)} {word(self.dna + 0x20C):x}",
                "it is at " + " ".join(reals(at, 1) for at in moved) + f" turned {angle(now['angles'][self.creature][1])}, she {angle(after)}, forgot {int(now['forgot'] == self.plays)}"
                + (", turns" if before != after else "")]


def angle(value):
    return f"{real(value):.3f}"


def drawn(rng):
    a, u = rng.choice, rng.uniform
    single = lambda x: struct.unpack("<f", struct.pack("<f", x))[0]  # noqa: E731
    box = lambda: [single(each) for each in (u(-90, -20), u(-90, -20), u(-60, -20), u(20, 90), u(20, 190), u(20, 60))]  # noqa: E731
    apart = a((-1, 1)) * a((u(0, 450), u(450, 900), u(450, 900), u(600, 1200), u(900, 3000), 700.0))
    samus = [single(u(-3000, 3000)), single(u(-3000, 3000)), 0.0]
    ball = [single(samus[0] + u(-5, 5)), single(samus[1] + u(-50, 5)), 0.0]
    is_ball = a((0, 0, 0, 1))
    creature = [single((ball if is_ball else samus)[0] + apart), single(samus[1] + u(-300, 600)), a((0.0, 0.0, single(u(-90, 90))))]
    look = [single(a((-1, 1, u(-1, 1)))), single(a((0, 0, u(-1, 1)))), 0.0]
    far = math.hypot(look[0], look[1])
    walled = a((0, 0, 1)) if far > 0.01 else 0
    along = (look[0] / far, look[1] / far) if far > 0.01 else (1, 0)
    by = (u(30, 80), u(-0.5, 0.5)) if walled else (u(-60, 80), a((-1, 1)) * u(20, 90))
    wall = [single(creature[0] + along[0] * by[0] - along[1] * by[1]), single(creature[1] + along[1] * by[0] + along[0] * by[1])]
    # The floor goes from the right to the left; walls are upright pieces of it.
    at = samus[0] if a((1, 1, 0)) else single(samus[0] + u(-150, 150))
    x, y, floor = at + a((20, 60, 90, 94.9, 95.1, 200, 500)), samus[1], []
    for _ in range(a((2, 3, 4, 5, 6))):
        floor.append([single(x), single(y)])
        if rng.random() < 0.45:
            y += a((-1, 1)) * u(50, 300)
        else:
            x -= a((30, 100, 180, 400))
            y += a((0, 0, u(-60, 60)))
    edge = rng.randrange(max(1, len(floor) - 1)) if rng.random() < 0.5 else a((0, min(1, len(floor) - 2)))
    known = [f"{USUAL.decode()}_{i:03}" for i in range(6)]
    points = [[each, *(single(samus[i] + u(-1, 1) * a((200, 1200, 1200, 6000))) for i in (0, 1)), 0.0] for each in rng.sample([*known, "LM_Other", "LM_ADNScanner_Sam"], a((1, 3, 6)))]
    return {"ball": is_ball, "hangs": a((0,) * 9 + (1,)), "on": a((1,) * 19 + (0,)), "in air": a((0,) * 9 + (1,)), "first": a((1, 1, 1, 1, 1, 2, 3, 0)), "file": a(("cameras/death.bccam", "cameras/other.bccam")),
            "samus": samus, "ball at": ball, "its": creature, "her angle": single(a((QUARTER, -QUARTER, u(-1.5, 1.5)))), "angle": single(a((QUARTER, -QUARTER, u(-1.5, 1.5)))),
            "samus low": single(u(-9, 9)), "ball low": single(u(-9, 9)), "samus box": box(), "ball box": box(), "its box": box(), "least": a((0.0, 400.0, 600.0)), "most": a((500.0, 1500.0)), "look": look,
            "layers": a((0x10, 0x400)), "walled": walled, "wall": wall, "ground": a((2,) * 8 + (0, 1)), "closed": a((0, 0, 1)), "floor": floor, "lands": a((1,) * 9 + (0,)), "drops": single(u(0, 190)),
            "edge": edge | 1 << 16 | a((0, 0, 1)) << 31, "at": single(at), "traps": [[a((0, 1)), a((0, 0, 1))] for _ in range(a((0, 0, 0, 1, 2)))], "shots": [a((1, 1, 1, 1, 4, 2)) for _ in range(a((0, 0, 1, 2)))],
            "points": points, "group": a(("-", "SG_Alpha_001", "SG_Alpha_001")), "names": rng.sample(known, a((0, 1, 3, 5))), "frame": a((0, 12, -1)), "comes for": single(u(0, 3)), "goes for": single(u(0, 3))}


def told(its):
    """The same for our program."""
    f = lambda *values: [bits(each) for each in values]  # noqa: E731
    line = [its["ball"], its["hangs"], its["on"], its["in air"], its["first"], its["file"], *f(*its["samus"], *its["ball at"], *its["its"], its["her angle"], its["angle"], its["samus low"], its["ball low"]),
            *f(*its["samus box"], *its["ball box"], *its["its box"], its["least"], its["most"], *its["look"]), its["layers"], 1, *f(*its["wall"]), its["ground"], len(its["floor"])]
    if its["ground"] == 2:
        line += [its["closed"], *f(*(each for corner in its["floor"] for each in corner))]
    line += [its["lands"], bits(its["drops"]), its["edge"], bits(its["at"]), len(its["traps"]), *(each for trap in its["traps"] for each in trap), len(its["shots"]), *its["shots"], len(its["points"])]
    for name, *place in its["points"]:
        line += [name, *f(*place)]
    return [*line, its["group"], len(its["names"]), *its["names"], its["frame"] & 0xFFFFFFFF, *f(its["comes for"], its["goes for"])]


def scored(rng):
    """The original's score of a landmark, and what ours is asked."""
    u, a = rng.uniform, rng.choice
    guest.begin()
    ranges, places, there = room(0x18), room(0x20), room(0x20)
    least, most = a((400.0, 600.0)), a((700.0, 1500.0))
    here = [u(-3000, 3000) for _ in range(6)]
    other = [here[0] + a((u(-300, 300), u(-12000, 12000), 0)), here[1] + a((0, 250, 1000, u(-250, 250), u(-1200, 1200))), here[2]] + [here[0] + a((-1, 1)) * a((u(0, 1600), u(0, 1600), 5000)), here[4], here[5]]
    line = [bits(each) for each in (least, most, *here, *other)]
    put(ranges, line[0], 0, 0, line[1])
    put(places + 4, *line[2:8])
    put(there + 4, *line[8:14])
    guest.call(0x5BE6C8, 0, ranges, places, there)
    return line, [f"score {uc.reg_read(S[0]):x}"]


def main():
    rng = random.Random("death_scene")
    ours = subprocess.Popen([os.environ["MSR_PROGRAM"]], stdin=subprocess.PIPE, stdout=subprocess.PIPE, text=True)

    def send(*line):
        print(*(each if isinstance(each, str) else f"{each:x}" for each in line), file=ours.stdin, flush=True)
        said = []
        while (its := ours.stdout.readline()) not in (".\n", ""):
            said.append(its.rstrip("\n"))
        return said

    def same(what, wanted, got):
        if wanted != got:
            raise SystemExit("\n".join([f"{what}", "original:", *wanted, "ours:", *got]))
    for _ in range(1500):
        line, wanted = scored(rng)
        same(line, wanted, send("score", *line))
    deaths = 3000
    for count in range(deaths):
        its = drawn(rng)
        got = send("death", *told(its))
        if not got:
            raise SystemExit(f"death {count}: ours came to an end: {its}")
        out.clear()
        wanted = Case(its, got[0].split()[1:]).run()
        same(f"death {count}: {its}", wanted, got[1:])
        said = {each.split()[0]: each.split() for each in wanted}
        _, from_afar, stays, turns, *_ = said["places"]
        problems, dropped = int(said["fit"][1], 16), sum(each.startswith("drops") for each in wanted)
        found.update(name for name, is_so in (
            ("where they are", stays == "1" and not dropped), ("from afar at a landmark", stays == "1" and dropped), ("she is moved", stays == "0" and dropped), ("only turned around", stays == "0" and not dropped),
            ("turns", turns == "1"), ("asks", "asks" in said), ("near", problems & 1), ("far", problems & 2), ("no floor", problems & 4), ("no room", problems & 0x40), ("plays", "plays" in said),
            ("plays the close one", "plays" in said and said["plays"][1] == "close"), ("the script's landmarks", "the" in said and its["names"]), ("the ball", its["ball"]), ("doesn't play", "plays" not in said)) if is_so)
    for case in ("where they are", "from afar at a landmark", "she is moved", "only turned around", "turns", "asks", "near", "far", "no floor", "no room", "plays the close one", "the script's landmarks", "doesn't play"):
        if found[case] < 15:
            raise SystemExit(f"hardly any case of {case}: {found}")
    print(f"1500 scores and {deaths} deaths alike: " + ", ".join(f"{case} {times}" for case, times in sorted(found.items())))


if __name__ == "__main__":
    main()
