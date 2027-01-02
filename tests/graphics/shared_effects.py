#!/usr/bin/env python3
"""The effects that anyone fires once, ours (src/game/graphics/shared_effects.h) and the original's (0x17C6B0, 0x1A058C, 0x11483C, 0x24A15C, 0x14322C, the color that one is given, 0x1B1694, and below them the holder, 0x1C3164 and
0x1D42E8): made ahead, fired, over and given back, dropped, all from drawn files. After each thing done it compares with which texture folders a file was loaded, who is in the pool and who is taken,
who flies in which order, how many stand in the pass, and of each that was fired all that effect_in_pass.py compares.

A file that isn't there the original ends on (it reads through null), so none is asked for. Stood in for: the game's allocator, its table of names, the loading of a file, the lists of a pass and of all things in passes, and what effect_in_pass.py stands in for. Run by the test ledger
(docs/testing.md), which sets MSR_PROGRAM."""
import os
import random
import struct
import subprocess

import effect_in_pass as one_effect
import particle_files as files
from effect_in_pass import DRAWER, LOADED_KIND, bits, three
from harness.original import MEMORY, code_bin
from particle_files import MANAGER, STOOD_IN, allocate, argument, byte, call, call_for, stand_in, text, uc, word, words
from unicorn import UC_HOOK_CODE
from unicorn import arm_const as arm

MAKE, DROP, FIRE, STEP, READY, LAST, TINT, END = range(8)
NAMES = ["actors/weapons/thing/fx/first.bcptl", "system/fx/second.bcptl", "maps/third.bcptl"]
TOP = MEMORY + 0xF00000                    # the game's own objects
EFFECTS, SCENE, TABLE, LAYERS, NO_NAME = TOP, TOP + 0x8000, TOP + 0x8400, TOP + 0x8500, TOP + 0x8600
said, folders, made, resources, users, passes, tinted = [], [], [], {}, {}, [0], [0]


def record(name):
    """The record of a name, one for each, as 0x1B28A0 reads it."""
    if name not in files.names:
        at = files.names[name] = allocate(0x18 + len(name) + 1)
        number = sum(ord(c) * 31 ** i for i, c in enumerate(name)) & 0xFFFFFFFF
        uc.mem_write(at, struct.pack("<6I", at + 0x18, len(name), 0, 0, number, 1) + name.encode() + b"\0")
    return files.names[name]


def give_record(name):
    uc.mem_write(argument(0), struct.pack("<I", record(name)))
    return argument(0)


def push():
    folders.append(text(word(word(argument(1)))))
    return 0


def pop():
    folders.pop()
    return 0


def load():
    """Said only when nobody has the file yet, which is when ours hears of it."""
    name = text(word(word(argument(1))))
    if not users.get(name):
        said.append(f"loaded with {' '.join(folders)}")
    users[name] = users.get(name, 0) + 1
    return resources[name]


def let_go():
    file = word(argument(1))
    users[next(name for name, at in resources.items() if at == file)] -= 1
    return 1


def into_pass():
    passes[0] += 1
    return 0


def out_of_pass():
    passes[0] -= 1
    return 0


STANDS = {0x1B2D94: lambda: give_record(text(argument(1))), 0x1B2EBC: lambda: give_record(text(word(argument(1)))), 0x16C8BC: push, 0x16C864: pop, 0x1B17B8: load,
          0x1554D8: into_pass, 0x173FF0: out_of_pass, 0x172EEC: let_go}
for at, does in STANDS.items():
    if at not in STOOD_IN:
        uc.hook_add(UC_HOOK_CODE, stand_in, begin=at, end=at)
    STOOD_IN[at] = does
uc.hook_add(UC_HOOK_CODE, lambda *_: made.append(argument(0)), begin=0x1D42E8, end=0x1D42E8)


def begin(datas):
    files.room[0] = files.ROOM
    files.names.clear(), one_effect.late.clear(), resources.clear(), users.clear(), folders.clear(), made.clear()
    passes[0] = 0
    uc.mem_write(TOP, bytes(0x9000))
    for name, data in zip(NAMES, datas):
        loaded, file, resource, itself = allocate(0x80), allocate(len(data)), allocate(0x40), allocate(0x14)
        uc.mem_write(loaded, bytes(0x80))
        uc.mem_write(loaded + 0x18, struct.pack("<I", file))
        uc.mem_write(file, data)
        call(0x550EEC, loaded, 0, file)
        uc.mem_write(itself, struct.pack("<5I", *[one_effect.RETURNS] * 5))
        uc.mem_write(resource, struct.pack("<3I", itself, 0, word(record(name) + 0x10)))
        uc.mem_write(resource + 0x30, struct.pack("<2I", loaded, LOADED_KIND))
        resources[name] = resource
    for at, folder in ((0x760C78, 0x5F1C10), (0x760C7C, 0x5F1C24)):   # what 0x5F1B38 puts there
        uc.mem_write(at, struct.pack("<I", record(code_bin.string(folder)[:-1].decode())))
    one_effect.name_of_radius()
    registry, table = allocate(0x40), allocate(4)
    uc.mem_write(registry + 8, struct.pack("<5I", MANAGER, 0, 0, table, 1) + struct.pack("<I", 1))
    for at, value in ((one_effect.REGISTRY, registry), (0x76F348, DRAWER), (0x76F360, SCENE), (0x76F2D8, TOP + 0x8700), (0x7049EC, NO_NAME)):
        uc.mem_write(at, struct.pack("<I", value))
    uc.mem_write(DRAWER + 8, struct.pack("<f", 1.0))
    uc.mem_write(SCENE + 0x210, struct.pack("<2I", TABLE, LAYERS))
    uc.mem_write(LAYERS + 4, struct.pack("<I", 5))
    uc.mem_write(TABLE + 4, struct.pack("<6I", MANAGER, 0, 0, allocate(4), 1, 1))
    uc.mem_write(word(TABLE + 0x10), bytes(4))
    buckets = allocate(44)
    uc.mem_write(buckets, bytes(44))
    for at in (0x10, 0x60, 0x80, 0xC0, 0x130):
        uc.mem_write(EFFECTS + at, struct.pack("<I", MANAGER))
    uc.mem_write(EFFECTS + 0x6C, struct.pack("<3I", buckets, 11, 11))


def chain(at, following):
    while at:
        yield at
        at = word(at + following)


def show():
    out = [*said, f"in the pass {passes[0]}, folders {len(folders)}"]
    said.clear()
    pools = {word(each): word(each + 4) for each in chain(word(EFFECTS + 0x88), 8)}
    where = {}
    for name in NAMES:
        pool = pools.pop(word(record(name) + 0x10), 0)
        if not pool:
            continue
        held = words(word(pool + 8), word(pool + 0xC)) if word(pool + 0xC) else ()
        out.append(f"pool {name} asked for {word(pool + 4)} taken {word(pool + 0x20):x}:" + "".join(f" {byte(h + 0xE5)}" if h else " none" for h in held))
        where.update({h: f"{name} {i}" for i, h in enumerate(held)})
    if pools:
        raise SystemExit("a pool of no name")
    fired = [word(each) for each in chain(word(EFFECTS + 0xB8), 4)]
    if len(fired) != word(EFFECTS + 0xB4):
        raise SystemExit("the original's count of what flies is wrong")
    for held in fired:
        out.append(f"fired {where.get(held, 'alone')} marks {word(held + 8):x} by {byte(held + 0x10F)} {word(held + 0xCC):x}")
        out.extend(one_effect.show(held + 0x14))
    return out, fired


def materials_of(held):
    effect = word(word(held + 0xEC) + 0x44)
    return words(word(effect + 0x2C), word(effect + 0x18))


def do(what, given, fired):
    name = TOP + 0x8800
    uc.mem_write(name, struct.pack("<I", record(NAMES[given[0] % len(NAMES)])))
    if what == MAKE:
        call(0x17C6B0, EFFECTS, name, given[1], given[2])
    elif what == DROP:
        uc.mem_write(name, struct.pack("<I", word(word(name) + 0x10)))
        call(0x24A15C, EFFECTS, name)
    elif what == FIRE:
        for i, value in enumerate(given[1:11]):
            uc.reg_write(getattr(arm, f"UC_ARM_REG_S{i}"), value)
        call(0x1A058C, EFFECTS, name)
    elif what == STEP:
        for held in fired:
            uc.reg_write(arm.UC_ARM_REG_S0, given[1])
            call(word(word(held + 0x14) + 0x10), held + 0x14)
        call(0x11483C, EFFECTS)
    elif what == READY:
        for held in fired:
            call(word(word(held + 0x14) + 0x30), held + 0x14, given[1])
    elif what == LAST and fired:
        uc.mem_write(fired[given[1] % len(fired)] + 0xF0, struct.pack("<I", given[2]))
    elif what == TINT and fired:
        its = fired[given[1] % len(fired)]
        if word(word(its + 0x114) + 0x44) != word(word(its + 0xEC) + 0x44):
            raise SystemExit("the effect that is tinted isn't the one that is drawn")
        uc.mem_write(name, struct.pack("<4I", *given[2:6]))
        before = [bytes(uc.mem_read(word(m + 0x24), 16)) for m in materials_of(its)]
        call(0x1B1694, its, name)
        tinted[0] += any(was != bytes(uc.mem_read(word(m + 0x24), 16)) for was, m in zip(before, materials_of(its)))
    elif what == END:
        call(0x14322C, EFFECTS)


def life_of(rng, count):
    out = []
    for _ in range(count):
        chance, name = rng.random(), rng.choice((0, 0, 0, 1, 1, 2))
        if chance < 0.09:
            out.append((MAKE, name, rng.choice((1, 2, 4)), rng.randrange(2)))
        elif chance < 0.13:
            out.append((DROP, name))
        elif chance < 0.45:
            speed, scale = rng.choice((1.0, 1.0, 0.4, 0.0)), rng.choice(((1.0, 1.0, 1.0), (0.5, 2.0, 1.5)))
            out.append((FIRE, name, *three(rng, 500), *three(rng, 3), bits(speed), *map(bits, scale)))
            if rng.random() < 0.4:
                out.append((TINT, 0, rng.choice((0xFFFFFFFF, rng.randrange(9))), *map(bits, rng.choice(((0.0, 1.0, 0.5, 1.0), (1.0, 0.1, 0.0, 1.0), (0.3, 0.3, 2.0, 0.2))))))
            out.append((READY, 0, 1))
        elif chance < 0.5:
            out.append((READY, 0, rng.randrange(2)))
        elif chance < 0.65:
            out.append((LAST, 0, rng.randrange(9), bits(rng.choice((0.0, 0.01, 0.05)))))
        elif chance < 0.67:
            out.append((END,))
        else:
            out.append((STEP, 0, bits(rng.choice((1 / 30, 0.07)))))
    return [tuple(each) + (0,) * (12 - len(each)) for each in [*out, (END,)]]


def main():
    rng = random.Random("shared_effects")
    wanted, given, done, most, loads = [], [], 0, 0, 0
    for game in range(40):
        datas, seed = [files.drawn_effect(rng, goes_on=True) for _ in range(3)], rng.randrange(1 << 32)
        begin(datas)
        call_for(0x101001, seed)
        life, fired, steps = life_of(rng, 40), [], []
        for i, (what, *more) in enumerate(life):
            made.clear()
            do(what, more, fired)
            for material in one_effect.late:
                for which in range(3):
                    call(0x1BE018, material, which)
            one_effect.late.clear()
            sets = []
            for held in made:
                item = word(held + 0xEC)
                if word(held + 4):
                    effect = word(item + 0x44)
                    sets += words(word(effect + 0x28), word(effect + 0x14))
            lines, fired = show()
            wanted.extend((f"game {game}, {i} {(what, *more)}", line) for line in lines)
            steps.append(struct.pack(f"<13I{len(sets)}I", what, *more, len(sets), *sets))
            most, loads, done = max(most, len(fired)), loads + len(made), done + 1
        given.append(b"".join(struct.pack("<I", len(data)) + data for data in datas) + struct.pack("<2I", seed, len(life)) + b"".join(steps))
    ours = subprocess.run([os.environ["MSR_PROGRAM"]], input=b"".join(given), stdout=subprocess.PIPE)
    answers = ours.stdout.decode().splitlines()
    for (where, line), got in zip(wanted, answers):
        if got != line:
            raise SystemExit(f"{where}:\n  the original: {line}\n  ours:         {got}")
    if ours.returncode or len(answers) != len(wanted):
        raise SystemExit(f"our program said {len(answers)} lines of {len(wanted)} and ended with {ours.returncode}")
    print(f"{done} things done with shared effects as in the original, {loads} made, {tinted[0]} given another color, up to {most} at once")


if __name__ == "__main__":
    main()
