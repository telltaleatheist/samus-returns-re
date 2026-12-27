#!/usr/bin/env python3
"""What scripts ask of an entity and tell it, ours (src/game/world/entity_for_scripts.cpp) against the original's (0x592AB0): scripts read its four fields and set the two of its place, and call
its eight functions. After each script what it printed, what the entity's parts were told and what the entity keeps are compared. The scripts are made up. Stood in for in the original: its
audio part (0x2D12FC, 0x20EEC4), the list of those to delete (0x18002C), where a place is on the screen (0x1D9BD0), the model in the scene (0x1733B0), and its parts, which say what they are told. On the script host of
script_calls.py and the entities of script_items.py. Run by the test ledger (docs/testing.md), which sets MSR_PROGRAM."""
import math
import os
from pathlib import Path
import random
import struct
import subprocess
import sys

sys.path.insert(0, str(Path(__file__).resolve().parent))
import script_calls as host  # noqa: E402
import script_items as items  # noqa: E402
from script_calls import GAME, RETURN, S0, SCRATCH, UC_HOOK_CODE, allocate, arg, arm, bits, call, out, put, text_at, text_in, uc, word  # noqa: E402

RECORD, CLASS = 0x798904, 0x5EA244
TOLD = {0x58: "turned on", 0x5C: "turned off", 0x70: "seen", 0xB0: "placed"}       # by the place in a part's vtable
SPOTS, SOUNDS = RETURN + 0x200, ("a/one.wav", "a/two.wav", "")
NUMBERS = ("0", "1", "0.3", "-1", "300", "1200.5", "-0.25", "1e9", "0/0")
its, found = {}, {}


def hears(what):
    found[what] = found.get(what, 0) + 1


def name_at(at):
    return text_at(word(word(at)))


def number(i):
    return f"{uc.reg_read(S0 + i):08x}"


def told(offset):
    def tells():
        part = its["parts"].index(arg(0))
        out.append(f"part {part} {TOLD[offset]}{f' {arg(1) & 0xFF}' if offset == 0x70 else ''}\n")
        hears("parts told")
        return 0
    return tells


def plays():
    joint, group, *flags = (arg(4 + i) for i in range(6))
    out.append(f"plays {arg(2)} '{name_at(arg(3))}' '{name_at(joint)}' {name_at(group)} {' '.join(map(number, range(6)))} {' '.join(map(str, flags[:3]))}\n")
    hears("loops")
    if flags[3] != 1:
        raise SystemExit("the last flag isn't 1")
    put(arg(0), 0, 0)
    return 0


def stops():
    out.append(f"stops '{name_at(arg(1))}' {number(0)}\n")
    hears("stops")
    return 0


def goes():
    uc.mem_write(arg(1) + 0x40, b"\1")
    hears("deleted")
    return 0


def on_screen():
    put(arg(2), its["screen"][0])
    put(arg(3), its["screen"][1])
    hears("looks at the screen")
    return 0


for address, answer in {0x2D12FC: plays, 0x20EEC4: stops, 0x18002C: goes, 0x1D9BD0: on_screen, 0x1733B0: lambda: 0, **{SPOTS + offset: told(offset) for offset in TOLD}}.items():
    host.CALLED[address] = answer
    uc.hook_add(UC_HOOK_CODE, host.at_call, begin=address, end=address)


def shows():
    entity = its["entity"]
    kept = [word(entity + at) for at in range(0x64, 0xC0, 4)]
    out.append(f"entity {' '.join(f'{each:08x}' for each in kept)} in {word(entity + 0xF4):08x} on {uc.mem_read(entity + 0x1C4, 1)[0]} "
               f"placed {uc.mem_read(entity + 0xF8, 1)[0]} turned {uc.mem_read(entity + 0x108, 1)[0]} goes {uc.mem_read(entity + 0x40, 1)[0]}\n")


def entity(is_on, waits, grouped, audio, model, second_enabled):
    """One of three parts: its movement, its audio part, and its model, which is out of view or not."""
    game, thing, lists, parts, table = word(GAME), allocate(0x1C8), allocate(16), allocate(12), allocate(0x100)
    uc.mem_write(thing, bytes(0x1C8))
    put(table, *(SPOTS + at for at in range(0, 0x100, 4)))
    made = [allocate(0x60) for _ in range(3)]
    for i, part in enumerate(made):
        uc.mem_write(part, bytes(0x60))
        put(part, table)
        put(part + 8, thing)
        uc.mem_write(part + 0x18, bytes([i != 1 or second_enabled]))
    put(parts, *made)
    put(thing, 0x6E0750)
    put(thing + 0x44, parts, 3)
    call(0x1B2D94, thing + 0x3C, text_in(SCRATCH + 0x900, b"thing"))
    put(thing + 0x60, thing if grouped else 0)
    for i in range(3):
        put(thing + 0x64 + 20 * i, bits(1.0))
        put(thing + 0x64 + 0x4C + 4 * i, bits(1.0))
    put(thing + 0x64 + 0x3C, bits(1.0))
    put(thing + 0x64 + 0x58, 7)
    put(thing + 0xF4, bits(-1.0))
    uc.mem_write(thing + 0x120, bytes([waits]))
    uc.mem_write(thing + 0x1C4, bytes([is_on]))
    put(thing + 0x148, made[0])
    if audio:
        put(thing + 0x1AC, made[1])
    if model:
        drawn = allocate(0x100)
        uc.mem_write(drawn, bytes(0x100))
        uc.mem_write(drawn + 0xEC, bytes([model == 2]))
        put(made[2] + 0x30, drawn)
        put(thing + 0x160, made[2])
    samus = word(items.there["part"] + 8)
    put(lists, samus, thing, word(samus + 0x3C), word(thing + 0x3C))
    put(game + 0x18, lists, lists + 8, 2)
    its.update(entity=thing, parts=made, screen=(0, 0))
    shows()


def screen(x, y):
    its["screen"] = x, y


def matrix(*numbers):
    """Turned by its matrix, so the angles have to be found."""
    for i, value in enumerate(numbers):
        put(its["entity"] + 0x64 + 4 * i, value)
    put(its["entity"] + 0x64 + 0x58, 4)
    shows()


def does(path):
    host.run(path)
    shows()


COMMANDS = {"new": host.new, "file": host.file, "inventory": items.inventory, "entity": entity, "screen": screen, "matrix": matrix, "does": does}


def on_our_line(command):
    if command[0] in ("entity", "screen", "matrix"):
        return "\t".join((command[0], *(str(int(each)) for each in command[1:])))
    return host.on_our_line(command) if command[0] != "does" else f"does\t{command[1]}"


def a_line(rng):
    n, sound = (lambda: rng.choice(NUMBERS)), rng.choice(SOUNDS)
    return rng.choice((
        "print(e.sName)", "print(e.bIsInFrustum)", "print(e.bIsInFrustum)", "local v = e.vPos print(v.x, v.y, v.z)", "local v = e.vAng print(v.x, v.y, v.z)",
        f"e.vPos = V3D({n()}, {n()}, {n()})", f"e.vAng = V3D({n()}, {n()}, {n()})", "local v = e.vPos v.x = v.x + 5 e.vPos = v", "e.sName = 'other'", "e.bIsInFrustum = true",
        f"e:PlayEntityLoop('{sound}', {n()}, {n()}, {n()}, {n()}, {rng.choice(('true', 'false'))})", f"e:StopEntityLoop('{sound}')", f"e:StopEntityLoopWithFade('{sound}', {n()})",
        "e:DelMe()", f"e:DelMeIn({n()})", f"e:DelMeIn({n()})", "e:Enable()", "e:Disable()", "e:SetVisible(true)", "e:SetVisible(false)", "print(e.NoSuchThing)", "print(e:Enable())"))


def a_run(rng):
    yield ("new",)
    yield "inventory", True
    yield "entity", rng.random() < 0.5, rng.random() < 0.5, rng.random() < 0.5, True, rng.randrange(3), rng.random() < 0.5
    for step in range(rng.randrange(8, 16)):
        kind = rng.random()
        if kind < 0.25:
            yield "screen", rng.choice((-1, 0, 200, 400, 401)), rng.choice((-1, 0, 100, 240, 241))
        elif kind < 0.4:
            a, scale = rng.uniform(-3, 3), rng.choice((1.0, 2.0))
            c, s = math.cos(a) * scale, math.sin(a) * scale
            yield "matrix", *(struct.unpack("<I", struct.pack("<f", each))[0] for each in rng.choice((
                (c, -s, 0, 10, s, c, 0, -20, 0, 0, scale, 5, 0, 0, 0, 1), (c, 0, s, 10, 0, scale, 0, -20, -s, 0, c, 5, 0, 0, 0, 1), (scale, 0, 0, 1, 0, c, -s, 2, 0, s, c, 3, 0, 0, 0, 1))))
        yield "file", f"t{step}.lc", "\n".join(["local e = Game.GetEntity('thing')", *(a_line(rng) for _ in range(rng.randrange(1, 6)))]).encode()
        yield "does", f"t{step}.lua"


def main():
    rng = random.Random("entity_scripts")
    runs, commands, theirs, lines = 100, [], [], []
    for run in range(runs):
        for command in a_run(rng):
            if command[0] == "new":
                items.there.clear()
            out.clear()
            COMMANDS[command[0]](*command[1:])
            if command[0] != "file":
                host.show()
            lines.append(on_our_line(command))
            commands.append((run, command))
            theirs.append("".join(out))
    program = subprocess.run([os.environ["MSR_PROGRAM"]], input=("\n".join(lines) + "\n").encode(), stdout=subprocess.PIPE)
    ours, at = program.stdout.decode("latin-1").splitlines(), 0
    for i, ((run, command), wanted) in enumerate(zip(commands, theirs)):
        for line in wanted.splitlines():
            if at >= len(ours) or ours[at] != line:
                raise SystemExit(f"run {run}, {command}, after {[c for _, c in commands[max(0, i - 2):i]]}:\n  the original: {line}\n  ours:         "
                                 f"{ours[at] if at < len(ours) else 'nothing'} (stopped with {program.returncode})")
            at += 1
    if program.returncode or at != len(ours):
        raise SystemExit(f"our program stopped with {program.returncode} and said {len(ours) - at} lines more")
    print(f"{runs} runs, {len(commands)} commands, {', '.join(f'{n} {what}' for what, n in found.items())}")


call(CLASS)
call(0x13CACC, RECORD)
call(0x1B2D94, 0x708170, text_in(SCRATCH, b"DEFAULT"))
host.START = host.keep()
if __name__ == "__main__":
    main()
