#!/usr/bin/env python3
"""What the Ice Beam and Super Missiles do to an Alpha and a Gamma, ours (src/game/world/alpha_ai.h, gamma_ai.h) against the original's: that ice makes an Alpha slower, and how it dodges or is thrown when it
is hurt (0x30C4D0 with 0x30A1B4, 0x5AD888), how that and its speed after a hit go by (0x30BF84 with 0x309F34, 0x30B9F4), and what a Super Missile does to either, by the room that is left along its path
(0x30CA44, 0x3141A8 with 0x5A22F8, 0x5C4300, 0x5C407C, 0x5C4768, 0x5C4574). Hits, numbers, places and paths are drawn, also what its action says and which actions may start.

Stood in for, but for what alpha_mines has: what every boss does when it is hurt and in a step (0x2E97EC, 0x391AC0), the ground and the arena's layers in that step (0x20B438, 0x30A830; `alpha_ai` has them), and
whether its own sound is heard (0x2D2150), and the flying pieces of ice (0x26D768). Not compared: effects, the color and the script's two calls, which `metroids_react_in_play` sees; the actions that an action names instead.
Run by the test ledger (docs/testing.md), which sets MSR_PROGRAM."""
import collections
import math
import os
from pathlib import Path
import random
import subprocess
import sys

sys.path.insert(0, str(Path(__file__).resolve().parent))
import alpha_mines  # noqa: E402
import alpha_ram  # noqa: E402
import sounds_noted  # noqa: E402
from alpha_mines import S0, bits, byte, f, guest, now, only, out, real, room, uc, word  # noqa: E402

NAMES = {0x708230: b"", 0x721120: b"generic/freezed_bosses_loop.wav", 0x721124: b"actors/alpha/alpha_loop.wav", 0x7210FC: b"core", 0x721100: b"head", 0x721104: b"Alpha Allow Missile Stagger", 0x721108: b"dodge", 0x72110C: b"Alpha Tweak Dodge Action", 0x721114: b"stagger", 0x721118: b"staggercorner",
         0x72111C: b"Alpha Ignore Super Missile Reaction", 0x721128: b"frozenimpact", 0x72112C: b"Alpha Tweak Frozen Impact Anim", 0x721130: b"icemodel", 0x721134: b"iceparticles", 0x708DC4: b"stagger",
         0x708F18: b"unfreeze", 0x708304: b"Flying", 0x708364: b"FX Control", 0x708F08: b"Tweak Motion Speed", 0x72C6C0: b"Gamma Ignore Damage", 0x72C670: b"core", 0x72C674: b"mouth", 0x72C678: b"neck", 0x72C67C: b"chin",
         0x72C680: b"back", 0x72C69C: b"Gamma FX Mouth", 0x72C66C: b"Gamma Ignore Super Missile Reaction", 0x72C6B4: b"airstagger", 0x72C6B8: b"airstaggercorner"}
TAGS = ("Flying", "Alpha Allow Missile Stagger", "Alpha Ignore Super Missile Reaction", "Gamma Ignore Super Missile Reaction")
ACTIONS = ("dodge", "stagger", "staggercorner", "frozenimpact", "unfreeze", "airstagger", "airstaggercorner")
ICE, CHARGED, MISSILE, SUPER, SPINS = 2, 0x400, 4, 8, 0x1000000
found = collections.Counter()


def none():
    """A handle to nothing."""
    guest.put(guest.arg(0), 0, 0)
    return guest.arg(0)


def thrown():
    out.append("thrown " + " ".join(f"{each:x}" for each in guest.words(guest.arg(1), 3)))
    return 0


STANDS = {**alpha_mines.STANDS, **{each: lambda: 0 for each in (0x2E97EC, 0x391AC0, 0x20B438, 0x30A830, 0x26D768, 0x20F0F0)}, 0x2D2150: none, 0x203F0C: thrown, **sounds_noted.STANDS}
for each in (0x30B9F4, 0x309F34, 0x30A1B4, 0x5AD888):         # the original's own
    STANDS.pop(each, None)


class Original(alpha_mines.Original):
    def __init__(self, walls):
        super().__init__(walls)
        only(STANDS)
        for at, text in NAMES.items():
            guest.new_name(at, text)
        self.gamma, self.its = room(0x1124), room(0xC38)
        guest.call(0x31589C, self.gamma)
        guest.new_name(self.its + 0x2F4, b"2ais")
        guest.new_name(self.its + 0x304, b"")
        guest.new_name(self.its + 0x308, b"")
        guest.new_name(self.settings + 0x200, b"2ais")
        for offset in (0x28, 0x814, 0xA80, 0xCC0, 0xCC4):
            guest.put(self.gamma + offset, self.its)
        guest.put(self.gamma + 8, self.entity)
        now["is"][self.gamma] = now["is"][self.its] = alpha_ram.All()
        self.holds, self.row, self.at_core = room(0xFC), room(0x1C), room(0x90)
        guest.new_name(self.row + 4, b"core")
        guest.put(self.row + 0x18, self.at_core)
        guest.put(word(self.entity + 0x1A0) + 0x30, self.row, 1)
        guest.put(self.holds + 8, self.entity)
        guest.put(self.entity + 0x160, room(0x100))  # a model that isn't drawn
        nav, was = room(0x134 + 0x1200), self.nav    # the mode that follows paths lies in it
        uc.mem_write(nav, bytes(uc.mem_read(was, 0x100)))
        uc.mem_write(nav + 0x134, bytes(uc.mem_read(self.mode, 0x1200)))
        self.nav, self.mode = nav, nav + 0x134
        guest.put(self.entity + 0x19C, nav)

    def state(self):
        a, g = self.alpha, self.gamma
        w = lambda at, *all_of_them: " ".join(f"{word(at + each):x}" for each in all_of_them)      # noqa: E731
        guest.call(0x5AD888, a)
        out.append(f"ice {word(a + 0xCCC)} {w(a, 0xCC4, 0xCC8)} speed {w(a, 0xD0C, 0xD10, 0xD14, 0xD18)} so {uc.reg_read(S0):x} thrown {w(a, 0xD2C, 0x8C4)} gamma {w(g, 0xD90, 0xD94, 0xD98, 0xD9C, 0xDF0)}")

    def hit(self, kinds, damage, x, y, touches=0):
        hit = room(0x80)
        guest.put(hit + 4, damage)
        guest.put(hit + 0x20, self.at_core if touches else 0)
        guest.put(hit + 0x34, x, y, bits(0.25))
        guest.put(hit + 0x50, 0x20)
        guest.put(hit + 0x64, kinds)
        return hit

    def do(self, what, *given):
        a, g, entity = self.alpha, self.gamma, self.entity
        if what == "goes":                           # along these
            guest.put(a + 0xAC4, 0)
            super().do("takes", *given)
            only(STANDS)
            for whose in (a, g):
                guest.put(whose + 0x1C0, 0)
                guest.put(whose + 0x2DC, *guest.words(a + 0xAC4, 0x29))
        elif what == "numbers_of":
            speed, *numbers = given
            guest.put(self.moving_settings + 0x30, speed)
            guest.put(self.settings + 0x1C4, numbers[0])
            guest.put(self.settings + 0x1CC, *numbers[1:6])
            guest.put(self.settings + 0x1F4, *numbers[6:9])
            guest.put(self.its + 0x274, numbers[0])
            guest.put(self.its + 0x2EC, *numbers[7:9])
        elif what == "so":
            guest.put(a + 0xCC4, given[1], given[2], given[0])
            guest.put(a + 0xD0C, *given[3:7])
            guest.put(a + 0xD2C, given[7])
            guest.put(a + 0x8C4, given[8])
            guest.put(a + 0x7F0, given[9])
            guest.put(g + 0xD90, *given[3:7])
            guest.put(g + 0xDF0, given[7])
        elif what == "may_do":
            tags, may, held, dead = given
            now["tags"] = {each for i, each in enumerate(TAGS) if tags >> i & 1}, now["tags"][1]
            now["may"] = {each for i, each in enumerate(ACTIONS) if may >> i & 1}
            guest.put(entity + 0x184, self.holds if held else 0)
            guest.put(self.holds + 0x38, handle := room(0xC) if held == 2 else 0, 0)
            if handle:
                guest.put(handle + 8, entity)
            guest.put(entity + 0x12C, life := room(0xC0))
            uc.mem_write(life + 0x51, bytes([2 if dead else 1]))
        elif what == "hurts":
            guest.call(0x30C4D0, a, self.hit(*given))
        elif what == "passes":
            uc.reg_write(S0, given[0])
            guest.call(0x30BF84, a)
        elif what in ("alpha", "gamma"):
            whose = a if what == "alpha" else g
            guest.put(entity + 0x16C, whose)
            uc.mem_write(whose + 0xA5C, b"\1")
            guest.call(0x30CA44 if what == "alpha" else 0x3141A8, whose, self.hit(*given, 1))
            out.append(f"answers {uc.reg_read(guest.R[0])}")
            guest.put(entity + 0x16C, a)
        else:
            return super().do(what, *given)
        self.state()
        done = out + sounds_noted.said()
        out.clear()
        return done


def requests(rng):
    a = rng.choice
    chance = lambda much: rng.random() < much                                                       # noqa: E731
    yield "settings", a((1, 2, 3))
    paths, kinds, names = [], {}, [f"PATH_{each}" for each in "abcd"[:a((1, 2, 3))]]
    for name in names:
        paths += (name, 1, count := a((2, 3, 4, 5)))
        kinds[name] = count
        x, y = rng.uniform(-900, 0), rng.uniform(0, 400)
        for _ in range(count):
            paths += f(x, y, 0)
            x, y = x + a((1, 1, 1, -1)) * rng.uniform(100, 900), y + rng.uniform(-60, 60)
    yield "paths", rng.randrange(1, 1 << 31), len(names), *paths
    yield "goes", *(a((*names, names[0], "PATH_none")) for _ in range(a((0, 1, 2, 3, 3))))
    for _ in range(10):
        yield "around", chance(0.9), 0, *f(rng.uniform(-900, 900), 200, 0, rng.uniform(-900, 900), 0, 0, a((math.pi / 2, -math.pi / 2, 0.0)))
        name = a(names)
        yield "mode", name, a((1, 2, 3)), rng.randrange(kinds[name]), a((1, 0xFFFFFFFF)), 0
        yield "numbers_of", *f(a((900, 300)), a((500, 0, 300)), a((10, 1)), 0.6, a((6, 2)), 0.3, a((450, 40)), a((0, 0.5, 1)), a((2, 3, 0.5, 1)), a((0.56, 1.5, 0.2)))
        times, seconds = a((1, 1, 2, 0.5)), a((0, 0.3, 1))
        yield ("so", a((0, 0, 1, 2)), *f(a((0, 0.02, 3)), a((0, 60)), a((times, 1)), times, seconds, a((seconds, seconds + 0.2)), a((0, 0, 0.01, 1)), 0, a((1, 0.5, 1.3))))
        for _ in range(12):
            yield "may_do", a((0, 1, 1, 3, 3, 4, 9)), a((0x7F, 0x7F, 0x7F, 0, rng.randrange(128))), a((0, 1, 1, 1, 2)), chance(0.05)
            hit = a((ICE, ICE | CHARGED, ICE | CHARGED, MISSILE, MISSILE | ICE, SUPER, 1, ICE | SPINS)), *f(rng.uniform(1, 90), rng.uniform(-1, 1), rng.uniform(-1, 1))
            yield "hurts", *hit
            for _ in range(a((0, 1, 4))):
                yield "passes", bits(a((1 / 30, 1 / 30, 0.2, 2)))
            yield a(("alpha", "gamma")), a((SUPER, SUPER, SUPER, SUPER | SPINS, MISSILE)), *hit[1:]


def main():
    rng = random.Random("metroid_reacts")
    ours = subprocess.Popen([os.environ["MSR_PROGRAM"]], stdin=subprocess.PIPE, stdout=subprocess.PIPE, text=True)

    def send(*line):
        print(*(each if isinstance(each, str) else f"{each & 0xFFFFFFFF:x}" for each in line), file=ours.stdin, flush=True)
        said = []
        while (its := ours.stdout.readline()) not in (".\n", ""):
            said.append(its.rstrip("\n"))
        return said

    count = 0
    for _ in range(int(os.environ.get("ROUNDS", 40))):
        _, walls = alpha_ram.level(rng)
        now["motion"] = [0, 0, 0]
        send("new"), send("hear")
        theirs = Original(walls)
        before = []
        for line in requests(rng):
            got = send(*line)
            wanted = theirs.do(*line)
            count += 1
            before.append(line)
            for each in wanted:
                words = each.split()
                found[" ".join(words[:2]) if words[0] in ("starts", "ice", "answers") else words[0]] += 1
            if wanted != got:
                raise SystemExit(f"request {count}: {before[-6:]}\n  original " + "\n           ".join(wanted) + "\n  ours     " + "\n           ".join(got))
    for case in ("sound", "stops", "ice 0", "ice 1", "ice 2", "thrown", "answers 0", "answers 1", *(f"starts '{each}'" for each in ACTIONS)):
        if found[case] < 20:
            raise SystemExit(f"hardly any case of {case}: {found}")
    print(f"{count} requests alike, {found['thrown']} times thrown, " + ", ".join(f"{found[chr(39).join(('starts ', each, ''))]} {each}" for each in ACTIONS))


if __name__ == "__main__":
    main()
