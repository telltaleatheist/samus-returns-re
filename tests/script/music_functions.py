#!/usr/bin/env python3
"""What scripts ask of the music, ours (src/game/script/music_functions.cpp and play_music_stream) against the original's: scripts call the functions with drawn arguments, now and then with a
wrong one, and what the keeper of the music and the streams are told is compared (tests/audio/music.py has what those do with it). The names are made up.
Run by the test ledger (docs/testing.md), which sets MSR_PROGRAM."""
import os
from pathlib import Path
import random
import subprocess
import sys

sys.path.insert(0, str(Path(__file__).resolve().parent))
import script_calls as host  # noqa: E402
from script_calls import GAME, R, S0, SP, UC_HOOK_CODE, allocate, arg, call, out, put, signed, text_at, uc, word  # noqa: E402

KEEPER = allocate(0x4F0)
asked = {}


def real(i):
    value = uc.reg_read(S0 + i)
    return "0" if value == 0x80000000 else f"{value:x}"


def tells(name, of):
    def does():
        asked[name] = asked.get(name, 0) + 1
        said = of()
        out.append(f"{name} {said}\n")
        return 0
    return does


def piece():
    at, place, way = arg(2), signed(arg(1)), word(arg(3))
    number = lambda offset: f"{word(at + offset):x}"  # noqa: E731
    assert word(at + 0x3C) == 0 and word(at + 0xC) == 0
    return (f"{place} {text_at(word(at + 0x10))} repeats {signed(word(at + 8))} importance {word(at + 0x24)} volume {number(0x28)} fades {number(0x2C)} {number(0x30)}"
            f" change {word(at + 0x34)} follows {uc.mem_read(at + 0x48, 1)[0]} way {way:x}")


stack = lambda i: word(uc.reg_read(SP) + 4 * i)  # noqa: E731
for address, answer in {
        0x1B5CB0: tells("play", lambda: f"{text_at(word(arg(1)))} importance {arg(2)} way {word(arg(3)):x} fades {real(0)} {real(1)} change {stack(0)} from {signed(stack(1))}"),
        0x1E7F4C: tells("piece", piece), 0x172CA4: tells("stop", lambda: f"{word(arg(2)):x} how {word(arg(1)):x} fade {real(0)}"),
        0x51CA14: tells("end streams", lambda: f"{arg(1)} {real(0)}"), 0x1CFFCC: tells("fade streams", lambda: f"{arg(1)} {real(0)} {real(1)}"),
        0x1CFFDC: tells("fade streams", lambda: f"{arg(1):x} {real(0)} {real(1)}"),
        0x13CF08: tells("volume", lambda: real(0)), 0x57B8E0: tells("enable", lambda: arg(1)), 0x57ADB4: lambda: uc.reg_write(S0, 0x3F400000) or 0}.items():
    host.CALLED[address] = answer
    uc.hook_add(UC_HOOK_CODE, host.at_call, begin=address, end=address)

NAMES = ("'some'", "'other'", "'m_piece'")
FILES = ("'streams/some.wav'", "'streams/Other.wav'")
IMPORTANCES = ("'NONE'", "'LOWEST'", "'ENVIRONMENT'", "'TRIGGER'", "'NORMAL'", "'EVENT'", "'STATE'", "'SCRIPT'", "'LOADING'", "'nobody'", "''")
FUNCTIONS = {"PlayMusic": "n|bbbi", "PlayMusicFromLoopStart": "n|bbbi", "PlayMusicFromSecond": "nf|bbbi", "PlayLoadingMusic": "n", "PlayCustomMusic": "nffi", "PlayMusicStream": "ipiiiffi",
             "PlayStream": "pbff", "PlayLoadingStream": "pif", "StopStream": "", "StopStreamSound": "", "FadeOutStream": "f", "FadeOutStreamSound": "f", "StopMusic": "b|w", "StopMusicWithFade": "f|bw",
             "SetMusicVolume": "f", "EnableMusic": "b"}


def a_value(rng, letter):
    return {"n": lambda: rng.choice(NAMES), "p": lambda: rng.choice(FILES), "w": lambda: rng.choice(IMPORTANCES), "b": lambda: rng.choice(("true", "false")),
            "i": lambda: str(rng.choice((0, 1, 2, 5, -1, 9, 100))), "f": lambda: rng.choice(("0", "0.5", "-1", "1", "12.25", "3"))}[letter]()


def a_script(rng):
    calls = []
    for _ in range(6):
        name = rng.choice(list(FUNCTIONS))
        needed, _, more = FUNCTIONS[name].partition("|")
        given = [a_value(rng, letter) for letter in needed + more[:rng.randrange(len(more) + 1)]]
        if given and rng.random() < 0.05:
            given[rng.randrange(len(given))] = rng.choice(("nil", "{}"))
        calls.append(f"Game.{name}({', '.join(given)})")
    return " ".join(calls)


def main():
    rng, theirs, lines = random.Random("music_functions"), [], ["new"]
    host.new()
    put(0x76F2C8, KEEPER)
    out.clear()
    for run in range(500):
        script = a_script(rng)
        for command in (("file", f"t{run}.lc", script.encode()), ("run", f"t{run}.lua")):
            out.clear()
            host.COMMANDS[command[0]](*command[1:])
            lines.append(host.on_our_line(command))
            theirs.append((script, "".join(out)))
    program = subprocess.run([os.environ["MSR_PROGRAM"]], input=("\n".join(lines) + "\n").encode(), stdout=subprocess.PIPE)
    ours = [line for line in program.stdout.decode("latin-1").splitlines() if not line.startswith(("top ", "scripts", "stack"))]
    at = 0
    for script, wanted in theirs:
        for line in wanted.splitlines():
            if at >= len(ours) or ours[at] != line:
                raise SystemExit(f"{script}:\n  the original: {line}\n  ours:         {ours[at] if at < len(ours) else 'nothing'} (stopped with {program.returncode})")
            at += 1
    if program.returncode or at != len(ours):
        raise SystemExit(f"our program stopped with {program.returncode} and said {len(ours) - at} lines more: {ours[at:at + 3]}")
    assert min(asked.get(each, 0) for each in ("play", "piece", "stop", "end streams", "fade streams", "volume", "enable")) > 20, asked
    print(f"{len(theirs) // 2} scripts: {', '.join(f'{n} {what}' for what, n in asked.items())}")


host.START = host.keep()
if __name__ == "__main__":
    main()
