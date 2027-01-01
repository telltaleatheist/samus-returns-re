#!/usr/bin/env python3
"""What the hatchling in Samus's ship does next, ours (src/game/world/menu_animation.h) against the original's, 0x420F78 and what it has the animation call, 0x420F58: that it asks to be told of its
actions' ends, which action it begins and how, from the same random numbers, and that it begins none while "exit" plays or without an animation.

Stood in for: the list of those that are told (0x3519B4, 0x353148), whether an action plays (0x1BECA4: drawn) and the begin of one (0x1E1FF8: noted).
Run by the test ledger (docs/testing.md), which sets MSR_PROGRAM."""
import collections
import os
from pathlib import Path
import random
import subprocess
import sys

sys.path.insert(0, str(Path(__file__).resolve().parents[2] / "tests" / "script"))
import script_calls as host  # noqa: E402
from script_calls import call, put, text_at, uc, word  # noqa: E402

now, told, found = {}, [], collections.Counter()


def noted(line):
    host.out.append(line)
    return 0


STANDS = {0x1BECA4: lambda: int(text_at(word(word(host.arg(1)))) != "exit" or host.arg(2) != 0 or now["exits"]), 0x353148: lambda: 0, 0x3519B4: lambda: told.append(host.arg(1)) or 0,
          0x1E1FF8: lambda: noted(f"plays {text_at(word(word(host.arg(1))))} {uc.reg_read(host.S0):x} {host.arg(2)} {host.arg(3)} {host.arg(4)}")}
for at, does in STANDS.items():
    host.CALLED[at] = does
    uc.hook_add(host.UC_HOOK_CODE, host.at_call, begin=at, end=at)


def room(size):
    uc.mem_write(at := host.allocate(size), bytes(size))
    return at


def main():
    rng = random.Random("menu_animation")
    ours = subprocess.Popen([os.environ["MSR_PROGRAM"]], stdin=subprocess.PIPE, stdout=subprocess.PIPE, text=True)
    part, whole, animation, tree, ended = call(0x420D94), room(0x1C8), room(0x140), room(0x14C), room(16)
    put(part + 8, whole)
    for count in range(4000):
        has, has_tree, now["exits"], seed = rng.random() < 0.9, rng.random() < 0.9, rng.random() < 0.3, rng.randrange(1 << 32)
        host.out.clear(), told.clear()
        put(whole + 0x15C, animation if has else 0)
        put(animation + 0x30, tree if has_tree else 0)
        call(0x101001, seed)
        call(0x420F78, part)
        if told and (told != [part + 0x30] or word(part + 0x34) != part or word(part + 0x38) != 0x420F58):
            raise SystemExit(f"the original asks for {told}, {word(part + 0x38):x}")
        put(ended, 1)
        stays = call(0x420F58, part, ended)
        wanted = [f"told {len(told)}", *host.out, f"stays {stays}", f"random {call(0x103581)}"]
        print(int(has), int(has_tree), int(now["exits"]), seed, file=ours.stdin, flush=True)
        got = []
        while (its := ours.stdout.readline()) not in (".\n", ""):
            got.append(its.rstrip("\n"))
        if got != wanted:
            raise SystemExit(f"request {count}: {has, has_tree, now['exits'], seed}\n  the original: {wanted}\n  ours:         {got}")
        found.update([" ".join(wanted[1].split()[:2])])
    ours.stdin.close()
    if ours.wait():
        raise SystemExit(f"our program stopped with {ours.returncode}")
    if rare := [each for each in ("plays relax1", "plays relax2", "plays relax3", "plays exit", "stays 1") if found[each] < 300]:
        raise SystemExit(f"hardly any case of {rare}: {found}")
    print(", ".join(f"{n} {what}" for what, n in found.items()))


if __name__ == "__main__":
    main()
