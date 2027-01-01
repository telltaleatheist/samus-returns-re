#!/usr/bin/env python3
"""The camera that draws near when a blow strikes back, ours (src/game/camera/melee_camera.h) against the original's: MELEE as it is made (0x2F4010, 0x41BC20), asked for by
0x2A1370 with a drawn creature, given the camera (0x41BA70), stepped (0x41B9EC, with 0x41B468 and 0x41B8AC), asked whether it is over (0x2F3EEC, 0x41B2DC), and at its end
(0x2F3FF8, 0x41BB54, 0x41B3A4). A drawn Samus and the creature, at times the Queen, for whom the Grapple Beam is chosen (0x2A8A58), go about in drawn regions; she turns round, is locked on it, fires, and loses her charge. After each step all that
the controller has is compared bit by bit, with the game's speed as it asks for it.

Stood in for: what metroid_camera.py names; the change of the gun and a shot (0x2AD648, 0x2AC270); that it comes to be at play (0x1C6B84), which here gives it the camera and nothing else; the look-up of the camera and of its
controller by name (0x1802CC, 0x18267C); what shakes the camera (0x26EFC0, 0x26F3C8); that creatures act again (0x26CDA8), which only says so; and the game's speed (0x1809DC,
0x26DB9C), of which only what is asked for is kept. Not covered: that a shot tells it (from 0x2A1858), which melee_in_play has. Run by the test ledger (docs/testing.md), which
sets MSR_PROGRAM."""
import math
import os
import random
import subprocess
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
import metroid_camera as metroid  # noqa: E402
from metroid_camera import S, at, bits, boundary, guest, handle, uc, word, words, zeros  # noqa: E402

now = metroid.now
metroid.TAGS[0x74CD4C] = "Melee Camera Allowed"
FLOATS = ("x", "y", "z", "turn", "wide", "tall", "above", "ox", "oy", "oz", "owide", "otall", "oabove", "delta", "for", "least", "cx", "cy", "cz", "field")
WHOLE = ("tags", "locked", "aim part", "gun part", "animation", "charge", "shot", "other", "wants", "next over", "turned off", "player", "fires", "charged", "what")
said = []


def asked(what, *registers):
    def answer():
        said.append(" ".join([what, *(f"{uc.reg_read(S[i]):08x}" for i in registers)]))
        return 0
    return answer


def eases_for():
    asked("slows", 0, 1)()
    said[-1] += " " + text_of(guest.arg(1))
    return 0


def text_of(at_):
    made = zeros(4)
    guest.put(made, at_)
    return guest.said(made)


def plays():
    said.append(f"plays {text_of(guest.arg(1))} {guest.arg(2)}")
    return 0


def selects():
    """0x002AD648, which puts the name that waits to nothing before anything else."""
    guest.put(at["gun"] + 0xBC, word(0x7049EC) + 4)
    return 0


QUEEN = 0x789F4C
NEXT = boundary.HOOK + 0x100                     # the functions of the controller behind it
for address, answer in {0x1802CC: lambda: at["part"], 0x18267C: lambda: now["made"], 0x1C6B84: plays, 0x26EFC0: lambda: 0, 0x26F3C8: lambda: 0, 0x26CDA8: asked("acts"),
                        0x1809DC: asked("speed", 0, 1), 0x26DB9C: eases_for, NEXT + 8: lambda: 0x79A088, NEXT + 0x18: asked("next begins"), NEXT + 0x2C: lambda: now["next over"], NEXT + 0x68: lambda: 1,
                        0x2AD648: selects, 0x2AC270: lambda: 0}.items():
    guest.CALLED[address] = answer
    uc.hook_add(guest.UC_HOOK_CODE, guest.at_call, begin=address, end=address)
guest.CALLED[0x1EB828] = lambda: int((guest.arg(0), guest.arg(1)) == (at["ai"], QUEEN) and now["other"] == 3) or metroid.is_a()   # hooked there already


class Original(metroid.Original):
    def __init__(self, file):
        super().__init__(file)
        for address, text in {0x708898: b"MELEE", 0x70F39C: b"MELEE", 0x70F3A0: b"diss", 0x708428: b"grapplebeam", 0x7049F8: b""}.items():
            guest.new_name(address, text)
        guest.put(0x7049EC, word(0x7049F8) - 4)
        at.update(gun=zeros(0x140), other=zeros(0x1D0), ai=zeros(0x900), own=zeros(0x130), next=zeros(0x9C), rows=[zeros(8), zeros(8)], vtable=zeros(0x80))
        at["animation"] = word(at["player"] + 0x15C)
        for way in (8, 0x18, 0x2C, 0x68):
            guest.put(at["vtable"] + way, NEXT + way)
        guest.put(at["next"], at["vtable"])
        guest.put(at["gun"] + 0x9C, in_hand := zeros(0x20))
        guest.put(in_hand, at["vtable"])
        guest.put(at["ai"] + 0x814, at["own"])
        guest.put(at["aim"] + 8, at["player"])
        guest.put(at["part"] + 0x30, at["camera"])
        guest.put(at["part"] + 0x4C, guest.ALLOCATOR)
        guest.put(at["other"] + 0x124, handle(at["other"]))
        made = zeros(0x1D0)                          # its constructor leaves what is only read once it is set
        guest.call(0x2F4010, made)
        guest.put(made + 0x8C, handle(at["part"]))
        self.at = now["made"] = made

    def step(self, given):
        now.update(given)
        said.clear()
        c, player, other, p = self.at, at["player"], at["other"], at["part"]
        guest.put(guest.GAME + 0xFC, at["player's"] if given["player"] else 0)
        for one, o in ((player, ""), (other, "o")):
            place = [given[o + name] for name in "xyz"]
            guest.put(one + 0xFC, *place)
            for i in range(3):
                guest.put(one + 0x70 + 16 * i, place[i])
            guest.put(one + 0xCC, given[o + "wide"], given[o + "tall"])
            guest.put(one + 0xD8, given[o + "above"])
        guest.put(player + 0x1A8, at["aim"] if given["aim part"] else 0)
        guest.put(player + 0x1A4, at["gun"] if given["gun part"] else 0)
        guest.put(player + 0x15C, at["animation"] if given["animation"] else 0)
        guest.put(other + 0x16C, at["ai"] if given["other"] in (1, 3) else 0)
        uc.mem_write(at["gun"] + 0xD1, bytes([given["charge"]]))
        uc.mem_write(at["gun"] + 0xDA, bytes([given["fires"]]))
        guest.put(at["gun"] + 0xCC, bits(given["charged"]))
        guest.put(at["gun"] + 0xB4, 3)
        guest.put(at["gun"] + 0xBC, word(0x7049EC) + 4)
        guest.put(at["aim"] + 0x38, at["state"])
        guest.put(at["state"] + 8, 3 if given["locked"] else 1)
        uc.mem_write(at["own"] + 0xAE, bytes([given["wants"]]))
        guest.put(at["own"] + 0xB0, given["least"], given["for"])
        guest.put(p + 0xCC, given["field"])
        for way, value in {0x44: 1, 0x50: 45, 0x80: -1}.items():
            guest.put(at["view"] + way, bits(value))
        uc.mem_write(c + 8, bytes([not given["turned off"]]))
        if given["shot"]:
            guest.call(0x2F3FEC, c)
        over = -1
        if given["what"] == 1:                    # a blow strikes back
            has = word(c + 0xC) != 0
            rows = at["rows"]
            guest.put(rows[0], c if has else at["next"], rows[1] if has else 0)
            guest.put(rows[1], at["next"], 0)
            guest.put(p + 0x40, 1 + has, rows[0], rows[has])
            guest.put(at["aim"] + 0x254, 0)
            guest.call(0x2A1370, at["aim"], other if given["other"] else 0, 1)
            if "plays MELEE 0" in said and not given["turned off"]:
                uc.mem_write(c + 0x7C, b"\1")
                self.virtual(0x18, at["camera"])
        elif given["what"] == 2 and word(c + 0xC):   # another takes the camera
            self.virtual(0x1C)
        if word(c + 0xC):
            uc.reg_write(S[0], given["delta"])
            self.virtual(0x28)
        guest.call(word(word(c) + 0x2C), c)
        over = guest.uc.reg_read(guest.R[0]) & 0xFF
        region, whom = word(p + 0xC80), word(c + 0x154)
        numbers = (*words(c + 0x28, 2), *words(c + 0x34, 18), *words(c + 0xFC, 9), *words(c + 0x12C, 7), *words(c + 0x158, 3), *words(c + 0x180, 2), *words(c + 0x190, 2), *words(c + 0x19C, 2),
                   *words(c + 0x1A8, 9), *words(p + 0xE8, 1), *words(p + 0xC84, 1), *words(c + 0x174, 3))
        flags = [*uc.mem_read(c + 0x148, 5), over, uc.mem_read(c + 0x1CC, 1)[0], int(whom != 0 and word(whom + 8) != 0), at["regions"].index(word(region + 8)) if region else -1]
        speeds = [line.split() for line in said if line.startswith(("speed", "slows"))]
        flags += ["acts" in said, said.count("next begins"), any(line[0] == "speed" for line in speeds)]
        return " ".join([*(f"{x:08x}" for x in numbers), *(str(int(flag)) for flag in flags), *(speeds[-1][1:] if speeds else ()), f"gun {word(at['gun'] + 0xB4)} '{guest.said(at['gun'] + 0xBC)}'"])


NAMES = [*"time field".split(), *(f"{a}.{b}" for a in ("now", "wanted") for b in "px py pz dx dy dz field roll depth".split()), *(f"{a}.{b}" for a in ("followed", "to follow") for b in "xyz"),
         "distance before", "distance", "wants distance", *"last.x last.y last.z push.x push.y pushes.x pushes.y".split(), *"along.x along.y along.z".split(), "slow for", "slow speed",
         *"ahead.x ahead.y behind.x behind.y".split(), "time left", "least", "began at", *"faced.x faced.y faced.z offset.x offset.y offset.z".split(), "interp", "wait", *"shakes.x shakes.y shakes.z".split(),
         "held", "region changed", "change waits", "holds x", "holds y", "over", "no shot", "other", "region", "acts", "next begins", "speed", "to", "for", "curve"]


def walk(rng, regions, steps, seen):
    original = Original(boundary.file_of(regions))
    print("regions", boundary.file_of(regions).hex(), file=ours.stdin)
    low_x, low_y, high_x, high_y = boundary.box_of(regions[0])
    x, y, turn = rng.uniform(low_x, high_x), rng.uniform(low_y, high_y), math.pi / 2
    ox, oy, blow, locked, charge = x + 200, y, 0, 0, 0
    wide, tall, above = rng.uniform(40, 120), rng.uniform(60, 180), rng.choice((0, 0, 75))
    owide, otall, oabove = rng.uniform(40, 500), rng.uniform(40, 400), rng.choice((0, 0, 60))
    has = False
    for i in range(steps):
        what = 0
        if rng.random() < (0.1 if not has else 0.02):
            what, blow, charge, turn = 1, i, 1, rng.choice((1, -1)) * math.pi / 2
            ox, oy = x + math.copysign(rng.uniform(50, 250), turn), y + rng.uniform(-60, 60)
        elif rng.random() < 0.01:
            what = 2
        locked = 1 if 8 < i - blow < 50 else 0
        if i - blow == 14:
            charge = rng.random() < 0.5
        if rng.random() < 0.04:
            turn = -turn
        x, y = x + rng.choice((0, 0, 9, -9, 32, -32)), y + rng.choice((0, 0, 20, -20))
        ox, oy = ox + rng.choice((0, 15, 30, -20)), oy + rng.choice((0, 9, -9))
        nan = rng.random() < 0.01
        numbers = dict(x=x, y=y, z=rng.choice((0, 0, -30)), turn=rng.choice((turn,) * 30 + (0, math.nan)), wide=wide, tall=tall, above=above, ox=ox, oy=oy, oz=rng.choice((0, 300)), owide=owide,
                       otall=math.nan if nan else otall, oabove=oabove, delta=rng.choice((1 / 30, 1 / 30, 1 / 30, 1 / 60, 0.0001, 0.1)), least=rng.choice((1400, 1400, 600, 100, -1, 0, math.nan)),
                       cx=x + rng.uniform(-300, 300), cy=y + rng.uniform(-200, 200), cz=rng.choice((1665.8, 1400, 900)), field=rng.choice((45, 45, 30)))
        numbers["for"] = rng.choice((-1, -1, -1, 0, 0.4, 1, math.nan))
        likely = lambda chance=0.985: rng.random() < chance  # noqa: E731
        allowed = i - blow < 12 and likely(0.95) or rng.random() < 0.3
        whole = {"tags": allowed << 6 | (rng.random() < 0.05) << 4, "locked": locked, "aim part": likely(), "gun part": likely(), "animation": likely(), "charge": charge, "shot": locked and rng.random() < 0.05,
                 "other": rng.choice((1,) * 14 + (3,) * 6 + (0, 2)), "wants": likely(0.95), "next over": rng.random() < 0.3, "turned off": not likely(0.995), "player": 1, "what": what, "fires": rng.random() < 0.3, "charged": rng.random() < 0.5}
        given = {name: bits(numbers[name]) for name in FLOATS} | {name: int(whole[name]) for name in WHOLE}
        print("step", *(f"{given[name]:08x}" for name in FLOATS), *(given[name] for name in WHOLE), file=ours.stdin, flush=True)
        had, wanted, got = has, original.step(given), " ".join(ours.stdout.readline().split())
        if wanted != got:
            different = [f"{name}: {w} {g}" for name, w, g in zip(NAMES, wanted.split(), got.split()) if w != g]
            raise SystemExit(f"step {i} differs, the original's first: {different[:12]} {wanted.split()[-7:]} {got.split()[-7:]}, after {whole} {numbers}")
        has = word(original.at + 0xC) != 0
        its = dict(zip(NAMES, wanted.split()))
        for name, is_so in {"began": what == 1 and has, "anew": what == 1 and had and its["acts"] == "1", "the next began in between": its["next begins"] == "1", "not wanted": what == 1 and not had and not has,
                            "it asked for slow time": "curve" in its, "over": has and its["over"] == "1", "over as she turned back": has and its["over"] == "1" and its["no shot"] == "0" and bool(locked),
                            "over without her charge": has and its["over"] == "1" and its["no shot"] == "1" and bool(locked) and not charge, "farther than the least": has and its["wants distance"] > its["least"] > "3f800000",
                            "at the region's edge": has and its["pushes.x"] != "00000000", "the Grapple Beam is chosen": wanted.endswith("gun 2 ''"),
                            "and waits": "'grapplebeam'" in wanted}.items():
            seen[name] = seen.get(name, 0) + is_so
        if has and its["over"] == "1" and rng.random() < 0.6:      # as the camera's part does
            blow = -99
    return steps


def main(rng):
    steps, seen = 0, {}
    for _ in range(30):
        steps += walk(rng, [boundary.a_region(rng, 900) for _ in range(5)], 200, seen)
    return boundary.said(steps, seen)


if __name__ == "__main__":
    ours = subprocess.Popen([os.environ["MSR_PROGRAM"]], stdin=subprocess.PIPE, stdout=subprocess.PIPE, text=True)
    print(main(random.Random("melee")))
