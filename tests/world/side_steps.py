#!/usr/bin/env python3
"""How a creature that is seen from the side walks on its path, ours (CSideEnemyMovement in src/game/world/enemy_movement.h) against the original's: whole steps as `ground_steps` has them, with
what it shows (0x371FBC), that its actions are those of its other side once it turned round (0x34E040), and how it looks along its line (0x5B30E8, 0x5B329C), at first by its state "Side" (0x3721E0).
All that ours keeps, the side, and the way that it looks are compared after each call, bit by bit.

Stood in for: what `ground_steps` names. Not in it: names of the two sides that stand for others than left and right, and an interpolation part.
Run by the test ledger (docs/testing.md), which sets MSR_PROGRAM."""
import os
from pathlib import Path
import random
import subprocess
import sys

sys.path.insert(0, str(Path(__file__).resolve().parent))
import ground_steps as steps  # noqa: E402
from ground_steps import NAN, bits, byte, found, guest, said, uc, word  # noqa: E402

S0 = steps.contacts.alone.S0
AT = {0x3720D0: "turns round first", 0x3720FC: "goes right", 0x372154: "goes left", 0x372048: "stands", 0x5B311C: "looks along a curve", 0x5B3150: "looks along its line on the left", 0x5B3160: "looks along its line",
      0x34E07C: "turned to the right", 0x34E0B4: "turned to the left"}
for each in AT:
    uc.hook_add(guest.UC_HOOK_CODE, lambda _uc, at, *_: found.update([AT[at]]), begin=each, end=each)


class Original(steps.Original):
    def do(self, what, *given):
        if what == "shows":
            said.clear()
            m, state = self.its, word(self.its + 0x228)
            for at, value in zip((0x30, 0x3C, 0x60), given):
                guest.put(m + at, value)
            uc.mem_write(m + 0x81, bytes([given[3]]))
            guest.new_name(asked := steps.room(0x20), b"")
            guest.call(0x371FBC, state, m + 0x21C, asked)
            found["shows of a way straight up"] += given[0] in (0, 1 << 31) and given[2] != 0
            return said + [f"shows '{guest.said(asked)}' {byte(m + 0x21C)} side {word(self.animation + 0x128)}"] + list(self.state())
        if what not in ("sided", "side"):
            return super().do(what, *given)
        said.clear()
        if what == "sided":
            guest.put(self.animation + 0x128, given[0])
            for at, name in zip((0x8C, 0x90), given[1:]):
                guest.new_name(self.settings + at, name.encode() if name != "-" else b"")
            guest.call(0x3721E0, word(self.its + 0x228))              # the state takes the name of how it walks as it begins
        guest.call(0x5B30E8, self.its)
        said.append(f"side {word(self.animation + 0x128)} looks " + " ".join(f"{uc.reg_read(S0 + i):x}" for i in range(3)))
        return said + list(self.state())


theirs = steps.theirs = steps.contacts.theirs = Original()


def requests(rng):
    for line in steps.requests(rng):
        if line[0] == "new":
            line = ("new", 1, *line[2:])
        if line[0] == "faces":
            continue
        yield line
        if line[0] == "begin_play":
            yield "calls", "Side"
            yield "sided", rng.choice((1, 2, 0, 5, 6)), rng.choice(("relax", "relax", "-")), rng.choice(("walk", "walk", "-"))
        if line[0] in ("take_path", "step"):
            yield ("side",)
        if line[0] == "step" and rng.random() < 0.2:
            yield "shows", *(bits(rng.choice((0.0, -0.0, 1.0, -1.0, rng.uniform(-1, 1), NAN))) for _ in range(2)), bits(rng.choice((0.0, 1.0, 1.0, 0.4))), rng.random() < 0.1


def main():
    rng = random.Random("side steps")
    ours = subprocess.Popen([os.environ["MSR_PROGRAM"]], stdin=subprocess.PIPE, stdout=subprocess.PIPE, text=True)
    count, last = 0, []
    print("shows_walk", file=ours.stdin)
    for _ in range(700):
        for line in requests(rng):
            last = [*last[-5:], line]
            if bits(NAN) in line[1:] and byte(theirs.its + 0x278):    # on a curve the original's sine never ends with one
                break
            print(*(each if isinstance(each, str) else f"{each:x}" for each in line), file=ours.stdin, flush=True)
            wanted, got = theirs.do(*line), []
            while (its := ours.stdout.readline()) not in (".\n", ""):
                got.append(its.rstrip("\n"))
            count += 1
            if wanted != got:
                pairs = [(a, b) for a, b in zip(wanted, got) if a != b] or [(wanted, got)]
                raise SystemExit(f"request {count}: {last[1:]}\n  original {pairs[0][0]}\n  ours     {pairs[0][1]}\n{wanted[:4]}\n{got[:4]}")
            if line[0] == "take_path" and theirs.lost():
                break
            for each in wanted:
                if each[:5] == "plays":
                    found["plays " + each.split("'")[1]] += line[0] == "step"
    cases = (*AT.values(), "shows of a way straight up", "steps on the path", "turned", "plays walk", "plays relax", "plays turn180")
    print(f"{count} requests alike: " + ", ".join(f"{found[each]} {each}" for each in cases))
    if min(found[each] for each in cases) < 40:
        raise SystemExit("hardly any of something")


if __name__ == "__main__":
    main()
