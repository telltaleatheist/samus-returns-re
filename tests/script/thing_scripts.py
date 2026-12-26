#!/usr/bin/env python3
"""The script that a thing in a level brings along, ours (src/game/world/script_component.h) against the original's: its file and name are given, as a level does (0x2F7F34), its own
functions and others are called (0x20F0F0, 0x203D84), as play begins, by an action (0x357854, 0x2F7C90) or by hand, some of them missing until later or failing, and it goes (0x2F80B4).
After each command what the scripts printed, the part's file, name and missing functions, Lua's stack and the loaded scripts are compared. Every script is made up. On the script host of
script_calls.py and the entity of script_items.py. Run by the test ledger (docs/testing.md), which sets MSR_PROGRAM."""
import os
from pathlib import Path
import random
import struct
import subprocess
import sys

sys.path.insert(0, str(Path(__file__).resolve().parent))
import script_calls as host  # noqa: E402
import script_items as items  # noqa: E402
from script_calls import SCRATCH, allocate, bits, call, out, put, slot, text_at, text_in, uc, word  # noqa: E402

FUNCTIONS = ["PreBeginPlay", "BeginPlay", "On", "OnEvent", "Fails", "Two Words", "TwoWords"]
VALUES = SCRATCH + 0x2000
its, found = {}, {}


def hears(what):
    found[what] = found.get(what, 0) + 1


def show():
    part = its["part"]
    missing = [word(word(part + 0x30) + 4 * i) for i in range(word(part + 0x34))]
    out.append(f"thing '{text_at(word(part + 0x48))}' '{text_at(word(part + 0x5C))}' missing{''.join(f' {each:08x}' for each in missing)}\n")
    if missing:
        hears("with some missing")


def thing():
    entity = word(items.there["part"] + 8)
    its["part"], its["callbacks"] = call(0x2F7BD0, 6), allocate(0x30)
    put(its["part"] + 8, entity)
    put(its["callbacks"] + 8, entity)
    put(entity + 0x140, its["part"])
    show()


def params(*texts):
    slot(its["part"], 0x20, items.stream(SCRATCH + 0xB80, b"".join(each.encode() + b"\0" for each in texts)))
    show()


def begins(play):
    slot(its["part"], 0x30 if play else 0x2C)
    show()


def laid_out(values, at_odd):
    """Values as the original's functions with a format take them: the letters, and the words from r3 (odd) on."""
    words, letters, at = [], "", VALUES
    for letter, value in values:
        letters += letter
        if letter == "f":
            words += [0] * ((len(words) + at_odd) % 2)
            words += struct.unpack("<II", struct.pack("<d", struct.unpack("<f", struct.pack("<I", value))[0]))
        elif letter in "sv":
            uc.mem_write(at, value.encode() + b"\0" if letter == "s" else struct.pack("<3I", *value))
            words.append(at)
            at += 0x100
        else:
            words.append(int(value))
    return text_in(SCRATCH + 0x700, letters.encode()), words


def calls(function, name, values):
    form, words = laid_out(values, 1)
    worked = call(function, its["part"], text_in(SCRATCH + 0x500, name.encode()), form, *words)
    out.append(f"worked {worked}\n")
    hears("calls that worked" if worked else "calls that didn't")
    show()


def event(kind, *texts):
    """An action's: a list of named texts, which 0x5E01C0 reads."""
    rows, data = [], b""
    for at, text in zip((0x707F78, 0x708A68, 0x708A6C), texts):
        if text is not None:
            rows.append((word(word(at) + 0x10), len(data), ord("s")))
            data += text.encode() + b"\0"
    given, told = SCRATCH + 0x2800, SCRATCH + 0xC00
    uc.mem_write(given, bytes(0x60))
    table, held = allocate(12 * len(rows) + 4), allocate(len(data) + 1)
    uc.mem_write(table, b"".join(struct.pack("<3I", *row) for row in rows))
    uc.mem_write(held, data + b"\0")
    put(given, table, len(rows))
    put(given + 0x44, held)
    uc.mem_write(told, bytes(16) + b"")
    uc.mem_write(told + 4, struct.pack("<h", kind))
    put(told + 8, given)
    call(0x357854, its["callbacks"], told, 0)
    hears("events")
    show()


def by_name(name, sets, *texts):
    given = SCRATCH + 0xB00
    uc.mem_write(given, bytes(0x34))
    call(0x1B2D94, given + 4, text_in(SCRATCH + 0x900, name.encode()))
    items.stream(given + 8, b"".join(each.encode() + b"\0" for each in texts) if sets else b"")
    uc.mem_write(given + 0x30, bytes([sets]))
    line = f"answers {slot(its['part'], 0x6C, given)}"
    if not sets and (size := word(given + 8 + 0x18)):
        line += f" {size} '{text_at(word(given + 8 + 0x14))}'"
    out.append(line + "\n")
    show()


def gone():
    slot(its.pop("part"), 0)
    put(word(items.there["part"] + 8) + 0x140, 0)


COMMANDS = {"new": host.new, "file": host.file, "run": host.run, "inventory": items.inventory, "thing": thing, "params": params, "begins": begins,
            "own": lambda name, *values: calls(0x20F0F0, name, values), "any": lambda name, *values: calls(0x203D84, name, values), "event": event, "byname": by_name, "gone": gone}


def on_our_line(command):
    what, *parts = command
    if what == "params":
        parts = [each.encode().hex() for each in parts]
    elif what in ("own", "any"):
        return "\t".join([what, parts[0].encode().hex(), *host.on_our_line(("call", "", *parts[1:])).split("\t")[2:]])
    elif what == "event":
        parts = [parts[0], *("-" if each is None else "." + each.encode().hex() for each in parts[1:])]
    elif what == "byname":
        parts = [*parts[:2], *(each.encode().hex() for each in parts[2:])]
    else:
        return host.on_our_line(command)
    return "\t".join([what, *(str(int(each)) if isinstance(each, bool) else str(each) for each in parts)])


def a_script(rng, table):
    """A file with some of the functions, one that fails among them, and sometimes a main."""
    says = "print(self == Game.GetEntity('samus'), select('#', ...), ...)"
    lines = [f"{table}['{each}'] = function(self, ...) print('{table} {each}') {says} {'error(3)' if each == 'Fails' else ''} end" for each in FUNCTIONS if rng.random() < 0.85]
    if rng.random() < 0.5:
        lines.append(f"{table}.main = function() print('main of {table}') end")
    return "\n".join(lines).encode()


def some_values(rng):
    kinds = {"s": lambda: rng.choice(("samus", "", "some text")), "v": lambda: tuple(bits(rng.choice((0.0, 1.0, -2.5))) for _ in range(3)), "b": lambda: rng.random() < 0.5,
             "i": lambda: rng.randrange(-3, 9), "f": lambda: bits(rng.choice((0.5, -1.0, 100.0)))}
    return [(letter, kinds[letter]()) for letter in rng.choice(("", "s", "ss", "svb", "sb", "ssv", "f", "sf", "ifs", "bf"))]


def a_run(rng):
    yield ("new",)
    for table in ("one", "Two"):
        yield "file", f"things/{table.lower()}.lc", a_script(rng, table)
    yield "file", "things/bad.lc", b"this is no Lua"
    yield "inventory", True
    yield ("thing",)
    for step in range(rng.randrange(15, 40)):
        kind, name = rng.random(), rng.choice((*FUNCTIONS, "NotThere"))
        if step == 0 or kind < 0.04:
            good = step == 0 and rng.random() < 0.85                # else all kinds of slips
            table = rng.choice(("one", "Two") if good else ("one", "Two", "", "bad", "none"))
            path = f"things/{table}.lua" if good else rng.choice((f"things/{table}.lua", f"Things/{table.upper()}.LUA", ""))
            yield "params", *(path, table)[:2 if good else rng.choice((2, 2, 2, 1, 0))]
        elif kind < 0.2:
            yield "begins", rng.random() < 0.5
        elif kind < 0.45:
            yield "own", name, *some_values(rng)
        elif kind < 0.65:
            yield "any", rng.choice((f"one.{name}", f"Two.{name}", f"{name}", f"none.{name}")), *some_values(rng)
        elif kind < 0.82:
            yield "event", rng.choice((1, 12, 13)), *(rng.choice((each, each, each, each, "", None)) for each in (name, "first", "second"))
        elif kind < 0.87:
            yield "byname", "LuaFilePath", False
        elif kind < 0.92:
            yield "byname", rng.choice(("PreBeginPlay", "PreBeginPlay", "BeginPlay", "NoSuchCall")), rng.random() < 0.5
        elif kind < 0.96:                                           # a function comes later
            table = rng.choice(("one", "Two"))
            yield "file", f"t{step}.lc", f"if {table} then {table}['{name}'] = function(...) print('late', select('#', ...)) end end".encode()
            yield "run", f"t{step}.lua"
        elif kind < 0.98:
            yield ("gone",)
            yield ("thing",)
    yield ("gone",)


def main():
    rng = random.Random("thing_scripts")
    runs, commands, theirs, lines = 60, [], [], []
    for number in range(runs):
        for command in a_run(rng):
            if command[0] == "new":
                items.there.clear()
            out.clear()
            COMMANDS[command[0]](*command[1:])
            if command[0] not in ("file", "read"):
                host.show()
            lines.append(on_our_line(command))
            commands.append((number, command))
            theirs.append("".join(out))
    program = subprocess.run([os.environ["MSR_PROGRAM"]], input=("\n".join(lines) + "\n").encode(), stdout=subprocess.PIPE)
    ours = program.stdout.decode("latin-1").splitlines()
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


for at, name in ((0x707F78, b"CallbackName"), (0x708A68, b"Param1"), (0x708A6C, b"Param2"), (0x70881C, b"LuaFilePath"), (0x708AF0, b"PreBeginPlay")):
    call(0x1B2D94, at, text_in(SCRATCH, name))
for at, name in ((0x249E1C, b"SetParams"), (0x249E20, b"SetScenarioParams"), (0x249E24, b"SetAABBTriggerScenarioParams"), (0x249E2C, b"BeginPlay"), (0x249E30, b"SetEnabled"),
                 (0x249E38, b"DrawDebug"), (0x249E3C, b"CharClass"), (0x249E40, b"SetValue")):
    call(0x1B2D94, word(at), text_in(SCRATCH, name))
host.START = host.keep()
if __name__ == "__main__":
    main()
