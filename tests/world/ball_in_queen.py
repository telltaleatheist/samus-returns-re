#!/usr/bin/env python3
"""How the ball moves inside the Metroid Queen (0x33CCE4), ours (src/game/world/ball_inside.cpp) against the original's: in the game itself, from your own dump. `queen_mouth_in_play_probe` rolls it in three times, and says for each step how the ball stood
before it and after it; the original does the same step from the same place. It is led in, once as if it had been higher up, moved deeper and back by the stick, and stays where it is. And how a wave of energy leaves it there (0x3C7864, CEnergyWaveQueenMovement in src/game/world/queen_inside.h), one after the other, though nothing fires
one in the game.

Stood in for: how far the ball's action moves it (0x5B4134), which our own part answers for the time that the original asks for; where the joint of that is at some time (0x212C5C), the same; how far the action is and how long (0x1D8414, 0x1D83EC), and where it is put (0x351C10); and what comes before that in a step
(0x2DCF14, 0x3395C4) and that the input is heard again (0x2D7F64).
Run by the test ledger (docs/testing.md), which sets MSR_PROGRAM."""
import collections
import os
from pathlib import Path
import subprocess
import sys

ROOT = Path(__file__).resolve().parents[2]
sys.path[:0] = [str(ROOT / "tests" / "script"), str(ROOT / "tools")]
import script_calls as host  # noqa: E402
from script_calls import S0, allocate, arg, call, put, uc, word  # noqa: E402

now, found = {}, collections.Counter()
MOVER = 2


def seconds():
    uc.reg_write(S0, now["seconds"])
    return 0


def moves():
    """From a time on, for so long: into a matrix, whose place is the way."""
    if arg(1) or arg(2) or word(arg(3)) != MOVER:
        raise SystemExit("the original asks for another motion")
    print(f"moves {uc.reg_read(S0):x} {uc.reg_read(S0 + 1):x}", file=ours.stdin, flush=True)
    into = word(uc.reg_read(host.SP))
    for i, value in enumerate(ours.stdout.readline().split()[1:]):
        put(into + 0xC + 16 * i, int(value, 16))
    found["moves"] += 1
    return into


def joint():
    if arg(1) != action or not word(uc.reg_read(host.SP)):
        raise SystemExit("the original asks for another joint")
    print(f"joint {uc.reg_read(S0):x}", file=ours.stdin, flush=True)
    for i, value in enumerate(ours.stdout.readline().split()[1:]):
        put(arg(3) + 0xC + 16 * i, int(value, 16))
    return 1


def wave_goes(its):
    *at, now["seconds"], x, y, z, ahead, length, delta = its
    for place, value in zip((0x70, 0x80, 0x90), at):
        put(entity + place, value)
    put(wave + 0x68, x, y, z)
    uc.mem_write(wave + 0x370, b"\1")
    put(wave + 0x374, ahead)
    put(action + 0x10, length)
    put(to, x, y, z)
    call(0x3C7864, wave, to, floats=(delta,))
    return [*(word(to + 4 * i) for i in range(3)), *(word(wave + 0x2D4 + 4 * i) for i in range(3)), word(wave + 0x374), uc.mem_read(wave + 0x370, 1)[0]]


def is_put():
    now["seconds"] = uc.reg_read(S0)
    return 0


for at, does in {0x2DCF14: lambda: 0, 0x3395C4: lambda: 0, 0x1D83EC: lambda: action, 0x1D8414: seconds, 0x5B4134: moves, 0x351C10: is_put, 0x212C5C: joint, 0x2D7F64: lambda: 0}.items():
    host.CALLED[at] = does
    uc.hook_add(host.UC_HOOK_CODE, host.at_call, begin=at, end=at)


def make(size):
    at = allocate(size)
    uc.mem_write(at, bytes(size))
    return at


def step(before, way, length, delta):
    *place, comes_down, now["seconds"], was_in, led = before
    for at, value in zip((0x70, 0x80, 0x90), place):
        put(entity + at, value)
    put(ball + 0x4E8, comes_down)
    uc.mem_write(ball + 0x4AC, bytes([was_in, led]))
    put(ball + 0x2B0, way)
    put(action + 0x10, length)
    put(clock + 0x28, delta)
    call(0x33CCE4, ball, floats=(delta,))
    return [*(word(entity + at) for at in (0x70, 0x80, 0x90)), word(ball + 0x4E8), now["seconds"], *uc.mem_read(ball + 0x4AC, 2)]


ours = subprocess.Popen([os.environ["MSR_PROGRAM"], "1", "asked"], stdin=subprocess.PIPE, stdout=subprocess.PIPE, text=True)
host.new()
entity, ball, action, queen, clock, link, game, wave, to, player = (make(size) for size in (0x200, 0x600, 0x40, 0x200, 0x40, 0x10, 0x2000, 0x378, 0x10, 0x10))
put(link, 0, 9, queen)
put(ball + 8, entity)
put(ball + 0x4A8, link)
put(entity + 0xC0, 0x3F800000)
put(entity + 0x15C, action)
put(entity + 0x13C, action)
put(entity + 0x154, ball)
put(player, 0, 9, entity)
put(game + 0xFC, player)
put(game + 0x318, game)
put(0x76F314, game)
put(0x76F368, clock)
steps = 0
for line in ours.stdout:
    if line.startswith("wave "):
        its = [int(each, 16) for each in line.split()[1:]]
        if (wanted := wave_goes(its[:10])) != its[10:]:
            raise SystemExit(f"after {found['steps of waves']} steps of waves alike, from {[f'{each:x}' for each in its[:10]]}:\n  the original: {[f'{each:x}' for each in wanted]}\n  ours:         {[f'{each:x}' for each in its[10:]]}")
        found["steps of waves"] += 1
        found["left the ball"] += not its[-1]
        print("go", file=ours.stdin, flush=True)
    if not line.startswith("inside "):
        continue
    its = [int(each, 16) for each in line.split()[1:]]
    before, after, (way, length, delta) = its[:7], its[7:14], its[14:]
    wanted = step(before, way, length, delta)
    if wanted != after:
        raise SystemExit(f"after {steps} steps alike, from {[f'{each:x}' for each in before]}, way {way:x}:\n  the original: {[f'{each:x}' for each in wanted]}\n  ours:         {[f'{each:x}' for each in after]}")
    found["led in"] += before[6]
    found["comes down"] += before[3] != 0
    found["deeper"] += not before[6] and after[4] > before[4]
    found["back"] += not before[6] and after[4] < before[4]
    steps += 1
    print("go", file=ours.stdin, flush=True)
if ours.wait():
    raise SystemExit(f"our program stopped with {ours.returncode}")
if steps < 300 or min(found[each] for each in ("moves", "led in", "deeper", "back", "steps of waves", "left the ball")) < 10 or not found["comes down"]:
    raise SystemExit(f"too little: {steps} {dict(found)}")
print(f"{steps} steps alike: {dict(found)}")
