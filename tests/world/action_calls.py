#!/usr/bin/env python3
"""What files and scripts call a creature's animation part for, ours (src/game/world/animation_component.h) against the original's, in the midst of the actions that tests/world/actions.py draws and with
all that it compares after each: its tree, by its file (0x3542C4) and by a level (0x1A9420), which keep the one that it has; its first action and its first one of rest (0x351470); an action (0x354504),
what it goes back to (0x35156C), and whether what plays has something of a name (0x35419C); and how an action moves the creature from any moment (0x5B4134) and has until now (0x5B4194).
Run by the test ledger (docs/testing.md), which sets MSR_PROGRAM."""
from actions import ACTIONS, ROOM, TAGS, TREE, allocate, bits, byte, call, classes_wanted, drawn, files, hexed_all, name, out, put, the, uc, with_float, word
from branches import Branches


def moves_from(since, seconds, own, tweaked, parts):
    at = allocate(0x50)
    put(at + 0x40, parts)
    uc.reg_write(files.arm.UC_ARM_REG_S1, bits(seconds))
    with_float(since, 0x5B4134, the["part"], own, tweaked, at + 0x40, at)
    out.append(f"moves from{hexed_all(at, 16)}")


def moved(parts):
    at = allocate(0x50)
    put(at + 0x40, parts)
    call(0x5B4194, the["part"], at + 0x40, at)
    out.append(f"moved{hexed_all(at, 16)}")


def stream(at, data):
    """Values, one after another, at their begin."""
    call(0x1D13D4, at)
    if data:
        room = allocate(len(data))
        uc.mem_write(room, data)
        call(0x1D1378, at, room, len(data), 1)
    put(at + 0xC, 0)
    return at


def asks(function, from_file, data):
    given = allocate(0x34)
    uc.mem_write(given, bytes(0x34))
    stream(given + 8, bytes.fromhex(data.replace("-", "")))
    files.name_of(function, given + 4)
    uc.mem_write(given + 0x30, bytes([from_file]))
    answer, size = call(0x3542C4, the["part"], given), word(given + 8 + 0x18)
    out.append(f"asked {answer} {bytes(uc.mem_read(word(given + 8 + 0x14), size)).hex() if size else '-'}")


def without_tree(by_level):
    """It loses the tree that it has, and gets one by its file's call, or as a level gives one. The second time, it has one."""
    put(the["part"] + 0x30, 0)
    for _ in range(2):
        if by_level:
            out.append(f"has one {call(0x1A9420, the['part'], name(TREE))}")
        else:
            asks("LoadAnimTree", 1, TREE.encode().hex() + "00")
    the["tree"] = word(the["part"] + 0x30)
    put(the["tree"] + 0x54, allocate(0x10 * ROOM), 0, ROOM)


def script(what, data):
    values = stream(allocate(0x24), bytes.fromhex(data))
    if what == "has":
        put(answer := allocate(8), 0, 0)
        call(0x35419C, the["part"], values, answer)
        return out.append(f"has {word(answer)} {byte(answer + 4)}")
    call({"action": 0x354504, "default": 0x35156C}[what], the["part"], values)


files.COMMANDS.update({"moves_from": moves_from, "moved": moved, "asks": asks, "without_tree": without_tree, "script": script, "begins": lambda: call(0x351470, the["part"])})


def text_of(text):
    return (text.encode() + b"\0").hex()


def called(rng):
    """The actions' requests, with calls among them."""
    for line in drawn(rng):
        if line[0] == "advance" and rng.random() < 0.2:
            named = text_of(rng.choice((*ACTIONS, "gone", "")))
            what = rng.choice(("SetInitialAction", "SetInitialDefaultLoop", "GetDefaultLoop", "Anim", "LoadAnimTree", "Nothing", "begins", "action", "default", "has"))
            if what == "GetDefaultLoop" and rng.random() < 0.4:
                yield "script", "default", text_of("")
            if what == "begins":
                yield (what,)
            elif what in ("action", "default", "has"):
                yield "script", what, text_of(rng.choice(TAGS)) if what == "has" else named + ("%02x" % rng.choice((0, 1, 1, 2)) if what == "action" else "")
            else:
                yield "asks", what, rng.randrange(2), "-" if what in ("GetDefaultLoop", "Anim", "Nothing") else named
        yield line
        if line[0] == "creature" and rng.random() < 0.5:
            yield "without_tree", rng.randrange(2)
        if line[0] == "moves":                           # where that may be asked, this may be too
            if rng.random() < 0.4:
                yield "moves_from", rng.choice((0.0, 1 / 30, 0.2)), 1 / 30, line[2], rng.randrange(2), rng.choice((0, 2, 4, 6, 6))
            if rng.random() < 0.4:
                yield "moved", rng.choice((0, 2, 4, 6, 6))


CALLS = [(at, at + size) for at, size in ((0x1A9420, 0x80), (0x351470, 132), (0x35156C, 96), (0x35419C, 96), (0x3542C4, 0x220), (0x354504, 120), (0x5B4134, 96), (0x5B4194, 180))]
THERE = "the nine trees that the files name are all there (docs/animation-trees.md)"
NEVER = {0x1A9444: "the trees' files are made once, before", 0x1A9458: "the same", 0x1A9470: THERE, (0x1A9490, 0x1A94A0): THERE, 0x3543D8: "the trees' files are made once, before", 0x3543F0: "the same",
         0x354408: THERE, (0x354438, 0x354448): THERE, 0x3544A0: "a text with its end is always written", 0x3544B0: "asked before, at 0x35445C", 0x5B41EC: "an action's set goes by a name that its tree has", 0x5B41F0: "the same"}


if __name__ == "__main__":
    classes_wanted()
    ways = Branches(uc, *CALLS)
    files.main("action_calls", called, 30, lambda command: [command])
    print(f"{ways.check(1, NEVER)} conditions either way")
