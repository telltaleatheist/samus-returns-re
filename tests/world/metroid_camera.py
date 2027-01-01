#!/usr/bin/env python3
"""The controller that follows Samus, ours (src/game/camera/metroid_camera.h) against the original's: METROID as it is made (0x33737C), with all of its own
functions, given the camera (0x337250), stepped (0x33715C) and set back (0x14B090, 0x337344, 0x3362B4). A drawn Samus walks, runs, jumps, spins and hangs through
drawn regions and through those of the first level on the player's cartridge, and looks up, down and to either side. At times she is the ball, which rolls, falls, holds on or flies by the Spider Boost. After each step all that the controller
has is compared bit by bit.

What it asks of Samus is given: where she is, how she faces, her speed, whether she is in the air, her jumps in a spin, the tags of her action (0x1ED38C),
whether she climbs a ledge (0x1BECA4), and how far up or down her upper half aims. The aim's state and the free aim's angle
are given too. The regions are found as in play. Without a player the original reads through null (0x35C85C). Run by the test ledger (docs/testing.md), which sets MSR_PROGRAM."""
import math
import os
from pathlib import Path
import random
import subprocess
import sys

sys.path.insert(0, str(Path(__file__).resolve().parent))
import boundary_camera as boundary  # noqa: E402
from boundary_camera import SUB_AREAS, at, bits, f32, guest, handle, uc, word, words, zeros  # noqa: E402

CLOCK, S = 0x76F368, [getattr(guest.arm, f"UC_ARM_REG_S{i}") for i in range(3)]
TAGS = {0x708510: "Ignore Metroid Camera Offsets", 0x708D98: "Spin Jump", 0x708494: "Hang", 0x70849C: "Hang Shot", 0x706768: "Force Camera Detph Entity Position Zero", 0x707DE0: "Analog Aim"}
MOVEMENT, BALL, AIM, NODE, METROID = 0x791CE4, 0x791458, 0x77B694, 0x77A1A8, 0x7912B4     # the classes of what she has, and the controller's
FLOATS = ("x", "y", "z", "turn", "vx", "vy", "delta", "wants", "cx", "cy", "cz", "angle")
WHOLE = ("tags", "jumps", "air", "aims", "climbs", "aim part", "state", "level camera", "tick", "way", "what")
now = {}


def is_a():
    return int((guest.arg(0), guest.arg(1)) in ((at["movement"], BALL if now.get("way") else MOVEMENT), (at["aim"], AIM), (at["node"], NODE), (at.get("made"), METROID)))


def set_numbers(*names):
    def answer():
        for register, name in zip(S, names):
            uc.reg_write(register, now[name] if name else 0)
        return 0
    return answer


def time():
    """0x0019E1E8, of the tick that ours is given too."""
    uc.reg_write(guest.R[1], 0)
    return ((now["tick"] * 0xBAD34AEE >> 32) + now["tick"] * 3) // 1000


def part():
    return {0x707D90: at["aim"] if now["aim part"] else 0, 0x70891C: 0 if now.get("way") else at["movement"]}[guest.arg(1)]


def tag():
    return now["tags"] >> list(TAGS).index(guest.arg(1)) & 1


for address, answer in {0x1EB828: is_a, 0x1E9878: part, 0x1ED38C: tag, 0x1BECA4: lambda: now["climbs"], 0x5E3190: set_numbers(None, "turn", None),
                        0x1ED108: set_numbers("cx", "cy", "cz"), 0x19E1E8: time}.items():
    guest.CALLED[address] = answer
    uc.hook_add(guest.UC_HOOK_CODE, guest.at_call, begin=address, end=address)


class Original(boundary.Original):
    def __init__(self, file):
        super().__init__(file, [0] * 6, True, [])
        p = at["part"]
        for where, value in {0x34: -1, 0x38: -1, 0x100: 500, 0xCC: 45, 0xE4: 1, 0xE8: 1, 0xEC: 1, 0xF0: -1}.items():   # as it is made (0x2EBE34)
            guest.put(p + where, bits(value))
        at.update(movement=zeros(0x400), aim=zeros(0x200), state=zeros(0x10), node=zeros(0xAC), clock=zeros(0x40), shown=zeros(0x5C))
        tree, animation, name, entry, rows = zeros(0x14C), zeros(0x180), zeros(0x14), zeros(0x14), zeros(4)
        guest.put(0x708EB0, name)
        guest.put(entry, name, at["node"])
        guest.put(rows, entry)
        guest.put(tree + 0x7C, rows, 1, 1)
        guest.put(animation + 0x30, tree)
        guest.put(at["movement"] + 8, at["player"])
        guest.put(at["player"] + 0x148, at["movement"])
        guest.put(at["player"] + 0x15C, animation)
        guest.put(CLOCK, at["clock"])
        made = guest.allocate(0x1C4)
        guest.call(0x33737C, made)
        guest.put(made + 0x8C, handle(p))
        at["made"] = made
        self.at, self.shown = made, handle(at["shown"])

    def virtual(self, way, *arguments):
        guest.call(word(word(self.at) + way), self.at, *arguments)

    def step(self, given):
        now.update(given)
        c, player, movement = self.at, at["player"], at["movement"]
        guest.put(guest.GAME + 0xFC, at["player's"])
        guest.put(player + 0xFC, *(given[name] for name in "xyz"))
        for where, name in ((0x70, "x"), (0x80, "y"), (0x90, "z")):
            guest.put(player + where, given[name])
        guest.put(player + 0xD0, bits(150))
        guest.put(movement + 0x90, given["vx"], given["vy"])
        uc.mem_write(movement + 0x81, bytes([given["air"]]))
        uc.mem_write(movement + 0x284, bytes([given["way"]]))
        guest.put(movement + 0x324, given["jumps"])
        uc.mem_write(at["node"] + 0xA9, bytes([given["aims"]]))
        guest.put(at["aim"] + 0x38, at["state"])
        guest.put(at["aim"] + 0x100, given["angle"])
        guest.put(at["state"] + 8, given["state"])
        guest.put(at["shown"] + 0x50, given["wants"])
        guest.put(c + 0x90, self.shown if given["level camera"] else 0)
        for way, value in {0x44: 1, 0x50: 45, 0x80: -1}.items():     # the depth, the field, and that it looks back along z
            guest.put(at["view"] + way, bits(value))
        if given["what"] == 1:                    # it gets the camera
            self.virtual(0x18, at["camera"])
        elif given["what"] == 2:                  # and loses it
            self.virtual(0x1C)
        elif given["what"] == 3:
            guest.call(0x14B090, c)
        elif given["what"] == 4:
            self.virtual(0x3C)
        elif given["what"] == 5:                  # as it was when it was made
            self.virtual(0x44)
        if word(c + 0xC):
            uc.reg_write(S[0], given["delta"])
            self.virtual(0x28)
        p = at["part"]
        region = word(p + 0xC80)
        numbers = (*words(c + 0x28, 2), *words(c + 0x34, 18), *words(c + 0xFC, 9), *words(c + 0x12C, 7), *words(c + 0x16C, 6), *words(c + 0x194, 7), *words(c + 0x1C0, 1),
                   *words(p + 0xE8, 1))
        flags = [*uc.mem_read(c + 0x1B0, 2), *uc.mem_read(c + 0x148, 5), word(c + 0x1B4), uc.mem_read(c + 0x1B8, 1)[0], word(c + 0x1BC), at["regions"].index(word(region + 8)) if region else -1]
        return " ".join([*(f"{x:08x}" for x in numbers), *map(str, flags)])


NAMES = [*("time field".split()), *(f"{a}.{b}" for a in ("now", "wanted") for b in "px py pz dx dy dz field roll depth".split()), *(f"{a}.{b}" for a in ("followed", "to follow") for b in "xyz"),
         "distance before", "distance", "wants distance", *"last.x last.y last.z push.x push.y pushes.x pushes.y".split(),
         "ahead.x", "lift", "ahead.y", "wants ahead.x", "wants lift", "wants ahead.y", "lift room", "across", "wants across", "up", "wants up", "height", "wants height", "at once", "interp",
         "followed flight", "followed ball", "held", "region changed", "change waits", "holds x", "holds y", "steps to jump", "jumps", "steps at once", "region"]


def walk(rng, file, regions, steps, seen):
    original = Original(file)
    print("regions", file.hex(), file=ours.stdin)
    corners = lambda: boundary.box_of(regions[rng.randrange(len(regions))])  # noqa: E731
    low_x, low_y, high_x, high_y = corners()
    x, y = rng.uniform(low_x, high_x), rng.uniform(low_y, high_y)
    turn, goes, vy, floor, tick, doing, left, aims, jumps = math.pi / 2, 0, 0, y, 10 ** 9, "stands", 5, 0, 0
    state, angle = 1, 0
    way = 0                                          # of the ball, 0: she is Samus
    wants, shown, z = rng.choice((1665.8073, 1200, 400)), rng.random() < 0.85, rng.choice((0, 0, -30))
    for i in range(steps):
        left -= 1
        if left < 0:
            doing, left = rng.choice(("stands", "runs", "runs", "jumps", "jumps", "spins", "spins", "hangs", "climbs")), rng.randrange(4, 40)
            goes, aims, jumps = rng.choice((0, 300, 550, 900, 1400)) * rng.choice((-1, 1)), rng.choice((0, 0, 1, 2, 3, 4, 5)), rng.choice((0, 1, 2, 3))
            state, angle = rng.choice((1, 1, 1, 2, 2, 3, 4)), rng.uniform(-1, 7)
            floor = y
            way = rng.choice((0, 0, 0, 0, 0, 1, 1, 2, 3, 3, 4, 5)) if rng.random() < 0.6 or way in (0, 3) else way
            if way == 3:
                doing, goes, rises = "runs", rng.choice((0, 2500, 4000, 4300)) * rng.choice((-1, 1)), rng.choice((0, 2500, 4000, 4300)) * rng.choice((-1, 1))
            vy = rng.uniform(700, 2200) if doing in ("jumps", "spins") else 0
            if rng.random() < 0.1:                       # somewhere else at once
                low_x, low_y, high_x, high_y = corners()
                x, y = rng.uniform(low_x, high_x), rng.uniform(low_y, high_y)
            if rng.random() < 0.15:
                wants, shown = rng.choice((1665.8073, 1200, 800, 2500)), rng.random() < 0.85
        moves = doing in ("runs", "jumps", "spins")
        delta = rng.choice((1 / 30, 1 / 30, 1 / 30, 1 / 60, 0.1))
        vx = goes if moves else 0
        if way == 3:
            floor += rises * delta
        if doing in ("jumps", "spins"):
            vy -= 3500 * delta
        elif doing == "stands" and rng.random() < 0.05:
            floor -= rng.uniform(0, 300)
        before = y
        x, y = x + vx * delta, y + vy * delta if doing in ("jumps", "spins") else floor
        side = math.copysign(math.pi / 2, goes) if goes else turn
        turn += max(-0.5, min(0.5, side - turn))
        tick += int(268111856 * (delta if rng.random() < 0.97 else 1.5))
        tags = (1 if rng.random() < 0.02 else 0) | (doing == "spins") << 1 | (doing in ("hangs", "climbs")) << 2 | (rng.random() < 0.3) << 3 | (rng.random() < 0.05) << 4 | (state > 1 and rng.random() < 0.95 or rng.random() < 0.03) << 5
        what = 1 if i == 0 else rng.choice((2, 1, 3, 3, 4, 5)) if rng.random() < 0.06 else 0
        numbers = dict(x=x, y=y, z=z, turn=turn if rng.random() < 0.97 else 0, vx=vx, vy=(y - before) / delta, delta=delta, wants=wants,
                       cx=x + rng.uniform(-300, 300), cy=y + rng.uniform(-200, 200), cz=rng.choice((1665.8, 1200, 499, 300, 15000)), angle=angle)
        whole = {"tags": tags, "jumps": jumps, "air": doing in ("jumps", "spins"), "aims": aims, "climbs": doing == "climbs", "aim part": rng.random() < (0.05 if way else 0.98), "state": state,
                 "level camera": shown, "tick": tick, "way": way, "what": what}
        given = {name: bits(numbers[name]) for name in FLOATS} | {name: int(whole[name]) for name in WHOLE}
        print("step", *(f"{given[name]:08x}" for name in FLOATS), *(given[name] for name in WHOLE), file=ours.stdin, flush=True)
        wanted, got = original.step(given).split(), ours.stdout.readline().split()
        if wanted != got:
            different = [f"{name}: {w} {g}" for name, w, g in zip(NAMES, wanted, got) if w != g]
            raise SystemExit(f"step {i} differs, the original's first: {different[:12]} ({len(wanted)}, {len(got)}, {len(NAMES)}), after {doing} {whole}")
        has = dict(zip(NAMES, wanted))
        for name, is_so in ((doing, True), ("follows a region's edge", has["pushes.x"] != "00000000" or has["pushes.y"] != "00000000"), ("another region", has["region changed"] == "1"),
                            ("at once", what == 3), ("the free aim or the lock", bool(whole["aim part"] and state in (2, 3) and tags & 32 and not tags & 1)), ("another distance", has["distance"] != has["wants distance"]), ("the ball", way not in (0, 3)), ("the ball flies", way == 3),
                            ("the ball flies into another region", way == 3 and has["region changed"] == "1"), ("looks up", aims in (1, 2) and has["lift"] > "3fffffff")):
            seen[name] = seen.get(name, 0) + is_so
    return steps


def drawn(rng):
    steps, seen = 0, {}
    for _ in range(40):
        regions = [boundary.a_region(rng, 900) for _ in range(5)]
        steps += walk(rng, boundary.file_of(regions), regions, 150, seen)
    return boundary.said(steps, seen)


def real(rng):
    steps, seen = 0, {}
    for data in boundary.camera_files():
        regions = boundary.regions_in(data)
        for _ in range(12):
            steps += walk(rng, data, regions, 150, seen)
    return boundary.said(steps, seen)


if __name__ == "__main__":
    ours = subprocess.Popen([os.environ["MSR_PROGRAM"]], stdin=subprocess.PIPE, stdout=subprocess.PIPE, text=True)
    print({"drawn": drawn, "real": real}[sys.argv[1]](random.Random("metroid " + sys.argv[1])))
