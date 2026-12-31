#!/usr/bin/env python3
"""Entering a level's sub-areas and turning their parts on and off, ours (src/game/world/sub_area_parts.cpp) against the original's (0x145920 with 0x15E3BC,
0x18260C, 0x147FAC and 0x1A6D74), and entering the one that has a camera's shape (0x2DFA04, 0x2DF108, 0x2DF160), and
crossing smoothly from one into another (0x15E4C0, 0x146300, 0x146318, 0x145D28, 0x2DF800, 0x2DFB98), also back again and into a third on the way: what the level is asked to do, in which order, and what each sub-area then says is on.

The files are made up, as in sub_areas.py. What the level does is said, not done; every third time a group isn't turned yet and is asked for again.
Whether files change is drawn; then the crossing is faded (0x15E008, 0x15F8F4): also what the player's place, angles, controls and stick are and where the effects' volume goes is compared, as
she walks on. The fade itself, the camera and her parts' steps are only said. When the camera is started again it looks for its sub-area, and may enter another.
Which lights fade (0x162364) and how strong each is are compared too; what lights a group has is made up.
Then scripts: a sub-area gets another of its setups (0x2DF470, 0x2DFBB8), all of it is turned on or off (0x2DF08C), and which crossing is preferred.
Where ours gives the controls back and the original doesn't (docs/fixes.md), the original is set the same
after it, and our program checks it by itself. Run by the test ledger (docs/testing.md), which sets MSR_PROGRAM."""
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
CONTROLLER, NODE, FADE, VOLUME, CLOCK, HEARS, STUB = (MANAGER + 0x60000 + 0x100 * i for i in (0, 1, 2, 3, 0x22, 0x23, 0x24))
STEPS, AIMED, FINDS = guest.RETURN + 0x300, guest.RETURN + 0x340, guest.RETURN + 0x400     # where code can be
on_the_way, faded = {"back": 0, "into a third": 0}, {"begun": 0, "over": 0, "stick freed": 0, "effects back": 0}
her = {}
real = lambda at: struct.unpack("<f", uc.mem_read(at, 4))[0]  # noqa: E731
number = lambda register: struct.unpack("<f", struct.pack("<I", uc.reg_read(register)))[0]  # noqa: E731
bits = lambda x: struct.unpack("<I", struct.pack("<f", x))[0]  # noqa: E731
BLACK, TENTH = [0.0, 0.0, 0.0], bits(0.1)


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
        if add is False and arg(2):
            say("again")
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
    if (arg(0), first, s0, s1, s2) != (CAMERA, CONTROLLER, 1.75 * change, 0.75 * change, 0.75):
        raise SystemExit(f"the camera is slowed otherwise: {arg(0):#x} {first} {s0} {s1} {s2}, not by {change}")


def of_the_game():
    """The entity that is the camera, found by its name."""
    say("slowed")
    return CAMERA + 0x10


def fade(runs, out):
    uc.mem_write(FADE + 0xE4, bytes([runs]))
    uc.mem_write(guest.GAME + 0x75C + 0x24, bytes([out]))


def fades_out():
    given = [arg(0), arg(2), uc.reg_read(arm.UC_ARM_REG_S0), number(arm.UC_ARM_REG_S1), *(real(arg(1) + 4 * i) for i in range(3))]
    if given != [guest.GAME + 0x75C, 1, bits(0.3), 0.25, *BLACK]:
        raise SystemExit(f"it fades out otherwise: {given}")
    say("fades out")
    fade(1, 1)
    faded["begun"] += 1


def fades_in():
    given = [arg(0), *(uc.reg_read(r) for r in (arm.UC_ARM_REG_S0, arm.UC_ARM_REG_S1)), number(arm.UC_ARM_REG_S2), *(real(arg(1) + 4 * i) for i in range(3))]
    if given != [guest.GAME + 0x75C, TENTH, bits(0.3), 0.25, *BLACK]:
        raise SystemExit(f"it fades in otherwise: {given}")
    say("fades in")
    faded["over"] += 1


def camera_turned():
    expect("whose part", arg(0), CAMERA)
    say("camera part", str(arg(1)), *(f"{word(CAMERA + at):08x}" for at in (0xE8, 0xF4, 0xF8)))


def aimed():
    given = arg(0), arg(1), number(arm.UC_ARM_REG_S0)
    if given != (CONTROLLER, 1, 0):
        raise SystemExit(f"the camera aims otherwise: {given}")


def is_put():
    expect("whether it is corrected", arg(2), 0)
    for i in range(3):
        put(arg(0) + 0x70 + 0x10 * i, word(arg(1) + 4 * i))


def faces():
    put(arg(0) + 0xA4, *struct.unpack("<3I", uc.mem_read(arg(1), 12)))


def steps():
    say("steps", f"{uc.reg_read(arm.UC_ARM_REG_S0):08x}")


def relaxes():
    if (arg(0), arg(1), arg(2), arg(3), number(arm.UC_ARM_REG_S0)) != (her["animation"], 0x708B78, 0x402, 0, 0):
        raise SystemExit("she starts another action")


def new_player():
    for what, size in (("entity", 0x200), ("input", 0xCC0), ("movement", 0x240), ("animation", 0x140), ("life", 0x80)):
        her[what] = guest.allocate(size)
        uc.mem_write(her[what], bytes(size))
    put(her["movement"], HEARS)                          # its class's functions: only its step is asked for
    put(HEARS + 0x54, STEPS)
    put(her["entity"] + 0xBC, 7)                         # her angles are known
    put(her["input"] + 8, her["entity"])


def is_there(mode, x, y, how):
    """0: nobody plays; 1: Samus, 2: the ball, 3: without controls, 4: standing in the air."""
    her["plays"] = mode
    at = her["entity"]
    put(at + 0x70, bits(x))
    put(at + 0x80, bits(y))
    put(at + 0xA8, bits((how % 3 - 1) * 1.5))
    put(her["input"] + 0xBA4, bits((how // 3 % 3 - 1) * 0.75))
    put(her["movement"] + 0x94, bits(2 if mode == 4 else 0))
    for offset, part, there in ((0x130, "life", 1), (0x13C, "input", mode != 3), (0x14C, "movement", 1), (0x150, "movement", mode != 2), (0x15C, "animation", 1)):
        put(at + offset, her[part] if there else 0)


def show_her():
    at = her["entity"]
    say("her", *(f"{word(each):08x}" for each in (at + 0x70, at + 0x80, at + 0x90, at + 0xA8, her["input"] + 0xC2C, her["movement"] + 0x218, her["movement"] + 0x21C)),
        str(uc.mem_read(her["input"] + 0xC32, 1)[0]), str(uc.mem_read(her["movement"] + 0x214, 1)[0]), str(uc.mem_read(her["life"] + 0x50, 1)[0]),
        *(f"{word(VOLUME + at):08x}" for at in (0x1DA0, 0x1D88)))
    if word(MANAGER + 8) == 2:
        say("walk", *(f"{word(MANAGER + each):08x}" for each in (0x34, 0x38, 0x3C, 0x4C, 0x50, 0x54, 0x58)))


def as_fixed():
    """What ours does at the end of every faded crossing."""
    if word(MANAGER + 8) == 2:
        return
    if uc.mem_read(her["movement"] + 0x214, 1)[0]:
        faded["stick freed"] += 1
        uc.mem_write(her["movement"] + 0x214, bytes(12))
    uc.mem_write(her["life"] + 0x50, bytes(1))
    uc.mem_write(MANAGER + 0x34, bytes(0x2C))
    if word(VOLUME + 0x1DA0) == 0:
        faded["effects back"] += 1
        volume()


def volume():
    put(VOLUME + 0x1D70, bits(1.0))
    put(VOLUME + 0x1D88, 0)
    put(VOLUME + 0x1DA0, bits(1.0))


def lights():
    first, second, stack = arg(2), arg(3), uc.reg_read(arm.UC_ARM_REG_SP)
    names = {word(at + 0x10): text.decode("latin-1") for text, at in guest.ids.items()}
    say("lights", names[first], names[second], str(arg(1)))
    to = word(stack)
    put(word(to) + 4 * word(to + 4), second if arg(1) else first)
    put(to + 4, word(to + 4) + 1)


def light_times(in_time, out_time):
    put(0x770B0C + 0x38, bits(in_time), bits(out_time))


def walls():
    expect("whether the name is kept", arg(2), 1)
    say("walls", said(arg(1)))


def script():
    stack = uc.reg_read(arm.UC_ARM_REG_SP)
    values = [arg(2), arg(3), *struct.unpack("<3I", uc.mem_read(stack, 12))]
    kinds = text_at(arg(1)).decode()
    lines.append("|".join([text_at(arg(0)).decode(), *(text_at(v).decode("latin-1") if kind == "s" else str(v) for kind, v in zip(kinds, values))]))


REGIONS, HANDLE = (MANAGER + 0x62800, MANAGER + 0x62880), MANAGER + 0x62900     # the camera's shape, and another where it is
there, changing = [False, False], [0]


def shape(on):
    return lambda: say("camera shape", said(arg(1)), str(on))


def keeps():
    """The section of the blackboard is asked for once the state has its new setup; there is none here."""
    if not changing[0]:                                  # it is the level's start that asks
        return guest.SECTION
    say("keeps", said(word(changing[0]) + 0x3C), said(changing[0] + 4))
    return 0


def region():
    if (arg(2), arg(3)) != (4, REGIONS[0]):
        raise SystemExit("another shape is looked for otherwise")
    return REGIONS[1] if there[1] else 0


NAME = lambda: said(arg(1))  # noqa: E731
CALLED = {0x1C5428: keeps, 0x59DD90: shape(0), 0x179BBC: shape(1), 0x1D2248: lambda: say("camera shapes settled"), 0x159030: region, 0x1802CC: lambda: CAMERA, 0x185948: lambda: 1, 0x1EB828: lambda: filmed, 0x1615F8: plan, 0x15FEA4: packs, 0x17AC94: lights,
          0x156AE4: lambda: say("light", f"{arg(1):08x}", f"{uc.reg_read(arm.UC_ARM_REG_S0):08x}"),
          0x14369C: fades_out, 0x15C8F8: fades_in, 0x17F5A0: camera_turned, 0x1D73E0: is_put, 0x1D7200: faces, 0x1E1FF8: relaxes, 0x1451E8: lambda: 0,
          0x1A5654: lambda: her["entity"] if her["plays"] else 0, 0x1A4D30: lambda: 0, 0x17D428: lambda: put(arg(0) + 4, 0), STEPS: steps, AIMED: aimed, 0x1C5E0C: of_the_game, 0x134364: slowed, 0x178FCC: walls, 0x18406C: script,
          0x164658: surroundings(), 0x16477C: surroundings(True), 0x1646B0: surroundings(None), 0x1D6224: answered("scenery", by_hash, lambda: arg(1), 2),
          0x1789EC: answered("actors", NAME, lambda: 1), 0x178C28: answered("actors", NAME, lambda: 0), 0x188D74: answered("blocks", NAME, lambda: arg(2)),
          0x175AF8: answered("scenery", lambda: by_hash(3), lambda: arg(1), 2, by_hash),
          0x1795A4: answered("actors", lambda: said(arg(2)), lambda: 1, 0, NAME), 0x1798B4: answered("actors", lambda: said(arg(2)), lambda: 0, 0, NAME),
          0x166038: answered("blocks", lambda: said(arg(2)), lambda: arg(3), 0, NAME),
          0x186A04: lambda: say("music of the one before ends", said(arg(1)), said(arg(2))) or name(b""), 0x19E478: lambda: 1,   # what that does: tests/audio/level_music.py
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
    uc.mem_write(CONTROLLER, bytes(0x2500))
    put(CAMERA + 0x44, NODE)
    put(NODE, CONTROLLER)
    put(CONTROLLER, STUB + 0xA0)
    put(STUB + 0xC0, AIMED)
    put(CAMERA + 0xE4, 0x3F800000)
    put(guest.GAME + 0x75C, FADE, 0)
    fade(0, 0)
    put(0x76F2C8, guest.allocate(0x4F0))
    put(0x76F340, VOLUME)
    volume()
    put(0x76F368, CLOCK)
    put(CLOCK + 0x28, 0x3D088889)
    for at in (0x170, 0x188):
        put(MANAGER + at, guest.allocate(0x40), 0)
    light_times(0.3, 0.15)
    new_player()
    is_there(1, 100, 100, 0)
    for what, which, a, b, c in commands:
        count = word(STATES + 4)
        state, other = (word(STATES) + 0x2C * (each % count) for each in (which, which + 1))
        for at in range(0x64, 0xF0, 0x18):
            put(MANAGER + at, 0)                         # what was planned came
        fades = word(MANAGER + 8) == 2                   # a smooth crossing begun then: only ours goes on from it, see the program
        under_way, last, before = word(MANAGER + 8) == 1, word(MANAGER + 0x138), word(MANAGER + 0x13C)
        if what == "enter":
            filmed, files_change = (0, 1) if fades else (b & 1, b >> 1)
            guest.call(0x145920, MANAGER, state, a)
        if what == "turn":
            put(guest.STACK_TOP - 64, other if c & 2 else 0)
            guest.call(0x147FAC, state, a, b, c & 1)
            say(str(uc.reg_read(R[0])))
        if what == "all":
            put(guest.ARGUMENTS + 0x40, a)
            put(guest.STACK_TOP - 64, other if c & 2 else 0)
            guest.call(0x18260C, state, guest.ARGUMENTS + 0x40, b, c & 1)
        if what == "aims":                               # the camera, when it starts again, finds a sub-area by that shape, or only its place
            shapes = [each for setup in rows(word(state) + 4, SETUPS) for each in rows(setup + 0x4C, 4)]
            put(STUB + 0xA0 + 0x20, FINDS if a < len(shapes) else AIMED)
            new_name(STUB + 0x40, texts[word(shapes[a])] if a < len(shapes) else b"")
            new_name(STUB + 0x44, b"")
            put(FINDS, 0xE92D4010, 0xE59F0010, 0xE59F1010, 0xE59F2010, 0xE59F3010, 0xE12FFF33, 0xE8BD8010, MANAGER, STUB + 0x44, STUB + 0x40, 0x2DFA04)
        if what == "player":
            is_there(which, a, b, c)
        if what == "walks":
            for at, by in ((0x70, a), (0x80, b)):
                put(her["entity"] + at, bits(real(her["entity"] + at) + by))
        if what == "fade" and word(MANAGER + 8) == 2:
            fade(a == 0, a < 2)
        if what == "step":
            change = a / 4
            light_times(*((0.3, 0.15) if a else (0, 0)))
            uc.mem_write(CAMERA + 0xF0, struct.pack("<f", change))
            for _ in range(b):
                uc.reg_write(arm.UC_ARM_REG_S0, 0x3D088889)
                guest.call(0x146300, MANAGER)
        setups = rows(word(state) + 4, SETUPS)
        first = next(s for s in range(word(STATES), state + 1, 0x2C) if word(word(word(s)) + 0x10) == word(word(word(state)) + 0x10))
        if what == "setup" and first == state and any(word(each) == word(state + 4) for each in setups):   # else the original reads through null
            shapes = [each for setup in setups for each in rows(setup + 0x4C, 4)]
            for i, at in enumerate(REGIONS):
                which = c // (8 if i else 1) % 8
                new_name(at + 0x28, texts[word(shapes[which])] if which < len(shapes) else b"")
                there[i] = which < len(shapes) and texts[word(shapes[which])] != b""
            put(HANDLE, 0, 0, REGIONS[0])
            put(CAMERA + 0xC80, HANDLE if there[0] else 0)
            filmed, files_change = 0, int(fades or b & 4 > 0)
            changing[0] = first
            put(guest.STACK_TOP - 64, b >> 1 & 1)
            guest.call(0x2DF470, MANAGER, word(state), setups[a % len(setups)], b & 1)
            changing[0] = 0
        if what == "prefers":
            put(MANAGER, a)
        if what == "area" and first == state:
            put(guest.ARGUMENTS + 0x40, 0xFF)
            put(guest.STACK_TOP - 64, b)
            guest.call(0x2DF08C, MANAGER, word(state), guest.ARGUMENTS + 0x40, a)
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
            filmed, files_change = 0, b >> 1 or int(fades and what == "camera")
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
        as_fixed()
        if under_way and word(MANAGER + 0x138) != last:
            on_the_way["back" if word(MANAGER + 0x138) == before else "into a third"] += 1
        for each in rows(STATES, 0x2C):
            say("state", *(said(each + at) for at in range(8, 0x24, 4)), str(word(each + 0x24)), str(word(each + 0x28)))
        say("crossing", str(word(MANAGER + 8)))
        show_her()
    return "".join(line + "\n" for line in lines)


def wanted(rng, count):
    """Crossings come in a row, with few steps in between: so there are some that turn back on the way, and some into a third sub-area."""
    yield "enter", rng.randrange(count), 0, 0, 0
    for _ in range(70):
        which, on, how = rng.randrange(count), rng.randrange(2), int(rng.random() < 0.3) + 2 * rng.randrange(2)
        what = rng.choices(("turn", "all", "keep", "enter", "blank", "lost", "hold", "follow", "camera", "step", "unseen", "player", "walks", "fade", "aims", "setup", "prefers", "area"),
                           (30, 5, 8, 14, 2, 1, 10, 25, 6, 50, 8, 5, 25, 30, 5, 30, 1, 4))[0]
        files = 2 * int(rng.random() < 0.35)
        yield {"setup": (what, which, rng.randrange(6), rng.randrange(4) + 2 * files, rng.randrange(64)), "prefers": (what, 0, rng.choice((0, 1, 2)), 0, 0),
               "area": (what, which, on, rng.randrange(2), 0), "turn": (what, which, rng.randrange(8), on, how), "all": (what, which, rng.randrange(256), on, how),
               "hold": (what, which, rng.choice((0xFF, 0xFF, rng.randrange(256))), on, 0), "keep": (what, which, rng.choice((0, 0, 0x55, 0xFF)), 0, 0),
               "enter": (what, which, int(rng.random() < 0.2), files + int(rng.random() < 0.3), 0), "step": (what, which, rng.choice((0, 4, 4, 3, 16)), rng.choice((1, 1, 7)), 0),
               "player": (what, rng.choice((0, 1, 1, 1, 1, 2, 3, 4)), *(rng.randrange(-300, 300) for _ in range(2)), rng.randrange(9)), "fade": (what, 0, rng.choice((0, 1, 1, 1, 2)), 0, 0),
               "walks": (what, 0, rng.choice((-90, -30, -10, 10, 30, 90)), rng.choice((0, 0, 20)), 0), "aims": (what, which, rng.choice((0, 0, 1, 99)), 0, 0),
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
    if not all(on_the_way.values()) or not faded["over"] or not faded["stick freed"]:
        raise SystemExit(f"no crossing went elsewhere on the way: {on_the_way}, or no faded one came to its end: {faded}")
    print(f"faded crossings: {faded}")
    print(", ".join(f"{count} times {where} on the way" for where, count in on_the_way.items()))
    print("sub-areas of 40 made-up files entered and turned as the original does: " + ", ".join(f"{count} {kind}" for kind, count in sorted(kinds.items()) if kind))


if __name__ == "__main__":
    main()
