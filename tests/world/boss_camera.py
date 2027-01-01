#!/usr/bin/env python3
"""The controller of a boss's fight, ours (src/game/camera/boss_camera.h) against the original's: BOSS as it is made (0x2D473C), with all of its own functions, given the camera
(0x2D4528), stepped (0x35D4E8, 0x2D36A8, 0x2D3884) or told to be there at once (0x35D504), set back (0x2D2B54) and taken from it (0x2D4698), given another boss or none (0x2D2BFC), and asked whether it is over (0x2D2A84). A drawn
Samus and a drawn boss go through drawn regions and through those of the first level on the player's cartridge; the boss dies now and then, and lives again. After each step all that
the controller has is compared bit by bit, with the shaking that it asks for.

"fall": Samus lands far below, while the camera that has only just begun still shows a Gamma up in its cave, in a region of Area 3: it says how long she is out of the picture.

The music that goes with the fight is asked for by the original too (0x57A988), and the game is told which boss it is (0x26DAE0); given is what music goes on.

Given: where the two are and how large they are, Samus's speed, whether she is the ball, whether the boss has a boss's AI, and its action's tag (0x1ED38C). How much around the boss is
to be seen is the original's too (0x5BAA4C, 0x5C1C54, a Gamma's 0x5C1EA4), and so is that its arena has a floor and a ceiling (0x5BA564, 0x5ABCA8), whose places are given. Without a player or a level the original reads through null. Run by the test ledger (docs/testing.md), which sets MSR_PROGRAM."""
import math
import os
from pathlib import Path
import random
import subprocess
import sys

sys.path.insert(0, str(Path(__file__).resolve().parent))
import boundary_camera as boundary  # noqa: E402
from boundary_camera import at, bits, guest, handle, uc, word, words, zeros  # noqa: E402

S = [getattr(guest.arm, f"UC_ARM_REG_S{i}") for i in range(3)]
STATICS = {0x78E388: (0.5, 0.25, 1), 0x78E3D0: (-1, 0, 0), 0x78E3C4: (1, 0, 0), 0x78E394: (0, 0, 0), 0x78E3E8: (0, 0, -1), 0x78E3DC: (0, 0, 1), 0x78E438: (0, 1, 0)}
FLOATS = ("x", "y", "z", "vy", "wide", "tall", "lifted", "bx", "by", "bz", "bwide", "btall", "blifted", "boxx", "boxy", "delta", "nearest", "farthest", "cx", "cy", "cz", "ax", "ay", "floor", "ceiling")
WHOLE = ("ball", "moves", "state", "ai", "watched", "tag", "level camera", "enabled", "jumps", "has floor", "has ceiling", "what", "kind", "music")
NO_MORE = 4                                            # with the Diggernaut's own answer to how much is seen above and below her (0x3DC9CC)
GAMMA = 3                                              # of "ai", beside none of a boss, one and none at all: a Gamma's
KINDS = (b"queen", b"gammaevolved", b"zeta", b"omega")
now, asked = {}, []


def is_a():
    """The two are told apart by who is asked: the class itself isn't looked at, as asking for it here would call the original within itself."""
    which = guest.arg(0)
    return int(now["ball"]) if which == at["movement"] else int(which == at["ai"] and now["ai"] != 0)


def seen_from():
    for register, name in zip(S, ("cx", "cy", "cz")):
        uc.reg_write(register, now[name])
    return 0


def shake():
    asked.append("shakes " + " ".join(f"{x:08x}" for x in words(guest.arg(2), 3)))
    return 1


def stop():
    asked.append("stops")
    return 1


for address, answer in {0x1EB828: is_a, 0x1ED38C: lambda: int(now["tag"] and guest.arg(1) == word(0x2D2B4C)), 0x1ED108: seen_from, 0x26EFC0: shake, 0x26F3C8: stop, 0x2E87CC: lambda: 0, 0x2C1148: lambda: 0}.items():
    guest.CALLED[address] = answer
    uc.hook_add(guest.UC_HOOK_CODE, guest.at_call, begin=address, end=address)


class Original(boundary.Original):
    def __init__(self, file):
        super().__init__(file, [0] * 6, True, [])
        p = at["part"]
        for where, value in {0x34: -1, 0x38: -1, 0x100: 500, 0xCC: 45, 0xE4: 1, 0xE8: 1, 0xEC: 1, 0xF0: -1}.items():   # as it is made (0x2EBE34)
            guest.put(p + where, bits(value))
        for where, value in STATICS.items():
            guest.put(where, *map(bits, value))
        at.update(movement=zeros(0x400), shown=zeros(0x5C), boss=zeros(0x1D0), life=zeros(0xF4), ai=zeros(0x14B4), settings=zeros(0x5B8), animation=zeros(0x180), floor=zeros(0x24), ceiling=zeros(0x24), sounds=zeros(0x4F0))
        guest.put(at["animation"] + 0x30, zeros(0x14C))
        guest.put(at["ai"], 0x6D0000)
        guest.put(table := zeros(0x1B0), *words(0x6D0000, 0x1B0 // 4))
        guest.put(table + 0x170, word(0x6DA848 + 0x170))
        self.tables = {NO_MORE: table}
        guest.put(at["settings"], 0x6DB100)
        for where in (0x814, 0xA80, 0xCD0):
            guest.put(at["ai"] + where, at["settings"])
        guest.put(word(0x2D4730), at["sounds"])
        guest.put(at["boss"] + 0x15C, at["animation"])
        for where in (guest.GAME + 0x17F4, guest.GAME + 0x17F8, word(0x2D2F90)):
            guest.new_name(where, b"")
        for where, name in ((0x7083AC, b"gamma"), (0x708FC4, b"zeta"), (0x7089BC, b"omega")):
            guest.new_name(where, name)
        at.update(kind=zeros(0x60), mode=zeros(0x10), goes=zeros(0x10))
        guest.put(at["boss"] + 0x5C, at["kind"])
        guest.put(at["mode"] + 8, 3)                   # play
        guest.put(at["sounds"] + 8, at["mode"])
        guest.put(at["sounds"] + 0xF0, at["goes"])
        made = zeros(0x228)                            # four of its numbers aren't set until the boss dies
        guest.call(0x2D473C, made)
        guest.put(made + 0x8C, handle(p))
        self.at, self.shown = made, handle(at["shown"])
        self.of_boss = handle(at["boss"])
        guest.put(at["boss"] + 0x124, self.of_boss)

    def virtual(self, way, *arguments):
        guest.call(word(word(self.at) + way), self.at, *arguments)
        return uc.reg_read(guest.R[0])

    def step(self, given):
        now.update(given)
        asked.clear()
        c, player, boss = self.at, at["player"], at["boss"]
        guest.put(guest.GAME + 0xFC, at["player's"])
        guest.put(player + 0xFC, *(given[name] for name in "xyz"))
        guest.put(player + 0xCC, given["wide"], given["tall"], 0, given["lifted"])
        guest.put(player + 0x148, at["movement"] if given["moves"] else 0)
        guest.put(at["movement"] + 0x90, 0, given["vy"], 0)
        for where, name in ((0x70, "bx"), (0x80, "by"), (0x90, "bz")):
            guest.put(boss + where, given[name])
        guest.put(boss + 0xCC, given["bwide"], given["btall"], given["bwide"], given["blifted"])
        guest.put(boss + 0x12C, at["life"])
        guest.put(boss + 0x16C, at["ai"] if given["ai"] != 2 else 0)
        for where, name in ((0x960, "floor"), (0x964, "ceiling")):   # the landmarks that a script named (0x2E8D20, 0x2E8E60)
            guest.put(at[name] + 0x18, given[name])
            guest.put(at["ai"] + where, at[name] if given["has " + name] else 0)
        uc.mem_write(at["life"] + 0x51, bytes([given["state"]]))
        guest.put(at["ai"], self.tables.get(given["ai"], 0x6D0000))
        guest.put(at["settings"], 0x6DB1EC if given["ai"] == GAMMA else 0x6DB100)
        for where in (0x1E0, 0x2C8):                   # an Alpha's and a Gamma's
            guest.put(at["settings"] + where, given["boxx"], given["boxy"], 0)
        guest.put(at["shown"] + 0x50, given["nearest"], given["farthest"])
        guest.put(c + 0x90, self.shown if given["level camera"] else 0)
        uc.mem_write(c + 8, bytes([given["enabled"]]))
        for way, value in {0x44: 1, 0x50: 45, 0x80: -1}.items():     # the depth, the field, and that it looks back along z
            guest.put(at["view"] + way, bits(value))
        guest.put(at["view"] + 0x78, given["ax"], given["ay"])
        guest.new_name(at["kind"] + 0x38, KINDS[given["kind"]])
        guest.put(at["goes"] + 8, given["music"])
        guest.put(at["sounds"] + 0x49C, 0)
        guest.call(0x2D2BFC, c, boss if given["watched"] else 0)
        if given["what"] == 1:
            self.virtual(0x18, at["camera"])
        elif given["what"] == 2:
            self.virtual(0x1C)
        elif given["what"] == 3:
            self.virtual(0x44)
        elif given["what"] == 4:
            self.virtual(0x38)
        elif given["what"] == 5:
            guest.call(0x2D2D9C, c)
        if word(c + 0xC):
            uc.reg_write(S[0], given["delta"])
            self.virtual(*((0x20, 1) if given["jumps"] else (0x28,)))
        over = self.virtual(0x2C)
        numbers = (*words(c + 0x28, 1), *words(c + 0x34, 18), *words(c + 0xFC, 6), *words(c + 0x118, 3), *words(c + 0x12C, 7), *words(c + 0x158, 12), *words(c + 0x1B8, 22), *words(c + 0x214, 5))
        region, regions = word(at["part"] + 0xC80), at["regions"]
        return " ".join([*(f"{x:08x}" for x in numbers), str(regions.index(word(region + 8)) if region else -1), *map(str, uc.mem_read(c + 0x148, 5)), str(uc.mem_read(c + 0x210, 1)[0]), str(over), *asked, *self.music()])

    def music(self):
        state = word(at["sounds"] + 0x49C)
        kind, group = (guest.said(guest.GAME + where).strip("-") or "-" for where in (0x17F8, 0x17F4))
        return f"asks {state} {word(at['sounds'] + 0x4A0) if state else 0:x} {uc.mem_read(at['sounds'] + 0x44, 1)[0]} fights {kind} {group}".split()


NAMES = ["time", *(f"{a}.{b}" for a in ("now", "wanted") for b in "px py pz dx dy dz field roll depth".split()), *(f"{a}.{b}" for a in ("followed", "to follow") for b in "xyz"),
         "distance", "wants distance", "distance speed", *"last.x last.y last.z push.x push.y pushes.x pushes.y".split(), *(f"seen{i}.{b}" for i in range(4) for b in "xyz"), *(f"{a}.{b}" for a in ("samus", "boss", "samus size", "boss size", "most", "least") for b in "xyz"),
         "left", "right", "below", "above", "nears", "nears less", "goes", "goes less", "share", "region", "held", "region changed", "change waits", "holds x", "holds y", "dead", "over"]


def alike(original, i, numbers, whole):
    given = {name: bits(numbers[name]) for name in FLOATS} | {name: int(whole[name]) for name in WHOLE}
    print("step", *(f"{given[name]:08x}" for name in FLOATS), *(given[name] for name in WHOLE), file=ours.stdin, flush=True)
    wanted, got = original.step(given).split(), ours.stdout.readline().split()
    if wanted != got:
        different = [f"{name}: {w} {g}" for name, w, g in zip(NAMES, wanted, got) if w != g]
        raise SystemExit(f"step {i} differs, the original's first: {different[:12]} {wanted[82:]} {got[82:]} ({len(wanted)}, {len(got)}, {len(NAMES)}), {whole}")
    return wanted


def walk(rng, file, regions, steps, seen):
    original = Original(file)
    print("regions", file.hex(), file=ours.stdin)
    low_x, low_y, high_x, high_y = boundary.box_of(regions[rng.randrange(len(regions))])
    place = [rng.uniform(low_x, high_x), rng.uniform(low_y, high_y)]
    other = [place[0] + rng.uniform(-900, 900), place[1] + rng.uniform(-300, 500)]
    speed, pace, dead, left = [0, 0], [0, 0], 0, 0
    nearest, farthest = rng.choice(((1665.8, 2500), (1200, 1900), (400, 5000), (1665.8, 1700)))
    sizes = dict(wide=rng.uniform(50, 120), tall=rng.uniform(80, 180), lifted=rng.choice((0, 40)), bwide=rng.uniform(80, 400), btall=rng.uniform(80, 400), blifted=rng.choice((0, 90)),
                 boxx=rng.choice((150, 0, 700)), boxy=rng.choice((150, 0, 700)))
    ends = {"floor": place[1] + rng.uniform(-900, 0), "ceiling": place[1] + rng.uniform(0, 900)}
    has_ends = {"has " + name: rng.random() < 0.4 for name in ends}
    kind = rng.randrange(len(KINDS))
    ball, ai, shown, watched = 0, rng.choice((1, 1, GAMMA, NO_MORE, NO_MORE, 0, 2)), 1, 1
    for i in range(steps):
        left -= 1
        if left < 0:
            left = rng.randrange(5, 50)
            speed, pace = [rng.uniform(-900, 900), rng.choice((0, 0, -700, 700))], [rng.uniform(-900, 900), rng.uniform(-500, 500)]
            ball = rng.random() < 0.2
            dead = 60 if not dead and rng.random() < 0.15 else dead
        dead = max(0, dead - 1)
        delta = rng.choice((1 / 30, 1 / 30, 1 / 30, 1 / 60, 0.1))
        for axis in (0, 1):
            place[axis] += speed[axis] * delta
            other[axis] += (pace[axis] + (place[axis] - other[axis]) * 0.4) * delta
            if abs(place[axis] - (low_x, low_y)[axis]) > 4000:
                speed[axis] = -speed[axis]
        numbers = sizes | dict(x=place[0], y=place[1], z=rng.choice((0, 0, -30)), vy=speed[1], bx=other[0], by=other[1], bz=0, delta=delta, nearest=nearest, farthest=farthest, cx=place[0] + rng.uniform(-300, 300),
                               cy=place[1] + rng.uniform(-200, 200), cz=rng.choice((1665.8, 1200, 499, 2999, 15000)), ax=rng.choice((0, 0, 0.2)), ay=rng.choice((0, 0, -0.2))) | ends
        whole = dict(ball=ball, moves=rng.random() < 0.97, state=2 if dead else 1, ai=ai, watched=watched and rng.random() < 0.98, tag=rng.random() < 0.3, enabled=rng.random() < 0.97, jumps=rng.random() < 0.03,
                     what=1 if i == 0 else rng.choice((1, 2, 3, 4, 5)) if rng.random() < 0.05 else 0) | has_ends | {"level camera": shown and rng.random() < 0.98, "kind": kind, "music": rng.choice((1, 3))}
        wanted = alike(original, i, numbers, whole)
        has = dict(zip(NAMES, wanted))
        value = lambda name: boundary.struct.unpack("<f", bytes.fromhex(has[name])[::-1])[0]  # noqa: E731
        for name, is_so in (("a dead one", has["dead"] == "1"), ("shakes", "shakes" in wanted), ("stops shaking", "stops" in wanted), ("over", has["over"] == "1"), ("a fight's music", "asks 3" in " ".join(wanted)), ("calm again", "asks 1" in " ".join(wanted)), ("the ball", ball), ("no boss's AI", ai in (0, 2)), ("a Gamma", ai == GAMMA),
                            ("as near as it gets", has["wants distance"] == f"{bits(nearest):08x}"), ("as far as it gets", has["wants distance"] == f"{bits(farthest):08x}"),
                            ("a region beside her", value("left") < 250 or value("right") < 250), ("slower", 0 < value("goes") < value("goes less") * 2), ("jumps", whole["jumps"]), ("down to its floor", has_ends["has floor"] and has["least.y"] == f"{bits(ends['floor']):08x}"),
                            ("up to its ceiling", has_ends["has ceiling"] and has["most.y"] == f"{bits(ends['ceiling']):08x}"),
                            ("in between", nearest < value("wants distance") < farthest)):
            seen[name] = seen.get(name, 0) + bool(is_so)
    return steps


def drawn(rng):
    steps, seen = 0, {}
    for _ in range(40):
        regions = [boundary.a_region(rng, 900) for _ in range(5)]
        steps += walk(rng, boundary.file_of(regions), regions, 200, seen)
    return boundary.said(steps, seen)


def real(rng):
    steps, seen = 0, {}
    for data in boundary.camera_files():
        regions = boundary.regions_in(data)
        for _ in range(12):
            steps += walk(rng, data, regions, 200, seen)
    return boundary.said(steps, seen)


def fall(_):
    """As a made-up player fell on the way through Area 3, by round numbers: up to 3212, the floor is at 2627."""
    region = "collision_camera_027"
    data, = (each for each in boundary.camera_files("s036") if region.encode() in each)
    original = Original(data)
    print("regions", data.hex(), file=ours.stdin)
    x, y, up, landed, seen = -590, 3142, 790, None, None
    own = dict(z=0, wide=80, tall=190, lifted=-32, bx=-3.3, by=3182, bz=0, bwide=360, btall=80, blifted=0, boxx=400, boxy=400, delta=1 / 30, nearest=1665.81, farthest=2250, cx=-827, cy=3134.6, cz=1665.8,
               ax=0, ay=0, floor=0, ceiling=3600)
    whole = dict.fromkeys(WHOLE, 0) | {"moves": 1, "state": 1, "ai": GAMMA, "watched": 1, "level camera": 1, "enabled": 1, "has ceiling": 1, "kind": 1, "music": 3}
    out, pace = 0, 1
    for i in range(120):
        pace += (10 - pace) * 0.1                                     # how fast the camera's part has it go, as in play: it was given the camera just now
        guest.put(at["part"] + 0xE8, bits(pace))
        print(f"interp {bits(pace):08x}", file=ours.stdin)
        has = dict(zip(NAMES, alike(original, i, own | dict(x=x, y=y, vy=up), whole | {"what": i == 0})))
        eye_y, eye_z = (boundary.struct.unpack(">f", bytes.fromhex(has["now." + each]))[0] for each in ("py", "pz"))
        low = eye_y - eye_z * 0.6 * math.tan(math.radians(22.5))      # the picture's lower edge
        feet = y - 84.656
        out += feet + 158 < low
        if landed is None and y == 2627:
            landed = i
        elif landed is None:
            up = max(up - 3700 / 30, -1862)
            x, y = x + 20, max(y + up / 30, 2627)
        if landed is not None and seen is None and feet >= low:
            seen = i
    if not out or seen is None:
        raise SystemExit(f"she is never out of the picture, or never back: {out} {seen}")
    return f"120 steps want what the original's do: she lands in step {landed}, is wholly out of the picture for {out} steps, and is wholly in it {seen - landed} after she landed"


if __name__ == "__main__":
    ours = subprocess.Popen([os.environ["MSR_PROGRAM"]], stdin=subprocess.PIPE, stdout=subprocess.PIPE, text=True)
    print({"drawn": drawn, "real": real, "fall": fall}[sys.argv[1]](random.Random("boss " + sys.argv[1])))
