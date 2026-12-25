#!/usr/bin/env python3
"""The input step, ours (src/game/input) against the original's: the devices, the queue and the listeners, over drawn runs.

The original makes its own objects (0x00128A94, 0x001289B4, 0x0013C52C, 0x001222CC), starts them (0x00113654, 0x001107A4) and
steps them (0x001136C4), all in Unicorn. Only what asks the console is replaced on both sides, by readings the test draws.
After each step, everything the game can ask is compared. Run by the test ledger (docs/testing.md), which sets MSR_PROGRAM."""
import os
from pathlib import Path
import random
import struct
import subprocess
import sys

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
from harness.original import MEMORY, RETURN, STACK_TOP, FPSCR, Original  # noqa: E402

machine = Original()
machine._start()
uc = machine._uc
from unicorn import UC_HOOK_CODE, UcError  # noqa: E402
from unicorn import arm_const as arm  # noqa: E402

R = [getattr(arm, f"UC_ARM_REG_R{i}") for i in range(4)]
S0 = arm.UC_ARM_REG_S0
DEVICES, QUEUE, GAME, CLOCK, POPUP, POOL, POOL_VTABLE, ANSWER, PROMPT, LISTENERS, HEAP = (MEMORY + 0x1000 * i for i in (0, 1, 4, 6, 7, 8, 9, 10, 11, 12, 18))
TAKE, GIVE_BACK, ANSWERED = RETURN + 0x100, RETURN + 0x110, RETURN + 0x120
SECOND_Y_FULL, ANY = 0xFFFFFFFF80000000, 0xFFFFFFFF
given, out, heap = {}, [], 0


def reg(r):
    return uc.reg_read(r)


def word(address):
    return struct.unpack("<I", uc.mem_read(address, 4))[0]


def put(address, *words):
    uc.mem_write(address, struct.pack(f"<{len(words)}I", *(w & 0xFFFFFFFF for w in words)))


def allocate(size):
    global heap
    at, heap = heap, heap + (size + 15 & ~15)
    if heap > MEMORY + 0x28000:
        raise SystemExit("the test's heap is full")
    uc.mem_write(at, b"\xA5" * size)
    return at


def newest_pad():
    """0x0042B488: the buttons, two words the caller writes itself, the stick."""
    put(reg(R[3]), given["fresh"])
    if given["fresh"]:
        uc.mem_write(reg(R[1]), struct.pack("<3I2h", given["held"], 0x5A5A5A5A, 0x5A5A5A5A, given["x"], given["y"]))


def newest_extra_pad():
    """0x0042B630: both sticks, the buttons, the battery and whether it is connected."""
    put(reg(R[3]), given["fresh"])
    if given["fresh"]:
        uc.mem_write(reg(R[1]), struct.pack("<4h3I2B", given["x"], given["y"], given["sx"], given["sy"], given["held"], 0x5A5A5A5A, 0x5A5A5A5A, 0, 0))


def newest_touch():
    put(reg(R[3]), given["tfresh"])
    if given["tfresh"]:
        uc.mem_write(reg(R[1]), struct.pack("<2HB", given["tx"], given["ty"], given["td"]))


def nothing_was_pressed():   # the first question on that way; loading, so it goes no further
    out.append("nothing was pressed")
    return 1


CALLED = {
    0x19E928: lambda: allocate(reg(R[0])), 0x18F964: lambda: POOL, TAKE: lambda: allocate(reg(R[1])), GIVE_BACK: lambda: 0,
    0x1264B8: lambda: 0, 0x51DCD0: lambda: given["second"], 0x51DEDC: lambda: 0, 0x426E70: lambda: 0, 0x426F5C: lambda: 0,
    0x426F04: lambda: given["answers"], 0x42B488: newest_pad, 0x42B630: newest_extra_pad, 0x42B7C8: newest_touch,
    0x100480: lambda: given["withheld"], 0x2FEA04: lambda: 0, 0x1406A0: lambda: given["paused"], 0x1300C8: nothing_was_pressed,
    ANSWERED: lambda: out.append(f"answered {word(reg(R[0]))} {reg(R[1])}") or 0,
}


def at_call(_uc, address, _size, _data):
    answer = CALLED[address]()
    uc.reg_write(R[0], 0 if answer is None else int(answer))
    uc.reg_write(arm.UC_ARM_REG_PC, reg(arm.UC_ARM_REG_LR))


for address in CALLED:
    uc.hook_add(UC_HOOK_CODE, at_call, begin=address, end=address)
DATA_AT_START = bytes(uc.mem_read(0x700000, 0x71000))


def call(function, *arguments, s0=0):
    for r, value in zip(R, [*arguments, 0, 0, 0, 0][:4]):
        uc.reg_write(r, value & 0xFFFFFFFF)
    uc.reg_write(S0, s0)
    uc.reg_write(arm.UC_ARM_REG_SP, STACK_TOP - 16)
    put(STACK_TOP - 16, 0)   # which pad, which the device doesn't look at
    uc.reg_write(arm.UC_ARM_REG_LR, RETURN)
    uc.reg_write(arm.UC_ARM_REG_FPSCR, FPSCR)
    try:
        uc.emu_start(function & ~1, RETURN, count=200_000)
    except UcError as error:
        raise SystemExit(f"the original stopped at 0x{reg(arm.UC_ARM_REG_PC):08X}: {error}") from None
    if reg(arm.UC_ARM_REG_PC) != RETURN:
        raise SystemExit(f"the original didn't return from 0x{function:08X}")
    return reg(R[0])


def of(device, slot):
    return word(word(device) + slot)


def new(second, shape):
    global heap, pad, touch
    heap = HEAP
    uc.mem_write(0x700000, DATA_AT_START)
    uc.mem_write(MEMORY, bytes(0x28000))
    given.clear()
    given.update(second=second, answers=0)
    put(POOL, POOL_VTABLE)
    put(POOL_VTABLE + 0x20, TAKE, GIVE_BACK)
    for pointer, value in ((0x76F300, DEVICES), (0x76F298, QUEUE), (0x76F314, GAME), (0x76F368, CLOCK), (0x76F320, POPUP)):
        put(pointer, value)
    call(0x13C52C, DEVICES)
    call(0x1222CC, QUEUE)
    call(0x113654, DEVICES)
    call(0x1107A4)
    pad, touch = word(DEVICES), word(DEVICES + 0xC)
    for unset, size in ((touch + 8, 16), (pad + 0xA8, 16), (pad + 0x160, 24), (pad + 0xB8 + 0x54, 4), (pad + 0x178 + 0x54, 4)):   # read before they are set: docs/fixes.md
        uc.mem_write(unset, bytes(size))
    for clamp in (0x28 + 0xC, 0x68 + 0xC, *(r + c for r in (0xB8, 0x178) for c in (8, 0x2C, 0x58 + 0xC))):
        uc.mem_write(pad + clamp + 0xC, bytes([shape]))


def listener(i):
    return LISTENERS + 0x1000 * i


def set_range(least, most):
    call(0x426C00, pad + 0xB8, least, most)
    call(0x14E9F0, pad + 0x28, least, most)


def listen(i, inputs, hears):
    put(listener(i) + 0x14, inputs)
    uc.mem_write(listener(i) + 0x18, bytes([hears]))
    call(0x122150, QUEUE, listener(i))


def enabled(devices, one, queue, which):
    call(0x13C4F8, DEVICES, devices)
    call(of(pad, 0x4C), pad, one)
    uc.mem_write(QUEUE + 0x1FFC, bytes([queue]))
    put(pad + 4, which)
    out.append(f"enabled {uc.mem_read(pad + 0x25, 1)[0]}")


STEP = ("time", "answers", "fresh", "withheld", "paused", "free", "held", "x", "y", "sx", "sy", "tfresh", "tx", "ty", "td")


def step(*values):
    given.update(zip(STEP, values))
    put(CLOCK + 0x24, given["time"])
    uc.mem_write(GAME + 0x1804, bytes([given["free"]]))
    call(0x1136C4, DEVICES, s0=0x3D088889)
    line = ""
    for number in (1 << 30, SECOND_Y_FULL, ANY, 0, 3):
        low, high = number & 0xFFFFFFFF, number >> 32
        line += "".join(str(call(of(pad, slot), pad, 0, low, high) & 0xFF) for slot in (0x18, 0x1C, 0x20))
        call(of(pad, 0x24), pad, 0, low, high)
        line += f" {reg(S0):08X} "
    put(ANSWER, 0xBF800000, 0xBF800000)
    call(of(touch, 0x24), touch, ANSWER, ANSWER + 4)
    out.append(line + "touch %d %08X %08X %08X %08X" % (call(of(touch, 0x1C), touch) & 0xFF, word(ANSWER), word(ANSWER + 4), word(touch + 0x18), word(touch + 0x1C)))
    out.append(f"queue {word(QUEUE + 0x1FF8)} buttons {word(pad + 8):X} {word(pad + 0x10):X}")
    for i in range(3):
        l = listener(i)
        line = f"listener {i} {word(l + 0xB64)}"
        for m in range(word(l + 0xB60)):
            number, event, time, value, which = struct.unpack("<QB3x3I", uc.mem_read(l + 0x20 + 0x18 * m, 0x18))
            line += f" {number:X}/{event}/{time:08X}/{value:08X}/{which:X}"
        out.append(line)


def prompt(shown, state, has_callback):
    put(ANSWER, 77)
    uc.mem_write(PROMPT, bytes([shown]))
    uc.mem_write(PROMPT + 0x50, bytes([state]))
    put(PROMPT + 0xC, ANSWER, ANSWERED if has_callback else 0)
    call(0x113760, PROMPT)
    out.append(f"prompt {uc.mem_read(PROMPT + 0x50, 1)[0]} {int(word(PROMPT + 0x10) != 0)} {int(word(PROMPT + 0xC) != 0)}")


COMMANDS = {"new": new, "range": set_range, "listen": listen, "stop": lambda i, forget: call(0x122208, QUEUE, listener(i), forget),
            "read": lambda i: put(listener(i) + 0xB60, 0), "enabled": enabled, "step": step, "prompt": prompt}


def position(rng, far):
    kind = rng.randrange(8)
    if kind < 3:
        return 0
    if kind == 3:
        return rng.choice((-1, 1)) * rng.choice((28, 29, 36, 37, 40, 41, 61, 62, 63, 64, 102, 103, 145, 146))
    return rng.randint(-32768, 32767) if far and kind == 4 else rng.randint(-160, 160)


def a_run(rng):
    """One game's worth of commands. Buttons and sticks stay as they were most of the time, as a player's do."""
    second = rng.random() < 0.6
    far = rng.random() < 0.2
    yield "new", int(second), rng.choice((0, 0, 0, 0, 1, 2))
    if rng.random() < 0.2:
        yield "range", rng.choice((0, 30, 36, 40, 50, 90)), rng.choice((91, 120, 145, 200))
    held, stick, pen, time = 0, [0] * 4, (0, 0, 0), 0.0
    paused = free = 0
    for _ in range(rng.randrange(10, 60)):
        for _ in range(rng.choice((0, 0, 0, 1, 2))):
            what = rng.randrange(20)
            if what < 9:
                yield "listen", rng.randrange(3), rng.choice((0x3FFFFFFF, rng.getrandbits(30), 0x0C000FFF)), rng.getrandbits(1)
            elif what < 11:
                yield "stop", rng.randrange(3), rng.getrandbits(1)
            elif what < 13:
                yield "enabled", int(rng.random() < 0.8), rng.getrandbits(1), int(rng.random() < 0.8), rng.choice((0xFE, 0xFE, 0xFF, 0, 1))
            elif what < 15:
                paused ^= 1
            elif what == 15:
                free ^= 1
        for i in range(3):
            if rng.random() < 0.7:
                yield "read", i
        if rng.random() < 0.4:
            held ^= 1 << rng.choice((*range(12), 2, 3, 13, 14, 15, 4, 5, 6, 7, rng.randrange(32)))
        if rng.random() < 0.1:
            held = 0
        if rng.random() < 0.5:
            stick = [position(rng, far) if rng.random() < 0.7 else v for v in stick]
        if rng.random() < 0.3:
            pen = rng.randrange(320), rng.randrange(240), rng.getrandbits(1)
        time += 1 / 30
        yield ("step", struct.unpack("<I", struct.pack("<f", time))[0], int(second and rng.random() < 0.9), int(rng.random() < 0.95), int(rng.random() < 0.05),
               paused, free, held, *stick, int(rng.random() < 0.95), *pen)


def cases():
    rng = random.Random("input_steps")
    for shown in (0, 1):
        for state in range(7):
            for callback in (0, 1):
                yield [("prompt", shown, state, callback)]
    for shape in range(3):   # every raw position of a stick along the axes, the diagonals and beside them
        for second in (0, 1):
            yield [("new", second, shape), ("listen", 0, 0x33C00000, 1),
                   *(part for i in range(-160, 161) for part in (("read", 0), ("step", 0, second, 1, 0, 0, 0, 0, i, 0 if i % 3 else i, -i, i // 2, 1, 0, 0, 0)))]
    for _ in range(400):
        yield list(a_run(rng))


def main():
    runs = list(cases())
    steps = 0
    text = "\n".join(" ".join(str(int(v)) if not isinstance(v, str) else v for v in command) for run in runs for command in run) + "\n"
    ours = subprocess.run([os.environ["MSR_PROGRAM"]], input=text, capture_output=True, text=True, check=True).stdout.splitlines()
    at = 0
    for number, run in enumerate(runs):
        for i, command in enumerate(run):
            out.clear()
            COMMANDS[command[0]](*command[1:])
            steps += command[0] == "step"
            got = ours[at:at + len(out)]
            if got != out:
                for a, b in zip(out, got + [""] * len(out)):
                    if a != b:
                        words = next((pair for pair in zip(a.split(), b.split()) if pair[0] != pair[1]), (a, b))
                        raise SystemExit(f"run {number}, command {i} {command}:\n  the original: {words[0]}\n  ours:         {words[1]}\n  in: {a[:300]}\n  and {b[:300]}")
            at += len(out)
    if at != len(ours):
        raise SystemExit(f"ours says {len(ours) - at} lines more")
    print(f"{len(runs)} runs, {steps} steps the same as the original's")


main()
