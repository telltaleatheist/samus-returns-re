#!/usr/bin/env python3
"""Effects as they go on, ours (src/game/graphics/particle_system.h, particle_rules.h) and the original's (0x194B1C, 0x578134), from the same
state of the random numbers. After each step it compares the emitters, which particles are alive and in which order, and every number of
theirs that is kept; and it takes a random number on both sides, so that one drawn too many or too few shows.

Without an argument: drawn files. With "real": every effect of the player's dump. Rules that aren't ported are taken out of the files first, for both
sides. What the original doesn't set in new memory is 0 here. Run by the test ledger (docs/testing.md), which sets MSR_PROGRAM."""
import os
import random
import struct
import subprocess
import sys
import zlib

import particle_files as files
from particle_files import NUMBERS, argument, byte, call_for, hexed, uc, word, words
from unicorn import arm_const as arm

PORTED = (0, 1, 2, 3, 5, 11)
STEP, RESTART, SEEN, EMITS = range(4)
files.fresh[0] = 0
taken_out, drew = [0, 0], [0, 0]


def without_unported(data):
    data = bytearray(data)

    def at(place):
        return struct.unpack_from("<I", data, place)[0]

    def is_ported(rule):
        way = at(rule + 4)
        return way in PORTED and (way not in (2, 3) or is_ported(rule + 8))

    def each(entry):
        while entry:
            yield at(entry)
            entry = at(entry + 4)
    for one in each(at(0x10)):
        for link in (one + 0x78, one + 0x7C):
            while entry := at(link):
                good = is_ported(at(entry))
                taken_out[good] += 1
                if good:
                    link = entry + 4
                else:
                    struct.pack_into("<I", data, link, at(entry + 4))
    return bytes(data)


def show(one):
    sets, emitters = words(word(one + 0x28), word(one + 0x14)), words(word(one + 0x34), word(one + 0x20))
    out = [f"effect {byte(one + 0xE4, 3)} {word(one + 0x3C):x}"]
    out.extend(f"emitter {hexed(words(e + 8, 3))} {byte(e + 0x8C)}" for e in emitters)
    for s in sets:
        most, alive = word(s + 0x288), word(s + 0x28C)
        order = struct.pack(f"<{most}I", *words(word(s + 0x290), most))
        line = f"set {word(s + 0x26C):x} {alive} {byte(s + 0x31B)} {zlib.crc32(order):x}"
        for which, (_, count, each) in enumerate(NUMBERS):
            if most and (array := word(s + each)):
                held = bytes(uc.mem_read(array, 4 * count * most))
                if which == 0:
                    held = struct.pack(f"<{most}I", *(emitters.index(e) + 1 if e else 0 for e in struct.unpack(f"<{most}I", held)))
                line += f" {zlib.crc32(held):x}"
            else:
                line += " -"
        out.append(line)
        drew[0] = max(drew[0], alive)
        drew[1] += alive
    out.append(f"random {call_for(0x103581):x}")
    return out


def original(place, data, seed, steps):
    one = files.make(place, data)
    call_for(0x101001, seed)
    out = []
    for what, value in steps:
        if what == STEP:
            uc.reg_write(arm.UC_ARM_REG_S0, value)
            call_for(0x194B1C, one)
        elif what == RESTART:
            call_for(0x578134, one)
        else:
            uc.mem_write(one + (0xE6 if what == SEEN else 0xE4), bytes([value]))
        out.append(show(one))
    return out


def life_of(rng, count):
    """What happens to an effect: mostly steps of the game, some longer or shorter, seen but for a while."""
    third = struct.unpack("<I", struct.pack("<f", 1 / 30))[0]
    steps = [(RESTART, 0), (SEEN, 1)]
    for i in range(count):
        chance = rng.random()
        if chance < 0.06:
            steps.append((SEEN, rng.randrange(2)))
        elif chance < 0.08:
            steps.append((EMITS, rng.randrange(2)))
        elif chance < 0.10:
            steps += [(RESTART, 0), (SEEN, 1)]
        steps.append((STEP, third if rng.random() < 0.7 else struct.unpack("<I", struct.pack("<f", rng.choice((0.0, 0.004, 0.05, 0.13, 0.4))))[0]))
    return steps


def main():
    rng, real = random.Random("particle_steps"), sys.argv[1:] == ["real"]
    wanted, given, steps_taken = [], [], 0
    for data in files.of_the_dump() if real else (files.drawn_effect(rng, PORTED) for _ in range(200)):
        data, seed = without_unported(data), rng.randrange(1 << 32)
        place = struct.pack("<16f", *(rng.uniform(-3, 3) for _ in range(12)), 0, 0, 0, 1)
        steps = life_of(rng, 60 if real else 25)
        for i, lines in enumerate(original(place, data, seed, steps)):
            wanted.extend((f"effect number {len(given)}, step {i} {steps[i]}", line) for line in lines)
        given.append(struct.pack("<I", len(data)) + place + data + struct.pack("<2I", seed, len(steps)) + b"".join(struct.pack("<2I", *s) for s in steps))
        steps_taken += len(steps)
    effects = len(given)
    ours = subprocess.run([os.environ["MSR_PROGRAM"]], input=b"".join(given), stdout=subprocess.PIPE)
    answers = ours.stdout.decode().splitlines()
    for (where, line), got in zip(wanted, answers):
        if got != line:
            raise SystemExit(f"{where}:\n  the original: {line}\n  ours:         {got}")
    if ours.returncode or len(answers) != len(wanted):
        raise SystemExit(f"our program said {len(answers)} lines of {len(wanted)} and ended with {ours.returncode}")
    print(f"{effects} effects go on as the original's, {steps_taken} steps, up to {drew[0]} particles in a set; {taken_out[0]} rules of {sum(taken_out)} taken out, as they aren't ported")


if __name__ == "__main__":
    main()
