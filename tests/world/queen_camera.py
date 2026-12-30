#!/usr/bin/env python3
"""The camera while the Grapple Beam holds the Metroid Queen's mouth, QUEENGRAPPLE, ours (src/game/camera/queen_camera.h) against the original's: as it is made (0x3B9F70), given whom it watches (0x3B9DB0) and the camera (0x3B9AFC), its steps with where it
wants to stand (0x3B8ECC, and with the ball inside her 0x3B97D8), whether it is over (0x3B8E80), and as it ends (0x3B9EAC). A drawn Samus goes about before a drawn Queen, at the back of the room and ahead, and is in her at times; up to two other cameras
come after it. After each step all that it has is compared bit by bit.

Stood in for: what metroid_camera.py names; the Queen's class (0x1EB828); that an action has the depth at zero or leaves the ball's joint alone (0x1ED38C); how far the ball's action is (0x1D8414), where its joint is (0x1BD000) and what the file has then
(0x5E0F4C), both drawn, with how the file is read and given back (0x1958E8, 0x19B1B4, 0x19B120); scripts (0x18406C); and the cameras that come after it (0x2E9F68, their vtables' +0x20 and +0x2C).
Run by the test ledger (docs/testing.md), which sets MSR_PROGRAM."""
import os
from pathlib import Path
import random
import subprocess
import sys

sys.path.insert(0, str(Path(__file__).resolve().parent))
import metroid_camera as metroid  # noqa: E402
from metroid_camera import CLOCK, S, at, bits, boundary, guest, handle, uc, word, words, zeros  # noqa: E402

now = metroid.now
QUEEN, DEPTH_AT_ZERO, KEEPS_FLOOR = 0x789F4C, 0x706768, 0x707F88
AIM, OVER = 0x7000, 0x7010
MOUTH = 1099.84
FLOATS = ("x", "y", "z", "qx", "qy", "qz", "delta", "clock", "field", "roll", "cx", "cy", "cz", "ax", "ay", "az", "seconds", "jx", "jy", "jz", "fx", "fy", "fz", "tx", "ty", "tz", "ffield", "froll")
WHOLE = ("at zero", "keeps floor", "has file", "ahead", "state", "ball", "inside", "what")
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


def seconds():
    uc.reg_write(S[0], now["seconds"])
    return 0


def joint():
    guest.put(guest.arg(2), now["jx"], now["jy"], now["jz"])
    return 1


def file_has():
    """The seconds, which of its cameras, and where the place, the target, the field and the roll go."""
    if uc.reg_read(S[0]) != now["seconds"] or guest.arg(1):
        raise SystemExit("the file is asked for another time or camera")
    guest.put(guest.arg(2), now["fx"], now["fy"], now["fz"])
    guest.put(guest.arg(3), now["tx"], now["ty"], now["tz"])
    stack = uc.reg_read(guest.arm.UC_ARM_REG_SP)
    guest.put(word(stack), now["ffield"])
    guest.put(word(stack + 4), now["froll"])
    return 0


uc.mem_map(0x7000, 0x1000)
for address, answer in {0x1EB828: lambda: int((guest.arg(0), guest.arg(1)) == (at["ai"], QUEEN)), 0x1ED38C: lambda: {DEPTH_AT_ZERO: now["at zero"], KEEPS_FLOOR: now["keeps floor"]}.get(guest.arg(1), 0), 0x2E9F68: another, AIM: aims,
                        OVER: lambda: int(next(each["over"] for each in now["others"] if each["at"] == guest.arg(0))), 0x1D8414: seconds, 0x1BD000: joint, 0x5E0F4C: file_has, 0x18406C: lambda: 0, 0x1958E8: lambda: 0,
                        0x19B1B4: lambda: 0, 0x19B120: lambda: 0}.items():
    if address not in guest.CALLED:
        uc.hook_add(guest.UC_HOOK_CODE, guest.at_call, begin=address, end=address)
    guest.CALLED[address] = answer

NAMES = [*"time field".split(), *(f"{a}.{b}" for a in ("now", "wanted") for b in "px py pz dx dy dz field roll depth".split()), *(f"from.{b}" for b in "xyz"), *(f"floor.{b}" for b in "xyz"), "interp", "other interp", "other for", "over"]


class Original(metroid.Original):
    def __init__(self, file):
        super().__init__(file)
        at.update(queen=zeros(0x1D0), ai=zeros(0x1794), state=zeros(0xC), animation=zeros(0x180), ball=zeros(0x600), file=zeros(0x90), things=zeros(0x300), others=[zeros(0x9C), zeros(0x9C)])
        queen, table = at["queen"], zeros(0x80)
        guest.put(queen + 0x124, handle(queen))
        guest.put(queen + 0x16C, at["ai"])
        guest.put(at["player"] + 0x15C, at["animation"])
        guest.put(at["player"] + 0x160, at["animation"])
        guest.put(0x76F360, at["things"])                # where the files are
        guest.put(table + 0x20, AIM)
        guest.put(table + 0x2C, OVER)
        for each in at["others"]:
            guest.put(each, table)
        made = zeros(0xC4)
        guest.call(0x3B9F70, made)
        guest.put(made + 0x8C, handle(at["part"]))
        self.at = made

    def step(self, given, others):
        now.update(given, others=[dict(at=its, over=over, ends=ends, wants=wants) for its, (over, ends, *wants) in zip(at["others"], others)])
        c, player, queen, p, ai = self.at, at["player"], at["queen"], at["part"], at["ai"]
        guest.put(guest.GAME + 0xF0, at["player's"])
        guest.put(guest.GAME + 0xFC, at["player's"])
        for one, names in ((player, "x y z"), (queen, "qx qy qz")):
            place = [given[name] for name in names.split()]
            guest.put(one + 0xFC, *place)
            for i in range(3):
                guest.put(one + 0x70 + 16 * i, place[i])
        guest.put(word(CLOCK) + 0x28, given["clock"])
        guest.put(p + 0xCC, given["field"], given["roll"])
        guest.put(at["view"] + 0x44, bits(1))
        guest.put(at["view"] + 0x50, bits(45))
        guest.put(at["view"] + 0x78, *(given[name] for name in ("ax", "ay", "az")))
        guest.put(ai + 0x16BC, given["ahead"])
        guest.put(ai + 0xA8C, at["state"])
        guest.put(at["state"] + 8, given["state"])
        guest.put(player + 0x154, at["ball"] if given["ball"] else 0)
        guest.put(at["ball"] + 0x4A8, word(queen + 0x124) if given["inside"] else 0)
        what = given["what"]
        if what == 1:
            self.virtual(0x18, at["camera"])
        elif what == 2:
            self.virtual(0x1C)
        elif what in (3, 4):
            guest.call(0x3B9DB0, c, queen if what == 3 else 0)
        guest.put(c + 0xB0, at["file"] if given["has file"] else 0)
        if word(c + 0xC):
            uc.reg_write(S[0], given["delta"])
            self.virtual(0x28)
        self.virtual(0x2C)
        over = uc.reg_read(guest.R[0]) & 0xFF
        numbers = (*words(c + 0x28, 2), *words(c + 0x34, 18), *words(c + 0xA4, 3), *words(c + 0xB8, 3), *words(p + 0xE8, 1), *words(p + 0xF4, 2))
        return " ".join([*(f"{x:08x}" for x in numbers), str(over)])


def main():
    rng = random.Random("queen_camera")
    u = rng.uniform
    ours = subprocess.Popen([os.environ["MSR_PROGRAM"]], stdin=subprocess.PIPE, stdout=subprocess.PIPE, text=True)
    steps = 0
    for turn in range(80):
        original = Original(boundary.file_of([boundary.a_region(rng, 900)]))
        print("new", file=ours.stdin)
        qx, qy, qz = u(-1300, -300), u(11000, 12000), rng.choice((0, 0, -50))
        x, y, z = qx + MOUTH + u(-100, 900), qy + u(-300, 100), rng.choice((0, 0, 30))
        ahead, state, ball, inside, time = rng.choice((0, 0, 1, 1, 2)), 2, 0, 0, 0.0
        goes = [u(-300, 300), 0]
        others, had = [], False
        for i in range(150):
            what = {0: 3, 1: 1}.get(i, 0) if i < 2 or rng.random() < 0.97 else rng.choice((1, 2, 3, 3, 4))
            had = had and what != 2 or what == 1
            if rng.random() < 0.06:
                goes = [u(-700, 700), u(-300, 300)]
            if rng.random() < 0.02:
                x, y = qx + MOUTH + u(-300, 1500), qy + rng.choice((u(-300, 0), u(-40, 700)))
            if rng.random() < 0.05:
                ahead = rng.choice((0, 0, 1, 1, 2))
            if rng.random() < 0.05:
                state = rng.choice((1, 2, 2, 3, 3))
            if rng.random() < 0.04:
                ball = int(rng.random() < 0.7)
                inside, time = int(ball and rng.random() < 0.7), 0.0
            if i == 0 or rng.random() < 0.08:
                others = [(int(rng.random() < 0.2), int(rng.random() < 0.2), *(bits(each) for each in (qx + u(500, 1500), qy + u(-300, 300), u(800, 2500), u(-0.3, 0.3), u(-0.3, 0.3), -1, rng.choice((45, 30)), rng.choice((0, 0.2)), u(300, 2000))))
                          for _ in range(rng.choice((0, 1, 1, 2)))]
            delta = rng.choice((1 / 30, 1 / 30, 1 / 60, 0.1))
            x, y, time = x + goes[0] * delta, y + goes[1] * delta, time + delta
            if abs(x - qx - MOUTH) > 1600 or abs(y - qy) > 700:
                goes = [(qx + MOUTH - x) * 0.5, (qy - y) * 0.5]
            if all(over or ends for over, ends, *_ in others):   # when the last of them ends as it is asked, the original reads on through null
                others = [(over, 0, *wants) for over, _, *wants in others]
            numbers = dict(x=x, y=y, z=z, qx=qx, qy=qy, qz=qz, delta=delta, clock=rng.choice((delta, delta, 1 / 60)), field=rng.choice((45, 45, 30)), roll=rng.choice((0, 0, 0.1)), cx=x + u(-300, 300), cy=y + u(-200, 200), cz=rng.choice((1665.8, 900)),
                           ax=u(-0.3, 0.3), ay=0.1, az=-1, seconds=rng.choice((time, time, 0, 16 / 30)), jx=x + u(-5, 5), jy=y + u(-5, 5), jz=u(-5, 5), fx=u(-300, 300), fy=u(-300, 300), fz=u(-600, 600), tx=u(-300, 300), ty=u(-300, 300), tz=u(-600, 600),
                           ffield=u(0.4, 1.2), froll=u(-0.2, 0.2))
            whole = {"at zero": int(rng.random() < 0.05), "keeps floor": int(rng.random() < 0.3), "has file": int(rng.random() < 0.9), "ahead": ahead, "state": state, "ball": ball, "inside": inside, "what": what}
            given = {name: bits(value) for name, value in numbers.items()} | whole
            print("step", *(f"{given[name]:x}" for name in (*FLOATS, *WHOLE)), len(others), *(f"{each:x}" for its in others for each in its), file=ours.stdin, flush=True)
            wanted, got = original.step(given, others).split(), ours.stdout.readline().split()
            if wanted != got:
                raise SystemExit(f"turn {turn}, step {i} differs, the original's first: {[(name, w, g) for name, w, g in zip(NAMES, wanted, got) if w != g][:12]}, {len(wanted)} {len(got)}, after {numbers} {whole} {len(others)}")
            for name, so in {"at the back": had and ahead == 0, "ahead, pulled": had and ahead == 1 and state == 2, "ahead, not pulled": had and ahead == 1 and state != 2, "high up": had and ahead == 1 and state != 2 and y - qy + 273.4 > 250,
                             "just entered": had and inside and 0 < numbers["seconds"] < 0.5, "deep in": had and inside and numbers["seconds"] > 0.6, "over": wanted[-1] == "1", "another after it": had and any(not over for over, *_ in others),
                             "ends": what == 2}.items():
                found[name] = found.get(name, 0) + bool(so)
            steps += 1
    if min(found.values()) < 20:
        raise SystemExit(f"too few of a kind: {found}")
    print(f"{steps} steps alike: " + ", ".join(f"{count} {name}" for name, count in found.items()))


if __name__ == "__main__":
    main()
