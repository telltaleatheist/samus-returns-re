#!/usr/bin/env python3
"""The machine that chases Samus in Area 4, ours (src/game/world/diggernaut_chase.h) against the original's: how it begins with the level (0x419480) or by a script (0x416CFC, 0x416DA4), its step (0x4193A8) with
how fast time goes for it (0x5C5668), its way and the end of a stage (0x41859C, 0x418B74, 0x41745C), the camera's ends (0x4186C0), the camera and the music of the chase (0x418A48), its sound (0x4179EC,
0x41786C), what its drill meets (0x417DD8, 0x416AF4, 0x419188) with the angles that she is turned to (0x418CB4), where the rock breaks (0x4175FC), and that she is dead or safe (0x4175DC, 0x418B40), and that it is made anew (0x417980). Places, tunable
numbers and what stands around are drawn; after each request all that the machine keeps is compared, with the camera's ends and each effect.

Stood in for: classes (0x1EB828), who plays (0x1A5654, 0x1D8124), actions, how far they go and their time (0x1E1FF8, 0x1BBCD4, 0x5B3938, 0x5B3584), what the drill touches (0x1BD84C), blocks (0x5B4B04, 0x15D7AC), her
life, the level's landmarks and cameras (0x59D3D8, 0x1801E8, 0x162564), the music (0x26DAE0, 0x57A988), the blackboard (0x1C5428 and its streams), the checkpoint (0x1802E0), the level's script (0x18406C), the
effects, sounds (sounds_noted.py), and what every movement does in a step (0x345E24, 0x344458) and when it is made anew (0x3445B8). Run by the test ledger (docs/testing.md), which sets MSR_PROGRAM."""
import collections
import math
import os
from pathlib import Path
import random
import struct
import subprocess
import sys

sys.path.insert(0, str(Path(__file__).resolve().parent))
import life  # noqa: E402
import sounds_noted  # noqa: E402
from life import S0, bits, byte, guest, out, room, uc, word  # noqa: E402

STAGES = [("LM_Stage1Start", "ST_ManicMinerBot_Stage1", "path1", "walkright", 1), ("LM_Stage2Start", "ST_ManicMinerBot_Stage2", "path2", "walkleft", -1), ("LM_Stage3Start", "ST_ManicMinerBot_Stage3", "path3", "walkright", 1)]
NAMES = {0x708354: b"FullBody", 0x7313B8: b"Drill", 0x7313BC: b"DrillPlayer", 0x7313C0: b"actors/manicminer/mminer_follow_loop.wav", 0x7313C4: b"actors/manicminer/mminer_followdestroy_loop.wav",
         0x7313C8: b"actors/characters/manicminerbothidden/fx/impact.bcptl", 0x7313D4: b"ManicMinerBotChaseStageIdx", 0x707C60: b"ChaseFinished", 0x708230: b"", 0x7049F8: b"", 0x7088C0: b"METROID", 0x7089C4: b"manicminerbot"}
TABLE, TUNABLES, MUSIC_OF_GAME = 0x731594, 0x787108, 0x76F2C8
HIT, PUT, TURN, SCALE, ON, EMIT, CLASS, FAR, BOX = (guest.RETURN + 0x940 + 4 * i for i in range(9))
IMPACTS, BLOCKS = 10, 8
OF_BLOCKS, OF_LEVEL, OF_ENTITY, OF_CAMERA = 1, 2, 3, 4
found, now = collections.Counter(), {}
real = lambda value: struct.unpack("<f", struct.pack("<I", value))[0]                       # noqa: E731
floats = lambda *offsets: [uc.reg_read(S0 + i) for i in offsets]                            # noqa: E731
row = lambda values: "".join(f" {value:x}" for value in values)                             # noqa: E731
signed = lambda value: value - (1 << 32) if value >> 31 else value                          # noqa: E731


def held():
    """Where the camera looks across, and stands, between those ends: 0x336D88 and 0x336DC0."""
    said = []
    for ahead in (-900.0, -50.0, 0.0, 700.0, math.nan):
        guest.put(now["follows"] + 0x16C, bits(ahead))
        for at in (0x336D88, 0x336DC0):
            guest.call(at, now["follows"])
            said.append(uc.reg_read(S0))
    guest.put(now["follows"] + 0x16C, 0)
    return said


def stand_in(at, its):
    if at in guest.HOOKS:
        uc.hook_del(guest.HOOKS.pop(at))
    guest.CALLED[at] = its
    guest.HOOKS[at] = uc.hook_add(guest.UC_HOOK_CODE, guest.at_call, begin=at, end=at)


def say(line, answer=0):
    out.append(line)
    return answer


def answer(value):
    uc.reg_write(S0, value)
    return 0


def find_action():
    name = guest.said(guest.arg(2))
    return now["paths"][name] if guest.said(guest.arg(1)) == "FullBody" else 0


def path_seconds():
    at, seconds = floats(0, 1)
    return say(f"path from {at:x} for {seconds:x}", answer(bits(real(seconds) * real(now["rate"]))))


def motion():
    at, seconds = floats(0, 1)
    sp = uc.reg_read(guest.arm.UC_ARM_REG_SP)
    if guest.arg(1) not in now["paths"].values() or guest.arg(2) != 1 or guest.arg(3) != 1 or word(word(sp)) != 2:
        raise SystemExit("the original asks for another motion")
    x, y, z = now["goes"]
    guest.put(word(sp + 4), bits(1), 0, 0, x, 0, bits(1), 0, y, 0, 0, bits(1), z, 0, 0, 0, bits(1))
    return say(f"goes from {at:x} for {seconds:x}")


def touches():
    layers, told = guest.arg(1), word(uc.reg_read(guest.arm.UC_ARM_REG_SP))
    many = now["touches"] if layers != 0x20 else now["other"]
    for i, (whose, *rest) in enumerate(many):
        guest.put(told + (8 if layers != 0x20 else 4) + 0x38 * i, now["met"][whose], *rest)
    if layers != 0x20:
        guest.put(told + 4, len(many))
    return say(f"looks in {layers:x}", int(bool(many)))


def block():
    owner = guest.arg(0)
    return now["owners"].index(owner) - 8 + 0x1000 if owner in now["owners"][8:] else 0


def hit():
    of = guest.arg(1)
    turn, part = word(of + 0x18), word(of + 0x14)
    side = STAGES[signed(word(now["part"] + 0x17C))][4]
    if turn != 0x418CB4 or part != now["part"]:
        raise SystemExit(f"the original has another function for where she looks: {turn:x}")
    guest_turn = (0, bits(0 - side * real(0x3FC90FDB)), 0)                                   # 0x00418CB4
    out.append(f"hit {word(of + 4):x} by it {int(word(of + 8) == now['entity'])} {byte(of + 0xC)}{byte(of + 0xD)}{byte(of + 0xF)} turned 1 for {word(of + 0x64):x} edge {word(of + 0x24):x} at{row(guest.words(of + 0x28, 11))}"
               f" looks{row(guest_turn)}")
    if now["dies"]:
        uc.mem_write(now["life"] + 0x51, b"\2")
    return 1


def of_effect(what, values):
    now["effects"][guest.arg(0)][what] = values
    return 0


def section():
    now["values"] = values = room(0x5C)
    entries = room(0x20)
    guest.put(values + 4, entries, 2)
    guest.put(values + 0x1C, room(4), 0, 4)
    guest.put(entries, guest.hash_of(b"ManicMinerBotChaseStageIdx"), 0, ord("i" if now["kept"] is not None else "n"), guest.hash_of(b"ChaseFinished"), 1, ord("b" if now["over"] is not None else "n"))
    guest.put(values + 0x1C, 0x7313D4, 1)
    return values


def seek():
    now["place"] = guest.arg(1)
    return 0


def value():
    uc.mem_write(guest.arg(1), bytes([now["over"]]) if now["place"] else struct.pack("<i", now["kept"]))
    return 1


def keeps():
    now["kept"] = signed(word(guest.arg(1)))
    return 4


def shows_camera():
    if guest.arg(3) != 1 or word(uc.reg_read(guest.arm.UC_ARM_REG_SP)) != 1 or guest.arg(2) != (guest.arg(1) == now["cameras"]["CAM_ManicMinerBotRun"]):
        raise SystemExit("the original shows a camera otherwise")
    return say("camera " + next(name for name, at in now["cameras"].items() if at == guest.arg(1)))


def box():
    guest.put(guest.arg(0), 0, now["height"][0], 0, 0, now["height"][1], 0)
    return guest.arg(0)


def put_at():
    at = guest.words(guest.arg(1), 3)
    for i in range(3):
        guest.put(guest.arg(0) + 0x70 + 0x10 * i, at[i])
    return 0


def begins_stage():
    guest.put(guest.arg(2), now["given"][0])
    uc.mem_write(guest.arg(3), bytes([now["given"][1]]))
    return 0


STANDS = {0x1EB828: lambda: int(now["classes"].get(guest.arg(0)) == guest.arg(1)), 0x12091C: lambda: OF_BLOCKS, 0x1FA938: lambda: OF_LEVEL, 0x1A9700: lambda: OF_ENTITY, 0x1353E8: lambda: OF_CAMERA,
          0x1A5654: lambda: now["her"], 0x1D8124: lambda: int(guest.arg(1) == now["her"]), 0x1E1FF8: lambda: say(f"it plays '{guest.said(guest.arg(1))}' {uc.reg_read(S0):x} {guest.arg(2)}", 1), 0x1BBCD4: find_action,
          0x5B3584: path_seconds, 0x5B3938: motion, 0x1BD84C: touches, 0x5B4B04: block, 0x15D7AC: lambda: say(f"broken {guest.arg(0) - 0x1000}") if guest.arg(1) == 2 and not guest.arg(2) else sys.exit("another state"),
          0x59D3D8: lambda: now["points"].get(guest.text_at(guest.arg(1)).decode(), 0), 0x1801E8: lambda: now["cameras"].get(guest.text_at(guest.arg(1)).decode(), 0), 0x162564: shows_camera,
          0x1802CC: lambda: now["camera"], 0x18267C: lambda: now["follows"] if guest.arg(1) == guest.name(b"METROID") else 0, 0x26DAE0: lambda: 0,
          0x57A988: lambda: say(f"music {guest.arg(1)} {uc.reg_read(S0 + 1):x}"), 0x1C5428: section, 0x1D1240: seek, 0x1D1230: value, 0x1D1378: keeps, 0x1D42CC: lambda: 0, 0x1D9F34: lambda: guest.new_name(guest.arg(0), b"a"),
          0x18406C: lambda: say(f"stage {guest.arg(2)} is over {guest.arg(3)}"), 0x344458: lambda: 0, 0x3445B8: lambda: 0, 0x1D6480: lambda: say(f"shown {guest.arg(1)}"), 0x1D73E0: put_at,
          0x1D7200: lambda: guest.put(guest.arg(0) + 0xA4, *guest.words(guest.arg(1), 3)) or 0, 0x1D0E40: begins_stage, 0x19DEA4: lambda: now["drill"] if guest.said(guest.arg(1)) == "Drill" else now["for her"],
          0x1A3BEC: lambda: guest.ALLOCATOR, 0x142AA4: lambda: now["effects"].pop(guest.arg(1)) and 0, 0x2FE4A0: lambda: 0, 0x541FE4: lambda: 0, 0x20EE90: lambda: 0,
          HIT: hit, PUT: lambda: of_effect("at", guest.words(guest.arg(1), 3)), TURN: lambda: 0, SCALE: lambda: 0, ON: lambda: of_effect("on", guest.arg(1)), EMIT: lambda: of_effect("emits", guest.arg(1)),
          CLASS: lambda: OF_CAMERA, FAR: lambda: answer(now["distance"]), BOX: box,
          0x1802E0: lambda: say(f"keeps {guest.text_at(word(guest.arg(1))).decode()} at {guest.text_at(word(guest.arg(2))).decode()}", 1)}


class Original:
    def __init__(self, tunables, points, seconds):
        guest.begin()
        for at, text in NAMES.items():
            guest.new_name(at, text)
        for i, (*names, side) in enumerate(STAGES):
            for k, text in enumerate(names):
                guest.new_name(TABLE + 0x14 * i + 4 * k, text.encode())
            guest.put(TABLE + 0x14 * i + 0x10, bits(side))
        for at, its in STANDS.items():
            stand_in(at, its)
        sounds_noted.listen()
        if 0x345E24 not in guest.HOOKS:                                                      # its base's step does nothing here but take its own (0x418B74), in that time
            guest.HOOKS[0x345E24] = uc.hook_add(guest.UC_HOOK_CODE, lambda *_: uc.reg_write(guest.arm.UC_ARM_REG_PC, 0x418B74), begin=0x345E24, end=0x345E24)
        uc.mem_write(guest.GAME, bytes(0x1C00))
        guest.put(guest.GAME + 0x318, guest.SCENARIO)
        guest.put(TUNABLES + 0x38, *tunables)
        self.part, self.entity, self.settings = room(0x1C8), room(0x1C8), room(0x38)
        now.clear()
        now.update(part=self.part, entity=self.entity, her=room(0x1C8), life=room(0xF8), camera=room(0xC90), follows=room(0x1C4), kept=None, over=None, goes=(0, 0, 0), classes={}, dies=False,
                   cameras={name: room(0x5C) for name in ("CAM_ManicMinerBotRun", "CAM_Default")}, points={}, paths={}, drill=room(0x90), effects={}, place=0)
        now["for her"] = room(0x90)
        self.music, self.playing = room(0x4F0), room(0xC)
        guest.put(MUSIC_OF_GAME, self.music)
        guest.put(self.music + 0xF0, self.playing)
        for (name, *_), point in zip(STAGES, points):
            if point:
                now["points"][name] = at = room(0x2C)
                guest.put(at + 0x14, *point)
        for i, its in enumerate(seconds):
            now["paths"][f"path{i + 1}"] = at = room(0x20)
            guest.put(at + 0x10, its)
        table = room(0x100)
        guest.put(table + 8, PUT, TURN, SCALE)
        guest.put(table + 0x20, ON)
        guest.put(table + 0x2C, EMIT)
        for _ in range(IMPACTS):
            at = room(8)
            guest.put(at, table)
            now["effects"][at] = {"at": (0, 0, 0), "on": 1, "emits": 0}
        self.effects = list(now["effects"])
        guest.put(row_of := room(4 * IMPACTS), *self.effects)
        uc.mem_write(self.part, bytes(0x1C8))
        guest.put(self.part + 8, self.entity)
        guest.put(self.part + 0x17C, 0xFFFFFFFF)
        guest.put(self.part + 0x18C, room(8 * 64), 0, 64, 10, 0x0F01, guest.ALLOCATOR)
        guest.put(self.part + 0x1AC, IMPACTS, 0, row_of)
        guest.new_name(self.part + 0x1C0, b"")
        for at, its in ((0x60, scenario := room(0x54C)), (0x15C, room(0x34)), (0x194, room(0x40)), (0x1A0, room(0x94))):
            guest.put(self.entity + at, its)
        guest.put(scenario + 0x4D8, room(0x10))
        for i in range(3):
            guest.put(self.entity + 0x64 + 0x14 * i, bits(1))
            guest.put(self.entity + 0xB0 + 4 * i, bits(1))
        guest.put(self.entity + 0xBC, 7)
        guest.put(now["her"] + 0x130, now["life"])
        lives, camera, shape = room(0x100), room(0x100), room(0x20)
        guest.put(now["life"], lives)
        guest.put(lives + 0x8C, HIT)
        guest.put(now["follows"], camera)
        guest.put(camera + 8, CLASS)
        guest.put(camera + 0x9C, FAR)
        for at in (0x184, 0x18C):
            guest.put(now["follows"] + at, 0xFF7FFFFF, 0x7F7FFFFF)
        guest.put(now["drill"] + 0x74, drill := room(0x90))
        guest.put(now["for her"] + 0x74, drill)
        guest.put(drill, shape)
        guest.put(shape + 0x10, BOX)
        # As in our program: nobody's, the level's, of blocks but none of them, hers, another's, and from 8 on the blocks
        now["owners"] = [0, *(room(0x100) for _ in range(7 + BLOCKS))]
        now["met"] = []
        for i, owner in enumerate(now["owners"]):
            guest.put(collider := room(0x90), 0, 0, owner)
            guest.put(at := room(0xC), 0, 1000, collider)
            now["met"].append(at)
            now["classes"][owner] = OF_BLOCKS if i == 2 or i >= 8 else OF_LEVEL if i == 1 else OF_ENTITY
        guest.put(now["owners"][3] + 8, now["her"])
        guest.put(now["owners"][4] + 8, room(0x1C8))

    def do(self, what, *given):
        part = self.part
        guest.put(self.playing + 8, 0)
        if what == "begin":
            over, stage, fights = given
            now.update(over=None if not over else over == 2, kept=None if not stage else stage - 2)
            guest.put(self.playing + 8, 3 if fights else 1)
            guest.call(0x419480, part)
        elif what == "script":
            now["given"] = given[:2]
            guest.put(self.playing + 8, 3 if given[2] else 1)
            uc.mem_write(now["life"] + 0x51, b"\1")
            guest.call(0x416CFC, part, room(0x24))
        elif what == "safe":
            guest.call(0x418B40, part)
        elif what == "dead":
            guest.call(0x4175DC, part)
        elif what == "goes":
            delta, *angles, x, y, z = given
            now["goes"] = x, y, z
            guest.put(self.entity + 0xA4, *angles)
            uc.reg_write(S0, delta)
            guest.call(0x418B74, part)
        elif what == "renew":
            guest.call(0x417980, part)
        elif what == "away":
            guest.call(0x41745C, part)
        elif what == "step":
            delta, now["rate"], fights, now["dies"], dead, x, y, z, *bounds, low, high, now["distance"], field = given[:16]
            rest = list(given[16:])
            guest.put(self.playing + 8, 3 if fights else 1)
            if dead:
                uc.mem_write(now["life"] + 0x51, b"\2")
            for i, each in enumerate((x, y, z)):
                guest.put(now["her"] + 0x70 + 0x10 * i, each)
            guest.put(now["drill"] + 0x78, *bounds)
            now["height"] = low, high
            guest.put(now["follows"] + 0x4C, field)
            take = lambda: [rest.pop(0) for _ in range(13)]                                 # noqa: E731
            now["touches"] = [take() for _ in range(rest.pop(0))]
            now["other"] = [take()] if rest.pop(0) else []
            uc.reg_write(S0, delta)
            guest.call(0x4193A8, part)
        said = [each for each in (*out, *sounds_noted.said())]
        out.clear()
        stage, at = signed(word(part + 0x17C)), word(part + 0x184)
        run = now["cameras"]["CAM_ManicMinerBotRun"]
        first, count = guest.words(part + 0x18C, 2)
        cameras = [each for each in said if each.startswith("camera")]
        said = [each for each in said if not each.startswith("camera")] + cameras[-1:]
        broken = sorted({each for each in said if each.startswith("broken")})                 # one that two touches break is broken once
        said = [each for each in said if not each.startswith("broken")] + broken
        return [*said, f"=kept {-9 if now['kept'] is None else now['kept']} far{row(guest.words(run + 0x50, 2))}",
                f"=stage {stage} safe {byte(part + 0x188)} dead {byte(part + 0x189)} chases {byte(part + 0x18A)} open {byte(part + 0x1A4)} sound '{guest.said(part + 0x1C0)}' {word(part + 0x1C4):x}",
                f"=at {at:x}{row(word(self.entity + 0x70 + 0x10 * i) for i in range(3))}{row(guest.words(self.entity + 0xA4, 3))}", f"=ends{row(guest.words(now['follows'] + 0x184, 4))}", f"=looks{row(held())}",
                f"=spans{row(guest.words(first, 2 * count))}", f"=shows {signed(word(part + 0x1B0))}",
                *(f"=impact {i} on {its['on']} {its['emits']}{row(its['at'])}" for i, its in enumerate(now["effects"].values()))]


def touch(rng, drill_y, half, whose):
    y = drill_y + rng.choice((rng.uniform(-half, half), rng.uniform(-1.2 * half, 1.2 * half)))
    up = rng.choice((1, -1, 0, rng.uniform(-1, 1), rng.uniform(-1, 1)))
    return [whose, rng.randrange(1 << 20), *(bits(each) for each in (rng.uniform(-900, 900), y, 0, rng.uniform(-1, 1), rng.uniform(-1, 1), 0, rng.uniform(-1, 1), up, 0, rng.random())), 0x58]


def requests(rng):
    yield "begin", rng.choice((0, 0, 1, 1, 2)), rng.choice((0, 0, 1, 2, 3, 4, 5)), 1
    for _ in range(60):
        what = rng.choice(("step",) * 24 + ("goes",) * 3 + ("script", "script", "begin", "safe", "dead", "renew", "renew"))
        if what == "begin":
            yield what, rng.choice((0, 0, 1, 2)), rng.choice((0, 1, 2, 3, 4, 5)), rng.randrange(2)
        elif what == "script":
            yield what, bits(rng.choice((0, 1, 2, 2, 3, -1, 1.7))), rng.randrange(2), rng.randrange(2)
        elif what in ("safe", "dead", "renew"):
            yield (what,)
        elif what == "goes":
            yield what, bits(1 / 30), *(bits(rng.choice((0, 0, rng.uniform(-3, 3)))) for _ in range(3)), *(bits(rng.uniform(-60, 60)) for _ in range(3))
        else:
            x, y, half = rng.uniform(-9000, 9000), rng.uniform(-9000, 0), rng.uniform(50, 500)
            whose = lambda: rng.choice((0, 1, 1, 1, 1, 1, 2, 4, *range(8, 8 + BLOCKS), 3 if rng.random() < 0.3 else 1))   # noqa: E731
            many = [touch(rng, y, half, whose()) for _ in range(rng.choice((0, 0, 1, 2, 3, 4, 6, 10)))]
            other = [touch(rng, y, half, rng.choice((3, 3, 3, 4, 1)))] if rng.random() < 0.12 else []
            wide = rng.uniform(1, 300)
            numbers = (rng.choice((1 / 30, 1 / 60, 0.1)), rng.choice((1, 1, 0.5, 20 if rng.random() < 0.2 else 1)))
            yield (what, *(bits(each) for each in numbers), rng.randrange(2), int(rng.random() < 0.7), int(rng.random() < 0.02), *(bits(each) for each in (x + rng.choice((0, 300, -300, 900, -900, rng.uniform(-4000, 4000))), y, 0)),
                   *(bits(each) for each in (x - wide, y - half, x + wide, y + half, -half, half, rng.uniform(600, 3000), rng.uniform(20, 70))), len(many), *(each for its in many for each in its), len(other), *(each for its in other for each in its))
    yield ("away",)


def main():
    rng = random.Random("diggernaut_chase")
    ours = subprocess.Popen([os.environ["MSR_PROGRAM"]], stdin=subprocess.PIPE, stdout=subprocess.PIPE, text=True)

    def send(*line):
        print(*(each if isinstance(each, str) else f"{each:x}" for each in line), file=ours.stdin, flush=True)
        said = []
        while (its := ours.stdout.readline()) not in (".\n", ""):
            said.append(its.rstrip("\n"))
        return said

    count = 0
    for _ in range(60):
        near, slow = rng.uniform(0, 800), rng.uniform(0.2, 1.5)
        tunables = [bits(each) for each in (rng.uniform(0, 900), rng.uniform(0, 1), near, near + rng.uniform(100, 3000), slow, rng.uniform(slow, 4))]
        points = [[bits(rng.uniform(-9000, 9000)) for _ in range(3)] + [bits(rng.uniform(-3, 3)) for _ in range(3)] if rng.random() < 0.9 else None for _ in STAGES]
        seconds = [bits(rng.choice((0.3, 1, 3, 20))) for _ in STAGES]
        theirs = Original(tunables, points, seconds)
        send("new", *tunables, *(each for point in points for each in ([1, *point] if point else [0])), *seconds)
        for line in requests(rng):
            wanted, got = theirs.do(*line), send(*line)
            count += 1
            found["gone"] += not now["effects"]
            if sorted(wanted) != sorted(got):
                a, b = set(wanted) - set(got), set(got) - set(wanted)
                raise SystemExit(f"request {count}: {line}\n  original " + "\n           ".join(sorted(a)) + "\n  ours     " + "\n           ".join(sorted(b)))
            found.update(" ".join(each.split()[:2 if each.startswith(("stage", "camera", "music")) else 1]) for each in wanted if not each.startswith("="))
            found["anew"] += line[0] == "renew"
            found["spans"] += any(each.startswith("=spans ") for each in wanted)
            found["two spans"] += any(each.startswith("=spans ") and len(each.split()) > 3 for each in wanted)
            if not now["effects"]:                                                           # it is over with it
                break
            found["over alive"] += any(each.startswith("stage") and each.endswith("1") for each in wanted)
    for case in ("anew", "spans", "two spans", "over alive", "hit", "broken", "keeps", "shown", "goes", "sound", "stops", "camera CAM_ManicMinerBotRun", "camera CAM_Default", "music 3", "music 1", "stage 0", "stage 1", "stage 2"):
        if found[case] < 8:
            raise SystemExit(f"hardly any case of {case}: {found[case]}\n{found}")
    print(f"{count} requests alike: " + ", ".join(f"{number} {what}" for what, number in sorted(found.items())))


if __name__ == "__main__":
    main()
