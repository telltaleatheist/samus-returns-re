#!/usr/bin/env python3
"""How a boss shows by its colors how much of its life is gone and flashes when it is hurt, ours (src/game/world/boss_colors.cpp) against the original's: the colors that it has unhurt (0x2E6F04), what it shows
at a step (0x2E941C with 0x2E86D4, 0x5ABCCC and 0x2E8E34), its flash (0x2E7228, 0x2E70B0; the Queen's 0x319DEC), a new start (0x2E7284), and event 140 of an action, by which its model in a scene gets the same
colors (0x357854 at 0x35A700). Lives, colors, names of materials and what the event says are drawn.

Stood in for: what the parents do as it begins (0x255B68), is renewed (0x256560) and steps (0x25B630), what else a boss's step does (0x25B0F0, 0x2E9034, 0x2E7E78), whether its action keeps the colors (0x1ED38C), her target (0x19E80C),
what a class is (0x1EB828), which numbers the event has (0x1D988C), and the materials of a model (0x19E400, 0x5E0E30, 0x5860A4, 0x5863D0), which here are a list of names and colors.
Not run: how much of her life the Queen says is gone by her stages (0x31D754).
Run by the test ledger (docs/testing.md), which sets MSR_PROGRAM."""
import collections
import os
import random
import struct
import subprocess

import queen_combos
from queen_combos import bits, byte, call, host, name_at, now, put, stand_in, text_in, uc, word

NAMES = [f"MP_OmegaMtl00_0{i}" for i in range(8)] + [f"MP_OmegaMtl00_{i}" for i in range(1, 8)]
BOSS, QUEEN, LAST = 0x6CF048, 0x6D0918, 0x76F228
found = collections.Counter()


def words(at, count):
    return struct.unpack(f"<{count}I", uc.mem_read(at, 4 * count))


def hexes(them):
    return " ".join(f"{each:x}" for each in them)


def of_model():
    return now["models"][host.arg(0)]


def find():
    model, name = now["models"][host.arg(0)], name_at(host.arg(1))
    if name not in NAMES:
        raise SystemExit(f"the original asks for '{name}'")
    there = [i for i, each in enumerate(model["names"]) if each == NAMES.index(name)]
    if there:
        put(host.arg(2), there[-1])
    return int(bool(there))


def within_one(them):
    """As the original tells a color (0x1B8724)."""
    return tuple(bits(min(max(struct.unpack("<f", struct.pack("<I", each))[0], 0.0), 1.0)) for each in them)


def color():
    put(host.arg(3), *within_one(of_model()["mix"][host.arg(1), host.arg(2)]))
    return 1


def set_color():
    model, key = of_model(), (host.arg(1), host.arg(2))
    if key in model["mix"]:
        model["mix"][key] = words(host.arg(3), 4)
        model["changes"].pop(key, None)
    return 0


def change_color():
    model, key = of_model(), (host.arg(1), host.arg(2))
    if key in model["mix"]:
        model["changes"][key] = words(host.arg(3), 4), uc.reg_read(host.S0)
    return 1


def number():
    name = name_at(host.arg(1))
    if name not in now["event"]:
        raise SystemExit(f"the event is asked for '{name}'")
    if now["event"][name] is not None:
        put(host.arg(2), now["event"][name])
    return 0


def has():
    if name_at(host.arg(1)) != "Ignore Color Change":
        raise SystemExit("the action is asked for another tag")
    return now["keeps"]


stand_in(0x19E400, find)
for at, does in {0x255B68: lambda: 0, 0x256560: lambda: 0, 0x25B630: lambda: 0, 0x25B0F0: lambda: 0, 0x2E9034: lambda: 0, 0x2E7E78: lambda: 0, 0x1ED38C: has, 0x1EB828: lambda: 1, 0x1D988C: number,
                 0x5E0E30: color, 0x5860A4: set_color, 0x5863D0: change_color}.items():
    stand_in(at, does)
for at in (0x2E6F04, 0x2E7284, 0x2E941C):            # which `queen_combos` stands in for
    queen_combos.stands_no_more(at)
for at, name in {0x71F25C: "Ignore Color Change", 0x707DB4: "alphanewborn", 0x75D8EC: "Factor", 0x75D8F0: "InterpTime"}.items():
    if not word(at):
        call(0x1B2D94, at, text_in(host.SCRATCH, name.encode()))
    if name_at(at) != name:
        raise SystemExit(f"0x{at:X} is '{name_at(at)}'")


class Original:
    def __init__(self):
        make = lambda size: (at := host.allocate(size), uc.mem_write(at, bytes(size)))[0]  # noqa: E731
        self.ai, self.entity, self.other, self.samus, self.settings, self.life, self.enemy, self.plays, self.ball = (make(size) for size in (0x1794, 0x200, 0x200, 0x200, 0x10F4, 0x100, 0x100, 0x100, 0x500))
        self.updaters, self.held, self.callbacks, self.event, self.kind, self.boss, self.last, self.inside = [make(0x40) for _ in range(2)], [make(0x200) for _ in range(2)], make(0x40), make(0x10), make(0x40), make(0x100), make(0x10), make(0x10)
        for entity, updater, held in zip((self.entity, self.other), self.updaters, self.held):
            put(entity + 0x160, updater)
            put(updater + 0x30, held)
            put(held + 0xF0, held)                   # the model, and by the same number its materials
            put(held + 0x44, held)
        put(self.entity + 0x5C, self.kind)
        put(self.entity + 0x12C, self.life)
        put(self.entity + 0x138, self.enemy)
        put(self.entity + 0x16C, self.ai)
        put(self.enemy + 0x28, self.enemy)
        put(self.callbacks + 8, self.other)
        put(self.samus + 0x154, self.ball)
        put(self.event + 4, 140)
        put(self.event + 8, self.event)
        put(self.last + 8, self.entity)
        put(self.inside + 8, self.entity)
        put(self.boss + 0x90, self.last)
        put(LAST, self.boss)
        now["samus"] = self.samus
        self.newborn, self.grown = word(0x707DB4), text_in(make(0x20), b"omega")

    def models(self, given):
        given = list(given)
        for held in self.held:
            model = now["models"][held] = {"names": [], "mix": {}, "changes": {}}
            for i in range(given.pop(0)):
                model["names"].append(given.pop(0))
                for which in (1, 2):
                    model["mix"][i, which], given = tuple(given[:4]), given[4:]

    def do(self, what, *given):
        ai, own = self.ai, self.entity
        host.out.clear()
        if what == "new":
            queen, newborn, shows, flash, has_model, most, *models = given
            uc.mem_write(ai, bytes(0x1794))
            put(ai, QUEEN if queen else BOSS)
            put(ai + 8, own)
            put(ai + 0xA80, self.settings)
            put(ai + 0x98C, bits(-1))
            uc.mem_write(self.settings + 0x17A, bytes([shows]))
            put(self.kind + 0x38, self.newborn if newborn else self.grown)
            put(self.enemy + 0x64, flash)
            put(own + 0x160, self.updaters[0] if has_model else 0)
            put(own + 0x15C, self.plays)
            put(self.life + 0x34, most, most)
            self.models(models)
            now["keeps"], self.queen = 0, queen
            call(0x2E6F04, ai)
        elif what == "stands":
            life, now["keeps"], plays, inside = given
            put(self.life + 0x38, life)
            put(own + 0x15C, self.plays if plays else 0)
            put(self.ball + 0x4A8, self.inside if inside else 0)
            self.is_inside = inside
        elif what == "steps":
            call(0x2E941C, ai, floats=given)
        elif what == "flashes":
            before = word(ai + 0xA78)
            answer = call(0x319DEC if self.queen else 0x2E7228, ai, floats=given)
            found["a flash begins" if answer and word(ai + 0xA78) != before else "none"] += 1
            found["not while the ball is inside"] += self.queen and self.is_inside
            host.out.append(f"flashes {answer}\n")
        elif what == "renews":
            call(0x2E7284, ai)
        elif what == "tells":
            which, gone, seconds = given
            now["event"] = {"Factor": gone if which & 1 else None, "InterpTime": seconds if which & 2 else None}
            before = dict(now["models"][self.held[1]]["mix"])
            call(0x357854, self.callbacks, self.event)
            other = now["models"][self.held[1]]
            found["the other's colors"] += other["mix"] != before
            found["the other's fade"] += bool(other["changes"])
        host.out.append(f"is {hexes(words(ai + 0x98C, 2))} {hexes(words(ai + 0xA78, 2))} of {word(ai + 0x994)}\n")
        for whose, held in zip(("it", "the other"), self.held):
            model = now["models"][held]
            if whose == "it":
                found["fades"] += bool(model["changes"])
                found["lit"] += any(key[1] == 1 and mix[3] and not any(mix[:3]) for key, mix in model["mix"].items())
            for i in range(len(model["names"])):
                for (material, which), (to, seconds) in model["changes"].items():
                    if material == i:
                        host.out.append(f"{whose} changes {i} {which} {hexes(to)} in {seconds:x}\n")
                host.out.append(f"{whose} has {i} {hexes(model['mix'][i, 1])} {hexes(model['mix'][i, 2])}\n")
            model["changes"].clear()
        done = "".join(host.out).splitlines()
        host.out.clear()
        return done


def requests(rng):
    a = rng.choice
    u = lambda low, high: bits(rng.uniform(low, high))  # noqa: E731

    def model():
        count = rng.randrange(1, 9)
        names = [a((15, each, each, each)) for each in rng.sample(range(15), count)]
        return count, *(each for name in names for each in (name, *(a((u(0, 1), u(0, 1), u(0, 1), u(-0.5, 1.8))) for _ in range(8))))

    for turn in range(700):
        most = rng.uniform(100, 5000)
        left = most
        yield "new", a((0, 0, 1)), a((0, 0, 1)), a((0, 1, 1, 1, 1, 1)), u(0.03, 0.2), a((0, *[1] * 9)), bits(most), *model(), *model()
        for _ in range(20):
            left = max(0, min(most, a((left, left - rng.uniform(0, most / 3), left - most / 20, left + rng.uniform(0, most / 5), most / 2, most * 0.9995))))
            yield "stands", bits(left), a((0, 0, 0, 0, 1)), a((0, *[1] * 9)), a((0, 0, 1))
            what = a(("steps", "steps", "steps", "steps", "steps", "flashes", "flashes", "tells", "tells", "renews"))
            if what == "steps":
                for _ in range(rng.randrange(1, 6)):
                    yield what, bits(a((1 / 30, 1 / 30, 1 / 30, 0, 0.3)))
            elif what == "flashes":
                yield what, u(0.05, 0.3)
            elif what == "tells":
                yield what, a((0, 0, 1, 2, 3)), bits(a((-1, 0, 0.0005, 0.5, 1, 1.6, rng.random(), rng.random()))), bits(a((0, rng.uniform(0, 2))))
            else:
                yield (what,)


def main():
    ours = subprocess.Popen([os.environ["MSR_PROGRAM"]], stdin=subprocess.PIPE, stdout=subprocess.PIPE, text=True)
    now["models"], now["event"] = {}, {}
    original, asked, before = Original(), collections.Counter(), []
    for what, *given in requests(random.Random("boss_colors")):
        line = " ".join([what, *(f"{each:x}" for each in given)])
        print(line, file=ours.stdin, flush=True)
        said = []
        while (its := ours.stdout.readline()) not in (".\n", ""):
            said.append(its.rstrip("\n"))
        wanted = original.do(what, *given)
        before = [*before[-2:], line[:200]]
        if said != wanted:
            differs = [(one, other) for one, other in zip(wanted, said) if one != other]
            raise SystemExit(f"{sum(asked.values())} requests agree, after {before}:\n  the original: {differs[0][0] if differs else wanted}\n  ours:         {differs[0][1] if differs else said}")
        asked[what] += 1
    ours.stdin.close()
    if ours.wait():
        raise SystemExit(f"our program stopped with {ours.returncode}")
    if rare := [each for each in ("a flash begins", "not while the ball is inside", "the other's colors", "the other's fade", "fades", "lit") if found[each] < 50]:
        raise SystemExit(f"hardly any case of {rare}")
    print(", ".join(f"{n} {what}" for what, n in (*asked.items(), *found.items())))


if __name__ == "__main__":
    main()
