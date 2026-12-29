#!/usr/bin/env python3
"""The ramulken, ours (src/game/world/ramulken_ai.h) against the original's: the settings of its rush (0x41E89C, 0x4135F8, 0x41E460), that its AI has it (0x3864B0, 0x36DDFC), whether that may begin
(0x5B6E2C with 0x59F5C0 and 0x5B7054; 0x5E19D4 `attack_choice` draws), its begin (0x36DAA8, 0x36CEB0 with 0x5E293C), its steps (0x36D7D0, 0x36D038, 0x36D178), its end (0x36D718), and that its
movement went or was stopped (0x36D0F8); what a hit does (0x386364, 0x36DD5C), a blow (0x5C5D58), and one that throws it back (0x386114). Places, paths with corners of all kinds, the settings, what
plays and the hits are drawn, numbers that are none among them.

Stood in for: what `moheek_ram` names, but how far it is carried, which is its own here; the action's tags (0x1ED38C) and its start (0x1E1FF8), turning round (0x2BC504, 0x34E040), who hears of the movement's
steps (0x2B90FC, 0x2BA5B8, which `enemy_movement` has), the kind of a collider (0x5B4BCC) and who plays (0x1A5654). The original sets the names of what it plays frozen, and these are compared.
Not in it: whether one that is seen from the side may begin, as in `moheek_ram`.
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

NAMES = {0x7082D8: b"fDirX", 0x708A64: b"Params", 0x708354: b"FullBody", 0x707F14: b"body", 0x7080D4: b"Crazy", 0x707DA8: b"Allow Crazy", 0x707E68: b"attackend", 0x708ECC: b"Turn", 0x708348: b"frozen",
         0x708F18: b"unfreeze", 0x73A400: b"frozenball", 0x73A404: b"unfreezeball", 0x73A408: b"impactball", 0x73A40C: b"attackturn"}
MOVES, SIDE, AI, RUSH, RAM, RUSH_SETTINGS, RAM_SETTINGS = 0x799CD4, 0x791754, 0x78A208, 0x78A0F0, 0x77C2FC, 0x78A064, 0x77BE10
OWN = (0xAC, 0xB0, 0xB4, 0xB8, 0xBC, 0xC0)
found = collections.Counter()


def starts():
    out.append(f"plays '{guest.said(guest.arg(1))}' {uc.reg_read(attack_choice.S0):x} {guest.arg(2):x} {guest.arg(3)}")
    return 1


turned = lambda: out.append(f"turns {guest.arg(1)}") or 1                  # noqa: E731
STANDS = {0x1ED38C: lambda: int(guest.said(guest.arg(1)).replace(" ", "_") in now["tags"]), 0x1E1FF8: starts, 0x2BC504: turned, 0x34E040: turned,
          0x5B4BCC: lambda: now["kind"], 0x1A5654: lambda: now["player"]}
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
        now.update(tags=(), hears=[], kind=0, player=self.hers)
        self.settings = its = room(0x208)
        uc.mem_write(its, bytes(uc.mem_read(self.ai_settings, 0x124)))
        guest.put(its, 0x6DDAC4)
        guest.call(0x4135F8, its + 0x144)
        guest.call(0x41E460, its)
        uc.mem_write(its + 0x99, b"\2")                # as 0x41E524 has it after that
        guest.put(its + 0xC0, 3)                       # as 0x393670 has it
        guest.put(its + 0x124, *numbers)
        guest.put(self.ai + 0x818, 0)
        guest.put(self.ai + 0x28, its)
        guest.put(self.ai + 0x814, its)
        self.rush = self.ai + 0x8DC
        guest.call(0x36DE34, self.rush)
        guest.put(self.rush + 8, self.entity)
        self.navigation, self.ice, self.colliders, self.walks = room(0x100), room(0xA0), room(0xA0), room(0xEC)
        self.names = {name: guest.new_name(room(4), name.encode()) for name in ("body", "shell", "")}
        uc.mem_write(self.walks + 0xDB, b"\1")
        for at, name in ((0x30, b"frozen"), (0x34, b"unfreeze")):
            guest.new_name(self.ice + at, name)
        now["is"] = {its + 0x144: (RUSH_SETTINGS, RAM_SETTINGS, attack_choice.SETTINGS), self.ai: (AI, 0x79A674), self.moves: (MOVES, 0x7915EC), self.rush: (RUSH, RAM)}
        guest.call(0x41E89C, its)
        guest.call(0x3864B0, self.ai)
        guest.call(0x2571C4, self.ai, attack_choice.base.Original.stream(None, b"fDirX\0" + struct.pack("<f", 1)))

    def begun(self):
        its, ai, rush = self.settings + 0x144, self.ai, self.rush
        preset = word(word(its + 8))
        now["is"][preset] = (PRESET,)
        return [f"'{guest.said(its + 0x24)}' '{guest.said(its + 0x20)}' {byte(its + 0x28)} {byte(its + 0x29)} {byte(its + 0x50)} {byte(its + 0x51)} {word(its + 0x4C)} {word(its + 0x30)}",
                "numbers " + " ".join(f"{word(its + at):x}" for at in (0x2C, 0x48, 0x54, 0x58, 0x5C, 0x60, 0x64, 0x74, 0x78, 0x7C, 0x9C, 0xA0, 0xA8, *OWN)) + f" {byte(its + 0x98)} {byte(its + 0xA4)} {byte(its + 0xA5)}",
                "preset " + " ".join(f"{word(preset + at):x}" for at in (0x18, 0x1C, 0x20, 0x28, 0x2C, 0x30, 0x34, 0x38, 0x3C))
                + f" {byte(preset + 0xC)} {byte(preset + 0x40)} {byte(preset + 0x41)} {word(preset + 0x44)} {byte(preset + 0x4C)}",
                f"{word(its + 0xC)} {word(ai + 0x818)} {int(word(ai + 0x81C) == rush)} {int(word(rush + 0xC) == its)} {int(word(rush + 0x10) == its)} {int(word(rush + 0x14) == its)}",
                f"ai {byte(self.settings + 0x54)} {byte(self.settings + 0x8C)} {byte(self.settings + 0x99)}"]

    def side(self):
        """The value fDirX of its tree."""
        guest.put(name := room(4), guest.hash_of(b"Params"))
        section = guest.call(0x1C5428, self.ai + 0x238, name) or uc.reg_read(guest.R[0])
        rows = [guest.words(word(section + 4) + 12 * i, 2) for i in range(word(section + 8))]
        at = next(row[1] for row in rows if row[0] == guest.hash_of(b"fDirX"))
        guest.call(0x1D1240, section + 0x34, at, 0)
        guest.call(0x1D1230, section + 0x34, said := room(4), 4)
        return word(said)

    def state(self):
        rush = self.rush
        out.append("rush " + " ".join(f"{each:x}" for each in guest.words(rush + 0x18, 7)) + f" ends {byte(rush + 0x34)} left {word(rush + 0x4C):x} hears {len(now['hears'])}")
        out.append(f"side {self.side():x} since {word(self.ai + 0x1AC):x} as '{guest.said(self.ice + 0x30)}' '{guest.said(self.ice + 0x34)}'")

    def do(self, what, *given):
        ai, rush, entity, moves, hers = self.ai, self.rush, self.entity, self.moves, self.hers
        if what == "around":
            how, tags, *numbers = given
            here, there, angles, look, (reached_for, line, count), points = numbers[:3], numbers[3:6], numbers[6:9], numbers[9:12], numbers[12:15], numbers[15:]
            now["sees"], now["tags"] = how >> 1 & 1, tags.split(",")
            for offset, thing in ((0x148, moves if how >> 12 & 1 else 0), (0x158, moves), (0x16C, ai), (0x19C, self.navigation if how & 4 else 0), (0x15C, self.animations[0]), (0x1B4, self.ice if how >> 11 & 1 else 0)):
                guest.put(entity + offset, thing)
            guest.put(moves, 0x6D2968 if how & 1 else 0x6CD730)
            uc.mem_write(moves + 0x3E0, struct.pack("<I", self.walks))
            guest.put(moves + 0x28, self.walks)
            now["is"][moves] = (MOVES, 0x7915EC) + ((SIDE,) if how & 1 else ())
            uc.mem_write(moves + 0x25C, bytes([how >> 3 & 1]))
            uc.mem_write(moves + 0x2E8, bytes([how >> 4 & 1]))
            uc.mem_write(ai + 0x2E, bytes([how >> 5 & 1]))
            now["target"] = hers if how >> 10 & 1 else 0
            guest.put(ai + 0x30, reached_for)
            guest.put(ai + 0x7F4, bits(5))               # it is on the screen for so long
            uc.mem_write(ai + 0x1A0, b"\1")
            guest.put(ai + 0x198, bits(2))
            guest.put(ai + 0x1AC, bits(5))
            for whose, at in ((entity, here), (hers, there)):
                for offset, value in zip((0x70, 0x80, 0x90), at):
                    guest.put(whose + offset, value)
                guest.put(whose + 0xBC, 7)                 # its angles and how it stands are both known
            guest.put(entity + 0xA4, *angles)
            guest.put(moves + 0x48, *look)
            for row, value in enumerate(look):           # and it stands so
                guest.put(entity + 0x64 + 0x10 * row + 8, value)
            guest.put(moves + 0x274, line)
            guest.put(ai + 0x4C, first := room(4 + 12 * count), count)
            uc.mem_write(ai + 0x68, bytes([how >> 9 & 1]))
            for i in range(count):
                guest.put(first + 12 * i, *points[2 * i:2 * i + 2], 1)
            lengths = points[2 * count + 1:]
            guest.put(ai + 0x7C, at := room(4 * len(lengths) + 4), len(lengths))
            guest.put(at, *lengths)
        elif what == "may":
            guest.put(rush + 0x4C, given[2])
            asked = room(0x30)
            guest.call(0x2E3E90, asked, entity, ai + 0x1DC)
            guest.put(asked + 4, given[0], given[0])
            uc.mem_write(asked + 0x11, bytes([given[1]]))
            guest.call(0x5B6E2C, rush, asked, 0)
            out.append(f"may {uc.reg_read(guest.R[0]) & 0xFF} minds {byte(asked + 0x11)}")
        elif what in ("begins", "step", "ends"):
            guest.put(moves + 0x260, *given)
            guest.call({"begins": 0x36DAA8, "step": 0x36D7D0, "ends": 0x36D718}[what], rush, entity)
            self.state()
        elif what == "stepped":
            guest.call(0x36D0F8, rush, given[0])
            self.state()
        elif what == "hit":
            how, kinds, kind = given
            self.around_hit(how, kind)
            hit = room(0x80)
            guest.put(hit + 0x64, kinds)
            guest.put(hit + 0x20, hit if how & 4 else 0)
            uc.mem_write(ai + 0x48, b"\0")
            guest.call(0x386364, ai, hit)
            out.append(f"comes {uc.reg_read(guest.R[0])} was hit {byte(ai + 0x48)}")
            guest.put(self.ice + 0x44, 0)
            self.state()
        elif what == "struck":
            self.around_hit(given[0], "")
            guest.call(0x5C5D58, self.settings, entity, 0, 0)
            out.append(f"struck {uc.reg_read(guest.R[0])}")
            guest.put(self.ice + 0x44, 0)
        elif what == "thrown":
            follows, up, across, blow = given
            uc.mem_write(self.settings + 0x99, bytes([follows]))
            guest.put(entity + 0x158, 0)                 # what its movement does then is for `countered`
            guest.put(entity + 0x68, up)
            guest.put(entity + 0x78, across)
            guest.call(0x386114, ai, hers, blow)
            guest.put(entity + 0x158, moves)
            uc.mem_write(self.settings + 0x99, b"\2")
            out.append(f"thrown {word(ai + 0x2C4):x} {word(ai + 0x8D0):x}")
        orders, others = [each for each in out if each[:5] == "order"], [each for each in out if each[:5] != "order"]
        done = [each for each in others if each[:5] in ("plays", "turns", "comes")] + orders[-1:] + [each for each in others if each[:5] not in ("plays", "turns", "comes")]   # ours tells the last order
        out.clear()
        return done

    def around_hit(self, how, kind):
        entity = self.entity
        guest.put(entity + 0x1A0, self.colliders if how & 1 else 0)
        guest.put(entity + 0x190, self.part if how & 2 else 0)
        now["kind"] = self.names[kind.strip("-")]
        guest.put(self.part + 0xD0, self.rush if how & 8 else self.attacks[0] if how & 16 else 0)
        uc.mem_write(self.settings + 0x98, bytes([how >> 5 & 1]))
        uc.mem_write(self.ice + 0x44, bytes([2 if how & 64 else 0]))


def main():
    rng = random.Random("ramulkens")
    a, u = rng.choice, rng.uniform
    ours = subprocess.Popen([os.environ["MSR_PROGRAM"]], stdin=subprocess.PIPE, stdout=subprocess.PIPE, text=True)

    def send(*line):
        print(*(each if isinstance(each, str) else f"{each:x}" for each in line), file=ours.stdin, flush=True)
        said = []
        while (its := ours.stdout.readline()) not in (".\n", ""):
            said.append(its.rstrip("\n"))
        return said

    def requests():
        for _ in range(10):
            odd = rng.random() < 0.1
            f = lambda value: NAN if odd and rng.random() < 0.1 else bits(value)     # noqa: E731
            points, at, way = [], [0.0, 0.0], a((0, 1, 2, 3))
            for _ in range(a((1, 2, 3, 3, 4, 5, 6))):
                points.append(tuple(at))
                angle, far = way * math.pi / 2 + a((0, 0, 0.3, 0.9, 1.0)), a((30, 100, 200, 500))
                at = [at[0] + far * math.cos(angle), at[1] + far * math.sin(angle)]
                way += a((0, 0, 1, -1))
            lines = len(points) - 1
            closed = len(points) > 2 and rng.random() < 0.2
            count = len(points) if closed else lines
            lengths = [math.dist(points[i], points[(i + 1) % len(points)]) for i in range(count)]

            def beside():
                if not lines:
                    return 0.0, 0.0
                i = rng.randrange(lines)
                share = a((0.0, 1.0, u(0, 1), u(0, 1)))
                (x, y), (to_x, to_y) = points[i], points[i + 1]
                return x + share * (to_x - x), y + share * (to_y - y)
            onward, back = a((0, 1)), int(rng.random() < 0.2)

            def around(here, there, tags="-"):
                look = a(((1, 0, 0), (-1, 0, 0), (0, 1, 0), (0, -1, 0)))
                how = (a((0, 0, 1)) | 2 * (rng.random() < 0.95) | 4 * (rng.random() < 0.95) | 8 * onward | 16 * back | 32 * (rng.random() < 0.93) | 512 * closed | 1024 * (rng.random() < 0.95)
                       | 2048 * (rng.random() < 0.95) | 4096 * (rng.random() < 0.97))
                return how, ("around", how, tags, *(bits(each) for each in here), a((0, 0, bits(3))), *(bits(each) for each in there), 0, 0, bits(a((math.pi / 2, -math.pi / 2, 0.5))), 0, *map(bits, look),
                             f(a((0, 1, 1.4, 2.5, 5))), rng.randrange(lines) if lines else 0, len(points), *(bits(each) for at in points for each in at), count, *map(bits, lengths))
            for _ in range(2):
                here, there = beside(), beside()
                how, line = around(here, there)
                yield line
                if not how & 1 and how & 4096:
                    yield "may", bits(math.dist(here, there)), a((1, 1, 0)), a((0, 1, 1, 2))
            place = list(here)
            yield "begins", *map(bits, place)
            for _ in range(a((3, 8, 14))):
                if rng.random() < 0.3:
                    there = beside() if rng.random() < 0.8 else (here[0] + u(-600, 600), here[1])
                    here = beside()
                    yield around(here, there, a(("-", "-", "Turn", "Crazy")))[1]
                place = [place[0] + a((0, 5, 40, -40, 150)), place[1] + a((0, 0, 0, 10, -60))] if rng.random() < 0.9 else list(beside())
                yield "step", *map(f, place)
                if rng.random() < 0.15:
                    yield "stepped", a((1, 2, 3, 6, 6))
                if rng.random() < 0.12:
                    yield "hit", 1 | 2 | 8 | rng.randrange(128) & 0x74, 0x10 | a((0, 0, 4)), a(("body", "shell"))
            if rng.random() < 0.9:
                yield "ends", *map(bits, place)
            yield around(here, there, a(("-", "Crazy", "Allow_Crazy")))[1]
            for _ in range(5):
                kinds = 1 << rng.randrange(32) | (1 << rng.randrange(17) if rng.random() < 0.5 else 0)
                yield "hit", a((7, 7, rng.randrange(8))) | rng.randrange(128) & 0x38 | 64 * (rng.random() < 0.15), a((kinds, 0x1000, 0x400, 0x11, 1)), a(("body", "shell", "shell", "-"))
            yield "struck", 64 * a((0, 0, 1))
            yield "thrown", a((2, 2, 1, 0)), f(u(-1, 1)), f(u(-1, 1)), rng.randrange(1000)

    count = 0
    for _ in range(150):
        far = a((500, 1000, 200, 60))
        numbers = [*map(bits, (far, a((far, 300, 80)), a((8, 0)), a((-1, 100)), a((1.5, 0.5)))), a((1, 1, 2, 3)), *map(bits, (a((100, 20)), a((200, 50))))]
        theirs = Original(numbers)
        got, wanted = send("new", *numbers), theirs.begun()
        if got != wanted:
            raise SystemExit(f"the settings\n  original {wanted}\n  ours     {got}")
        for line in requests():
            wanted, got = theirs.do(*line), send(*line)
            count += 1
            found.update([line[0]] + [" ".join(each.split()[:2]) for each in wanted if each.split()[0] in ("may", "plays", "order", "comes", "struck")])
            if wanted != got:
                raise SystemExit(f"request {count}: {line}\n  original {wanted}\n  ours     {got}")
    for case in ("may 0", "may 1", "plays 'attackend'", "plays 'attackturn'", "plays 'impactball'", "order 1", "comes 0", "comes 2", "struck 1", "struck 2", "struck 3"):
        if found[case] < 50:
            raise SystemExit(f"hardly any case of {case}: {found}")
    turns = found["plays 'attackturn'"]
    print(f"{count} requests alike, {found['may 1']} of {found['may']} may rush, {found['begins']} rushes with {found['step']} steps, {turns} turned back, "
          f"{found['comes 2']} of {found['hit']} hits kept off")


if __name__ == "__main__":
    main()
