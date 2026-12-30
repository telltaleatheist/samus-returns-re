#!/usr/bin/env python3
"""The camera while the Diggernaut is stunned, MANICMINERBOTSTUN, ours (src/game/camera/diggernaut_camera.h) against the original's: as it is made (0x41A810), given whom it watches (0x41A4D0) and the camera (0x41A710), its steps (0x41A614 with
0x419D38), whether it is over (0x419CEC), and as it ends (0x41A7A4). A drawn Samus goes about around a drawn machine, on her feet and rolling along the ring, and up to two other cameras may come after it. After each step all that it has is
compared bit by bit.

Stood in for: what metroid_camera.py names; the machine's class (0x1EB828) and that its action has it stunned (0x1ED38C); and the cameras that come after it (0x2E9F68, their vtables' +0x20 and +0x2C).
Run by the test ledger (docs/testing.md), which sets MSR_PROGRAM."""
import os
from pathlib import Path
import random
import struct
import subprocess
import sys

sys.path.insert(0, str(Path(__file__).resolve().parent))
import metroid_camera as metroid  # noqa: E402
from metroid_camera import CLOCK, S, at, bits, boundary, guest, handle, uc, word, words, zeros  # noqa: E402

now = metroid.now
DIGGERNAUT, DEPTH_AT_ZERO = 0x787C74, 0x706768
AIM, OVER = 0x7000, 0x7010
FLOATS = ("x", "y", "z", "mx", "my", "mz", "delta", "clock", "field", "roll", "cx", "cy", "cz", "ax", "ay", "az")
WHOLE = ("at zero", "stunned", "tag", "lost left", "lost right", "in the air", "ground", "what")
STAND = 9                                            # numbers of what another camera wants
found = {}


def another():
    """The first of those after it that isn't over."""
    return next((its["at"] for its in now["others"] if not its["over"]), 0)


def aims():
    its = next(each for each in now["others"] if each["at"] == guest.arg(0))
    if uc.reg_read(S[0]) or guest.arg(1) != 1:
        raise SystemExit("the next camera is asked otherwise")
    its["over"] |= its["ends"]
    guest.put(its["at"] + 0x58, *its["wants"])
    return 0


def is_a():
    return int((guest.arg(0), guest.arg(1)) == (at["ai"], DIGGERNAUT))


uc.mem_map(0x7000, 0x1000)
for address, answer in {0x1EB828: is_a, 0x1ED38C: lambda: now["at zero"] if guest.arg(1) == DEPTH_AT_ZERO else now["tag"], 0x2E9F68: another, AIM: aims,
                        OVER: lambda: int(next(each["over"] for each in now["others"] if each["at"] == guest.arg(0)))}.items():
    if address not in guest.CALLED:
        uc.hook_add(guest.UC_HOOK_CODE, guest.at_call, begin=address, end=address)
    guest.CALLED[address] = answer

NAMES = [*"time field".split(), *(f"{a}.{b}" for a in ("now", "wanted") for b in "px py pz dx dy dz field roll depth".split()), "next share", "for", "share", *(f"goes to.{b}" for b in "xyz"), *(f"looks to.{b}" for b in "xyz"), "interp",
         "other interp", "other for", "over", "lost right", "lost left"]


class Original(metroid.Original):
    def __init__(self, file):
        super().__init__(file)
        at.update(machine=zeros(0x1D0), ai=zeros(0xF08), state=zeros(0xC), animation=zeros(0x180), ball=zeros(0x400), under=zeros(0x90), others=[zeros(0x9C), zeros(0x9C)])
        machine, table = at["machine"], zeros(0x80)
        guest.put(machine + 0x124, handle(machine))
        guest.put(machine + 0x16C, at["ai"])
        guest.put(machine + 0x15C, at["animation"])
        guest.put(at["player"] + 0x154, at["ball"])
        guest.put(at["ball"] + 0xA0, handle(at["under"]))
        guest.put(table + 0x20, AIM)
        guest.put(table + 0x2C, OVER)
        for each in at["others"]:
            guest.put(each, table)
        made = zeros(0xCC)
        guest.call(0x41A810, made)
        guest.put(made + 0x8C, handle(at["part"]))
        self.at = made

    def step(self, given, others):
        now.update(given, others=[dict(at=its, over=over, ends=ends, wants=wants) for its, (over, ends, *wants) in zip(at["others"], others)])
        c, player, machine, p = self.at, at["player"], at["machine"], at["part"]
        guest.put(guest.GAME + 0xF0, at["player's"])
        guest.put(guest.GAME + 0xFC, at["player's"])
        for one, names in ((player, "x y z"), (machine, "mx my mz")):
            place = [given[name] for name in names.split()]
            guest.put(one + 0xFC, *place)
            for i in range(3):
                guest.put(one + 0x70 + 16 * i, place[i])
        guest.put(word(CLOCK) + 0x28, given["clock"])
        guest.put(p + 0xCC, given["field"], given["roll"])
        guest.put(at["view"] + 0x44, bits(1))
        guest.put(at["view"] + 0x50, bits(45))
        guest.put(at["view"] + 0x78, *(given[name] for name in ("ax", "ay", "az")))
        guest.put(at["ai"] + 0xA8C, at["state"] if given["stunned"] else 0)
        guest.put(at["state"] + 8, given["stunned"])
        uc.mem_write(at["ai"] + 0xB1C, bytes([given["lost left"], given["lost right"]]))
        uc.mem_write(at["ball"] + 0x81, bytes([given["in the air"]]))
        guest.put(at["under"] + 0x88, given["ground"])
        what = given["what"]
        if what == 1:
            self.virtual(0x18, at["camera"])
        elif what == 2:
            self.virtual(0x1C)
        elif what in (3, 4):
            guest.call(0x41A4D0, c, machine if what == 3 else 0)
        if word(c + 0xC):
            uc.reg_write(S[0], given["delta"])
            self.virtual(0x28)
        self.virtual(0x2C)
        numbers = (*words(c + 0x28, 2), *words(c + 0x34, 18), *words(c + 0xA4, 2), *words(c + 0xB0, 7), *words(p + 0xE8, 1), *words(p + 0xF4, 2))
        return " ".join([*(f"{x:08x}" for x in numbers), str(uc.reg_read(guest.R[0]) & 0xFF), *(str(uc.mem_read(c + way, 1)[0]) for way in (0xAC, 0xAD))])


def main():
    rng = random.Random("stun_camera")
    ours = subprocess.Popen([os.environ["MSR_PROGRAM"]], stdin=subprocess.PIPE, stdout=subprocess.PIPE, text=True)
    real = lambda text: struct.unpack("<f", bytes.fromhex(text)[::-1])[0]                              # noqa: E731
    steps = 0
    for turn in range(70):
        file = boundary.file_of([boundary.a_region(rng, 900)])
        original = Original(file)
        print("new", file=ours.stdin)
        mx, my, mz = rng.uniform(-3000, 3000), rng.uniform(-3000, 3000), rng.choice((0, 0, -50))
        x, y, z = mx + rng.uniform(-900, 900), my + rng.uniform(-700, 300), rng.choice((0, 0, 30))
        both, left, ground, air, how = rng.random() < 0.5, rng.random() < 0.5, 1, 0, 0
        goes = [rng.uniform(-600, 600), rng.uniform(-600, 600)]
        others, had = [], False
        for i in range(150):
            what = {0: 3, 1: 1}.get(i, 0) if i < 2 or rng.random() < 0.97 else rng.choice((1, 2, 3, 4))
            if what == 3:
                how = both * 3 or 1 + left if rng.random() < 0.95 else 0
            had = had and what != 2 or what == 1
            if rng.random() < 0.05:
                goes = [rng.uniform(-900, 900), rng.uniform(-900, 900)]
            if rng.random() < 0.02:
                x, y = mx + rng.uniform(-900, 900), my + rng.choice((rng.uniform(-900, 900), rng.uniform(150, 700), -350))
            if rng.random() < 0.06:
                ground, air = rng.choice((1, 0x8000, 0x8000, 0x8001)), int(rng.random() < 0.2)
            if i == 0 or rng.random() < 0.08:
                others = [(int(rng.random() < 0.2), int(rng.random() < 0.2), *(bits(each) for each in (mx + rng.uniform(-300, 300), my + rng.uniform(-300, 300), rng.uniform(800, 2500), rng.uniform(-0.3, 0.3), rng.uniform(-0.3, 0.3), -1,
                                                                                                      rng.choice((45, 30)), rng.choice((0, 0.2)), rng.uniform(300, 2000)))) for _ in range(rng.choice((0, 1, 1, 2)))]
            delta = rng.choice((1 / 30, 1 / 30, 1 / 60, 0.1))
            x, y = x + goes[0] * delta, y + goes[1] * delta
            if abs(x - mx) > 1000 or abs(y - my) > 1000:
                goes = [(mx - x) * 0.5, (my - y) * 0.5]
            if all(over or ends for over, ends, *_ in others):   # nor does the original stop when the last of them ends as it is asked
                others = [(over, 0, *wants) for over, _, *wants in others]
            if all(over for over, *_ in others):
                y = min(y, my - 380)                 # higher up the original reads the next camera through null
            numbers = dict(x=x if rng.random() < 0.98 else mx, y=y, z=z, mx=mx, my=my, mz=mz, delta=delta, clock=rng.choice((delta, delta, 1 / 60)), field=rng.choice((45, 45, 30)), roll=rng.choice((0, 0, 0.1)), cx=x + rng.uniform(-300, 300),
                           cy=y + rng.uniform(-200, 200), cz=rng.choice((1665.8, 900)), ax=rng.uniform(-0.3, 0.3), ay=0.1, az=-1)
            whole = {"at zero": int(rng.random() < 0.05), "stunned": rng.choice((2, 2, 2, 1, 0)), "tag": int(rng.random() < 0.95), "lost left": how >> 1, "lost right": how & 1, "in the air": air, "ground": ground, "what": what}
            given = {name: bits(value) for name, value in numbers.items()} | whole
            print("step", *(f"{given[name]:x}" for name in (*FLOATS, *WHOLE)), len(others), *(f"{each:x}" for its in others for each in its), file=ours.stdin, flush=True)
            wanted, got = original.step(given, others).split(), ours.stdout.readline().split()
            if wanted != got:
                raise SystemExit(f"turn {turn}, step {i} differs, the original's first: {[(name, w, g) for name, w, g in zip(NAMES, wanted, got) if w != g][:12]}, {len(wanted)} {len(got)}, after {numbers} {whole} {len(others)}")
            its = dict(zip(NAMES, wanted))
            share, next_share = real(its["share"]), real(its["next share"])
            for name, so in {"both arms gone": had and how == 3, "one": had and how in (1, 2), "in the middle": had and share == 1, "on the way there": had and 0 < share < 1, "rolls along the ring": had and how == 3 and share > 0,
                             "gives way to the next": had and next_share > 0, "over": its["over"] == "1", "nothing after it": had and not any(not over for over, *_ in others), "ends": what == 2}.items():
                found[name] = found.get(name, 0) + bool(so)
            steps += 1
    if min(found.values()) < 20:
        raise SystemExit(f"too few of a kind: {found}")
    print(f"{steps} steps alike: " + ", ".join(f"{count} {name}" for name, count in found.items()))


if __name__ == "__main__":
    main()
