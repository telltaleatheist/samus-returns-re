#!/usr/bin/env python3
"""The Diggernaut's lasers, ours (src/game/world/diggernaut_lasers.h) against the original's. Those that go round: what is so as the attack begins and ends (0x43C8DC, 0x43B638), what follows each time an action has ended (0x43BE74), and a
step (0x43C3EC with 0x43B7E0, 0x43BF18, 0x43BCE0, 0x43BE08, 0x43B6E0, 0x246584): where each laser ends, whom it hurts and with what, and where which effect is shown, how it is turned and how bright. The eight at once: a step (0x5179C8 with
0x517630, 0x517E44), as it begins to show them (0x51791C), what follows as an action of the lasers' actor ends (0x419948, 0x51781C), and the end (0x51799C). `diggernaut_drills` has the settings and with which action they begin.

Stood in for: what the actions say and which plays (0x1ED38C, 0x19E888), an action's start (0x1E1FF8), who is told of its end (0x3519B4, 0x353148), where a joint is (0x19DFBC: drawn), effects by their names, their switches and what they are
told (0x26A488, 0x1C5C40, 0x17FF4C, 0x1B7394, 0x57D9B0, 0x57D998, 0x57D548, 0x57D530, 0x57FBDC, 0x5801CC), her life, the damage (0x3D2264), who goes into the store (0x1D71EC), and what a line meets (0x20B438): round things of all kinds, for
which ours is asked, so that both are told of the same contacts; the nearest eight are kept in the order of the original's listener (0x6BA710), which isn't run. The actor of the eight is made in `diggernaut_lasers_in_play`.
Run by the test ledger (docs/testing.md), which sets MSR_PROGRAM."""
import collections
import math
import os
from pathlib import Path
import random
import subprocess
import sys

sys.path.insert(0, str(Path(__file__).resolve().parent))
import diggernaut_ai  # noqa: E402
from diggernaut_ai import COLLISION, attack_choice, bits, byte, guest, now, out, real, room, uc, word  # noqa: E402

S0 = attack_choice.S0
NEAREST, TURNING, PIERCING, TELLS, LASER_ATTACK, OTHER_PART = 0x6E76D4, 0x6DF7F8, 0x6E0394, 0x6DD448, 0x78775C, 0x79BF74
LIFE_HIT = 0x5A305C                                  # a place that nothing here runs
row = lambda at, names: {at + 4 * i: name for i, name in enumerate(names)}   # noqa: E731
JOINTS = [f"C0{i + 1}_Laser_SKN" for i in range(8)]
LASERS, POINTERS = [f"laser0{i}" for i in range(8)], [f"pointer0{i}" for i in range(8)]
OTHERS = [f"{name}0{i}" for name in ("particleLaser", "Impact", "trail") for i in range(3)]
FIRST, THEN, LAST = "attackpiercinglaserxinit", "attackpiercinglaserx", "attackpiercinglaserxend"
NAMES = {0x732FD8: "C02_HeadRing_SKN", 0x732FDC: "Manic Miner Bot Laser", 0x732FE0: "fDamageManicMinerBotRotatingLaser", 0x732A20: "C02_HeadRing_SKN", 0x732A24: FIRST, 0x732A28: THEN, 0x732A2C: LAST, 0x708904: "Modify Collider State",
         **row(0x787AB8, LASERS[:3]), **row(0x787AC4, OTHERS), **row(0x787874, JOINTS), **row(0x787894, LASERS), **row(0x7878B4, LASERS), **row(0x7878D4, POINTERS)}
THOUSANDTH = real(bits(0.001))
found = collections.Counter()
ours = None


def send(*line):
    print(*(each if isinstance(each, str) else f"{each:x}" for each in line), file=ours.stdin, flush=True)
    said = []
    while (its := ours.stdout.readline()) not in (".\n", ""):
        said.append(its.rstrip("\n"))
    return said


class Effect:
    def __init__(self, is_model):
        self.at, self.is_model = room(0x1D8), is_model
        guest.put(self.at + 8, (5 if is_model else 6) << 24)
        self.on = self.emits = self.ends = 0
        self.place = self.angles = self.scale = (0, 0, 0)
        if is_model:
            self.scale = (bits(1),) * 3

    def switch(self, on):
        if self.on != on:
            self.on, self.ends = on, 0
        uc.mem_write(self.at + 0xE5, bytes([self.on]))

    def end_after_last(self):
        self.ends |= self.on

    def says(self, name):
        words = lambda three: "".join(f" {each:x}" for each in three)   # noqa: E731
        return f"{name} {self.on}{words(self.place)}{words(self.angles)}" + (f" {word(self.at + 0xF4):x}{words(self.scale)}" if self.is_model else f" {self.emits} {self.ends}")


def named():
    return now["shown"][guest.arg(0)].get(guest.said(guest.arg(1)))


def enable():
    if (its := named()):
        its.switch(guest.arg(2) & 1)
        its.emits |= guest.arg(3) & 1                # begun anew
    return 0


def activate():
    if (its := named()):
        its.emits = guest.arg(2) & 1
        if its.emits:
            its.switch(1)
        if guest.arg(3) & 1:
            its.end_after_last()
    return 0


def of(at):
    return next((each for one in now["shown"].values() for each in one.values() if each.at == at), None)


def is_off(kept, given):
    """What an effect is told is dropped if it's all within a thousandth of what is so, as in the original (0x6C85A0)."""
    return real(bits(kept - THOUSANDTH)) > given or real(bits(kept + THOUSANDTH)) < given


def told(what, offset=0):
    def tells():
        if (its := of(guest.arg(0) - offset)):       # a kind that isn't there is told nothing
            given = guest.words(guest.arg(1), 3)
            if any(is_off(real(one), real(other)) for one, other in zip(getattr(its, what), given)):
                setattr(its, what, given)
        return 0
    return tells


def alpha():
    guest.put(guest.arg(0) - 0x14 + 0xF4, uc.reg_read(S0))
    return 0


def ends_after():
    if (its := of(guest.arg(0) - 0x14)):
        its.end_after_last()
    return 0


def joint():
    given = now["joints"].get((guest.arg(0), guest.said(guest.arg(1))))
    if given:
        guest.put(guest.arg(2), *given)
    return int(given is not None)


def plays():
    who = "machine" if guest.arg(0) == now["machine"] else "laser"
    out.append(f"{who} plays {guest.said(guest.arg(1))} {uc.reg_read(S0):x} {guest.arg(2):x}")
    return 1


def meets():
    listener, line = guest.arg(3), guest.words(guest.arg(2), 6)
    if word(listener) != NEAREST or word(listener + 4) != 0:
        raise SystemExit("another listener is told")
    touches = [[int(each, 16) if i else int(each) for i, each in enumerate(said.split())] for said in send("line", guest.arg(1), *line)]
    x, y = (real(each) for each in guest.words(listener + 0x1C8, 2))
    touches.sort(key=lambda each: math.hypot(real(each[2]) - x, real(each[3]) - y))
    guest.put(listener + 4, len(touches[:8]))
    for i, touch in enumerate(touches[:8]):
        guest.put(listener + 8 + 0x38 * i, word(now["colliders"][touch[0]] + 4), *touch[1:])
    return int(bool(touches))


def hurts():
    hit = guest.arg(1)
    number = lambda at: now["colliders"].index(at) if at in now["colliders"] else -1   # noqa: E731
    out.append(f"hurts by {int(word(hit + 8) == now['own'])} with {word(hit + 4):x} {word(hit + 0x64):x} {guest.said(hit + 0x68)}, {number(word(hit + 0x20))} {number(word(hit + 0x54))} {word(hit + 0x24):x}"
               + "".join(f" {each:x}" for each in guest.words(hit + 0x28, 11)))
    return now["comes"]


def damage():
    if guest.text_at(guest.arg(0)).decode() != "fDamageManicMinerBotRotatingLaser":
        raise SystemExit("another damage is asked for")
    uc.reg_write(S0, now["damage"])
    return 0


STANDS = {0x1ED38C: lambda: int(now["tag"] == (guest.arg(0), guest.said(guest.arg(1)))), 0x19E888: lambda: int(guest.said(guest.arg(1)) == now["does"]), 0x1E1FF8: plays,
          0x3519B4: lambda: out.append("listens") or 0, 0x353148: lambda: out.append("no longer") or 0, 0x19DFBC: joint, 0x26A488: lambda: its.at if (its := named()) else 0, 0x1C5C40: enable, 0x17FF4C: activate,
          0x1B7394: ends_after, 0x57D9B0: told("place"), 0x57D548: told("place"), 0x57D998: told("angles"), 0x57D530: told("angles"), 0x57FBDC: alpha, 0x5801CC: told("scale", 0x14), 0x3D2264: damage, 0x20B438: meets,
          LIFE_HIT: hurts, 0x1D71EC: lambda: out.append("the laser goes") or 0, 0x19E80C: lambda: now["target"]}
for each, its in STANDS.items():
    if each in guest.HOOKS:
        uc.hook_del(guest.HOOKS.pop(each))
    guest.CALLED[each] = its
    guest.HOOKS[each] = uc.hook_add(guest.UC_HOOK_CODE, guest.at_call, begin=each, end=each)


class Original(diggernaut_ai.Original):
    def __init__(self, without, without_too, harm):
        super().__init__()
        for at, text in NAMES.items():
            guest.new_name(at, text.encode())
        e = self.entity
        self.turning, self.piercing, self.tells = room(0x50), room(0x30), room(0x48)
        self.turns, self.pierces, self.laser, self.handle, self.space = room(0x9C), room(0x88), room(0x200), room(0xC), room(0x100)
        self.models, self.effects, trees, self.acts = (room(4), room(4)), (room(4), room(4)), (room(4), room(4)), (room(0x40), room(0x40))
        guest.new_name(self.turns + 0x84, b"turns")
        guest.new_name(self.turns + 0x88, b"ends")
        guest.new_name(self.pierces + 0x84, b"piercingends")
        guest.put(self.turning, TURNING, 0, e, self.turns, self.turns)
        guest.put(self.piercing, PIERCING, 0, e, self.pierces, 0)
        guest.put(self.piercing + 0x24, self.pierces)
        guest.put(self.tells, TELLS, 0, self.laser)
        self.its_handle = room(0xC)
        guest.put(self.handle, 0, 1000, self.laser)
        guest.put(self.its_handle, 0, 1000, e)
        for i, (at, act) in enumerate(zip((e, self.laser), self.acts)):
            guest.put(act + 0x30, trees[i])
            guest.put(act + 4, listened := room(0xC))
            guest.put(listened, 0, 1000, act)
            guest.put(at + 0x15C, act, self.models[i])
            guest.put(at + 0x194, self.effects[i])
        self.trees = trees
        kinds = {}
        for at, names, missing in ((self.effects[0], LASERS + OTHERS, without), (self.effects[1], LASERS + POINTERS, without_too)):
            models = 8 if at == self.effects[0] else 0
            kinds[at] = {name: Effect(i < models) for i, name in enumerate(names) if i < models or not missing >> i & 1}
        guest.put(self.life_of_her, table := room(0x100))
        guest.put(table + 0x8C, LIFE_HIT)
        self.parts_of = room(0x40), room(0x40), room(0x40)      # another's, hers, and one without an entity
        for part, its in zip(self.parts_of, (room(0x200), self.target, 0)):
            guest.put(part + 8, its)
            now["is"][part] = (COLLISION,)
        self.levels = room(0x40)
        now["is"][self.levels] = (OTHER_PART,)
        self.other_attack = room(0x40)
        now["is"][self.piercing] = (LASER_ATTACK,)
        guest.put(word(0x76F314) + 0x318, self.level)
        now.update(shown=kinds, joints={}, tag=None, does="", comes=0, damage=harm, colliders=[], own=e, machine=self.acts[0])

    def shows(self, which):
        for name in LASERS + (OTHERS if which == 0 else POINTERS):
            if (its := now["shown"][self.effects[which]].get(name)):
                out.append(its.says(name))

    def listens(self):
        return int(word(self.turning + 0x34) != 0)

    def put_flag(self, at, on):
        uc.mem_write(at, bytes([on]))

    def joints(self, given, which=0):
        names = ["C02_HeadRing_SKN"] if which == 0 else JOINTS
        for i, name in enumerate(names):
            now["joints"][self.models[which], name] = (*given[12 * i:12 * i + 12], 0, 0, 0, bits(1))

    def do(self, what, *given):
        its = self.turning
        if what == "settings":
            guest.put(self.turns + 0x94, *given)
        elif what == "around":
            tag, turns, level, model, there, lives, state, going, now["comes"] = given[:9]
            now["tag"] = (self.trees[0], "Manic Miner Bot Laser") if tag else None
            now["does"] = "turns" if turns else "relax"
            guest.put(self.level + 0x4D8, self.space if level else 0)
            guest.put(self.entity + 0x160, self.models[0] if model else 0)
            now["target"] = self.target if there else 0
            guest.put(self.target + 0x12C, self.life_of_her if lives else 0)
            self.put_flag(self.life_of_her + 0x51, state)
            self.put_flag(self.target + 0x40, going)
            self.joints(given[9:])
        elif what == "things":
            now["colliders"] = []
            for whose, *_ in zip(*[iter(given[1:])] * 4):
                handle, one = room(0xC), room(0x90)
                guest.put(handle, 0, 1000, one)
                guest.put(one + 4, handle, 0 if whose == 0 else self.levels if whose == 1 else self.parts_of[whose - 2])
                now["colliders"].append(one)
        elif what == "begins":
            guest.put(its + 0x1C, 7)
            self.put_flag(its + 0x18, given[0])
            guest.call(0x43C8DC, its)
            out[:] = [f"listens {self.listens()}, {word(its + 0x1C)} {byte(its + 0x18)}"]
            self.shows(0)
        elif what == "ends":
            self.put_flag(its + 0x18, given[0])
            guest.call(0x43B638, its)
            out[:] = [f"listens {self.listens()}, {byte(its + 0x18)}"]
            self.shows(0)
        elif what == "ended":
            guest.new_name(self.its_handle_name() + 0x20, given[0].encode())
            guest.put(its + 0x1C, given[1])
            guest.call(0x43BE74, its, self.ended())
            out.append(f"stays {uc.reg_read(guest.R[0]) & 0xFF}, {word(its + 0x1C)}")
        elif what == "step":
            uc.reg_write(S0, bits(1 / 30))
            guest.call(0x43C3EC, its)
            out.append(f"shoots {byte(its + 0x18)}")
            self.shows(0)
        elif what == "pierces":
            its = self.piercing
            shows, burns, tag, there = given[:4]
            self.put_flag(its + 0x2C, shows)
            self.put_flag(its + 0x2D, burns)
            now["tag"] = (self.trees[1], "Modify Collider State") if tag else None
            guest.put(its + 0x28, self.handle if there else 0)
            guest.put(self.entity + 0x160, self.models[0])
            self.joints(given[4:16])
            self.joints(given[16:], 1)
            guest.call(0x5179C8, its)
            out.append(f"shows {byte(its + 0x2C)} burns {byte(its + 0x2D)}")
            self.shows(0)
            self.shows(1)
        elif what == "points":
            guest.put(self.piercing + 0x28, self.handle)
            self.put_flag(self.piercing + 0x2C, 0)
            guest.call(0x51791C, self.piercing)
            out.append(f"shows {byte(self.piercing + 0x2C)}")
            self.shows(1)
        elif what == "tells":
            guest.new_name(self.its_handle_name() + 0x20, given[0].encode())
            guest.put(self.piercing + 0x28, self.handle if given[1] else 0)
            guest.put(self.entity + 0x190, self.part)
            guest.put(self.part + 0xD0, (0, self.piercing, self.other_attack)[given[2]])
            guest.put(self.tells + 0x34, self.its_handle if given[3] else 0)
            guest.call(0x419948, self.tells, self.ended())
            stays, goes = uc.reg_read(guest.R[0]) & 0xFF, "the laser goes" in out
            out[:] = [each for each in out if each != "the laser goes"] + [f"stays {stays}"] + ["the laser goes"] * goes
        elif what == "over":
            guest.put(self.piercing + 0x28, self.handle if given[0] else 0)
            guest.call(0x51799C, self.piercing)
            out[:] = [each for each in out if each != "no longer"]
        done = out[:]
        out.clear()
        return done

    def its_handle_name(self):
        if not hasattr(self, "action"):
            self.action, self.told = room(0xF8), room(8)
            guest.put(self.told, 1, self.action)
        return self.action

    def ended(self):
        return self.told


def requests(rng):
    a, near = rng.choice, lambda: bits(rng.uniform(-900, 900))

    def joint(x=None, y=None):
        """Turned any way, and mostly about the way it is seen."""
        if rng.random() < 0.1:
            return [bits(rng.uniform(-1.5, 1.5)) if i % 4 < 3 else near() for i in range(12)]
        angle, size = a((rng.uniform(-4, 4), a((-1, 1, 2, 0)) * math.pi / 2)), a((1, 1, 1.2))
        s, c = math.sin(angle) * size, math.cos(angle) * size
        at = [near() if x is None else bits(x), near() if y is None else bits(y), near()]
        rows = a((((c, -s, 0), (s, c, 0), (0, 0, size)), ((0, c, -s), (0, s, c), (size, 0, 0))))
        return [each for i in range(3) for each in (*map(bits, rows[i]), at[i])]

    for _ in range(60):
        yield "settings", rng.randrange(1, 5), a((1, 1, 2, 2, 2, 3))
        yield "begins", a((0, 1))
        for _ in range(8):
            yield ("around", a((0, 1, 1, 1, 1)), a((0, 1, 1)), a((0, 1, 1, 1, 1, 1)), a((0, 1, 1, 1, 1, 1)), a((0, 1, 1, 1, 1)), a((0, 1, 1, 1, 1)), a((0, 1, 1, 1, 2)), a((0, 0, 0, 0, 1)), a((0, 0, 1, 1, 2)),
                   *joint(rng.uniform(-200, 200), rng.uniform(-200, 200)))
            whose = [a((0, 1, 1, 2, 3, 3, 3, 3, 4)) for _ in range(rng.randrange(14))]
            yield "things", len(whose), *(each for one in whose for each in (one, bits(rng.uniform(-2500, 2500)), bits(rng.uniform(-2500, 2500)), bits(rng.uniform(100, 900))))
            yield ("step",)
        yield "ended", a(("turns", "turns", "turns", "ends", "relax")), rng.randrange(5)
        yield "ends", a((0, 1))
        yield ("points",)
        for _ in range(4):
            yield "pierces", a((0, 1)), a((0, 1)), a((0, 1)), a((0, 1, 1, 1)), *joint(), *(each for _ in range(8) for each in joint())
        for _ in range(4):
            yield "tells", a((FIRST, THEN, LAST, "relax")), a((0, 1, 1, 1, 1)), a((0, 1, 1, 1, 1, 1, 2)), a((0, 1, 1, 1, 1, 1))
        yield "over", a((0, 1))


def main():
    global ours
    rng = random.Random("diggernaut_lasers")
    ours = subprocess.Popen([os.environ["MSR_PROGRAM"]], stdin=subprocess.PIPE, stdout=subprocess.PIPE, text=True)
    count = 0
    for i in range(12):
        without = (rng.randrange(1 << 17) if i % 4 == 0 else 0, rng.randrange(1 << 16) if i % 4 == 0 else 0)
        harm = bits(rng.uniform(1, 200))
        theirs = Original(*without, harm)
        send("new", *without, harm)
        for line in requests(rng):
            if line[0] in ("settings", "around", "things"):   # ours has them first: it is asked what lines meet
                send(*line)
                theirs.do(*line)
                continue
            wanted, got = theirs.do(*line), send(*line)
            count += 1
            shoots = line[0] == "step" and wanted and "shoots 1" in wanted
            hits = sum(each.startswith("hurts") for each in wanted)
            found.update([line[0], f"hurts {min(hits, 2)}"] + ["shoots"] * shoots + [" ".join(each.split()[:3]) for each in wanted if " plays " in each or each.startswith("stays") or each == "the laser goes"]
                         + [f"{each.split()[0]} seen" for each in wanted if line[0] == "step" and each.split()[0] in LASERS[:3] + OTHERS and each.split()[1] == "1"])
            if wanted != got:
                wrong = next((n for n, (one, two) in enumerate(zip(wanted, got)) if one != two), min(len(wanted), len(got)))
                raise SystemExit(f"request {count}: {line}, line {wrong}\n  original " + "\n           ".join(wanted[max(0, wrong - 2):wrong + 3]) + "\n  ours     " + "\n           ".join(got[max(0, wrong - 2):wrong + 3]))
    for case in ("hurts 1", "hurts 2", "shoots", "machine plays turns", "machine plays ends", f"laser plays {THEN}", f"laser plays {LAST}", "machine plays piercingends", "the laser goes", "stays 0", "stays 1",
                 *(f"{each} seen" for each in LASERS[:3] + OTHERS)):
        if not any(each.startswith(case) and often >= 20 for each, often in found.items()):
            raise SystemExit(f"hardly any case of {case}: {found[case]}")
    print(f"{count} requests alike")


if __name__ == "__main__":
    main()
