#!/usr/bin/env python3
"""What a level's .bmsnd puts in it, ours (src/game/world/level_sounds.h, placed_sound.h) against the original's: the file is read (0x168444, with 0x19D460, 0x189EEC, 0x189A4C,
0x189654 and 0x1ABF58), and every entity, its parts with their numbers and an area's shape are compared. Then placed sounds take steps (0x3E00F8) while the ear is drawn near and far,
and are moved, turned on and off (0x3DFA54) and called by name (0x3E0558): compared are what each asks for, what it keeps and which sound is drawn. Then the level ends. Where the ear is
(in 0x26DBD4) is compared apart, for drawn cameras and players.

Without an argument: drawn files, and damaged ones, which only ours is given. With "real": every such file of the player's dump. Stood in for: the sounds themselves
(0x1B1CA8, 0x16C948, 0x1B1A3C, 0x19BC04), which all begin and last, and loading them (0x1B1A7C). Run by the test ledger (docs/testing.md), which sets MSR_PROGRAM."""
import os
from pathlib import Path
import random
import struct
import subprocess
import sys

sys.path.insert(0, str(Path(__file__).resolve().parent))
import entities  # noqa: E402
import entity_lists as lists  # noqa: E402
import scenario_list  # noqa: E402
from entities import GAME, PARTS, R, actors, arm, byte, call, files, name_at, out, put, signed, text_at, uc, word  # noqa: E402

SOUND_OBJECT, EAR = 0x76F340, 0x1CF8
PLACED, AREA, MUSIC = 0x6DAA5C, 0x6D2ED8, 0x6D2E30     # the parts' tables
FLOATS = [getattr(arm, f"UC_ARM_REG_S{i}") for i in range(5)]
CALLS = {"InitSoundParams": 0x708640, "SetLoop": 0x708CC4, "SetLaunchEvery": 0x708CC0, "SetCandidates": 0x708CA0}
NAN = 0x7FC00000
loops, once, things = {}, {}, []                       # each sound's name and place by its handle; the level's entities


def hexed(*values):
    return "".join(f" {NAN if value & 0x7FFFFFFF > 0x7F800000 else value:x}" for value in values)


def words(at, count):
    return struct.unpack(f"<{count}I", uc.mem_read(at, 4 * count))


def real(*registers):
    return hexed(*(uc.reg_read(FLOATS[i]) for i in registers))


def begins(everywhere):
    """0x1B1CA8 with the volume, how near and how far, the pitch and the fade; 0x16C948 with the volume, the pitch and the fade. The name is in r3."""
    def stand_in(*_):
        name, stack = text_at(word(word(files.arg(3)))), words(uc.reg_read(files.SP), 2)
        repeats = stack[0 if everywhere else 1] & 0xFF
        at = (0, 0, 0) if everywhere else words(stack[0], 3)
        numbers = real(0) + " 0 0" + real(1, 2) if everywhere else real(0, 1, 2, 3, 4)
        out.append(f"begins {name}{hexed(*at)}{numbers} {repeats} {int(everywhere)}")
        its = files.allocate(8)
        put(its, its, 1)
        put(files.arg(0), its, 1)
        (loops if repeats else once)[its] = [name, at]
        entities.return_now()
    return stand_in


def ends(*_):
    its = files.arg(1)
    out.append(f"ends {(loops.pop(its, None) or once.pop(its))[0]}")
    entities.return_now()


def moves(*_):
    loops[files.arg(0)][1] = words(files.arg(1), 3)
    entities.return_now()


for address, stand_in in {0x1B1CA8: begins(False), 0x16C948: begins(True), 0x1B1A3C: ends, 0x19BC04: moves}.items():
    uc.hook_add(entities.UC_HOOK_CODE, stand_in, begin=address, end=address)


def text(at):
    return f"'{text_at(word(at))}'" if word(at) else "''"


def name(at):
    return f"'{name_at(at)}'"


def show_part(part):
    settings, table = word(part + 0x28), word(part)
    out.append(f"part {name_at(settings + 8)} {name_at(settings + 0xC)} {signed(word(part + 0xC))}{hexed(word(part + 0x10), word(part + 0x14))} {byte(part + 0x18)}")
    if table == PLACED:
        out.append("placed " + " ".join(text(part + at) for at in (0x30, 0x44, 0x58, 0x6C)) + hexed(*(word(part + at) for at in (0x80, 0x84, 0x88, 0x8C, 0x90, 0x94, 0xB0, 0xB8, 0xBC)))
                   + f" {byte(part + 0xA8)} {int(word(part + 0x98) != 0)} {int(word(part + 0xA0) != 0)}")
    if table == AREA:
        out.append("sound " + " ".join(name(part + at) for at in (0x1D4, 0x1D8, 0x1DC)) + hexed(*words(part + 0x1C4, 4)))
    if table == MUSIC:
        out.append(f"music {text(part + 0x1DC)} {signed(word(part + 0x1D4))} {signed(word(part + 0x1D8))}")
    if table in (AREA, MUSIC):
        collider = word(part + 0x1C0)
        out.append(f"layers {word(collider + 0x88) & 0xFFFF:x}")
        out.extend(scenario_list.shape(word(collider + 0x74)) if word(collider + 0x74) else ["no shape"])


def show(entity):
    out.append(f"entity {name_at(entity + 0x3C)} {byte(entity + 0x120)} {byte(entity + 0x1C4)} {byte(entity + 0xF8)} {int(word(entity + 0xF0) == scenario_list.steps.scene['at'])} "
               f"{byte(entity + 0xE9)}{hexed(*words(entity + 0x64, 12))}")
    for i in range(word(entity + PARTS + 4)):
        show_part(word(word(entity + PARTS) + 4 * i))


def part_of(which):
    return word(things[int(which)] + 0x178)


def file(data):
    files.new()
    files.boot()
    actors.register()
    scenario_list.steps.ready()
    loops.clear(), once.clear(), things.clear()
    put(SOUND_OBJECT, files.allocate(0x2400))
    uc.mem_write(word(SOUND_OBJECT), bytes(0x2400))
    scenario_list.scenario()
    out.clear()
    files.cartridge["rom:/level.bmsnd"] = "whole", bytes.fromhex(data)
    at = scenario_list.steps.scene["at"]
    scenario_list.without_end(0x168444, word(GAME), at, scenario_list.text(files.SCRATCH + 0x700, "level.bmsnd"))
    out[:] = ["read 1"]
    names, node = "", word(at + 0x330)
    while node:
        names, node = names + " " + name(node), word(node + 4)
    out.append("names" + names)
    things.extend(word(word(word(at + 0x514) + 4 * i) + 8) for i in range(word(at + 0x518)))
    lists.entities_made.extend(things)
    for entity in things:
        show(entity)


def step(which, delta):
    part = part_of(which)
    uc.reg_write(FLOATS[0], int(delta, 16))
    call(word(word(part) + 0x54), part)
    show_part(part)


def turn(which, on):
    call(0x1B9B64, things[int(which)], int(on))
    show_part(part_of(which))


def told(which, function, by_name, data):
    given, part, data = files.allocate(0x34), part_of(which), bytes.fromhex(data[1:])
    uc.mem_write(given, bytes(0x34))
    files.name_of("", given)
    files.name_of(function, given + 4)
    call(0x1D13D4, given + 8)
    uc.mem_write(files.SCRATCH + 0x700, data + b"\0")
    if data:
        call(0x1D1378, given + 8, files.SCRATCH + 0x700, len(data), 1)
        call(0x1D1240, given + 8, 0, 0)
    uc.mem_write(given + 0x30, bytes([int(by_name)]))
    out.append(f"answer {call(word(word(part) + 0x6C), part, given)}")
    show_part(part)


def between(*numbers):
    """From where 0x26DBD4 has asked the camera for its own place of the ear (0x2EA6D8) and got none, up to 0x1B2090."""
    camera, player, share = [int(x, 16) for x in numbers[:3]], [int(x, 16) for x in numbers[3:6]], int(numbers[6], 16)
    part, first, controller, entity, game = (files.allocate(size) for size in (0x100, 8, 0x60, 0x1C8, 0x1C00))
    put(part + 0x44, first)
    put(first, controller)
    put(controller + 0x34, *camera)
    put(controller + 0x40, 0, 0, 0xBF800000)
    for at, value in zip((0x70, 0x80, 0x90), player):
        put(entity + at, value)
    put(game + 0x183C, share)
    for register, value in ((arm.UC_ARM_REG_R4, game), (arm.UC_ARM_REG_R5, part), (arm.UC_ARM_REG_R7, entity), (arm.UC_ARM_REG_S17, 0), (files.SP, files.STACK_TOP - 256),
                            (arm.UC_ARM_REG_FPSCR, files.FPSCR)):
        uc.reg_write(register, value)
    uc.emu_start(0x26DDC4, 0x26DED0)
    if uc.reg_read(files.PC) != 0x26DED0:
        raise SystemExit("the original didn't come to where it places the ear")
    out.append("ear" + hexed(*words(files.arg(1), 3)))


def end():
    at = scenario_list.steps.scene.pop("at")
    call(0x158234, at)
    call(0x158518, at)
    put(word(GAME) + 0x318, 0)
    call(0x116338, word(GAME))


COMMANDS = {"file": file, "seed": lambda: call(0x101000 | 1, 1), "ear": lambda *at: put(word(SOUND_OBJECT) + EAR, *(int(x, 16) for x in at)), "between": between, "step": step,
            "turn": turn, "put": lambda which, *at: [put(things[int(which)] + to, int(x, 16)) for to, x in zip((0x70, 0x80, 0x90), at)], "call": told, "end": end}


# --- drawn files -----------------------------------------------------------------------------------------------------------------

def pack(*values):
    return struct.pack(f"<{len(values)}f", *values)


def shown(value):
    return pack(value)[::-1].hex()


class Draw:
    def __init__(self, rng):
        self.rng = rng

    def text(self, some=(b"", b"one.wav", b"levels/two.wav", b"three", b"four.wav")):
        return self.rng.choice(some) + b"\0"

    def named(self):
        return self.text((b"sound", b"sound_1", b"x", b"y", b""))

    def number(self, most):
        return self.rng.choice((0.0, 1.0, self.rng.uniform(-most, most), *(self.rng.uniform(0, most) for _ in range(4))))

    def numbers(self, *most):
        return pack(*map(self.number, most))

    def counted(self, make, most):
        count = self.rng.choice((0, 1, self.rng.randrange(most + 1)))
        return struct.pack("<i", count) + b"".join(make() for _ in range(count))

    def shapes(self):
        return self.counted(lambda: self.numbers(900, 900), 2) + self.counted(lambda: self.numbers(900), 2) + self.counted(
            lambda: self.counted(lambda: self.numbers(900, 900), 9), 3)

    def placed(self):
        near = self.number(1500)
        far = self.rng.choice((near, near * 2, near * 2, near / 2, self.number(3000)))
        return self.named() + self.numbers(900, 900, 50) + self.rng.choice((b"\0", b"\1")) + pack(self.rng.choice((0.0, 0.05, 0.1, 0.4, -1.0)), near, far) + b"".join(
            self.text() for _ in range(4)) + self.numbers(1, 2) + self.rng.choice((b"\0", b"\1")) + pack(*self.rng.choice(((1, 1), (1, 1), (0.5, 1), (0, 2), (1, 0.25))))

    def file(self):
        kind = lambda: struct.pack("<i", self.rng.choice((-1, -7, 0, 1, 2)))  # noqa: E731
        return b"MSND\1\0\6\0" + self.counted(self.text, 6) + self.counted(self.placed, 6) + self.counted(
            lambda: self.named() + self.numbers(900, 900, 50, 3, 3, 1, 2) + self.text() + self.text() + self.text() + self.shapes(), 4) + self.counted(
            lambda: self.named() + self.text((b"CaveMusic", b"")) + self.numbers(900, 900, 50) + kind() + kind() + self.shapes(), 4)


def of_the_dump():
    import packs
    rom, found = packs.RomFs(os.environ["MSR_DUMP"]), []
    for path in sorted(rom.files):
        if path.endswith(".pkg"):
            data = rom.read(path)
            found += [data[start:stop] for _, start, stop in packs.read_pack(data) if data[start:start + 4] == b"MSND"]
    return found


def requests(rng, data, steps):
    draw = Draw(rng)
    yield "file", data.hex()
    yield ("seed",)
    placed = [i for i, entity in enumerate(things) if word(entity + 0x178)]
    for which in rng.sample(placed, min(len(placed), 4)):
        yield "ear", *(shown(struct.unpack("<f", uc.mem_read(things[which] + offset, 4))[0]) for offset in (0x70, 0x80, 0x90))
        for _ in range(steps):
            part = part_of(which)
            at = struct.unpack("<3f", b"".join(uc.mem_read(things[which] + offset, 4) for offset in (0x70, 0x80, 0x90)))
            far = struct.unpack("<f", uc.mem_read(part + 0x84, 4))[0]
            kind = rng.choice(("ear", "ear", *["step"] * 8, "turn", "put", "call", "call"))
            if kind == "ear":
                share = rng.choice((0, 0.3, 0.3, 0.7, 1, 1.2))
                away = rng.choice(((share, 0, 0), (0, share, 0), (0, 0, share), (share * 0.6, share * 0.8, 0), (share * 0.6, 0, -share * 0.8)))
                yield "ear", *(shown(a + b * far) for a, b in zip(at, away))
            elif kind == "step":
                yield "step", which, shown(rng.choice((0.05, 0.05, 1 / 30, 0.3)))
            elif kind == "turn":
                yield "turn", which, rng.randrange(2)
            elif kind == "put":
                yield "put", which, *(shown(x + rng.uniform(-300, 300)) for x in at)
            else:
                name, given = rng.choice((("InitSoundParams", draw.numbers(1, 2) + pack(*rng.choice(((300, 900), (900, 300), (500, 500))))), ("SetLoop", rng.choice((b"\0", b"\1"))),
                                          ("SetLaunchEvery", pack(rng.choice((0.0, 0.1, 0.5)))), ("SetCandidates", b"".join(draw.text() for _ in range(rng.randrange(6)))),
                                          ("SetLoop", b""), ("Nothing", b"")))
                yield "call", which, name, int(rng.random() < 0.9), "x" + given.hex()
    if rng.random() < 0.8:
        yield ("end",)


def damaged(rng, data):
    if rng.random() < 0.5:
        return data[:rng.randrange(8, len(data) - 1)]
    data = bytearray(data)
    for _ in range(rng.randrange(1, 4)):
        struct.pack_into("<I", data, rng.randrange(8, len(data) - 4), rng.choice((0xFFFFFFFF, 0x7FFFFFFF, len(data), rng.getrandbits(32))))
    return bytes(data)


def main():
    rng, is_real = random.Random("level sounds"), sys.argv[1:] == ["real"]
    entities.learn()
    entities.real_ones.update(("CPositionalSoundComponent", "CAreaSoundComponent", "CAreaMusicComponent", "CScriptComponent"))
    all_files = of_the_dump() if is_real else [Draw(rng).file() for _ in range(25)]
    lines, wanted, kinds = [], [], {}
    for i, data in enumerate(all_files):
        for command in requests(rng, data, 10 if is_real else 30):
            out.clear()
            COMMANDS[command[0]](*command[1:])
            out.extend(f"loop {its[0]}{hexed(*its[1])}" for its in loops.values())
            lines.append(" ".join(map(str, command)))
            wanted.append(list(out))
            for line in out:
                kind = " ".join(line.split(" ")[::len(line.split(" ")) - 1]) if line.startswith("begins ") else line.split(" ")[0]
                kind = {"begins 0": "begins in its place", "begins 1": "begins everywhere"}.get(kind, kind)
                if kind.startswith("begins"):
                    kind += " to repeat" if line.split(" ")[-2] == "1" else " once"
                kinds[kind] = kinds.get(kind, 0) + 1
        if i == 0:
            for _ in range(200):
                numbers = [rng.choice((0.0, rng.uniform(-9000, 9000))) for _ in range(6)]
                if rng.random() < 0.1:
                    numbers[3:] = numbers[:3]
                command = "between", *map(shown, numbers), shown(rng.choice((0.64, 0.0, 1.0)))
                out.clear()
                between(*command[1:])
                lines.append(" ".join(command)), wanted.append(list(out))
                kinds["ear"] = kinds.get("ear", 0) + 1
    spoiled = [] if is_real else [damaged(rng, data) for data in all_files if len(data) > 60 for _ in range(25)]
    answer = subprocess.run([os.environ["MSR_PROGRAM"]], input="\n".join([*lines, *(f"damaged {data.hex()}" for data in spoiled)]) + "\n", capture_output=True, text=True, errors="replace")
    if answer.returncode:
        raise SystemExit(f"our program stopped with {answer.returncode}: {answer.stderr[-500:]}")
    ours, at = answer.stdout.splitlines(), 0
    for line, theirs in zip(lines, wanted):
        got = ours[at:at + len(theirs)]
        if got != theirs:
            first = next(i for i in range(len(theirs)) if i >= len(got) or got[i] != theirs[i])
            raise SystemExit(f"{line[:200]}, line {first}:\n  the original: {theirs[first][:600]}\n  ours:         {got[first][:600] if first < len(got) else 'nothing'}")
        at += len(theirs)
    rest = [line for line in ours[at:] if line.startswith("damaged ")]
    if len(rest) != len(spoiled) or is_real and at != len(ours):
        raise SystemExit(f"ours says more, first: {ours[at]}")
    refused = rest.count("damaged 0")
    if spoiled and not len(spoiled) // 2 < refused < len(spoiled):
        raise SystemExit(f"{refused} of {len(spoiled)} damaged files refused")
    print(f"{len(all_files)} files read and used as the original does, lines compared: {kinds}" + (f"; {refused} of {len(spoiled)} damaged files refused" if spoiled else ""))


if __name__ == "__main__":
    main()
