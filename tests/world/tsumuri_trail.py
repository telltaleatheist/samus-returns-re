#!/usr/bin/env python3
"""A tsumuri's trail, ours (src/game/world/trail_collision.h, tsumuri_trail.h) against the original's: how its line grows and gets shorter (0x2E0830, 0x2E0590) and goes with time (0x2E1004, 0x5AB490),
whether the tsumuri's path goes on for as long as the trail gets (0x5BD758, 0x5E27FC, 0x5E293C), how often the trail hurts and when it goes (0x3BD50C, 0x3BD3FC), what the scripts hear of it
(0x3BD0D0, 0x3BCF58, with 0x5E30C4 and 0x5E3000), and that a creature looks away from its target (in 0x5B9784). Lines, paths, places and seconds are drawn, without a NaN: none comes about in play.

Stood in for: what `tsumuri` names, the step of all that touch (0x14B344), the shape that the line is put into (0x1E5338, 0x1E5358, 0x1ED028), how far off the target is along the path (`tsumuri`
has it), which way the creature goes (0x5A9018, which `crawl` has), what comes of a hit, the scripts (0x18406C), who plays (0x1A5654, 0x1D8124), what she carries (0x1C895C), what is deleted
(0x1D71EC), and where an interpolation shows someone (0x5E2F40: where they are). Of the sounds, none is heard before (0x2D2150), so that the alarm begins anew each time; what
it does to one that is heard already isn't compared.
Run by the test ledger (docs/testing.md), which sets MSR_PROGRAM."""
import collections
import math
import os
from pathlib import Path
import random
import subprocess
import sys

sys.path.insert(0, str(Path(__file__).resolve().parent))
import sounds_noted  # noqa: E402
import tsumuri  # noqa: E402
from tsumuri import S0, attack_choice, bits, byte, guest, now, out, room, uc, word  # noqa: E402

HIT, FAR, KIND = attack_choice.attack.HIT, guest.RETURN + 0x9A0, guest.RETURN + 0x9B0
SIDEWAYS, ATTACK_TABLE = 0x791754, 0x6D8BD8
HEAT, LAVA = 1 << 18, 1 << 21
NAMES = {0x7086CC: b"ITEM_GRAVITY_SUIT", 0x708708: b"ITEM_VARIA_SUIT", 0x73F4A8: b"actors/samus/damage_alarm.wav", 0x708230: b"", 0x708170: b"DEFAULT"}
found = collections.Counter()


def floats(*values):
    for i, value in enumerate(values):
        uc.reg_write(S0 + i, value)
    return 0


def hit():
    out.append(f"hit {word(guest.arg(1) + 4):x}")
    return now["comes"]


def deleted():
    now["deleted"] = 1
    return 0


for each, its in {HIT: hit, FAR: lambda: floats(now["far"]), KIND: lambda: 0x10, 0x5A9018: lambda: now["onward"], 0x5AFD78: lambda: 0, 0x14B344: lambda: 0, 0x1E5338: lambda: 0, 0x1E5358: lambda: 0,
                  0x1ED028: lambda: 0, 0x1D71EC: deleted, 0x18406C: lambda: out.append("script " + guest.text_at(guest.arg(0)).decode().split(".")[1]) or 0, 0x1A5654: lambda: now["player"], 0x1D8124: lambda: 1,
                  0x1C895C: lambda: floats(now["items"].get(guest.said(guest.arg(1)), 0)), 0x2D2150: lambda: guest.put(guest.arg(0), 0, 0) or guest.arg(0), 0x19BB40: lambda: 0,
                  0x5E2F40: lambda: floats(*guest.words(guest.arg(0) + 0xA4, 3)), 0x35EF70: lambda: 0}.items():
    if each in guest.HOOKS:
        uc.hook_del(guest.HOOKS.pop(each))
    guest.CALLED[each] = its
    guest.HOOKS[each] = uc.hook_add(guest.UC_HOOK_CODE, guest.at_call, begin=each, end=each)
sounds_noted.listen()


class Original(tsumuri.Original):
    def __init__(self):
        super().__init__()
        for at, text in NAMES.items():
            guest.new_name(at, text)
        now.update(comes=0, far=0, onward=0, player=0, items={}, deleted=0)
        its = self.settings
        guest.put(its + 0x124, bits(200), bits(50), bits(3), bits(100), 0, 0)
        guest.call(0x413D20, its)
        self.drool = its + 0x13C
        self.preset = word(word(self.drool + 8))
        now["is"][self.preset] = (tsumuri.PRESET,)
        guest.put(word(self.ai) + 0xC8, FAR)
        self.leaves = room(0x64)
        guest.put(self.leaves + 8, self.entity)
        guest.put(self.leaves + 0x5C, self.drool)
        self.shape, self.held = room(0x20), room(0x90)
        guest.put(self.shape, room(0x20))
        guest.put(word(self.shape) + 8, KIND)
        guest.put(self.held + 0x74, self.shape)
        self.trail = self.hurts = 0

    def line(self, answer=None):
        trail, speeds = self.trail, []
        node = word(trail + 0x9C)
        while node:
            speeds.append(word(node))
            node = word(node + 4)
        corners = [guest.words(word(trail + 0xB0) + 12 * i, 2) for i in range(word(trail + 0xB4))]
        out.append(" ".join(["line", *(f"{each:x}" for corner in corners for each in corner), "speeds", *(f"{each:x}" for each in speeds), "age", f"{word(trail + 0xE0):x}", "gone", str(now["deleted"])]
                            + ([] if answer is None else ["left", str(answer)])))

    def do(self, what, *given):
        ai, entity, moves, hers = self.ai, self.entity, self.moves, self.hers
        if what == "path":
            super().do("path", *given, 0)          # the lengths of its lines, which none of this reads
        elif what == "room":
            how, now["onward"], now["far"], length, x, y = given
            guest.put(entity + 0x16C, ai if how & 1 else 0)
            guest.put(entity + 0x148, moves if how & 2 else 0)
            guest.put(moves + 0xA0, self.collider if how & 4 else 0)
            uc.mem_write(ai + 0x2C0, bytes([how >> 3 & 1]))
            guest.put(self.drool + 0x8C, length)
            for offset, value in zip((0x70, 0x80, 0x90), (x, y, 0)):
                guest.put(entity + offset, value)
            guest.call(0x5BD758, self.leaves)
            out.append(f"room {uc.reg_read(guest.R[0]) & 0xFF}")
        elif what == "trail":
            self.trail = trail = room(0x114)
            guest.put(trail, table := room(0x90))
            guest.put(table + 0x80, 0x5AB490)
            guest.put(trail + 8, room(0x1C8))
            guest.put(trail + 0xA4, 0x10, guest.ALLOCATOR, self.held)
            guest.put(trail + 0xB0, 0, 0, 0, 4, 0x0701, guest.ALLOCATOR)
            guest.put(trail + 0xE4, *given[:2])
            uc.mem_write(trail + 0x108, bytes([given[2]]))
            now["deleted"] = 0
            guest.call(0x2E0830, trail, room(12), 1)     # what 0x2E09AC begins with: two corners and one line
            guest.call(0x6B7B68, trail + 0xB0, room(12))
            self.line()
        elif what == "extend":
            guest.put(at := room(12), *given[:2])
            guest.call(0x2E0830, self.trail, at, given[2])
            self.line()
        elif what == "shorten":
            uc.reg_write(S0, given[0])
            guest.call(0x2E0590, self.trail)
            self.line(uc.reg_read(guest.R[0]) & 0xFF)
        elif what == "goes_on":
            uc.reg_write(S0, given[0])
            guest.call(0x2E1004, self.trail)
            self.line()
        elif what == "acid":
            self.hurts, self.acid_settings, self.acid = room(0x210), room(0xC8), room(0x1C8)
            guest.call(0x3267E4, self.hurts)
            guest.call(0x3D22BC, self.acid_settings)
            self.text(self.acid_settings + 0x30, given[0])
            uc.mem_write(self.acid_settings + 0x64, bytes([given[1]]))
            guest.put(self.acid_settings + 0xB8, *given[2:4])
            guest.call(0x2E6808, self.hurts, self.acid_settings, 0)
            guest.put(self.hurts, ATTACK_TABLE)
            guest.put(self.hurts + 8, self.acid)
            guest.put(self.hurts + 0x208, self.acid_settings)
            guest.put(self.hurts + 0x1F4, given[3], given[4])
            now["deleted"] = 0
        elif what == "around_her":
            now["items"] = {"ITEM_GRAVITY_SUIT": given[0], "ITEM_VARIA_SUIT": given[1]}
            first = 0
            for kinds in given[:1:-1]:
                guest.put(part := room(0x194), 0)
                guest.put(part + 0x190, kinds)
                guest.put(thing := room(0x1C8), 0)
                guest.put(thing + 0x144, part)
                guest.put(node := room(12), thing, first, 0)
                first = node
            guest.put(hers + 0x10, first)
            guest.put(hers + 0x18C, room(4))
        elif what in ("touches", "beat"):
            if what == "touches":
                now["comes"], now["player"] = given[0], hers
                guest.put(hers + 0x12C, self.life)
                uc.mem_write(self.life + 0x51, b"\1")
                guest.put(guest.STACK_TOP - 64, 0)
                guest.call(0x3BD50C, self.hurts, hers, room(0x80), 0)
                out.append(f"answer {uc.reg_read(guest.R[0])}")
            else:
                now["player"] = hers
                uc.reg_write(S0, given[0])
                guest.call(0x3BD3FC, self.hurts)
            its = self.hurts
            out.append(f"acid {byte(its + 0x1EC)} {word(its + 0x1F0):x} {word(its + 0x1F4):x} {word(its + 0x1F8):x} {byte(its + 0x204)} gone {now['deleted']}")
        elif what == "looks":
            how, look, angle, x, there = given
            now["target"] = hers if how & 1 else 0
            now["is"][moves] = (tsumuri.MOVES, 0x7915EC) + ((SIDEWAYS,) if how & 2 else ())
            guest.put(entity + 0x16C, ai)
            guest.put(entity + 0x148, moves if how & 4 else 0)
            guest.put(moves + 0x48, look)
            guest.put(entity + 0xA4, 0, angle, 0)
            for whose, at in ((entity, x), (hers, there)):
                for offset, value in zip((0x70, 0x80, 0x90), (at, 0, 0)):
                    guest.put(whose + offset, value)
                guest.put(whose + 0xBC, 7)
            preset, asked = self.preset, room(0x30)
            guest.put(preset + 0x20, bits(-1))
            uc.mem_write(preset + 0xC, b"\1")
            uc.mem_write(preset + 0x40, bytes([0, how >> 3 & 1]))
            guest.put(preset + 0x44, 0)
            uc.mem_write(preset + 0x4C, b"\0")
            guest.call(0x2E3E90, asked, entity, ai + 0x1DC)
            uc.mem_write(asked + 0x11, bytes([how >> 4 & 1]))
            guest.call(0x5B9784, preset, asked, self.drool)
            out.append(f"may {uc.reg_read(guest.R[0]) & 0xFF}")
        done = out + sounds_noted.said()
        out.clear()
        return done


def main():
    rng = random.Random("tsumuri_trail")
    a = rng.choice
    ours = subprocess.Popen([os.environ["MSR_PROGRAM"]], stdin=subprocess.PIPE, stdout=subprocess.PIPE, text=True)

    def send(*line):
        print(*(each if isinstance(each, str) else f"{each:x}" for each in line), file=ours.stdin, flush=True)
        said = []
        while (its := ours.stdout.readline()) not in (".\n", ""):
            said.append(its.rstrip("\n"))
        return said

    def most(*of):
        return sum(bit for bit in of if rng.random() < 0.95)

    def requests():
        for _ in range(4):
            points, at, way = [], [0.0, 0.0], a((0, 1, 2, 3))
            for _ in range(a((2, 3, 3, 4, 5))):
                points.append(tuple(at))
                angle, far = way * math.pi / 2 + a((0, 0, 0.3, 0.9)), a((30, 100, 200))
                at = [at[0] + far * math.cos(angle), at[1] + far * math.sin(angle)]
                way += a((0, 1, -1))
            yield "path", int(len(points) > 2 and rng.random() < 0.15), len(points), *(bits(each) for at in points for each in at)
            for _ in range(6):
                (x, y), (to_x, to_y) = points[i := rng.randrange(len(points) - 1)], points[i + 1]
                share = rng.random()
                yield ("room", most(1, 2, 4, 8), a((0, 1)), *map(bits, (a((-50.0, 0.0, 70.0, 3.4e38)), a((400.0, 100.0, 60.0, 20.0)), x + share * (to_x - x) + a((0, 0, 9)), y + share * (to_y - y) + a((0, 0, 9)))))
        for _ in range(3):
            yield "trail", bits(a((3.0, 0.2, 0.2, 0.0))), bits(a((100.0, 100.0, 300.0, 0.0))), a((0, 1, 1))
            x = y = 0.0
            for _ in range(rng.randrange(8)):
                x, y = x + rng.uniform(-60, 60), y + rng.uniform(-60, 60)
                yield "extend", bits(x), bits(y), a((0, 1))
            for _ in range(4):
                yield "shorten", bits(a((0.0, 5.0, 40.0, 100.0, 100.0, -1.0) if rng.random() < 0.3 else (0.0, 5.0, 20.0)))
            for _ in range(a((3, 25))):
                yield "goes_on", bits(a((1 / 30, 1 / 60, 0.1)))
        for _ in range(3):
            yield "acid", a(("fDamageAutoadDefault", "fDamageAutoadShockwave", "fNoSuch")), a((0, 1, 1, 1)), bits(a((0.5, 1.0, 0.0))), bits(a((-1.0, -1.0, 0.3))), bits(a((-1.0, -1.0, 0.4, 0.05)))
            for _ in range(25):
                if rng.random() < 0.3:
                    yield "around_her", bits(a((0.0, 1.0))), bits(a((0.0, 1.0))), *(a((HEAT, LAVA, HEAT | 1, 1 << 16, 0)) for _ in range(rng.randrange(3)))
                if rng.random() < 0.6:
                    yield "touches", a((1, 1, 1, 7, 0))
                yield "beat", bits(a((1 / 30, 1 / 30, 0.1, 0.2)))
        for _ in range(20):
            x = rng.uniform(-900, 900)
            yield ("looks", most(1, 4, 16) | a((0, 2)) | (8 if rng.random() < 0.9 else 0), *map(bits, (a((1.0, -1.0, 0.0, 0.7)), a((math.pi / 2, -math.pi / 2, 0.0, 1.5, -1.5, 1.49, 2.4)), x, x + a((0, 60, -60, 5, -5)))))

    count = 0
    for _ in range(40):
        theirs = Original()
        send("new")
        for line in requests():
            wanted, got = theirs.do(*line), send(*line)
            count += 1
            found.update([line[0]] + [each for each in wanted if each[:4] in ("room", "may ", "scri", "answ")] + [each.split()[0] for each in wanted if each[:4] in ("soun", "stop")] + [each[each.index("left"):] for each in wanted if "left" in each] + [each[-6:] for each in wanted if "gone" in each])
            if wanted != got:
                raise SystemExit(f"request {count}: {line}\n  original {wanted}\n  ours     {got}")
    for case, least in {"room 0": 100, "room 1": 100, "left 0": 20, "left 1": 100, "gone 1": 30, "gone 0": 500, "answer 1": 100, "answer 7": 100, "script OnPlayerContinuousDamageStart": 50,
                        "script OnPlayerContinuousDamageEnd": 20, "may 0": 100, "may 1": 100, "sound": 50, "stops": 50}.items():
        if found[case] < least:
            raise SystemExit(f"hardly any case of {case}: {found}")
    print(f"{count} requests alike: {found['room 1']} of {found['room']} times there is room, {found['shorten'] + found['goes_on']} times the line may get shorter, "
          f"{found['answer 1']} of {found['touches']} touches hurt, {found['may 1']} of {found['looks']} times it looks as the attack wants it")


if __name__ == "__main__":
    main()
