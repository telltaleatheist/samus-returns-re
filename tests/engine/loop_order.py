#!/usr/bin/env python3
"""The order the main loop and a frame do things in, ours (src/game/engine) against the original's.

The original's 0x001099AC, 0x00112FA4 and what of theirs we ported run in Unicorn. What they call is replaced on both sides
by a note of the call, its arguments and the state at that moment, and an answer drawn for the case; then the notes are
compared. Run by the test ledger (docs/testing.md), which sets MSR_PROGRAM."""
import itertools
import os
from pathlib import Path
import random
import struct
import subprocess
import sys

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
from harness.original import MEMORY, RETURN, STACK_TOP, FPSCR, Original  # noqa: E402

RENDERER, GAME, CLOCK, SAMUS, MODE, MODE_VTABLE, PLAYER, HEAP, HEAP_VTABLE, OTHER = (MEMORY + 0x4000 * i for i in range(10))
MODE_24, HEAP_24, BEFORE_SLEEP, HOME_REFUSED, FRAME = (RETURN + 0x100 + 0x10 * i for i in range(5))
LOOP, COUNTS, STEP_COUNT, SHADER_CONSTANT = 0x704B00, 0x7045F8, 0x7049FC, 0x70461C
POSITION = struct.pack("<3f", 1.5, -2.25, 1e-3)

machine = Original()
machine._start()
uc = machine._uc
from unicorn import UC_HOOK_CODE, UcError  # noqa: E402
from unicorn import arm_const as arm  # noqa: E402

R = [getattr(arm, f"UC_ARM_REG_R{i}") for i in range(4)]
S0, S1, S2 = arm.UC_ARM_REG_S0, arm.UC_ARM_REG_S1, arm.UC_ARM_REG_S2
notes, answers, asked, in_loop = [], {}, {}, False


def reg(r):
    return uc.reg_read(r)


def word(address):
    return struct.unpack("<I", uc.mem_read(address, 4))[0]


def note(name, *arguments):
    text = " ".join([name, *(f"{a:08X}" for a in arguments)])
    if in_loop:
        state = "".join(str(b) for b in uc.mem_read(LOOP, 6))
        notes.append(f"{text} | {state} {word(CLOCK + 0x2C):08X}")
    else:
        notes.append(f"{text} | {word(STEP_COUNT)} {word(COUNTS + 0x10)}")


def answer(name):
    given, at = answers.get(name, ""), asked.get(name, 0)
    asked[name] = at + 1
    return int(given[at]) if at < len(given) else int(name == "close")


def says(name, *registers):
    return lambda: note(name, *(reg(r) for r in registers))


def asks(name, question):
    def called():
        note(name)
        return answer(question)
    return called


def expect(what, got, want):
    if got != want:
        raise SystemExit(f"the original's {what} is {got}, not {want}: the test is wrong about it")


def clock_step():
    expect("game speed", reg(S0), int(answers["speed"], 16))
    uc.mem_write(STEP_COUNT, struct.pack("<I", word(STEP_COUNT) + 1))
    uc.mem_write(CLOCK + 0x28, struct.pack("<I", int(answers["delta"], 16)))


def zero_layer_vector():
    expect("layer vector", (reg(S0), reg(S1), reg(S2)), (0, 0, 0))
    note("zero_layer_vector", reg(R[1]))


def player_position():
    note("player_position")
    return SAMUS if answer("player") else 0


def set_layer_player_position():
    expect("shader constant", reg(R[1]), SHADER_CONSTANT)
    note("set_layer_player_position", reg(R[3]), *struct.unpack("<3I", uc.mem_read(reg(R[2]), 12)))


def closing():   # the first of the two questions; the second is only asked when this one says no
    note("close?")
    answers["now"] = answer("close")
    return int(answers["now"] == 1)


def screens():
    expect("screens waited for", reg(R[0]), 0x402)
    note("wait_for_both_screens")


def first_event():
    if reg(R[0]) == 0x7706E4:
        note("close_graphics")


def stop_player():
    expect("player", reg(R[0]), PLAYER + 4)
    note("stop_player")
    uc.mem_write(PLAYER, b"\1")   # playing again: that it is stopped only once is the player's own affair


SILENT = lambda: 0  # noqa: E731
CALLED = {
    # the frame
    0x12B6FC: SILENT, 0x12A7C4: zero_layer_vector, 0x13C608: clock_step, 0x146300: says("step_sub_areas", S0),
    0x110718: says("step_lighting", S0), 0x1300C8: asks("scenario_is_loading", "loading"), 0x113760: says("step_prompt"),
    0x1136C4: says("step_input", S0), 0x13EFC8: says("begin_scene", R[1]), 0x10FE58: says("drop_unused_resources", R[1]),
    0x10C688: says("step_game", S0), 0x12C7F8: SILENT, 0x112C1C: SILENT, 0x1A5654: player_position,
    0x13D93C: set_layer_player_position, 0x1802CC: lambda: OTHER, 0x158D6C: lambda: OTHER,
    0x1755F0: asks("loading_screen_is_active", "screen"), 0x15C2D4: says("collect_script_garbage"), 0x10C5C8: says("gate_menu_input"),
    **{getter: lambda: OTHER for getter in (0x113C80, 0x113D1C, 0x113EFC, 0x113DF8, 0x113F30, 0x113CE8, 0x113BD4, 0x113E94)},
    # the draw
    0x1406A0: asks("game_is_paused", "paused"), MODE_24: asks("pause_lets_drawing_move", "moves"),
    0x12BAB0: says("prepare_drawing", S0), 0x12BA84: says("draw_scene"), 0x12BB0C: says("present"),
    # the loop
    FRAME: says("frame"), 0x2FDF4C: closing, 0x2FE1D8: lambda: int(answers["now"] == 2), 0x101380: asks("sleep_is_asked", "sleep"),
    BEFORE_SLEEP: says("wait_for_save"), HOME_REFUSED: says("show_home_refused"), 0x2FEA18: says("answer_sleep"),
    0x2FE768: says("wait_for_wake"), 0x100B88: asks("home_is_pressed", "home"), 0x140950: asks("gpu_commands_are_running", "gpu"),
    0x159738: says("finish_gpu_commands"), 0x17C4A4: SILENT, 0x159790: SILENT, 0x15982C: screens, 0x10052C: says("open_home_menu"),
    0x1009FC: says("forget_home_press"), 0x101D6C: asks("jump_is_asked", "jump"), 0x2FD758: says("forbid_sleep"),
    0x101C60: says("jump"), 0x2FD788: says("allow_sleep"),
    # the end
    0x152090: stop_player, 0x14E8E4: first_event, 0x18F964: lambda: HEAP, HEAP_24: SILENT, 0x1595D4: SILENT, 0x100D4C: says("leave_to_system"),
}
seen = set()


def at_call(_uc, address, _size, _data):
    seen.add(address)
    given = CALLED[address]()
    if given is not None:
        uc.reg_write(R[0], given)
    uc.reg_write(arm.UC_ARM_REG_PC, reg(arm.UC_ARM_REG_LR))


for address in CALLED:
    uc.hook_add(UC_HOOK_CODE, at_call, begin=address, end=address)
DATA_AT_START = bytes(uc.mem_read(0x700000, 0x71000))


def original(case):
    global answers, in_loop
    kind, answers = case[0], dict(case[1])
    in_loop = kind != "frame"
    notes.clear()
    asked.clear()
    uc.mem_write(0x700000, DATA_AT_START)
    uc.mem_write(MEMORY, bytes(0x28000))
    for pointer, value in ((0x76F360, RENDERER), (0x76F314, GAME), (0x76F368, CLOCK), (0x76F320, OTHER), (0x76F310, PLAYER),
                           (GAME + 0x280, MODE), (MODE, MODE_VTABLE), (MODE_VTABLE + 0x24, MODE_24), (HEAP, HEAP_VTABLE),
                           (HEAP_VTABLE + 0x24, HEAP_24), (CLOCK + 0x2C, 0xBF800000)):
        uc.mem_write(pointer, struct.pack("<I", value))
    uc.mem_write(PLAYER, b"\1")
    for at, i in ((0x70, 0), (0x80, 4), (0x90, 8)):
        uc.mem_write(SAMUS + at, POSITION[i:i + 4])
    registers = []
    if kind == "frame":
        uc.mem_write(GAME + 0x374, struct.pack("<I", int(answers["speed"], 16)))
        uc.mem_write(GAME + 0x1804, bytes([int(answers["free"])]))
        uc.mem_write(OTHER + 0x44, bytes([int(answers["held"])]))
        function = 0x1099AC
    else:
        uc.mem_write(LOOP, bytes(int(b) for b in answers["state"]))
        if answers["callbacks"] == "1":
            uc.mem_write(LOOP + 0xC, struct.pack("<II", HOME_REFUSED, BEFORE_SLEEP))
        function, registers = {"loop": lambda: (0x112FA4, [FRAME]),
                               "home": lambda: (0x127ABC, [0, int(answers["asked"]), int(answers["kind"])]),
                               "allow": lambda: (0x16CC58, [int(answers["allowed"]), int(answers["show"])])}[kind]()
    for r, value in zip(R, registers + [0] * 4):
        uc.reg_write(r, value)
    uc.reg_write(arm.UC_ARM_REG_SP, STACK_TOP)
    uc.reg_write(arm.UC_ARM_REG_LR, RETURN)
    uc.reg_write(arm.UC_ARM_REG_FPSCR, FPSCR)
    try:
        uc.emu_start(function, RETURN, count=100_000)
    except UcError as error:
        raise SystemExit(f"the original stopped at 0x{reg(arm.UC_ARM_REG_PC):08X}: {error}") from None
    expect("last address", hex(reg(arm.UC_ARM_REG_PC)), hex(RETURN))
    note(f"returned {reg(R[0])}" if kind in ("frame", "home") else "returned")
    return list(notes)


def f32(value):
    return struct.unpack("<f", struct.pack("<I", value))[0]


def cases():
    rng = random.Random("loop order")
    for values in itertools.product("01", repeat=7):
        for speed in (0x3F800000, 0x3F000000, 0x3E99999A):
            delta = struct.unpack("<I", struct.pack("<f", f32(0x3D088889) * f32(speed)))[0]
            yield "frame", {**dict(zip(("loading", "player", "screen", "held", "paused", "free", "moves"), values)),
                            "speed": f"{speed:08X}", "delta": f"{delta:08X}"}
    for _ in range(2000):
        likely = lambda p, n: "".join(str(int(rng.random() < p)) for _ in range(n))  # noqa: B023, E731
        yield "loop", {"state": "0" + likely(0.5, 5), "callbacks": likely(0.8, 1),
                       "close": "".join(rng.choices("012", (12, 1, 1), k=12)), "sleep": likely(0.2, 12), "home": likely(0.5, 12),
                       "gpu": likely(0.5, 12), "jump": likely(0.3, 12)}
    yield "loop", {"state": "100100", "callbacks": "1"}
    for state in itertools.product("01", repeat=6):
        for callbacks, one, two in itertools.product("01", "01", "012"):
            yield "home", {"state": "".join(state), "callbacks": callbacks, "asked": one, "kind": two}
        for one, two in itertools.product("01", "01"):
            yield "allow", {"state": "".join(state), "callbacks": "0", "allowed": one, "show": two}


def main():
    ours = subprocess.Popen([os.environ["MSR_PROGRAM"]], stdin=subprocess.PIPE, stdout=subprocess.PIPE, text=True)
    count = calls = 0
    for case in cases():
        ours.stdin.write(" ".join([case[0], *(f"{k}={v}" for k, v in case[1].items())]) + "\n")
        ours.stdin.flush()
        got = list(itertools.takewhile(lambda line: line != "end", (line.rstrip("\n") for line in iter(ours.stdout.readline, ""))))
        want = original(case)
        if got != want:
            at = next((i for i, (a, b) in enumerate(itertools.zip_longest(got, want)) if a != b))
            print(f"case {count}, {case}: call {at} is\n  {(got + ['nothing'])[at]!r}, and the original's\n  {(want + ['nothing'])[at]!r}")
            return 1
        count, calls = count + 1, calls + len(want)
    ours.stdin.close()
    ours.wait()
    unseen = CALLED.keys() - seen
    if unseen:
        print("never called:", ", ".join(f"0x{a:08X}" for a in sorted(unseen)))
        return 1
    print(f"{count} cases, {calls} calls in the original's order")
    return 0


if __name__ == "__main__":
    sys.exit(main())
