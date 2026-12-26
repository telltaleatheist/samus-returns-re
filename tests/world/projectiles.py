#!/usr/bin/env python3
"""What flies as an actor of its own, ours (src/game/world/projectile_movement.h) against the original's: Samus's missile and the plain one that it derives from. Made
(0x2F405C, 0x36CA50, 0x2E35EC), given its settings (0x2E3454), its speeds (0x2F4150, 0x2E271C), begun (0x2F4040, 0x36A724, 0x343BF8, 0x2F47F8, 0x36C9A8), begun anew
(0x2F437C, 0x36AA1C, 0x2E27F4), given a shooter (0x36C874, 0x2E3354), turned along its way (0x1EF544), and its steps (0x2F47E4, 0x345E24, 0x2F41CC, 0x36A820): the shooter's
speed (0x36C0BC), its way (0x36AB28, 0x36BA08, 0x36A730), and when it is over (0x36C22C, 0x1BE718, 0x1D9BD0). Drawn flights; after each call all that is kept is compared bit
by bit.

Stood in for in the original: the action's tags (0x1ED38C), the hit test (0x2F4738, 0x36C374), the effects (0x1C5C40, 0x26A488), its model and animation (0x1733B0,
0x173384, 0x163DE0), and what deletes it (0x1D71EC), which here
only says so. It has no collider; tests/world/shots.py ("missiles") has what it hits. And whose side it is on (0x0030F95C, 0x0030F854), with the strings kept as where their text is. Run by the test ledger (docs/testing.md), which sets MSR_PROGRAM."""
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
from sub_areas import uc, word, words  # noqa: E402

SCREEN, STAYS = 0x76F360, 0x708594
CONSOLE = 0x1FF81000                                    # its page that all programs read: the 3D slider is at 0
MISSILE, PLAIN = 0x2F405C, 0x36A780
found, stays = collections.Counter(), [0]
bits = lambda value: struct.unpack("<I", struct.pack("<f", value))[0]
number = lambda value: struct.unpack("<f", struct.pack("<I", value))[0]
byte = lambda at: uc.mem_read(at, 1)[0]


def room(count):
    at = guest.allocate(count)
    uc.mem_write(at, bytes(count))
    return at


def deleted():
    uc.mem_write(guest.arg(0) + 0x40, b"\1")
    return 0


uc.mem_map(CONSOLE, 0x1000)
for each in (0x1D1240, 0x1D1318):                       # out of a stream: here the original's own
    uc.hook_del(guest.HOOKS.pop(each))
for at, its in {0x19E928: lambda: guest.allocate(guest.arg(0)), 0x1337E8: lambda: 0, 0x1912A8: lambda: guest.arg(0), 0x1ED38C: lambda: int(stays[0] and guest.arg(1) == STAYS),
                0x2F4738: lambda: 0, 0x36C374: lambda: 0, 0x1C5C40: lambda: 0, 0x26A488: lambda: 0, 0x1D71EC: deleted,
                0x1733B0: lambda: 0, 0x173384: lambda: 0, 0x163DE0: lambda: 0}.items():
    guest.CALLED[at] = its
    guest.HOOKS[at] = uc.hook_add(guest.UC_HOOK_CODE, guest.at_call, begin=at, end=at)


class Original:
    def __init__(self, missile):
        guest.begin()
        guest.new_name(0x7049F8, b"")
        uc.mem_write(guest.GAME, bytes(0x1C00))
        screen, scene, passes, its_pass, camera, self.view, self.matrices = (room(size) for size in (0x240, 0x4C, 4, 0x8C, 0xE0, 0x1F0, 0xA8))
        guest.put(SCREEN, screen)
        guest.put(screen + 0x214, scene)
        guest.put(scene, passes, 1)
        guest.put(passes, its_pass)
        guest.put(its_pass + 4, camera)
        guest.put(its_pass + 0x34, 0, 0, 400, 240, 0, 0x3F800000)
        guest.put(camera + 0xD8, self.view)
        guest.put(self.view + 0x114, self.matrices)
        self.screen = screen
        for at in (0x7CB6AC + 0xC, 0x7A09D4 + 0x48):     # as in shots.py: any will do while 3D is off
            guest.put(at, 0x3F800000)
        self.missile, stays[0] = missile, 0
        self.entity, self.shooter, self.model = room(0x1C8), room(0x1C8), room(0x100)
        for entity in (self.entity, self.shooter):
            for i in range(3):
                guest.put(entity + 0x64 + 0x14 * i, 0x3F800000)
                guest.put(entity + 0xB0 + 4 * i, 0x3F800000)
            guest.put(entity + 0xBC, 7)
        guest.put(updater := room(0x100), 0)
        guest.put(updater + 0x30, self.model)
        guest.put(self.entity + 0x160, updater)
        guest.put(self.entity + 0x15C, room(0x140))
        guest.call(MISSILE if missile else PLAIN, 0)
        self.at = uc.reg_read(guest.R[0])
        settings = room(0x74)
        guest.put(settings + 0x34, 0)
        guest.put(settings + 0x5C, 0x5A)
        guest.call(0x2E3454, self.at, settings, 0)
        guest.put(self.at + 8, self.entity)
        guest.put(self.entity + 0x148, self.at)
        self.table = word(self.at)

    def stream(self, data):
        stream = room(0x24)
        guest.call(0x1D13D4, stream)
        uc.mem_write(filled := room(len(data) + 1), data)
        guest.call(0x1D1378, stream, filled, len(data), 1)
        return stream

    def slot(self, offset, *arguments, seconds=None):
        if seconds is not None:
            uc.reg_write(guest.arm.UC_ARM_REG_S0, seconds)
        guest.call(word(self.table + offset), self.at, *arguments)

    def place(self, entity, at):
        for i in range(3):
            guest.put(entity + 0x70 + 0x10 * i, at[i])

    def do(self, what, given):
        at = self.at
        if what == "numbers":
            guest.put(at + 0x2AC, given[0], given[1])
            guest.put(at + 0x2C8, given[2])
            uc.mem_write(at + 0x8C, bytes([given[3]]))
            uc.mem_write(at + 0x33C, bytes(given[4:6]))
        elif what == "speeds":
            self.slot(0xF4, self.stream(struct.pack(f"<{len(given)}I", *given)))
        elif what in ("start", "renew", "begin"):
            self.slot({"start": 0x18, "renew": 0x34, "begin": 0x30}[what])
        elif what == "way":
            guest.put(at + 0x30, *given[:3])
            guest.put(at + 0x17C, *given[3:])
        elif what == "push":
            guest.put(at + 0x310, *given[:3])
            guest.put(at + 0x320, *given[3:])
        elif what == "shooter":
            guest.put(self.shooter + 0x14C, 1 if given[0] == 2 else 0)
            self.slot(0xF0, self.shooter if given[0] else 0, 0)
        elif what == "walks":
            self.place(self.shooter, given)
        elif what == "gone":
            if handle := word(self.shooter + 0x124):
                guest.put(handle + 8, 0)
                guest.put(self.shooter + 0x124, 0)
        elif what == "put":
            guest.put(way := room(16), *given[3:])
            uc.mem_write(to := room(16), struct.pack("<3I", *given[:3]))
            guest.call(0x1D73E0, self.entity, to, 0)
            guest.call(0x1EF544, way)
            guest.put(angles := room(16), *(uc.reg_read(guest.arm.UC_ARM_REG_S0 + i) for i in range(3)))
            guest.call(0x1D7200, self.entity, angles)
        elif what == "says":
            stays[0] = given[0]
            uc.mem_write(self.model + 0xEC, bytes([given[1]]))
            if self.missile:
                uc.mem_write(at + 0x35C, bytes([given[2]]))
                uc.mem_write(at + 0x36C, bytes([given[3]]))
        elif what == "step":
            self.slot(0x54, seconds=given[0])

    def lines(self):
        at, entity = self.at, self.entity
        if not word(entity + 0xBC) & 1:
            raise SystemExit("the original's angles aren't known")
        line = lambda what, *all: " ".join([what, *(f"{each:x}" for each in all)])
        shooter = word(at + 0x178)
        out = [line("way", *words(at + 0x30, 3)), line("asked", *words(at + 0x60, 2)), line("was", *words(at + 0x68, 3)), line("angles were", *words(at + 0x74, 3)), line("added", *words(at + 0x17C, 3)),
               line("velocity", *words(at + 0x2D4, 3)), line("shooter was", *words(at + 0x2E0, 3)), line("left", word(at + 0x338), word(at + 0x320), *words(at + 0x148, 2)),
               line("hits", word(at + 0x208), word(at + 0x268), *words(at + 0x270, 2), int(word(at + 0x20C) == entity), word(at + 0x284), struct.unpack("<H", uc.mem_read(at + 0x280, 2))[0],
                    int(shooter != 0 and word(shooter + 8) != 0))]
        if self.missile:
            out.append(line("missile", byte(at + 0x348), word(at + 0x34C), byte(at + 0x35C), *words(at + 0x360, 3), byte(at + 0x36C)))
        return [*out, line("at", *(word(entity + 0x70 + 0x10 * i) for i in range(3))), line("angles", *words(entity + 0xA4, 3)), line("going", byte(entity + 0x40))]


def side(texts):
    """What a faction part keeps after it was given those names, one after the other."""
    usual = guest.CALLED[0x1912A8]
    mine = {0x1912A8: lambda: guest.put(guest.arg(0), guest.arg(1), len(guest.text_at(guest.arg(1)))) or guest.arg(0), 0x1D0180: lambda: kept.__setitem__(0, guest.text_at(word(guest.arg(1)))) or 0, 0x1B28E8: lambda: 0}
    guest.begin()
    kept = [b""]
    guest.CALLED.update(mine)
    for at in mine:
        if at not in guest.HOOKS:
            guest.HOOKS[at] = uc.hook_add(guest.UC_HOOK_CODE, guest.at_call, begin=at, end=at)
    guest.call(0x30F95C, part := room(0x48))
    for text in texts:
        guest.call(0x1D13D4, stream := room(0x24))
        uc.mem_write(filled := room(len(text) + 2), text + b"\0")
        guest.call(0x1D1378, stream, filled, len(text) + 1, 1)
        guest.call(0x30F854, part, stream)
    guest.CALLED[0x1912A8] = usual
    for at in (0x1D0180, 0x1B28E8):
        uc.hook_del(guest.HOOKS.pop(at))
    its = kept[0]
    return f"side {byte(part + 0x44):x} {its.decode() if isinstance(its, bytes) else its}"


def way(rng):
    if rng.random() < 0.6:
        return rng.choice(((1, 0, 0), (-1, 0, 0), (0, 1, 0), (0, -1, 0), (1, 1e-7, 0), (-1, 0, 0)))
    turn = rng.choice((math.pi / 4, 3 * math.pi / 4, -math.pi / 4, rng.uniform(-4, 4)))
    return math.cos(turn), math.sin(turn), 0


def main():
    rng = random.Random("projectiles")
    ours = subprocess.Popen([os.environ["MSR_PROGRAM"]], stdin=subprocess.PIPE, stdout=subprocess.PIPE, text=True)

    def tell(what, given):
        print(what, *(f"{each:x}" for each in given), file=ours.stdin, flush=True)

    def send(what, given):
        tell(what, given)
        out = []
        while (its := ours.stdout.readline()) not in (".\n", ""):
            out.append(its.rstrip("\n"))
        return out

    names = [b"Players", b"Neutral", b"Enemies", b"", b"players", b"Player", b"Players2"]
    for texts in [[name] for name in names] + [[rng.choice(names) for _ in range(3)] for _ in range(300)]:
        said = side(texts)
        print("side", *(text.hex() or "-" for text in texts), file=ours.stdin, flush=True)
        if (mine := ours.stdout.readline().rstrip("\n")) != said:
            sys.exit(f"{texts}: theirs {said!r}, ours {mine!r}")
        found[said.split()[1] + " as a side"] += 1
    floats = lambda *values: [bits(value) for value in values]
    for turn in range(160):
        missile = turn % 4 != 3
        theirs = Original(missile)
        eye, away = (rng.uniform(-300, 300), rng.uniform(-200, 200)), rng.choice((1500, 2500))
        view = floats(rng.choice((45, 34.5, 60)), 1, 0, 0, -eye[0], 0, 1, 0, -eye[1], 0, 0, 1, -away, 0, 0, 0, 1)
        guest.put(theirs.view + 0x50, view[0])
        guest.put(theirs.matrices + 0x14, *view[1:])
        uc.mem_write(theirs.screen + 0x23C, b"\1")               # with nothing drawn the original goes by what its stack held
        tell("camera", [1, *view])
        said = theirs.lines()
        if (mine := send("new", [int(missile)])) != said:
            sys.exit(f"turn {turn}: made differently\n  theirs {said}\n  ours   {mine}")
        far = rng.choice((-1, 0, 300, 1400, 1400))
        steps = [("numbers", floats(far, rng.choice((-1, -1, 0, 0.2, 1)), rng.choice((0, 0, 900))) + [rng.choice((0, 1)), int(rng.random() < 0.8), int(rng.random() < (0.2 if missile else 0.7))]),
                 ("speeds", floats(2750, *rng.choice(((), (1000, 0.2, 0.4), (1000, 0.2, 0.4), (500, 0, 0.1), (300, 0.1, 0.1))) if missile else [2750])), ("start", [])]
        for flight in range(2):
            her = [rng.uniform(-200, 200), rng.uniform(-200, 200), 0]
            her_speed = rng.choice(((0, 0), (0, 0), (rng.uniform(-900, 900), 0), (rng.uniform(-900, 900), rng.uniform(-900, 900))))
            its_way = way(rng)
            steps += [("renew", [])] if flight else []
            steps += [("walks", floats(*her)), ("put", floats(her[0] + 60, her[1] + 90, 0, *its_way)), ("way", floats(*its_way, *rng.choice(((0, 0, 0), (rng.uniform(-300, 300), 0, 0), (0, rng.uniform(-300, 300), 0))))),
                      ("shooter", [rng.choice((0, 1, 2, 2, 2, 2))]), ("begin", [])]
            if rng.random() < 0.3:
                steps.append(("push", floats(*its_way, rng.choice((0, 5e-6, 300, -200)), rng.choice((0, 3, 70)))))
            for i in range(rng.choice((12, 45))):
                delta = rng.choice((1 / 60, 1 / 30, 1 / 30, rng.uniform(0, 0.05)))
                her[0], her[1] = her[0] + her_speed[0] * delta, her[1] + her_speed[1] * delta
                steps.append(("walks", floats(*her)))
                if rng.random() < 0.04:
                    steps.append(("says", [int(rng.random() < 0.3), int(rng.random() < 0.4), int(rng.random() < 0.1), int(rng.random() < 0.1)]))
                if rng.random() < 0.01:
                    steps.append(("gone", []))
                steps.append(("step", [bits(delta)] if rng.random() < 0.99 else [0]))
        for step in steps:
            before = said
            theirs.do(*step)
            mine, said = send(*step), theirs.lines()
            if mine != said:
                sys.exit(f"turn {turn}, missile {missile}, {step}: differs\n  before " + "\n         ".join(before) + "\n  theirs " + "\n         ".join(said) + "\n  ours   " + "\n         ".join(mine))
            found[step[0]] += 1
            if step[0] == "step":
                now, was = ({each.split()[0]: each for each in lines} for lines in (said, before))
                found["steps onward"] += now["at"] != was["at"]
                found["steps in which the shooter's speed grows"] += now["added"] != was["added"]
                found["steps in which its own speed changes"] += now["velocity"] != was["velocity"]
                found["ends"] += now["going"] != was["going"]
                if missile:
                    found["times at full speed"] += now["missile"].split()[1] != was["missile"].split()[1]
    if min(found.values()) < 10:
        sys.exit(f"too few of a kind: {dict(found)}")
    print(", ".join(f"{count} {what}" for what, count in found.items()))


main()
