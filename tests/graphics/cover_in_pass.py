#!/usr/bin/env python3
"""A material over other models, ours (src/game/graphics/cover_in_pass.h, model_cover.h) and the original's (0x1B6EA4 and its functions at 0x6E8668): faded, switched and stepped, laid on models whole or by
their parts and taken off again, models gone meanwhile, and the parts shown as they are drawn. After each it compares the object, its color, what it lies on, and each model's materials and parts.

Stood in for: the game's allocator, its table of names, the list of the models that are there, the models themselves, and the step of its own (0x1D3B78), of which the time is taken. Not compared: how its file
is loaded, of which only the material is told (0x576AE4). In no layer here. Run by the test ledger (docs/testing.md), which sets MSR_PROGRAM."""
import os
import random
import struct
import subprocess

import effect_in_pass as effects
import particle_files as files
from effect_in_pass import DRAWER, FADE, LATER, ON, READY, SHOWN, SPEED, STEP, bits
from particle_files import UC_HOOK_CODE, allocate, argument, arm, byte, call, call_for, uc, word, words

LAY, TAKE_OFF, ADD_PART, GONE, BEGIN, END, STOP = range(20, 27)
ALIVE, EMPTY = 0x76F338, 0x7049EC
MODELS, PARTS = 3, 5
stepped = [0]
here = {}


def step():
    if argument(0) != here["own"]:
        raise SystemExit("the original steps another model")
    seconds = uc.reg_read(arm.UC_ARM_REG_S0)
    stepped[0] = seconds if seconds > 0x3A83126F else 0   # its animations move on by more than 0.001 only
    return 0


for at, its in {0x1D3B78: step, 0x19E928: lambda: allocate(argument(0)), 0x194634: lambda: 1}.items():
    files.STOOD_IN[at] = its
    uc.hook_add(UC_HOOK_CODE, files.stand_in, begin=at, end=at)


def put(at, *numbers):
    uc.mem_write(at, struct.pack(f"<{len(numbers)}I", *numbers))


def name(what):
    at, written = allocate(4), allocate(16)
    uc.mem_write(written, what.encode() + b"\0")
    call(0x1B2D94, at, written)
    return at


def material(color, write, compare, moved):
    thing, at = allocate(0x114), allocate(0x120)
    uc.mem_write(thing + 0x58, struct.pack("<4f", *color))
    uc.mem_write(thing + 0xB3, bytes([write]))
    put(thing + 0xBC, compare)
    put(at, thing)
    put(at + 0x24, thing + 0x58)
    if moved:
        other = allocate(16)
        uc.mem_write(other, struct.pack("<4f", *color))
        put(at + 0x24, other)
    uc.mem_write(at + 0xBB, bytes([write]))
    put(at + 0x6C, compare)
    return at


def model(rng, names):
    """Two materials, three parts of different names and a mesh in each: 0x553400 makes the table of the parts, here with one row."""
    at, materials, table, nodes = allocate(0x200), allocate(8), allocate(4), allocate(3 * 0x14)
    of = [(rng.randrange(2), rng.randrange(8)) for _ in range(2)]
    put(materials, *(material((0.0,) * 4, *one, False) for one in of))
    put(at + 0x20, 2)
    put(at + 0x28, 3, nodes)
    put(at + 0x34, materials)
    put(at + 0xCC, table, 1, 1)
    parts, shown, made = rng.sample(range(1, PARTS), 3), [rng.randrange(2) for _ in range(3)], [rng.randrange(2) for _ in range(3)]
    before = last = 0
    ids = []
    for i, part in enumerate(parts):
        one, entry, item = allocate(8), allocate(0x14), allocate(12)
        put(one, word(names[part]))
        uc.mem_write(one + 4, bytes([shown[i], 1]))
        put(entry, word(word(names[part]) + 0x10), one, 0, 0, before)
        put(item, 0, one, last)
        put(nodes + 0x14 * i, 0, word(materials + 4 * made[i]), one)
        before, last = entry, item
        ids.append(one)
    put(table, before)
    put(at + 0xE8, last)
    return dict(at=at, materials=words(materials, 2), ids=ids, there=True), struct.pack("<13I", *of[0], *of[1], *parts, *shown, *made)


def tell_there(its):
    """The game's table of the models that are there, by their addresses, here with one row."""
    last = 0
    for one in its:
        entry = allocate(0x14)
        put(entry, one, 0, 0, 0, last)
        last = entry
    put(here["row"], last)


def make(rng):
    files.room[0] = files.ROOM
    files.names.clear()
    here["names"] = [name(what) for what in ("", "head", "tail", "shell", "eyes")]
    put(EMPTY, word(here["names"][0]) - 4)
    registry, here["row"] = allocate(0x40), allocate(4)
    put(registry + 0x14, here["row"], 1, 1)
    put(ALIVE, registry)
    put(0x76F348, DRAWER)
    uc.mem_write(DRAWER + 8, struct.pack("<f", 1.0))
    color, write, moved = [struct.unpack("<f", struct.pack("<f", rng.random()))[0] for _ in range(4)], int(rng.random() < 0.7), int(rng.random() < 0.2)
    one = allocate(0x100)
    call(0x1B6EA4, one)
    here["own"], here["material"], here["held"] = allocate(0x40), material(color, write, 4, moved), allocate(0x114)
    here["item"] = word(one + 0xD8)
    put(here["item"] + 0x44, here["own"])
    call(0x576AE4, here["item"] + 0x48, here["material"])
    put(here["held"] + 0xEC, here["item"])
    here["models"], given = [], struct.pack("<4f2I", *color, write, moved)
    for _ in range(MODELS):
        its, said = model(rng, here["names"])
        carrier, holder = allocate(0x100), allocate(0x48)
        put(carrier + 0xE8, holder)
        put(holder + 0x44, its["at"])
        here["models"].append(dict(its, carrier=carrier))
        given += said
    tell_there(one["at"] for one in here["models"])
    return one, given


def do(one, what, *given):
    item = here["item"]
    if what == FADE:
        uc.reg_write(arm.UC_ARM_REG_S0, given[0])
        uc.reg_write(arm.UC_ARM_REG_S0 + 1, given[1])
        uc.reg_write(arm.UC_ARM_REG_S0 + 2, given[2])
        call(0x580EB4, one, given[3], given[4])
    elif what == LATER:
        put(one + 0xF0, given[0])
        uc.mem_write(one + 0xF6, bytes([given[1]]))
    elif what == SPEED:
        put(one + 0xB8, given[0])
        uc.mem_write(one + 0xF7, bytes([given[1]]))
        put(DRAWER + 8, given[2])
    elif what == LAY:
        call(0x212C44, here["held"], here["models"][given[0]]["carrier"], given[1])
    elif what == TAKE_OFF:
        call(0x209B04, here["held"], here["models"][given[0]]["carrier"])
    elif what == ADD_PART:
        call(0x588C4C, item, here["names"][given[0]])
    elif what == GONE:
        here["models"][given[0]]["there"] = False
        tell_there(its["at"] for its in here["models"] if its["there"])
    elif what == BEGIN:
        got = call_for(0x5DF660, item + 0x48, given[0])
        return [f"begins {[0, *(its['at'] for its in here['models'])].index(got)}"]
    elif what == END:
        call(0x5DF78C, item + 0x48, given[0])
    elif what == STOP:
        call(0x588D24, one)
    else:
        effects.do(one, what, *given)
    return []


def show(one):
    item, of = here["item"], here["material"]
    lies = words(word(item + 0x50), 2 * word(item + 0x54))
    addresses, names = [its["at"] for its in here["models"]], [word(at) for at in here["names"]]
    out = [f"object {byte(one + 0xCD)} {byte(one + 0xCF)} {byte(one + 0xD0, 2)}", f"numbers {word(one + 0xE4):x} {word(one + 0xF0):x} {stepped[0]:x}", "color" + "".join(f" {c:x}" for c in words(item + 0x68, 4)),
           "shown" + "".join(f" {c:x}" for c in words(word(of + 0x24), 4)) + " " + " ".join(str(uc.mem_read(of + 0x3F + 3 * i, 1)[0]) for i in range(4)),
           "lies on" + "".join(f" {addresses.index(lies[i])}:{names.index(lies[i + 1])}" for i in range(0, len(lies), 2)), f"parts {word(item + 0x7C)}"]
    for its in here["models"]:
        out.append("gone" if not its["there"] else "model" + "".join(f" {byte(m + 0xBB)} {word(m + 0x6C)}" for m in its["materials"]) + " parts" + "".join(f" {byte(i + 4, 2)}" for i in its["ids"]))
    return out


def life_of(rng):
    there, out = set(range(MODELS)), []
    real = lambda *of: bits(rng.choice(of))
    for _ in range(rng.randrange(10, 50)):
        chance = rng.random()
        if chance < 0.3 and there:
            out.append((LAY, rng.choice(sorted(there)), rng.randrange(2)))
        elif chance < 0.4 and there:
            out.append((TAKE_OFF, rng.choice(sorted(there))))
        elif chance < 0.47:
            out.append((ADD_PART, rng.randrange(1, PARTS)))
        elif chance < 0.5 and there:
            out.append((GONE, there.pop()))
        elif chance < 0.65:
            at = rng.randrange(5)
            out += [(BEGIN, at), (END, at)]
        elif chance < 0.72:
            out.append((ON, rng.choice((0, 1, 1))))
        elif chance < 0.75:
            out.append((rng.choice((SHOWN, READY)), rng.randrange(2)))
        elif chance < 0.85:
            out.append((FADE, real(0.1, 0.5, 0.01), real(1.0, 0.7, 0.0), real(-1.0, 0.0, 0.3), rng.randrange(2), int(rng.random() < 0.3)))
        elif chance < 0.88:
            out.append((LATER, real(0.0, 0.05), rng.randrange(2)))
        elif chance < 0.92:
            out.append((SPEED, real(-1.0, -1.0, 0.2, 0.7, 2.0), rng.randrange(2), real(1.0, 0.0, 0.995, 0.5, 1.6)))
        out.append((STEP, real(1 / 30, 1 / 30, 0.0, 0.07)))
    if rng.random() < 0.3:
        out += [(ON, 0), (STOP,)]
    return [tuple(one) + (0,) * (8 - len(one)) for one in out]


def main():
    rng, given, wanted, done = random.Random("cover_in_pass"), [], [], 0
    for number in range(400):
        stepped[0] = 0
        one, its = make(rng)
        wanted.extend((f"material number {number}, made", line) for line in show(one))
        life = life_of(rng)
        for i, what in enumerate(life):
            stepped[0] = 0
            wanted.extend((f"material number {number}, {i} {what}", line) for line in do(one, *what) + show(one))
        given.append(its + struct.pack("<I", len(life)) + b"".join(struct.pack("<8I", *what) for what in life))
        done += len(life)
    ours = subprocess.run([os.environ["MSR_PROGRAM"]], input=b"".join(given), stdout=subprocess.PIPE)
    answers = ours.stdout.decode().splitlines()
    for (where, line), got in zip(wanted, answers):
        if got != line:
            raise SystemExit(f"{where}:\n  the original: {line}\n  ours:         {got}")
    if ours.returncode or len(answers) != len(wanted):
        raise SystemExit(f"our program said {len(answers)} lines of {len(wanted)} and ended with {ours.returncode}")
    print(f"{len(given)} materials lie over models as the original's, after each of {done} things done with them")


if __name__ == "__main__":
    main()
