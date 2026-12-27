#!/usr/bin/env python3
"""How a script puts an entity at a landmark of the level (src/game/script/level_functions.cpp, start_point.h, camera_component.h) against the original (0x23EF34, 0x592FB4, 0x148D50): for one who plays or not,
who moves by herself or not, with and without the level's landmark, on the ground or not, with an offset, stopped or not, and with the cameras at play, some of which are over from the start or once they have
looked, and hand on to the next. Compared: what the entity's movement and the cameras are told, in their order, where it looks, the map's mark, and how the cameras come to theirs.

Stood in for: how the script's values are read (0x2251B8), who has the name (0x1C5E0C), the landmarks by name (0x59D3D8), the entity's placing and turning (0x1D73E0, 0x1D7200), and in the movement and the cameras
the functions that are called. Not compared: that one who stops on the ground plays "relax" (0x1E1FF8). Run by the test ledger (docs/testing.md), which sets MSR_PROGRAM."""
import collections
import math
import os
from pathlib import Path
import random
import struct
import subprocess
import sys

sys.path.insert(0, str(Path(__file__).resolve().parent))
import life as base  # noqa: E402
from life import S0, bits, byte, guest, room, say, uc, word  # noqa: E402

SPOTS = guest.RETURN + 0xA00
now, cameras = {}, []


def words(at, count):
    return " ".join(f"{word(at + 4 * i):x}" for i in range(count))


def text_to(at, text):
    guest.put(at, kept := room(16))
    uc.mem_write(kept, text.encode() + b"\0")


def reads():
    assert guest.text_at(guest.arg(1)) == b"ssbfbfff"
    who, landmark, ground, seconds, camera, *offset = now["given"]
    stack = uc.reg_read(guest.arm.UC_ARM_REG_SP)
    to = [guest.arg(2), guest.arg(3), *(word(stack + 4 * i) for i in range(6))]
    text_to(to[0], who), text_to(to[1], landmark)
    uc.mem_write(to[2], bytes([ground])), uc.mem_write(to[4], bytes([camera]))
    for at, value in zip((to[3], *to[5:]), (seconds, *offset)):
        guest.put(at, value)
    return 1


def landmark():
    return now["marks"].get(guest.text_at(guest.arg(1)).decode(), 0)


def told(what):
    def tells():
        if now["moves"]:
            say(f"{what} {words(guest.arg(1), 3)}")
        return 0
    return tells


def drops():
    say(f"drops {words(guest.arg(1), 3)} {uc.reg_read(S0):x} {guest.arg(2)}")
    for i in range(3):
        uc.reg_write(S0 + i, word(guest.arg(1) + 4 * i))
    uc.reg_write(S0 + 1, bits(real(word(guest.arg(1) + 4)) - 50))
    return 0


def real(value):
    return struct.unpack("<f", struct.pack("<I", value))[0]


def aims():
    i = cameras.index(guest.arg(0))
    say(f"aims {i} {uc.reg_read(S0):x} {guest.arg(1)}")
    now["over"][i] |= now["ends"][i]
    return 0


for at, its in {0x2251B8: reads, 0x1C5E0C: lambda: now["entity"] if now["given"][0] == "hers" else 0, 0x59D3D8: landmark, 0x1D73E0: told("placed"), 0x1D7200: told("faces"), 0x1AE614: lambda: now["map"],
                0x1802CC: lambda: now["camera"], SPOTS + 0x9C: drops, SPOTS + 0xCC: lambda: say(f"stops {guest.arg(1) & 0xFF}"), SPOTS + 0x20: aims,
                SPOTS + 0x2C: lambda: int(now["over"][cameras.index(guest.arg(0))])}.items():
    if at in guest.HOOKS:
        uc.hook_del(guest.HOOKS.pop(at))
    guest.CALLED[at] = its
    guest.HOOKS[at] = uc.hook_add(guest.UC_HOOK_CODE, guest.at_call, begin=at, end=at)


def theirs(moves, has_camera, over, ends, eases, marks, given):
    guest.begin()
    base.out.clear(), cameras.clear()
    entity, movement, table, camera = room(0x1C8), room(0x200), room(0x140), room(0xC90)
    guest.put(guest.GAME + 0x318, room(0x140))
    guest.put(table, *(SPOTS + at for at in range(0, 0x140, 4)))
    guest.put(movement, table)
    guest.put(entity + 0x148, movement if moves else 0)
    before = 0
    for i in reversed(range(len(over))):
        cameras.insert(0, one := room(0x9C))
        guest.put(one, table)
        uc.mem_write(one + 0x7C, bytes([eases[i]]))
        guest.put(node := room(12), one, before)
        before = node
    guest.put(camera + 0x40, len(over), before)
    kept = {}
    for name, *its in marks:
        guest.put(at := room(0x2C), 0)
        guest.put(at + 0x14, *its)
        kept[name] = at
    now.update(entity=entity, moves=moves, map=room(0x240), camera=camera if has_camera else 0, over=list(over), ends=ends, marks=kept, given=given)
    guest.call(0x23EF34, 0)
    say(f"looks {words(movement + 0x48, 3)} goes {words(movement + 0x30, 3)} map {byte(now['map'] + 0x229)} eases" + "".join(f" {byte(each + 0x7C)}" for each in cameras))
    return list(base.out)


def main():
    rng, found, count = random.Random("landmarks"), collections.Counter(), 0
    a = rng.choice
    ours = subprocess.Popen([os.environ["MSR_PROGRAM"]], stdin=subprocess.PIPE, stdout=subprocess.PIPE, text=True)
    for _ in range(3000):
        flag = lambda: int(rng.random() < 0.5)                                                                # noqa: E731
        cams = rng.randrange(5)
        over, ends, eases = ([int(rng.random() < odds) for _ in range(cams)] for odds in (0.3, 0.4, 0.6))
        place = lambda: bits(rng.uniform(-9000, 9000))                                                        # noqa: E731
        marks = [(name, place(), place(), a((0, place())), 0, bits(a((-math.pi / 2, math.pi / 2, 0.0, -0.0, math.nan))), 0) for name in ("LM_A", "LM_B")]
        given = (a(("hers", "hers", "hers", "hers", "nobody")), a(("LM_A", "LM_A", "LM_B", "LM_B", "LM_None")), flag(), a((0, 0, bits(0.5), bits(-1))), flag(), *(a((0, 0, bits(40.5), place())) for _ in range(3)))
        moves, has_camera = int(rng.random() < 0.8), int(rng.random() < 0.9)
        wanted = theirs(moves, has_camera, over, ends, eases, marks, given)
        line = [moves, has_camera, cams, *(each for three in zip(over, ends, eases) for each in three), *(each for mark in marks for each in mark), *given]
        print(*(each if isinstance(each, str) else f"{each:x}" for each in line), file=ours.stdin, flush=True)
        got = []
        while (its := ours.stdout.readline()) not in (".\n", ""):
            got.append(its.rstrip("\n"))
        count += 1
        found.update({each.split()[0] for each in wanted})
        found["hands on"] += len({each for each in wanted if each.startswith("aims")}) > 1
        found["at once"] += wanted[-1].split("eases")[1].split() != [str(each) for each in eases]
        if wanted != got:
            raise SystemExit(f"{count}: {line}\n  original {wanted}\n  ours     {got}")
    for each in ("placed", "faces", "drops", "stops", "aims", "hands on", "at once"):
        if found[each] < 50:
            raise SystemExit(f"hardly any case of {each}: {found}")
    print(f"{count} alike; {dict(found)}")


if __name__ == "__main__":
    main()
