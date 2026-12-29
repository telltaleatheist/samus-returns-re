#!/usr/bin/env python3
"""The halzyn, ours (src/game/world/halzyn_ai.h) against the original's: the settings of its two stomps (0x3FE45C, 0x3FE47C, 0x3FEACC), that its AI has them (0x333E40, 0x334354, 0x33431C) and what it
finds out of its actions for the one upward (0x333A64), whether one may begin (0x5B0CF0 with 0x5E19D4, 0x333C58 and 0x333CE0), its begin (0x33427C), its steps and the way back (0x3340F4, 0x333F6C), that it hits
something (0x334038), and what a hit does to it (0x5C3A2C, 0x5C3AF4). Places, speeds, paths, the settings, what plays and the hits are drawn, numbers that are none among them.

Stood in for: what `moheek_ram` names; which path of its preset it goes along (0x5A22F8, which `ai` has); an action's tags (0x1ED38C), its start (0x1E1FF8), what it says of its speed (0x5E1378) and how far it goes
(0x1BBCD4, 0x5B3938: the test of the animations has them; here ours says how); the kind of a collider (0x5B4BCC), who plays (0x1A5654), whether Samus hangs from a grapple point (0x5AA4B8) and the camera (0x257D00).
Not in it: what the original reads through null for, which is one without a target, a path or those two actions; and whether one that is seen from the side may begin, as in `moheek_ram`.
Run by the test ledger (docs/testing.md), which sets MSR_PROGRAM."""
import collections
import math
import os
from pathlib import Path
import random
import struct
import subprocess
import sys

sys.path.insert(0, str(Path(__file__).resolve().parent))
import moheek_ram  # noqa: E402
from moheek_ram import NAN, PRESET, attack_choice, bits, byte, guest, now, out, room, uc, word  # noqa: E402

NAMES = {0x708354: b"FullBody", 0x707F14: b"body", 0x7080D4: b"Crazy", 0x707DA8: b"Allow Crazy", 0x730340: b"attacktopinit", 0x730344: b"attacktop", 0x72FFA4: b"HALZYN_STOMP_SHAKE", 0x708B78: b"relax",
         0x707E28: b"Anim Speed", 0x708D94: b"Speed Multiplier"}
AI, STOMP, STOMP_SETTINGS, SAMUS, BALL, CHARACTER = 0x786B7C, 0x786A64, 0x7869D8, 0x791CE4, 0x791458, 0x7915EC
S0, SP = attack_choice.S0, attack_choice.attack.SP
real = lambda value: struct.unpack("<f", struct.pack("<I", value))[0]            # noqa: E731
found = collections.Counter()


def starts():
    out.append(f"plays '{guest.said(guest.arg(1))}' {uc.reg_read(S0):x} {guest.arg(2):x} {guest.arg(3)}")
    return 1


def shakes():
    if guest.arg(2):
        raise SystemExit("it shakes the Spider Ball off")
    out.append(f"shakes '{guest.said(guest.arg(1))}' " + " ".join(f"{uc.reg_read(S0 + i):x}" for i in range(3)))
    return 0


def finds():
    name = guest.said(guest.arg(2))
    if guest.said(guest.arg(1)) != "FullBody" or guest.arg(3):
        raise SystemExit("another action is looked for")
    return now["actions"][name][0]


def says_speed():
    if (guest.arg(0), guest.said(guest.arg(1)), guest.said(guest.arg(2)), guest.arg(3)) != (now["actions"]["attacktopinit"][0], "Anim Speed", "Speed Multiplier", 0):
        raise SystemExit("it asks something else of the action")
    if now["times"] is not None:
        guest.put(word(uc.reg_read(SP)), now["times"])
    return int(now["times"] is not None)


def moves_so():
    """The way of an action up to that second, as ours says."""
    asked, seconds, way = next(each for each in now["actions"].values() if each[0] == guest.arg(1))
    if uc.reg_read(S0) or guest.arg(2) or guest.arg(3) != 1 or word(word(uc.reg_read(SP))) != 2 or uc.reg_read(S0 + 1) != seconds:
        raise SystemExit(f"the way of an action is asked for otherwise: {uc.reg_read(S0 + 1):x} for {seconds:x}")
    guest.put(matrix := word(uc.reg_read(SP) + 4), *(bits(row == column) if column < 3 else way[row] for row in range(3) for column in range(4)))
    return matrix


STANDS = {0x1ED38C: lambda: int(guest.said(guest.arg(1)).replace(" ", "_") in now["tags"]), 0x1E1FF8: starts, 0x5B4BCC: lambda: now["kind"], 0x1A5654: lambda: now["target"], 0x257D00: shakes,
          0x5AA4B8: lambda: now["grapples"], 0x5A22F8: lambda: now["path"], 0x1BBCD4: finds, 0x5E1378: says_speed, 0x5B3938: moves_so, 0x255B68: lambda: 0}
for each, its in STANDS.items():
    if each in guest.HOOKS:
        uc.hook_del(guest.HOOKS.pop(each))
    guest.CALLED[each] = its
    guest.HOOKS[each] = uc.hook_add(guest.UC_HOOK_CODE, guest.at_call, begin=each, end=each)


class Original(attack_choice.Original):
    def __init__(self, numbers):
        super().__init__()
        for at, text in NAMES.items():
            guest.new_name(at, text)
        guest.put(PRESET + 8, 0x390094)
        now.update(tags=(), kind=0, target=self.hers, grapples=0, path=0)
        self.settings = its = room(0x29C)
        uc.mem_write(its, bytes(uc.mem_read(self.ai_settings, 0x124)))
        guest.put(its, 0x6DC2A4)
        self.stomps = [self.ai + 0x8E8, self.ai + 0x90C]
        for at in (its + 0x144, its + 0x1F0):
            guest.call(0x3FEACC, at)
        uc.mem_write(its + 0x99, b"\1")                # as 0x3FE7C8 has it
        guest.put(its + 0xC0, 3)                       # as 0x393670 has it
        guest.call(0x3FE45C, its)
        guest.put(its + 0x124, *numbers)
        guest.put(self.ai + 0x818, 0)
        guest.put(self.ai + 0x28, its)
        guest.put(self.ai + 0x814, its)
        for each in self.stomps:
            guest.call(0x334354, each)
            guest.put(each + 8, self.entity)
        self.navigation, self.ice, self.colliders, self.hittable, self.own_body = room(0x100), room(0xA0), room(0xA0), room(0x90), room(0x90)
        self.names = {name: guest.new_name(room(4), name.encode()) for name in ("body", "protection", "")}
        now["name"] = self.names[""]
        now["is"] = {its + 0x144: (STOMP_SETTINGS, attack_choice.SETTINGS), its + 0x1F0: (STOMP_SETTINGS, attack_choice.SETTINGS), self.ai: (AI, 0x79A674), self.moves: (moheek_ram.MOVES, CHARACTER),
                     **{each: (STOMP,) for each in self.stomps}}
        guest.call(0x3FE47C, its)
        guest.call(0x333E40, self.ai, its, 0)

    def begun(self):
        ai, said = self.ai, []
        for at, stomp, place in zip((0x144, 0x1F0), self.stomps, (0, 1)):
            its = self.settings + at
            preset = word(word(its + 8))
            now["is"][preset] = (PRESET,)
            said += [f"'{guest.said(its + 0x24)}' '{guest.said(its + 0x20)}' '{guest.said(its + 0xA0)}' '{guest.said(its + 0xA4)}' {byte(its + 0x28)} {byte(its + 0x29)} {byte(its + 0x50)} {byte(its + 0x51)} "
                     f"{word(its + 0x4C)} {word(its + 0x30)} {byte(its + 0x9C)}",
                     "numbers " + " ".join(f"{word(its + at):x}" for at in (0x2C, 0x48, 0x54, 0x58, 0x5C, 0x60, 0x64, 0x74, 0x78, 0x7C, 0x84, 0x88, 0xA8)),
                     "preset " + " ".join(f"{word(preset + at):x}" for at in (0x18, 0x1C, 0x20, 0x28, 0x2C, 0x30, 0x34, 0x38, 0x3C))
                     + f" {byte(preset + 0xC)} {byte(preset + 0x40)} {byte(preset + 0x41)} {word(preset + 0x44)} {byte(preset + 0x4C)}",
                     f"{word(its + 0xC)} {word(ai + 0x818)} {int(word(ai + 0x81C + 4 * place) == stomp)} {int(word(stomp + 0xC) == its)} {int(word(stomp + 0x10) == its)}"]
        return said + [f"ai {byte(self.settings + 0x54)} {byte(self.settings + 0x8C)} {byte(self.settings + 0x99)}"]

    def do(self, what, *given):
        ai, entity, moves, hers, her_moves = self.ai, self.entity, self.moves, self.hers, self.her_moves
        if what == "around":
            how, tags, *numbers = given
            here, there, angles, speed, bodies = (numbers[at:at + 3] for at in range(0, 15, 3))
            now["sees"], now["tags"], now["grapples"] = how >> 1 & 1, tags.split(","), how >> 6 & 1
            now["target"] = hers if how & 8 else 0
            for offset, thing in ((0x148, moves if how & 1 else 0), (0x158, moves), (0x16C, ai), (0x19C, self.navigation if how & 4 else 0), (0x15C, self.animations[0]), (0x1B4, self.ice)):
                guest.put(entity + offset, thing)
            guest.put(hers + 0x148, 0 if how & 128 else her_moves)
            guest.put(hers + 0x14C, her_moves if how & 256 else 0)
            guest.put(hers + 0x15C, self.animations[1])
            now["is"][her_moves] = (BALL if how & 16 else SAMUS, CHARACTER)
            guest.put(her_moves + 0x240, self.hittable if how & 512 else 0)
            uc.mem_write(her_moves + 0x284, bytes([2 if how & 32 else 0]))
            guest.put(her_moves + 0x90, *speed)
            guest.put(ai + 0x7F4, bits(5))               # it is on the screen for so long
            uc.mem_write(ai + 0x1A0, b"\1")
            guest.put(ai + 0x198, bits(2))
            guest.put(ai + 0x1AC, bits(5))
            for whose, at in ((entity, here), (hers, there)):
                for offset, value in zip((0x70, 0x80, 0x90), at):
                    guest.put(whose + offset, value)
                guest.put(whose + 0xBC, 7)                 # its angles and how it stands are both known
            guest.put(entity + 0xA4, *angles)
            half, left, right = bodies
            guest.put(self.own_body + 0x78, half ^ 0x80000000, bits(-1), half, bits(1))
            guest.put(moves + 0x1BC, self.own_body if how & 1024 else 0)
            guest.put(self.hittable + 0x78, left, bits(-10), right, bits(10))
        elif what == "path":
            lines, *numbers = given
            now["path"] = path = room(0x30)
            guest.put(path, 0x6CBC00)
            guest.put(path + 0x18, first := room(0x38 * lines + 4), lines)
            its = iter(numbers)
            for i in range(lines):
                count = next(its)
                guest.put(first + 0x38 * i, 0x6CD4C8, places := room(0x10 * count + 4), count)
                uc.mem_write(first + 0x38 * i + 0x1C, b"\1")
                for j in range(count):
                    guest.put(places + 0x10 * j, 0x6CDE9C, next(its), next(its), 0)
        elif what == "may":
            stomp = self.stomps[given[0]]
            asked = room(0x30)
            guest.call(0x2E3E90, asked, entity, ai + 0x1DC)
            guest.put(asked + 4, given[1], given[1])
            guest.call(0x5B0CF0, stomp, asked, 0)
            out.append(f"may {uc.reg_read(guest.R[0]) & 0xFF}")
        elif what == "past":
            guest.call(0x333CE0, ai)
            out.append(f"past its end {uc.reg_read(guest.R[0])}")
        elif what == "estimate":
            guest.put(ai + 0x8DC, *given[:3])
            guest.put(at := room(24), *given[3:9])
            guest.call(0x333C58, ai, at, at + 12)
            out.append(f"estimate {uc.reg_read(S0):x}")
        elif what in ("begins", "step"):
            stomp = self.stomps[given[0]]
            guest.call({"begins": 0x33427C, "step": 0x3340F4}[what], stomp, entity)
            self.state(stomp)
        elif what == "most":
            for at, value in zip((0x144, 0x1F0), given):
                guest.put(self.settings + at + 0xA8, value)
        elif what == "met":
            which, up, has_ai = given
            guest.put(at := room(0x60), 0)
            guest.put(at + 0x20, 0, up, 0)
            guest.put(entity + 0x16C, ai if has_ai else 0)
            guest.call(0x334038, self.stomps[which], entity, at)
            guest.put(entity + 0x16C, ai)
        elif what == "hit":
            how, kinds, kind = given
            guest.put(entity + 0x1A0, self.colliders if how & 1 else 0)
            now["kind"] = self.names[kind.strip("-")]
            uc.mem_write(self.ice + 0x44, bytes([how >> 2 & 1]))
            hit = room(0x80)
            guest.put(hit + 0x64, kinds)
            guest.put(hit + 0x20, hit if how & 2 else 0)
            guest.call(0x5C3A2C, self.settings, entity, hit)
            out.append(f"ignores {uc.reg_read(guest.R[0]) & 0xFF}")
            guest.call(0x5C3AF4, self.settings, entity, 0, 0)
            out.append(f"struck {uc.reg_read(guest.R[0])}")
            uc.mem_write(self.ice + 0x44, b"\0")
        elif what == "acts":                             # the seconds and the ways of its two actions, how fast the first plays, and its angles
            first, second, times, way, goes, angles = given
            now["times"], now["actions"] = times, {}
            for name, seconds, asked, its in (("attacktopinit", first[0], first[1], way), ("attacktop", second, second, goes)):
                guest.put(action := room(0x20), 0, 0, 0, 0, seconds)
                now["actions"][name] = action, asked, its
            guest.put(entity + 0xA4, *angles)
            guest.put(entity + 0xBC, 7)
            guest.put(entity + 0x15C, self.animations[0])
            guest.call(0x333A64, ai)
            out.append("up " + " ".join(f"{each:x}" for each in guest.words(ai + 0x8DC, 3)))
        done = out[:]
        out.clear()
        return done

    def state(self, stomp):
        out.append("stomp " + " ".join(f"{each:x}" for each in guest.words(stomp + 0x14, 3)) + f" back {byte(stomp + 0x20)} angles " + " ".join(f"{each:x}" for each in guest.words(self.entity + 0xA4, 3)))


def main():
    rng = random.Random("halzyns")
    a, u = rng.choice, rng.uniform
    ours = subprocess.Popen([os.environ["MSR_PROGRAM"]], stdin=subprocess.PIPE, stdout=subprocess.PIPE, text=True)

    def send(*line):
        print(*(each if isinstance(each, str) else f"{each:x}" for each in line), file=ours.stdin, flush=True)
        said = []
        while (its := ours.stdout.readline()) not in (".\n", ""):
            said.append(its.rstrip("\n"))
        return said

    def acts(theirs):
        """Ours is asked how far its actions go, and that is what the original hears."""
        seconds, second, times = a((0.5, 0.4, 1.0)), a((0.3, 1.0, 0.7)), a((None, 2.0, 1.0, 0.5, 3))
        ways = [(u(-50, 50), a((60.0, 25.0, 700.0, -30.0)), u(-50, 50)) for _ in range(2)]
        angles = (0, a((math.pi / 2, -math.pi / 2, 0.5)), a((0, 0, 0.3)))
        got = send("acts", bits(seconds), bits(second), {None: 0, 3: 2}.get(times, 1), bits(times or 0) if times != 3 else 3, *(bits(each) for way in ways for each in way), *map(bits, angles))
        moved = [int(each, 16) for each in got.pop(0).split()]
        asked = bits(real(bits(seconds)) / (1 if times is None else times))
        wanted = theirs.do("acts", (bits(seconds), asked), bits(second), None if times is None else bits(times), moved[:3], moved[3:], [bits(each) for each in angles])
        return wanted, got

    def requests():
        for _ in range(12):
            odd = rng.random() < 0.1
            f = lambda value: NAN if odd and rng.random() < 0.1 else bits(value)     # noqa: E731
            lines = [[(u(-400, 400), u(-50, 50)) for _ in range(a((1, 2, 2, 3, 4)))] for _ in range(a((1, 1, 1, 1, 1, 2)))]
            yield "path", len(lines), *(each for line in lines for each in (len(line), *(f(one) for at in line for one in at)))
            ends = [f_(at[0] for at in lines[0]) for f_ in (min, max)]

            def around(tags=None, here=None):
                here = here or a(((a(ends) + a((0, 0, u(-60, 60))), u(-50, 50)), (u(-400, 400), u(-50, 50))))
                there = here[0] + a((0, u(-60, 60), u(-160, 160), u(-400, 400))), here[1] + a((u(20, 300), u(-300, -20), u(-300, 300), 0))
                speed = a(((0, 0), (a((150, 300, -300, 40)), a((0, 0, 30, 200, -400))), ((here[0] - there[0]) * a((1, 1, -1)), a((0, 50)))))
                how = ((rng.random() < 0.95) | 2 * (rng.random() < 0.92) | 4 * (rng.random() < 0.9) | 8 | 16 * a((0, 1)) | 32 * (rng.random() < 0.8) | 64 * (rng.random() < 0.2) | 128 * (rng.random() < 0.03)
                       | 256 * (rng.random() < 0.9) | 512 * (rng.random() < 0.9) | 1024 * (rng.random() < 0.9))
                left = there[0] - a((10, 30))
                said = tags or ",".join([each for each, often in (("Flying", 0.95), ("Hang", 0.8), ("Crazy", 0.2), ("Allow_Crazy", 0.2)) if rng.random() < often] or ["-"])
                return ("around", how, said, *map(f, here), 0, *map(f, there), 0, 0, bits(a((math.pi / 2, -math.pi / 2, 0.5))), bits(a((0, 0.2))), *map(f, speed), 0,
                        bits(a((60, 25))), bits(left), bits(there[0] + a((10, 30, 90)))), here, there, speed
            for _ in range(6):
                line, here, there, speed = around()
                yield line
                yield "estimate", *map(f, (a((0.3, 0.5)), a((60, 25)), a((900, 1500, 300)))), *map(f, there), 0, *map(f, speed), 0
                yield "past",
                for which in (0, 1):
                    yield "may", which, bits(math.dist(here, there))
            which = a((0, 1))
            yield "most", f(a((1000, 100, -1, 0))), f(a((1000, 100, 50)))
            yield "begins", which
            start = here
            for _ in range(a((3, 8))):
                away = a((0, 5, 9.99, 10.01, 40, 99, 101, 1001, -300))
                yield around(here=(start[0] + a((0, 0, 3)), start[1] + away))[0]
                yield "step", which
                if rng.random() < 0.4:
                    yield "met", which, f(a((0, 1, -1, 0.5, -0.5, -0.0))), int(rng.random() < 0.9)
            for _ in range(6):
                kinds = 1 << rng.randrange(17) | (1 << rng.randrange(17) if rng.random() < 0.5 else 0)
                yield around()[0]
                yield "hit", a((3, 3, 3, 3, rng.randrange(4))) | 4 * (rng.random() < 0.1), a((kinds, kinds, 0x1000, 0x400, 0x11, 1)), a(("body", "protection", "protection", "protection", "-"))

    count = 0
    for _ in range(150):
        numbers = [*map(bits, (a((-1, 500)), a((100, 40, 250)), a((50, 0, 200)), a((0, 100))))]
        theirs = Original(numbers)
        got, wanted = send("new", *numbers), theirs.begun()
        if got != wanted:
            raise SystemExit(f"the settings\n  original {wanted}\n  ours     {got}")
        wanted, got = acts(theirs)
        if got != wanted:
            raise SystemExit(f"its actions\n  original {wanted}\n  ours     {got}")
        past = []
        for line in requests():
            past.append(line)
            wanted, got = theirs.do(*line), send(*line)
            count += 1
            found.update([line[0]] + [(f"{line[0]} {line[1]}: " if line[0] == "may" else "") + " ".join(each.split()[:4 if each[:4] == "past" else 2]) for each in wanted if each.split()[0] != "stomp"])
            if wanted != got:
                raise SystemExit(f"request {count}: {past[-9:]}\n  original {wanted}\n  ours     {got}")
    for case in ("may 0: may 0", "may 0: may 1", "may 1: may 0", "may 1: may 1", "past its end 1", "plays 'relax'", "plays 'attackfallend'", "plays 'attacktopend'", "plays 'attackfallstop'", "plays 'attacktopstop'",
                 "order 1", "shakes 'HALZYN_STOMP_SHAKE'", "ignores 0", "ignores 1", "struck 1", "struck 2", "struck 3"):
        if found[case] < 50:
            raise SystemExit(f"hardly any case of {case}: {found}")
    print(f"{count} requests alike: {found['may 0: may 1']} of {found['may'] // 2} may stomp down and {found['may 1: may 1']} up, {found['past its end 1']} times she is past the end of its path, "
          f"{found['order 1']} stomps go back, {found['ignores 1']} of {found['hit']} hits kept off")


if __name__ == "__main__":
    main()
