#!/usr/bin/env python3
"""What an entity has, ours (src/game/world/inventory_component.h, src/game/script/item_functions.cpp) against the original's: its own functions, the scripts'
five for it, and the blackboard's section it follows. After each command its amounts in their order and all the section holds are compared; so are the cameras that
scripts make, and what a script gets when it asks for an entity and its part (camera_functions.cpp). The names, amounts and scripts are made up. On the script host of script_calls.py. Run by the test ledger (docs/testing.md), which sets MSR_PROGRAM."""
import os
from pathlib import Path
import random
import struct
import subprocess
import sys

sys.path.insert(0, str(Path(__file__).resolve().parent))
import script_calls as host  # noqa: E402
from script_calls import ALLOCATOR, BOARDS, GAME, SCRATCH, allocate, arg, arm, bits, call, out, put, text_at, text_id, text_in, uc, word  # noqa: E402

ITEMS = ["ITEM_A", "ITEM_B", "ITEM_C", "ITEM_GRAVITY_SUIT", "ID", "", *(f"ITEM_{i}" for i in range(12))]
SECTIONS = ["BAG", "OTHER"]
CAMERAS = ["CAM_A", "CAM_B"]
AMOUNTS = [0.0, -0.0, 1.0, 1.0, 0.5, 0.49999997, -0.5, 2.5, 99.0, 1e-8, 1.0000001, 5e-8, -3.0, 3e9, -3e9, float("inf"), float("nan"), 1e-40]
found = {}
there = {}


def hears(what, count=1):
    found[what] = found.get(what, 0) + count


def item(name):
    call(0x1B2D94, SCRATCH + 0x980, text_in(SCRATCH + 0x900, name.encode()))
    return SCRATCH + 0x980


def stream(at, data):
    call(0x1D13D4, at)
    if data:
        uc.mem_write(SCRATCH + 0xA00, data)
        call(0x1D1378, at, SCRATCH + 0xA00, len(data), 1)
        call(0x1D1240, at, 0, 0)
    return at


HEARS = tuple(0x4FA29C + 4 * i for i in range(5))   # what listeners are called at: in the HUD's own, which nothing here calls
ITEM_LISTENERS = 0x179C


def heard(number):
    """Of five who listen: the third hears once only, the fourth goes as it hears, and the fifth, who comes with that, stays."""
    out.append(f"hears {number} {arg(0)} {word(arg(1)):08x} {word(arg(1) + 4):08x}\n")
    hears("listeners called")
    group = word(GAME) + ITEM_LISTENERS
    if number == 3 and not word(group + 0x20):
        entries = there["listeners"]
        for at, entry in ((0x1C, entries[4]), (0x34, entries[3])):
            put(group + at, entries_at := allocate(16), 1, 4)
            put(entries_at, entry)
    return number != 2


def listen():
    group, entries = word(GAME) + ITEM_LISTENERS, []
    for i in range(5):
        entries.append(allocate(0xC))
        put(entries[i], 0, 10 + i, HEARS[i])
    there["listeners"] = entries
    uc.mem_write(group, bytes(0x50))
    everyone = allocate(4 * 8)
    put(everyone, entries[0], entries[1], entries[2], entries[3])
    put(group + 4, everyone, 4, 8)


def inventory(plays):
    """Samus, who has nothing yet, and plays or not; and someone who has no parts and isn't in play yet."""
    game, entity, handle, lists, settings, parts = word(GAME), allocate(0x1C8), allocate(0xC), allocate(8), allocate(0x30), allocate(4)
    uc.mem_write(entity, bytes(0x1C8))
    for initializer in (0x5F1278, 0x641F24, 0x5FE18C):   # the classes CComponent and CInventoryComponent, and the names of a camera's values
        call(initializer)
    call(0x1B2D94, 0x7088C0, text_in(SCRATCH + 0x900, b"METROID"))
    put(game + 0x1810, 0, allocate(4 * 7), 0, 7, 10, 1, ALLOCATOR, 0, 0, 0, 0)   # an empty map of 7 lists
    call(0x1B2D94, settings + 8, text_in(SCRATCH + 0x900, b"INVENTORY"))
    put(entity, 0x6E0750)
    put(entity + 0x44, parts, 1)
    part = call(0x3690A8, allocate(0x64))
    put(part + 8, entity)
    put(part + 0x28, settings)
    put(parts, part)
    put(entity + 0x18C, part)
    call(0x1B2D94, entity + 0x3C, text_in(SCRATCH + 0x900, b"samus"))
    put(lists, entity, word(entity + 0x3C))
    put(game + 0x18, lists, lists + 4, 1)
    put(handle, 0, 0, entity)
    put(game + 0xF0, handle, 0, 0, handle if plays else 0)
    waits, link = allocate(0x1C8), allocate(8)
    uc.mem_write(waits, bytes(0x1C8))
    put(waits, 0x6E0750)
    call(0x1B2D94, waits + 0x3C, text_in(SCRATCH + 0x900, b"waits"))
    put(link, waits, 0)
    put(game + 0x218, 1, link, link)
    put(0x705100, 6)   # what the scripts' functions look among, as it is while the game runs. The file has 0
    there["part"] = part


def follow(section):
    call(0x368E58, there["part"], stream(SCRATCH + 0xB80, section.encode() + b"\0"))


def set_named(name, amount, tells):
    call(0x368C4C, there["part"], stream(SCRATCH + 0xB80, name.encode() + b"\0" + struct.pack("<IB", amount, tells)))


def ask(what, name):
    part = there["part"]
    if what == "amount":
        call(0x1C895C, part, item(name))
        got = uc.reg_read(arm.UC_ARM_REG_S0)
    elif what in ("HasItem", "GetItemAmount"):
        given = SCRATCH + 0xB00
        uc.mem_write(given, bytes(0x34))
        call(0x1B2D94, given + 4, text_in(SCRATCH + 0x900, what.encode()))
        stream(given + 8, name.encode() + b"\0")
        out.append(f"done {call(0x368F34, part, given)}\n")
        got = int.from_bytes(uc.mem_read(word(given + 8 + 0x14), 1 if what == "HasItem" else 4), "little")
    else:
        got = call({"whole": 0x186F58, "knows": 0x368CD8, "has": 0x368F00}[what], part, item(name), 0)
        got = int(got != 0) if what in ("knows", "has") else got
    out.append(f"{what} {got:08x}\n")
    hears("questions")


def set_to(name, amount):
    call(0x1A9FE0, there["part"], word(word(item(name)) + 0x10), 1, 1, floats=(amount,))


def add(name, amount):
    call(0x368BB0, there["part"], item(name), floats=(amount,))


def lock(on):
    uc.mem_write(word(GAME) + BOARDS["now"] + 0x7C, bytes([on]))


def items():
    one = word(there["part"] + 0x5C)
    out.append("has")
    while one:
        out.append(f" {word(one):08x}={word(word(one + 4)):08x}")
        one = word(one + 8)
        hears("amounts")
    out.append("\n")
    for name in SECTIONS:
        if not call(0x143368, word(GAME) + BOARDS["now"], text_id(name)):
            continue
        section = call(0x1C5428, word(GAME) + BOARDS["now"], text_id(name))
        out.append(f"section {name} {uc.mem_read(section + 0x58, 1)[0]}")
        for i in range(word(section + 8)):
            its, place, kind = struct.unpack("<IIB", uc.mem_read(word(section + 4) + 12 * i, 9))
            data = word(section + 0x34 + 0x14) + place
            value = {"b": lambda: f"{int(uc.mem_read(data, 1)[0] != 0)}", "s": lambda: text_at(data).encode("latin-1").hex(), "u": lambda: ""}.get(chr(kind), lambda: f"{word(data):08x}")()
            out.append(f" {its:08x}{chr(kind)}{value}")
            hears("values in the section")
        out.append("\n")
    for name in CAMERAS:
        its = call(0x1801E8, word(GAME), text_in(SCRATCH + 0x900, name.encode()))
        if its:
            out.append(f"camera {text_at(word(its + 8))} {text_at(word(its + 0x1C))} {uc.mem_read(its + 0x30, 1)[0]}" + "".join(f" {word(its + i):08x}" for i in range(0x34, 0x5C, 4)) + "\n")
            hears("cameras")


COMMANDS = {"new": host.new, "file": host.file, "run": host.run, "inventory": inventory, "follow": follow, "setnamed": set_named, "ask": ask, "set": set_to, "add": add,
            "lock": lock, "listen": listen, "again": lambda: call(0x186FB8, there["part"]), "renew": lambda: call(0x368CEC, there["part"]), "items": items}


def on_our_line(command):
    what, *parts = command
    if what == "file":
        return host.on_our_line(command)
    if what in ("set", "add", "setnamed"):
        parts[1] = f"{parts[1]:08x}"
    return "\t".join([what, *(str(int(p)) if isinstance(p, bool) else p or "-" for p in parts)])


def a_camera(rng):
    """What a script does with cameras and entities."""
    name = rng.choice(CAMERAS)
    values = {"Controller": "'METROID'", "Static": "true", "FovX": "30.5", "MinExtraZDist": "'1665.807358'", "MaxExtraZDist": "2000.0", "DefaultInterp": "10", "ParamsInterp": "'1.5'"}
    values |= {"Controller": rng.choice(("'BOSS'", "3.5")), "FovX": rng.choice(("'60.25'", "60", "true"))} if rng.random() < 0.5 else {}
    given = ", ".join(f"{key} = {value}" for key, value in values.items() if rng.random() < 0.7)
    return rng.choice((f"print(Game.CreateLogicCamera('{name}', {{{given}}}))", f"print(Game.CreateLogicCamera('{name}', {{{given}}}))", f"print(Game.DeleteLogicCamera('{name}'))",
                       f"print(Game.ExistsLogicCamera('{name}'))", "print(Game.ExistsLogicCamera())", "print(Game.GetEntity('samus') ~= nil, Game.GetEntity('nobody') == nil, Game.GetEntity('waits') ~= nil)",
                       "print(Game.GetEntity('samus').INVENTORY ~= nil, Game.GetEntity('samus') == Game.GetEntity('samus'))", "Game.GetEntity('samus').IgnoreSlomo = false"))


def a_script(rng):
    if rng.random() < 0.3:
        return a_camera(rng)
    name, amount = rng.choice(ITEMS[:8]), rng.choice(("0", "1", "0.4", "2", "-1", "1e-8"))
    who = rng.choice(("samus", "samus", "samus", "nobody", "waits"))
    return rng.choice((
        f"print(Game.GetItemAmount('{who}', '{name}'))", f"print(Game.HasItem('{who}', '{name}'))", f"print(Game.SetItemAmount('{who}', '{name}', {amount}))",
        f"print(Game.SetItem('{who}', '{name}'))", "print(Game.ReinitPlayerFromBlackboard())", "print(Game.GetItemAmount('samus'))", "print(Game.GetPlayerBlackboardSectionName())", "print(Game.HasItem('samus', 'ITEM_A', 1))",
        *[f"Blackboard.SetProp('{rng.choice(SECTIONS)}', '{name or 'x'}', '{kind}', {value})" for kind, value in (("f", amount), ("f", amount), ("i", rng.choice("0123")), ("b", "true"), ("s", "'some text'"))],
        "Blackboard.Reset()"))


def a_run(rng, number):
    yield ("new",)
    yield "file", "t.lc", b"guicallbacks = {OnPlayerReinit = function() print('set back') end}"
    yield "run", "t.lua"
    before = rng.randrange(4)
    for i in range(before):
        yield "file", f"b{i}.lc", f"Blackboard.SetProp('BAG', '{rng.choice(ITEMS[:4])}', '{rng.choice('fi')}', {rng.randrange(5)})".encode()
        yield "run", f"b{i}.lua"
    yield "inventory", rng.random() < 0.8
    if number % 3:
        yield ("listen",)
    if number % 5:
        yield "follow", "BAG"
    for step in range(rng.randrange(20, 50)):
        kind, name, amount = rng.random(), rng.choice(ITEMS), bits(rng.choice(AMOUNTS))
        if kind < 0.3:
            yield "ask", rng.choice(("amount", "whole", "whole", "knows", "has", "HasItem", "GetItemAmount")), name
        elif kind < 0.45:
            yield "set", name, amount
        elif kind < 0.55:
            yield "add", name, amount
        elif kind < 0.62:
            yield "setnamed", name, amount, rng.random() < 0.5
        elif kind < 0.9:
            yield "file", f"t{step}.lc", a_script(rng).encode()
            yield "run", f"t{step}.lua"
        elif kind < 0.95:
            yield rng.choice((("again",), ("renew",)))
        elif kind < 0.97:
            yield "follow", rng.choice((*SECTIONS, ""))
        else:
            yield "lock", rng.random() < 0.4


def main():
    rng = random.Random("script_items")
    runs, commands, theirs, lines = 50, [], [], []
    for number in range(runs):
        for command in a_run(rng, number):
            told = [command] if command[0] in ("new", "file") else [command, ("items",)]
            for each in told:
                if each[0] == "new":
                    there.clear()
                if each[0] == "items" and not there:
                    continue
                out.clear()
                COMMANDS[each[0]](*each[1:])
                lines.append(on_our_line(each))
                commands.append((number, each))
                theirs.append("".join(out))
    program = subprocess.run([os.environ["MSR_PROGRAM"]], input=("\n".join(lines) + "\n").encode(), stdout=subprocess.PIPE)
    ours = [line for line in program.stdout.decode("latin-1").splitlines() if not line.startswith("stack ")]
    at = 0
    for i, ((number, command), wanted) in enumerate(zip(commands, theirs)):
        for line in wanted.splitlines():
            if at >= len(ours) or ours[at] != line:
                raise SystemExit(f"run {number}, {command}, after {[c for _, c in commands[max(0, i - 4):i]]}:\n  the original: {line}\n  ours:         "
                                 f"{ours[at] if at < len(ours) else 'nothing'} (stopped with {program.returncode})")
            at += 1
    if program.returncode or at != len(ours):
        raise SystemExit(f"our program stopped with {program.returncode} and said {len(ours) - at} lines more")
    print(f"{runs} runs, {len(commands)} commands, {', '.join(f'{n} {what}' for what, n in found.items())}")


call(0x641F24)
for at, name in ((0x7084CC, b"HasItem"), (0x7083D0, b"GetItemAmount"), (0x7086CC, b"ITEM_GRAVITY_SUIT"), (0x708AAC, b"PLAYER")):
    call(0x1B2D94, at, text_in(SCRATCH, name))
for i, at in enumerate(HEARS):
    host.CALLED[at] = lambda i=i: heard(i)
    uc.hook_add(host.UC_HOOK_CODE, host.at_call, begin=at, end=at)
host.START = host.keep()
if __name__ == "__main__":
    main()
