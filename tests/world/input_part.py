#!/usr/bin/env python3
"""Samus's input part, ours (src/game/world/input_component.h, src/game/input/button_layout.h) against the original's: its constructor 0x2D9998, its
step 0x2D911C with 0x1451E8 and 0x230610, the layouts 0x115674, 0x2D989C, 0x2D7630, 0x2D7FC8, 0x2D8144, 0x2D76CC, 0x2D792C, 0x2D7D80, 0x2D7788, 0x2D7F64,
0x2D8FC0, 0x2D906C, 0x1A6808, and what her movement does when it is told (0x2C5E10, 0x2C5A1C).

First the stick at the border of running, then drawn commands and messages. After each all that the part holds, what its hearers were told and her
movement's numbers are compared. The action that begins
when her input is taken away is only looked at in the original. Run by the test
ledger (docs/testing.md), which sets MSR_PROGRAM."""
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

STOP, FADE = guest.RETURN + 0x200, guest.MEMORY + 0x2800
SAMUS_TABLE, TABLE = 0x6CDC74, guest.MEMORY + 0x2C00
STICK_X, STICK_Y, PAUSED = 1 << 22, 1 << 23, 1 << 19
NAMES = "Move Look Fire SwitchGunMode Jump Aim Melee ActivateAbility SelectAbilityLeftRight SelectAbilityUpDown SwitchGun AimX AimY LoosingInputs Convert".split()
ACTIONS = [1, 2, 4, *(1 << i for i in range(4, 16))]
the = {}
state = {"tag": 0, "stopped": [0, 0], "called": ""}
bits = lambda value: struct.unpack("<I", struct.pack("<f", value))[0]
byte = lambda at: uc.mem_read(at, 1)[0]


def stopped():
    state["stopped"][1 if guest.arg(1) & 0xFF else 0] += 1
    return 0


def relaxes():
    if (*map(guest.arg, range(4)), uc.reg_read(guest.arm.UC_ARM_REG_S0)) != (the["animation"], the["animation"] + 0x34, 1, 0, bits(-1)):
        raise SystemExit("the original starts another action than the default one, or with other flags")
    return 1


def script_called():
    if guest.text_at(guest.arg(0)) != b"guicallbacks.OnInputEnabledChanged" or guest.text_at(guest.arg(1)) != b"b":
        raise SystemExit("the original calls another script")
    state["called"] += "1" if guest.arg(2) else "0"
    return 1


for each in (0x1D1240, 0x1D1318):                       # texts out of a stream: here the original's own
    uc.hook_del(guest.HOOKS.pop(each))
for at, its in ((STOP, stopped), (0x1BEDB4, lambda: guest.allocate(guest.arg(0))), (0x1ED38C, lambda: state["tag"]), (0x1E1FF8, relaxes),
                (0x18406C, script_called), (0x2FE4A0, lambda: 0)):
    guest.CALLED[at] = its
    guest.HOOKS[at] = uc.hook_add(guest.UC_HOOK_CODE, guest.at_call, begin=at, end=at)


def call(address, *arguments, s0=0):
    uc.reg_write(guest.arm.UC_ARM_REG_S0, s0)
    uc.mem_write(guest.STACK_TOP - 64, struct.pack("<2I", *([*arguments, 0, 0, 0, 0, 0, 0][4:6])))
    guest.call(address, *arguments[:4])
    return uc.reg_read(guest.R[0])


def room(count):
    at = guest.allocate(count)
    uc.mem_write(at, bytes(count))
    return at


def new():
    guest.begin()
    uc.mem_write(TABLE, bytes(uc.mem_read(SAMUS_TABLE, 0x160)))
    guest.put(TABLE + 0xCC, STOP)
    guest.put(guest.GAME + 0x75C, FADE)
    guest.put(guest.GAME + 0x108, 0, 0, 0, 10, 0x0F01, guest.ALLOCATOR)
    guest.put(0x76F320, room(0x100))
    guest.put(word(0x76F320), room(0x100), 0)
    call(0x115674, guest.GAME + 0x100)
    the.update(queue=room(0x200C), entity=room(0x200), movement=room(0xBE4), animation=room(0x140), part=room(0xCC0), life=room(0x140))
    call(0x1222CC, the["queue"])
    guest.put(0x76F298, the["queue"])
    call(0x2D9998, the["part"])
    guest.put(the["movement"], TABLE)
    for part in ("part", "movement"):
        guest.put(the[part] + 8, the["entity"])
    uc.mem_write(the["movement"] + 0x18, b"\1")
    uc.mem_write(the["movement"] + 0x2C1, b"\1")
    guest.put(the["movement"] + 0x30, bits(1))           # as our movement is made
    guest.put(the["entity"] + 0x13C, the["part"])
    guest.put(the["entity"] + 0x14C, the["movement"])
    guest.put(the["entity"] + 0x15C, the["animation"])
    guest.put(the["entity"] + 0x12C, the["life"], the["life"])   # just hit; it has no functions here: whoever called one would stop
    guest.put(the["life"] + 0x4C, bits(1))
    uc.mem_write(the["entity"] + 0x1C4, b"\1")
    the["hearers"] = [room(0x28) for _ in range(3)]
    for each in the["hearers"]:
        guest.put(each + 0x20, room(0x18 * 64))
    state["stopped"] = [0, 0]


def chain(first, link=4):
    while first:
        yield first
        first = word(first + link)


def actions_at(what):
    """0x2D7D80 and 0x2D7788 want a list."""
    nodes = [room(8) for a in ACTIONS if what & a]
    for i, (node, action) in enumerate(zip(nodes, [a for a in ACTIONS if what & a])):
        guest.put(node, action, nodes[i + 1] if i + 1 < len(nodes) else 0)
    head = room(0x18)
    guest.put(head, 0, len(nodes), nodes[0] if nodes else 0, nodes[-1] if nodes else 0, guest.ALLOCATOR)
    return head


def a_stream(data):
    at = room(0x24)
    call(0x1D13D4, at)
    filled = room(len(data) + 1)
    uc.mem_write(filled, data)
    if data:
        call(0x1D1378, at, filled, len(data), 1)
    return at


def do(what, *given):
    part, entity, movement = the.get("part"), the.get("entity"), the.get("movement")
    answer = None
    if what == "layouts":
        first, count = words(guest.GAME + 0x108, 2)
        return [guest.text_at(word(at + 4)).decode() + (" in use" if at == word(guest.GAME + 0x120) else "") + "".join(
            f" {word(row + 4) & 0xFFFF:x} {word(row + 8):x}" for row in range(word(at + 0x18), word(at + 0x18) + 12 * word(at + 0x1C), 12))
            for at in range(first, first + 0x30 * count, 0x30)]
    if what == "new":
        new()
    elif what == "movement":
        for at in (0x30, 0x34, 0x38, 0x60, 0x90, 0x94, 0x98, 0x220, 0x1F4, 0x1F8):
            guest.put(movement + at, bits(2))
        uc.mem_write(movement + 0x2C1, b"\0")
    elif what == "message":
        count = word(part + 0xB90)
        uc.mem_write(part + 0x50 + 0x18 * count, struct.pack("<QIIII", *given, 0xFE))
        guest.put(part + 0xB90, count + 1)
    elif what == "step":
        call(0x2D911C, part, s0=given[0])
    elif what == "tag":
        state["tag"] = given[0]
    elif what == "in_play":
        for at, value in zip((part + 0x18, entity + 0x1C4, entity + 0x120), given):
            uc.mem_write(at, bytes([value]))
    elif what == "movement_on":
        uc.mem_write(movement + 0x18, bytes(given))
    elif what in ("turned_on", "turned_off", "hear_nothing", "plays", "level"):
        call({"plays": 0x1A6804, "level": 0x17F580, "turned_on": 0x2D989C, "turned_off": 0x2D7630, "hear_nothing": 0x2D7FC8}[what], part)
    elif what == "hear_again":
        uc.mem_write(FADE + 0xE4, bytes(given))
        call(0x2D8144, part)
    elif what in ("IgnoreInput", "IgnoreInputFor"):
        call(0x2D76CC if what == "IgnoreInput" else 0x2D792C, part, a_stream(bytes(given)))
    elif what == "ignore_for":
        call(0x2D7D80, part, actions_at(given[1]), given[2], given[3], given[4], s0=given[0])
    elif what == "ignore":
        call(0x2D7788, part, actions_at(given[0]), *given[1:])
    elif what == "ignore_nothing":
        call(0x2D7F64, part)
    elif what == "add":
        hearer = the["hearers"][given[0]]
        guest.put(hearer + 0x18, given[1])
        guest.put(hearer + 0x24, movement if given[2] else 0)
        answer = call(0x2D8FC0, part, hearer)
    elif what == "remove":
        call(0x2D906C, part, the["hearers"][given[0]])
    elif what == "take_out":
        guest.put(the["hearers"][given[0]] + 0x1C, 0)
    if what in ("message", "tag", "in_play", "movement_on"):
        return None
    return ([] if answer is None else [str(answer)]) + show()


def blocked():
    part, all_of = the["part"], 0
    for i in range(word(part + 0xC48) and word(part + 0xC4C)):
        for row in chain(word(word(part + 0xC44) + 4 * i), 0xC):
            action, value = struct.unpack("<HB", uc.mem_read(row, 3))
            all_of |= action if value else 0
    return all_of


def show():
    part, movement = the["part"], the["movement"]
    plain, real = (lambda at: f" {word(at):x}"), (lambda at: f" {word(at):08x}")
    ignored = 0
    for node in chain(word(part + 0xC18)):
        ignored |= word(node) & 0xFFFF
    listening = sum(word(node) == part + 0x30 for node in chain(word(the["queue"] + 8)))
    lines = ["part" + "".join(plain(part + at) for at in (0xB98, 0xB9C, 0xBA0)) + "".join(real(part + at) for at in (0xBA4, 0xBA8, 0xBAC)) + f" {ignored:x} "
             f"{byte(part + 0xC30):x} {byte(part + 0xC31):x}{real(part + 0xC28)}{real(part + 0xC2C)} {byte(part + 0xC32):x} {byte(part + 0xC33):x} {blocked():x}"
             f"{plain(part + 0xB90)}{plain(part + 0xB94)} {listening:x} calls{state['called']}",
             "movement" + "".join(real(movement + at) for at in (0x30, 0x34, 0x38, 0x60, 0x90, 0x94, 0x98, 0x220, 0x1F4, 0x1F8))
             + f" {byte(movement + 0x2C1)} {state['stopped'][0]} {state['stopped'][1]} safe for{real(the['life'] + 0x4C)}"]
    state["called"] = ""
    for hearer in the["hearers"]:
        line = "hearer"
        for i in range(word(hearer + 0x1C)):
            action, event, time, is_blocked, delta, m10, value = struct.unpack("<HBxIB3xIB3xI", uc.mem_read(word(hearer + 0x20) + 0x18 * i, 0x18))
            line += f" {action:x} {event:x} {time:08x} {is_blocked:x} {delta:08x} {m10:x} {value:08x}"
        lines.append(line)
    return lines


def at_the_border():
    """Lengths about 0.7071068 along each axis and the diagonals, and what is no number."""
    middle, half = 0x3F3504F3, 0x3F000000
    values = [middle - 1, middle, middle + 1, 0, 0x3F800000, 0x3E570A3D, 0x7FC00000, 0xFFC00001, 0x7F800000, 1]
    pairs = [(x, y) for x in values for y in values]
    pairs += [(half + i, half + j) for i in range(-3, 4) for j in range(-3, 4)]      # 0.5, 0.5 is as long
    for i in range(16):                                                             # all the way round, just at that length
        for length in (0.70710671, 0.70710678, 0.70710685, 0.7071075):
            pairs.append((bits(length * math.cos(i * math.pi / 8)), bits(length * math.sin(i * math.pi / 8))))
    signs = (0, 0x80000000)
    return [(x ^ a, y ^ b) for x, y in pairs for a in signs for b in signs]


def drawn(rng):
    yield ("new",)
    yield "in_play", 1, 1, 0
    yield ("turned_on",)
    delta = bits(1 / 30)
    some = lambda: sum(rng.sample(ACTIONS, rng.choice((0, 0, 1, 2, 5))))
    seconds = lambda: bits(rng.choice((0.0, 0.02, 0.05, 0.3, -1.0, math.nan)))
    flag = lambda: rng.randrange(2)
    for i in range(90):
        kind = rng.choice(("steps",) * 14 + ("turned_on", "turned_off", "plays", "level", "hear_nothing", "hear_again", "IgnoreInput", "IgnoreInputFor", "IgnoreInputFor", "ignore_for",
                                            "ignore_for", "ignore", "ignore_nothing", "add", "add", "add", "remove", "tag", "in_play", "movement_on", "take_out"))
        yield ("movement",)
        if kind == "steps":
            for _ in range(rng.choice((0, 1, 3, 8, 8, 60 if i % 9 == 0 else 2))):
                value = rng.choice((0.0, -0.0, 1.0, -1.0, 0.5, math.nan, rng.uniform(-1, 1), rng.uniform(-1, 1)))
                which = rng.choice((STICK_X, STICK_X, STICK_Y, PAUSED, 0xFFFFFFFF80000000, *(1 << i for i in range(31))))
                yield "message", which, rng.randrange(1, 4), bits(i / 30), bits(value)
            yield "step", delta
        elif kind == "IgnoreInput":
            yield (kind, *rng.choice((b"", b"\0", b"\1", bytes([flag(), flag()]))))
        elif kind == "IgnoreInputFor":
            names = rng.sample([*NAMES, "MoveRight", "MoveLeft", "Nothing", ""], rng.choice((0, 1, 1, 3)))
            yield (kind, *rng.choice((b"", struct.pack("<IB", seconds(), flag()) + b"".join(n.encode() + b"\0" for n in names))))
        elif kind == "ignore_for":
            yield kind, seconds(), some(), flag(), flag(), flag()
        elif kind == "ignore":
            yield kind, some(), flag(), flag(), flag()
        elif kind == "add":
            yield kind, rng.randrange(3), rng.choice((2, 40, 60)), flag()
        elif kind in ("remove", "take_out"):
            yield kind, rng.randrange(3)
        elif kind == "in_play":
            yield kind, *rng.choice(((1, 1, 0), (1, 1, 0), (0, 1, 0), (1, 0, 0), (1, 1, 1)))
        elif kind in ("hear_again", "tag", "movement_on"):
            yield kind, flag()
        else:
            yield (kind,)


def main():
    ours = subprocess.Popen([os.environ["MSR_PROGRAM"]], stdin=subprocess.PIPE, stdout=subprocess.PIPE, text=True)
    seen = {"compared": 0, "runs": 0, "heard": 0, "ignored": 0}

    def compare(command, where):
        wanted = do(*command)
        ours.stdin.write(" ".join([command[0], *(f"{value:x}" for value in command[1:])]) + "\n")
        if wanted is None:
            return
        ours.stdin.flush()
        got = []
        while (line := ours.stdout.readline()) != ".\n":
            if not line:
                raise SystemExit(f"our program stopped with {ours.wait()} at {where}, {command}")
            got.append(line.rstrip("\n"))
        if got != wanted:
            pair = next(((w, g) for w, g in zip(wanted, got) if w != g), (wanted, got))
            raise SystemExit(f"{where}, {command}:\n  the original: {pair[0]}\n  ours:         {pair[1]}")
        seen["compared"] += 1
        seen["runs"] += wanted[0].split()[6:7] == ["3f800000"]
        seen["heard"] += command[0] != "layouts" and sum(len(line) > 6 for line in wanted[-3:])
        seen["ignored"] += command[0] == "step" and wanted[0].split()[14] != "0"

    compare(("new",), "the border")
    compare(("layouts",), "the layouts")
    for x, y in at_the_border():
        for command in (("message", STICK_X, 2, 0, x), ("message", STICK_Y, 2, 0, y), ("step", bits(1 / 30))):
            compare(command, f"the border at {x:08x} {y:08x}")
    border = seen["compared"] - 2
    for run in range(40):
        for i, command in enumerate(drawn(random.Random(f"input part {run}"))):
            compare(command, f"run {run}, command {i}")
    if not all(seen.values()):
        raise SystemExit(f"something never happened: {seen}")
    print(f"{border} places of the stick at the border and 40 drawn runs as in the original: {seen}")


if __name__ == "__main__":
    main()
