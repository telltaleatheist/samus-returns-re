#!/usr/bin/env python3
"""Entering a level's sub-areas and turning their parts on and off, ours (src/game/world/sub_area_parts.cpp) against the original's (0x145920 with 0x15E3BC,
0x18260C, 0x147FAC and 0x1A6D74), and entering the one that has a camera's shape (0x2DFA04, 0x2DF108, 0x2DF160), and
crossing smoothly from one into another (0x15E4C0, 0x146300, 0x146318, 0x145D28, 0x2DF800, 0x2DFB98), also back again and into a third on the way: what the level is asked to do, in which order, and what each sub-area then says is on.

The files are made up, as in sub_areas.py. What the level does is said, not done; every third time a group isn't turned yet and is asked for again.
Whether files change is drawn, and of a faded crossing (0x15E008) only that it begins is compared. The lights that fade (0x162364) aren't ported. Run by the test ledger (docs/testing.md), which sets MSR_PROGRAM."""
import os
from pathlib import Path
import random
import struct
import subprocess
import sys

sys.path.insert(0, str(Path(__file__).resolve().parent))
import sub_areas as guest  # noqa: E402
from sub_areas import MANAGER, R, UC_HOOK_CODE, arg, arm, name, new_name, put, rows, said, text_at, texts, uc, word  # noqa: E402

STATES, SETUPS, AREAS = MANAGER + 0x140, 0x80, 0x40
lines, asked, filmed, files_change, change = [], 0, 0, 0, 1.0
CAMERA = MANAGER + 0x2600
on_the_way = {"back": 0, "into a third": 0}


def say(*what):
    lines.append("|".join(what))


def answered(what, name_of, on, not_yet=0, staying=None):
    def turn():
        global asked
        say(what, name_of(), str(on()), *(("but", staying()) if staying else ("all", "")))
        asked += 1
        return not_yet if asked % 3 == 1 else 1
    return turn


def by_hash(i=2):
    return next(text.decode("latin-1") for text, at in guest.ids.items() if word(at + 0x10) == arg(i))


def expect(what, got, wanted):
    if got != wanted:
        raise SystemExit(f"{what}: {got:#x}, not {wanted:#x}")


def surroundings(add=False):
    def part():
        at_once = arg(3) if add is not None else word(uc.reg_read(arm.UC_ARM_REG_SP))
        if add is None:
            lines[-1] += f"|{said_or_none(arg(1))}|{said_or_none(arg(2))}|{at_once}"
        elif add:
            lines[-1] += "|" + said_or_none(arg(1))
        else:
            say("surroundings", said_or_none(arg(1)))
    return part


def said_or_none(at):
    return said(at)


def packs():
    expect("the packs' list", arg(1), MANAGER + 0x60)
    say("packs", said(word(word(MANAGER + 0x138))))


def plan():
    expect("the plan's list", arg(3), MANAGER + 0x60)
    say("plan", said(word(arg(2))))
    put(MANAGER + rng_of_files(), files_change)
    return 0


def rng_of_files():
    """Which of the plan's six lists has something: a different one each time."""
    return 0x64 + 0x18 * (len(lines) % 6)


def slowed():
    first, s0, s1, s2 = arg(1), *(struct.unpack("<f", struct.pack("<I", uc.reg_read(r)))[0] for r in (arm.UC_ARM_REG_S0, arm.UC_ARM_REG_S1, arm.UC_ARM_REG_S2))
    if (arg(0), first, s0, s1, s2) != (CAMERA, 1, 1.75 * change, 0.75 * change, 0.75):
        raise SystemExit(f"the camera is slowed otherwise: {arg(0):#x} {first} {s0} {s1} {s2}, not by {change}")


def of_the_game():
    """The entity that is the camera, found by its name."""
    say("slowed")
    return CAMERA + 0x10


def camera():
    """One is there every other time that a sub-area is entered, and plays a file."""
    return filmed


def fades():
    say("fades", *(said(word(word(MANAGER + at))) for at in (0x13C, 0x138)))


def walls():
    expect("whether the name is kept", arg(2), 1)
    say("walls", said(arg(1)))


def script():
    stack = uc.reg_read(arm.UC_ARM_REG_SP)
    values = [arg(2), arg(3), *struct.unpack("<3I", uc.mem_read(stack, 12))]
    kinds = text_at(arg(1)).decode()
    lines.append("|".join([text_at(arg(0)).decode(), *(text_at(v).decode("latin-1") if kind == "s" else str(v) for kind, v in zip(kinds, values))]))


NAME = lambda: said(arg(1))  # noqa: E731
CALLED = {0x1802CC: camera, 0x1826E8: lambda: 1, 0x185948: lambda: 1, 0x1EB828: lambda: 1, 0x1615F8: plan, 0x15FEA4: packs, 0x15E008: fades, 0x162364: lambda: None, 0x1C5E0C: of_the_game, 0x134364: slowed, 0x178FCC: walls, 0x18406C: script,
          0x164658: surroundings(), 0x16477C: surroundings(True), 0x1646B0: surroundings(None), 0x1D6224: answered("scenery", by_hash, lambda: arg(1), 2),
          0x1789EC: answered("actors", NAME, lambda: 1), 0x178C28: answered("actors", NAME, lambda: 0), 0x188D74: answered("blocks", NAME, lambda: arg(2)),
          0x175AF8: answered("scenery", lambda: by_hash(3), lambda: arg(1), 2, by_hash),
          0x1795A4: answered("actors", lambda: said(arg(2)), lambda: 1, 0, NAME), 0x1798B4: answered("actors", lambda: said(arg(2)), lambda: 0, 0, NAME),
          0x166038: answered("blocks", lambda: said(arg(2)), lambda: arg(3), 0, NAME),
          0x179C3C: lambda: say("settled"), 0x179E70: lambda: say("settled")}


def at_call(_uc, address, _size, _data):
    uc.reg_write(R[0], CALLED[address]() or 0)
    uc.reg_write(arm.UC_ARM_REG_PC, uc.reg_read(arm.UC_ARM_REG_LR))


for hooked in CALLED:
    uc.hook_add(UC_HOOK_CODE, at_call, begin=hooked, end=hooked)


def original(commands):
    global filmed, files_change, change
    lines.clear()
    filmed, files_change, change = 0, 0, 1.0
    put(CAMERA + 0x10 + 0x174, CAMERA)
    put(CAMERA + 0xF0, 0x3F800000)
    put(0x76F240, MANAGER)
    for what, which, a, b, c in commands:
        count = word(STATES + 4)
        state, other = (word(STATES) + 0x2C * (each % count) for each in (which, which + 1))
        for at in range(0x64, 0xF0, 0x18):
            put(MANAGER + at, 0)                         # what was planned came
        under_way, last, before = word(MANAGER + 8) == 1, word(MANAGER + 0x138), word(MANAGER + 0x13C)
        if what == "enter":
            filmed, files_change = b & 1, b >> 1
            guest.call(0x145920, MANAGER, state, a)
        if what == "turn":
            put(guest.STACK_TOP - 64, other if c & 2 else 0)
            guest.call(0x147FAC, state, a, b, c & 1)
            say(str(uc.reg_read(R[0])))
        if what == "all":
            put(guest.ARGUMENTS + 0x40, a)
            put(guest.STACK_TOP - 64, other if c & 2 else 0)
            guest.call(0x18260C, state, guest.ARGUMENTS + 0x40, b, c & 1)
        if what == "step":
            change = a / 4
            uc.mem_write(CAMERA + 0xF0, struct.pack("<f", change))
            uc.reg_write(arm.UC_ARM_REG_S0, 0x3D088889)
            guest.call(0x146300, MANAGER)
        if what == "unseen":
            guest.call(0x2DFB98, MANAGER)
        first = next(s for s in range(word(STATES), state + 1, 0x2C) if word(word(word(s)) + 0x10) == word(word(word(state)) + 0x10))
        if what == "hold" and (b or first == word(MANAGER + 0x138)):   # of two with one name it finds the first
            put(guest.ARGUMENTS + 0x40, a)
            guest.call(0x1A6D74, MANAGER, word(state), guest.ARGUMENTS + 0x40, b)
        if what == "keep":
            put(state + 0x24, a)
        if what in ("follow", "camera"):                 # into the one that has a shape of this one's setup, if it has as many
            shapes = [each for setup in rows(word(state) + 4, SETUPS) for each in rows(setup + 0x4C, 4)]
            shape = guest.ARGUMENTS + 0x40
            new_name(shape, texts[word(shapes[a])] if a < len(shapes) else b"no such shape")
            filmed, files_change = 0, b >> 1
            if what == "follow":
                new_name(shape + 4, b"")
                guest.call(0x2DFA04, MANAGER, shape + 4, shape)
                say("goes on", str(int(uc.reg_read(R[0]) == 1)))
            elif b & 1:
                guest.call(0x2DF108, MANAGER, shape)
            else:
                guest.call(0x2DF160, MANAGER)
            say("camera", str(uc.mem_read(MANAGER + 0x1BC, 1)[0]), said(MANAGER + 0x1C0), said(word(word(MANAGER + 0x138))))
        setups = rows(word(state) + 4, SETUPS)
        if what == "blank":
            for setup in setups:
                for at in (0x14, 0x18, 0x1C, 0x20):
                    new_name(setup + at, b"")
        if what == "lost":
            new_name(state + 4, b"nowhere")
            for setup in setups:
                new_name(setup, b"Gone")
        if under_way and word(MANAGER + 0x138) != last:
            on_the_way["back" if word(MANAGER + 0x138) == before else "into a third"] += 1
        for each in rows(STATES, 0x2C):
            say("state", *(said(each + at) for at in range(8, 0x24, 4)), str(word(each + 0x24)), str(word(each + 0x28)))
        say("crossing", str(word(MANAGER + 8)))
    return "".join(line + "\n" for line in lines)


def wanted(rng, count):
    """Crossings come in a row, with few steps in between: so there are some that turn back on the way, and some into a third sub-area."""
    yield "enter", rng.randrange(count), 0, 0, 0
    for _ in range(45):
        which, on, how = rng.randrange(count), rng.randrange(2), int(rng.random() < 0.3) + 2 * rng.randrange(2)
        what = rng.choices(("turn", "all", "keep", "enter", "blank", "lost", "hold", "follow", "camera", "step", "unseen"), (30, 5, 8, 14, 2, 1, 10, 20, 6, 40, 8))[0]
        files = 2 * int(rng.random() < 0.15)
        yield {"turn": (what, which, rng.randrange(8), on, how), "all": (what, which, rng.randrange(256), on, how),
               "hold": (what, which, rng.choice((0xFF, 0xFF, rng.randrange(256))), on, 0), "keep": (what, which, rng.choice((0, 0, 0x55, 0xFF)), 0, 0),
               "enter": (what, which, int(rng.random() < 0.2), files + int(rng.random() < 0.3), 0), "step": (what, which, rng.choice((0, 4, 4, 3, 16)), 0, 0),
               "follow": (what, which, rng.randrange(6), files, 0), "camera": (what, which, rng.randrange(6), files + on, 0)}.get(what, (what, which, 0, 0, 0))


def main():
    ours = subprocess.Popen([os.environ["MSR_PROGRAM"]], stdin=subprocess.PIPE, stdout=subprocess.PIPE)
    rng, kinds = random.Random("sub_area_parts"), {}
    for i in range(40):
        guest.begin()
        for at in (0x708230, 0x7049F8):
            new_name(at, b"")
        put(0x76FF20, 0, 0, 1, 0)                        # the mask of all the parts is made anew
        data = guest.made_up(rng)[0]
        guest.original(data, b"s0_Test", lambda area: None)
        commands = list(wanted(rng, word(STATES + 4)))
        theirs = original(commands)
        sent = "".join(" ".join(map(str, command)) + "\n" for command in commands).encode()
        ours.stdin.write(struct.pack("<I", len(data)) + data + struct.pack("<I", len(sent)) + sent)
        ours.stdin.flush()
        length = ours.stdout.read(4)
        if len(length) != 4:
            raise SystemExit(f"our program stopped with {ours.wait()}")
        got = ours.stdout.read(struct.unpack("<I", length)[0]).decode("latin-1")
        if got != theirs:
            at, pair = next(((n, p) for n, p in enumerate(zip(theirs.split("\n"), got.split("\n"))) if p[0] != p[1]), (-1, ("another length", "")))
            raise SystemExit(f"made-up file {i}, line {at}:\n  the original: {pair[0]:.300}\n  ours:         {pair[1]:.300}")
        for line in theirs.split("\n"):
            kinds[line.split("|")[0]] = kinds.get(line.split("|")[0], 0) + 1
    if not all(on_the_way.values()):
        raise SystemExit(f"no crossing went elsewhere on the way: {on_the_way}")
    print(", ".join(f"{count} times {where} on the way" for where, count in on_the_way.items()))
    print("sub-areas of 40 made-up files entered and turned as the original does: " + ", ".join(f"{count} {kind}" for kind, count in sorted(kinds.items()) if kind))


if __name__ == "__main__":
    main()
