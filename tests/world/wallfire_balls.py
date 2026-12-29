#!/usr/bin/env python3
"""The wallfires that spit balls of fire, ours (src/game/world/wallfire_ball_ai.h) against the original's: the settings (0x41EF54, 0x41EC40), that its AI has the attack (0x38BCFC with 0x3BDA2C), the attack's
begin and steps (0x3BDA10, 0x3BD9BC), the ball that it spits (0x3BD658: where it begins, how it lies, its way, its speed, what it does to whom it hits, who shot it, and that one which begins inside something is
gone), how long it waits for the next (0x28BE74), and what comes of a hit on a black one (0x3E4B0C). All numbers are drawn, NaN among them.

Stood in for: what `drivel_bomb` names, but the joint gives a whole matrix here (0x19DFBC); the group of the wallfire's point (0x386B64), what a hit takes by its name (0x3D2264), the start and the length of an
action (0x1E1FF8, 0x1BBCD4), and a value by its name (0x5A6194). How the ball flies and bursts has `fire_balls` (tests/world/shots.py).
Run by the test ledger (docs/testing.md), which sets MSR_PROGRAM."""
import collections
import math
import os
from pathlib import Path
import random
import subprocess
import sys

sys.path.insert(0, str(Path(__file__).resolve().parent))
import drivel_bomb  # noqa: E402
from drivel_bomb import NAN, PRESET, attack_choice, bits, byte, drop, guest, gullugg_dive, now, out, real, room, uc, word  # noqa: E402

arm = guest.arm
AI, SETTINGS, ATTACK, TIMED, ITS_SETTINGS = 0x78C0E8, 0x78BFD0, 0x78BEB8, 0x77C52C, 0x78BDA0
DAMAGE = "fDamageWallFireBall"
NAMES = {0x740128: b"attackshot", 0x718540: b"attackshot", 0x74012C: b"wallfirefireballprojectile", 0x708354: b"FullBody"}
said = lambda i: guest.said(guest.arg(i))                                          # noqa: E731
found = collections.Counter()
drivel_bomb.SPAT["name"] = "wallfirefireballprojectile"


def joint():
    if said(1) != "DC_Shot" or not now["joint"]:
        return 0
    guest.put(guest.arg(2), *now["joint"])
    return 1


def damage():
    name = guest.text_at(guest.arg(0)).decode()
    if name not in (DAMAGE, ""):
        raise SystemExit("another damage is asked for")
    uc.reg_write(arm.UC_ARM_REG_S0, now["damage"] if name else 0)
    return now["damage"] if name else 0


def plays():
    out.append(f"plays {said(1)}")
    return 1


def action_of():
    if said(1) != "FullBody" or guest.arg(3):
        raise SystemExit("the length of an action is asked for otherwise")
    if said(2) != "attackshot" or now["length"] is None:
        return 0
    guest.put((at := room(0x20)) + 0x10, now["length"])
    return at


def number_named():
    if said(1) != "fAttackFrequency":
        return 0
    guest.put(guest.arg(2), now["frequency"])
    return 1


for each, its in {0x19DFBC: joint, 0x386B64: lambda: 0, 0x3D2264: damage, 0x1E1FF8: plays, 0x1BBCD4: action_of, 0x5A6194: number_named}.items():
    if each in guest.HOOKS:
        uc.hook_del(guest.HOOKS.pop(each))
    guest.CALLED[each] = its
    guest.HOOKS[each] = uc.hook_add(guest.UC_HOOK_CODE, guest.at_call, begin=each, end=each)


class Original(gullugg_dive.Original):
    def __init__(self, between, prepares, farthest, speed, name):
        super().__init__()
        out.clear()
        for at, text in {0x70815C: b"DC_Shot", 0x70891C: b"MOVEMENT", **NAMES}.items():
            guest.new_name(at, text)
        uc.mem_write(0x706AF0, b"\x1f")
        guest.put(0x76F260, room(0x70))
        guest.put(PRESET + 8, 0x390094)
        guest.call(0x41EF54, 0)
        self.settings = its = uc.reg_read(guest.R[0])
        guest.put(its + 0x128, between, prepares, farthest, speed)
        guest.call(0x16E660, its + 0x1E0, self.letters(name.strip("-")))
        guest.put(self.ai + 0x818, 0)
        guest.put(self.ai + 0x28, its)
        guest.put(self.ai + 0x814, its)
        self.ball, self.ball_settings = self.ai + 0x8E0, its + 0x138
        guest.put(self.ball, 0x6D8C88, 0, self.entity)
        now["is"] = {self.ball_settings: (ITS_SETTINGS, attack_choice.SETTINGS), self.ai: (AI, 0x79A674, 0x78B570), its: (SETTINGS, 0x7837D0), self.ball: (ATTACK, TIMED, 0x77B898)}
        guest.call(0x41EC40, its)
        guest.call(0x38BCFC, self.ai, its, 0)
        guest.put(self.ball + 8, self.entity)
        now["length"] = None

    def begun(self):
        its, ai, ball = self.ball_settings, self.ai, self.ball
        preset = word(word(its + 8))
        now["is"][preset] = (PRESET,)
        return [f"'{guest.said(its + 0x24)}' '{guest.said(its + 0x20)}' {byte(its + 0x28)} {byte(its + 0x29)} {byte(its + 0x50)} {byte(its + 0x51)} {word(its + 0x4C)}",
                "numbers " + " ".join(f"{word(its + at):x}" for at in (0x2C, 0x48, 0x54, 0x58, 0x5C, 0x60, 0x64, 0x74, 0x78, 0x7C, 0x84, 0x90)) + f" '{guest.text_at(word(its + 0x94)).decode() if word(its + 0x94) else ''}'",
                "preset " + " ".join(f"{word(preset + at):x}" for at in (0x18, 0x1C, 0x20, 0x28, 0x2C, 0x30, 0x34, 0x38, 0x3C))
                + f" {byte(preset + 0xC)} {byte(preset + 0x40)} {byte(preset + 0x41)} {word(preset + 0x44)} {byte(preset + 0x4C)}",
                f"{word(its + 0xC)} {word(ai + 0x818)} {int(word(ai + 0x81C) == ball)} {int(word(ball + 0xC) == its)} {int(word(ball + 0x14) == its)} pause {word(ball + 0x10):x}"]

    def do(self, what, *given):
        ai, entity, ball = self.ai, self.entity, self.ball
        if what == "begins":
            guest.call(0x3BDA10, ball)
            out.append(f"left {word(ball + 0x18):x}")
        elif what == "step":
            uc.reg_write(arm.UC_ARM_REG_S0, given[0])
            guest.call(0x3BD9BC, ball)
            out.append(f"left {word(ball + 0x18):x}")
        elif what == "spits":
            has_joint, now["inside"], *numbers = given
            here, angles, now["joint"] = numbers[:3], numbers[3:6], numbers[6:] if has_joint else ()
            for offset, value in zip((0x70, 0x80, 0x90), here):
                guest.put(entity + offset, value)
            guest.put(entity + 0xA4, *angles)
            guest.put(entity + 0xBC, 7)
            guest.put(entity + 0x160, room(0x100))
            guest.put(entity + 0x12C, 0)
            drop.clear()
            guest.call(0x3BD658, ball)
            out.clear()                                     # what `gullugg_dive` says of a turn
            x = lambda all_of_them: " ".join(f"{each:x}" for each in all_of_them)                                # noqa: E731
            moves = drop["moves"]
            out.append(f"drop {x(drop['at'])} angles {x(drop['angles'])} way {x(guest.words(moves + 0x30, 3))} its {int(drop['shooter'][0] == word(entity))} gone {drop['gone']}")
            out.append(f"ball {word(moves + 0x60):x} {word(moves + 0x2C8):x} {word(moves + 0x208):x}")
        elif what == "frequency":
            there, name, seconds, pause, prepares, named, now["frequency"], length = given
            now["length"] = None if length == 0xFFFFFFFF else length
            node = room(0x38)
            guest.put(node, 0x6E2204, 0, 0, entity if there else 0)
            guest.put(entity + 0x16C, ai)
            guest.put(entity + 0x15C, self.animations[0])
            guest.call(0x16E660, node + 0x18, self.letters(name.strip("-")))
            guest.put(node + 0x2C, seconds)
            guest.new_name(node + 0x30, named.strip("-").encode())
            guest.put(ball + 0x10, pause)
            guest.put(self.ball_settings + 0x84, prepares)
            guest.call(0x28BE74, node)
            out.append(f"status {byte(node + 0x34)} {word(ball + 0x10):x}")
        elif what == "met":
            uc.mem_write(entity + 0x1C5, bytes(given[:1]))
            uc.mem_write(ai + 0x21C, bytes(given[1:]))
            guest.call(0x3E4B0C, ai, room(0x80))
            out.append(f"answer {uc.reg_read(guest.R[0]) & 0xFF} sleeps {byte(entity + 0x1C5)} {byte(ai + 0x21C)}")
        done = out[:]
        out.clear()
        return done


def main():
    rng = random.Random("wallfire_balls")
    a, u = rng.choice, rng.uniform
    ours = subprocess.Popen([os.environ["MSR_PROGRAM"]], stdin=subprocess.PIPE, stdout=subprocess.PIPE, text=True)

    def send(*line):
        print(*(each if isinstance(each, str) else f"{each:x}" for each in line), file=ours.stdin, flush=True)
        said = []
        while (its := ours.stdout.readline()) not in (".\n", ""):
            said.append(its.rstrip("\n"))
        return said

    def time(most):
        return a((0, NAN, bits(-0.0), *(bits(u(0, most)) for _ in range(9))))

    def requests():
        for _ in range(12):
            yield ("begins",)
            for _ in range(rng.randrange(2, 12)):
                yield "step", a((bits(1 / 30),) * 9 + (bits(0.2), 0, NAN))
            turn, tilt = u(-math.pi, math.pi), a((0, 0, u(-1, 1)))
            way = math.cos(turn) * math.cos(tilt), math.sin(turn) * math.cos(tilt), math.sin(tilt)
            size = a((1, 1, u(0.5, 2)))
            joint = [u(-1, 1) for _ in range(12)]
            joint[0::4], joint[3::4] = (each * size for each in way), (u(-900, 900), u(-900, 900), u(-60, 60))
            angles = a(((0, math.pi / 2, 0), (0, -math.pi / 2, 0), tuple(u(-3, 3) for _ in range(3))))
            its = [bits(each) for each in (u(-900, 900), u(-900, 900), u(-50, 50), *angles, *joint)]
            yield "spits", int(rng.random() < 0.7), int(rng.random() < 0.3), *its
            yield ("frequency", int(rng.random() < 0.95), a(("FIREBALL",) * 8 + ("-", "OTHER")), time(9), bits(7), time(1), a(("-", "fAttackFrequency", "fAttackFrequency", "fNone")), time(9),
                   a((0xFFFFFFFF, *(bits(u(0, 2)),) * 5)))
            yield "met", rng.randrange(2), rng.randrange(2)

    count = 0
    for _ in range(80):
        new = time(5), time(1), bits(u(100, 2000)), time(2000), a(("-", DAMAGE, DAMAGE))
        theirs = Original(*new)
        got, wanted = send("new", *new), theirs.begun()
        now["damage"] = int(got.pop(), 16)
        if got != wanted:
            raise SystemExit(f"the settings\n  original {wanted}\n  ours     {got}")
        for line in requests():
            wanted = theirs.do(*line)
            if line[0] == "spits":                          # a block in the middle of the way that the original asked for, or none
                asked = [real(each) for each in drop["asked"]]
                line = (*line, *(bits((asked[i] + asked[i + 3]) / 2) for i in (0, 1)))
            got = send(*line)
            count += 1
            found.update([line[0], *(" ".join(each.split()[:2]) for each in wanted if each.startswith(("plays", "status", "answer"))), *("gone " + each.split()[-1] for each in wanted if each.startswith("drop"))])
            if wanted != got:
                raise SystemExit(f"request {count}: {line}\n  original {wanted}\n  ours     {got}")
    for case in ("plays attackshot", "status 5", "status 6", "gone 0", "gone 1", "answer 0"):
        if found[case] < 100:
            raise SystemExit(f"hardly any case of {case}: {found}")
    print(f"{count} requests alike: {found['step']} steps, {found['spits']} balls, of which {found['gone 1']} were gone at once")


if __name__ == "__main__":
    main()
