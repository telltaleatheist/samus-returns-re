#!/usr/bin/env python3
"""The Diggernaut's vortex, ours (src/game/world/diggernaut_vortex.h) against the original's: what its settings are without a file (0x51A474), with which action it begins (0x5CBFAC), what is so as the attack begins and ends (0x447788, 0x447120), what follows each time an action has
ended (0x4469D4), and its steps (0x447270 with 0x446AC4, 0x522880, 0x2A4AEC): which of her bombs and missiles it draws in, how they come to its mouth, what the bombs do there, and with what the machine takes hold of her. And what she
loses while it has her (0x3DB64C with number 158). `diggernaut_drills` has the settings.

Stood in for: what the action says (0x1ED38C), an action's start (0x1E1FF8), who is told of its end (0x3519B4, 0x353148), where a joint is (0x19DFBC: drawn), its collider by its kind (0x5B4F3C), who is there (0x19E80C), Samus asked for
in place of the ball (0x1A52D8), the hold as it is asked for (0x2BDBEC), how a missile is turned (0x1D7200), who goes into the store (0x1D71EC), a bomb as it goes off (0x2A48C4), a hit, the room for the two lists, and what the circle
touches (0x1BD84C): round things of all kinds, for which ours is asked, so that both are told of the same contacts. What the hold does is in `holds`, and how a bomb that is held waits in `diggernaut_vortex_in_play`.
Run by the test ledger (docs/testing.md), which sets MSR_PROGRAM."""
import collections
import math
import os
from pathlib import Path
import random
import subprocess
import sys

sys.path.insert(0, str(Path(__file__).resolve().parent))
import diggernaut_lasers as lasers  # noqa: E402
from diggernaut_lasers import COLLISION, LIFE_HIT, NEAREST, OTHER_PART, S0, bits, byte, diggernaut_ai, guest, now, out, real, room, uc, word  # noqa: E402

VORTEX, BOMB = 0x6DFFC4, 0x6CCA6C
TAKES, GIVES, SHAPE_IS, GOES_OFF = (LIFE_HIT + 4 * i for i in range(1, 5))   # places that nothing here runs
LEFT, MIDDLE, RIGHT = (f"grabmanicminerbotsamus{side}" for side in ("left", "mid", "right"))
NAMES = {0x732490: "absorptionvortex", 0x732494: "Manic Miner Bot Absorption Vortex", 0x732498: "C01_Mouth_SKN", 0x73249C: LEFT, 0x7324A0: MIDDLE, 0x7324A4: RIGHT, 0x733670: "fDamageManicMinerBotGrab", 0x7049F8: ""}
ACTIONS = "l2rinit", "l2r", "l2rend", "r2linit", "r2l", "r2lend"
found = collections.Counter()
more = lambda i: word(uc.reg_read(guest.arm.UC_ARM_REG_SP) + 4 * i)   # noqa: E731, of what is told on the stack


def touches():
    listener = more(0)
    if word(listener) != NEAREST or word(listener + 4) != 0 or more(1):
        raise SystemExit("another listener is told")
    met = [[int(each, 16) if i else int(each) for i, each in enumerate(said.split())] for said in lasers.send("circle", guest.arg(1))]
    middle = [real(each) for each in guest.words(listener + 0x1C8, 3)]
    met.sort(key=lambda each: math.dist([real(at) for at in each[2:5]], middle))
    guest.put(listener + 4, len(met[:8]))
    for i, touch in enumerate(met[:8]):
        guest.put(listener + 8 + 0x38 * i, word(now["colliders"][touch[0]] + 4), *touch[1:])
    return int(bool(met))


def hurts():
    hit = guest.arg(1)
    out.append(f"hurts {now['lives'][guest.arg(0)]} by {int(word(hit + 8) == now['own'])} with {word(hit + 4):x} {word(hit + 0x64):x} {guest.said(hit + 0x68)}, {int(word(hit + 0x20) != 0)} {int(word(hit + 0x54) != 0)} {word(hit + 0x24):x}"
               + "".join(f" {each:x}" for each in guest.words(hit + 0x28, 11)))
    return 1


def goes_off():
    uc.mem_write(guest.arg(0) + 0x2C4, b"\1")
    out.append(f"goes off {now['bombs'].index(guest.arg(0))}")
    return 0


def asks():
    now["asked"] = f"asks for Samus {guest.arg(1)} {guest.arg(2)} {guest.arg(3)} {guest.said(more(0)) or '-'} {more(1)}"
    return 0


def holds():
    now["hold"] = f"takes hold with {guest.said(guest.arg(1) + 8)} {int(real(word(guest.arg(1) + 0x10)))} of it {int(guest.arg(2) == now['own'] and guest.arg(0) == now['her_grab'])}"
    return 0


def turned():
    now["angles"][guest.arg(0)] = guest.words(guest.arg(1), 3)
    return 0


STANDS = {0x1BD84C: touches, LIFE_HIT: hurts, GOES_OFF: goes_off, 0x1A52D8: asks, 0x2BDBEC: holds, 0x1D7200: turned, 0x1D71EC: lambda: now["gone"].add(guest.arg(0)) or 0, TAKES: lambda: room(guest.arg(1)), GIVES: lambda: 0,
          SHAPE_IS: lambda: 2 * now["shape"], 0x5B4F3C: lambda: now["reach"] if now["shape"] and guest.said(guest.arg(1)) == "absorptionvortex" else 0, 0x258084: lambda: 0, 0x19E80C: lambda: now["target"]}
uc.hook_del(guest.HOOKS.pop(0x1FDFD0))               # what `alpha_ai` stands in for
for each, its in STANDS.items():
    if each in guest.HOOKS:
        uc.hook_del(guest.HOOKS.pop(each))
    guest.CALLED[each] = its
    guest.HOOKS[each] = uc.hook_add(guest.UC_HOOK_CODE, guest.at_call, begin=each, end=each)


class Original(diggernaut_ai.Original):
    def __init__(self):
        super().__init__()
        for at, text in NAMES.items():
            guest.new_name(at, text.encode())
        e = self.entity
        self.vortex, self.its_own, self.acts, self.tree, self.model, self.space = room(0xA8), room(0xA4), room(0x40), room(4), room(4), room(0x100)
        self.shape, self.reach, self.grab, self.her_grab, self.its_kinds, self.ball = room(0x60), room(0x90), room(0x100), room(0x100), room(0x4C), room(0x4EC)
        guest.put(pool := room(4), table := room(0x40))
        guest.put(table + 0x20, TAKES, GIVES)
        guest.put(self.vortex, VORTEX, 0, e, self.its_own, self.its_own)
        guest.put(self.vortex + 0x28, pool)
        guest.put(self.vortex + 0x68, pool)
        for i, text in enumerate(ACTIONS):
            guest.new_name(self.its_own + 0x84 + 4 * i, text.encode())
        guest.put(self.acts + 0x30, self.tree)
        guest.put(self.acts + 4, listened := room(0xC))
        guest.put(listened, 0, 1000, self.acts)
        guest.put(e + 0x15C, self.acts)
        guest.put(self.shape, table := room(0x40))
        guest.put(table + 8, SHAPE_IS)
        guest.put(self.reach + 0x74, self.shape)
        guest.put(self.grab + 0x28, self.its_kinds)
        guest.put(self.target + 0x184, self.her_grab)
        for life in (self.its_life, self.life_of_her):
            guest.put(life, table := room(0x100))
            guest.put(table + 0x8C, LIFE_HIT)
        self.bomb_table = room(0x118)
        uc.mem_write(self.bomb_table, bytes(uc.mem_read(BOMB, 0x118)))
        guest.put(self.bomb_table + 0x110, GOES_OFF)
        self.parts_of = room(0x40), room(0x40), room(0x40)      # another's, hers, and one without an entity
        for part, its in zip(self.parts_of, (room(0x200), self.target, 0)):
            guest.put(part + 8, its)
            now["is"][part] = (COLLISION,)
        self.levels = room(0x40)
        now["is"][self.levels] = (OTHER_PART,)
        guest.put(word(0x76F314) + 0x318, self.level)
        self.action, self.told = room(0xF8), room(8)
        guest.put(self.told, 1, self.action)
        now.update(joints={}, tag=None, does="relax", colliders=[], own=e, machine=self.acts, reach=self.reach, shape=1, bombs=[], missiles=[], angles={}, gone=set(), lives={self.its_life: "it", self.life_of_her: "her"},
                   her_grab=self.her_grab, target=self.target)

    @staticmethod
    def stand_at(entity, place):
        for i, each in enumerate(place):
            guest.put(entity + 0x70 + 0x10 * i, each)

    def shots(self, listed):
        """Bombs or missiles, and the chain that the level has of them."""
        made = []
        bombs = len(now["bombs"]) == 0
        node = None
        for *place, radius, stays, over in listed:
            its, entity = room(0x370), room(0x200)
            guest.put(its, self.bomb_table if bombs else 0)
            guest.put(its + 8, entity)
            self.stand_at(entity, place)
            guest.put(entity + 0xC0, radius)
            uc.mem_write(its + (0x2B0 if bombs else 0x36C), bytes([stays]))
            uc.mem_write(its + (0x2C4 if bombs else 0x35C), bytes([over]))
            guest.put(at := room(8), its, 0)
            guest.put(self.level + (0x210 if bombs else 0x250) if node is None else node + 4, at)
            node = at
            made.append(its)
        return made

    def says(self):
        for i, its in enumerate(now["bombs"]):
            e = word(its + 8)
            out.append(f"bomb {i} {word(e + 0x70):x} {word(e + 0x80):x} {word(e + 0x90):x} {byte(e + 0xF8)} {byte(its + 0x2B0)} {byte(its + 0x2C4)}")
            uc.mem_write(e + 0xF8, b"\0")
        for i, its in enumerate(now["missiles"]):
            e = word(its + 8)
            out.append(f"missile {i} {word(e + 0x70):x} {word(e + 0x80):x} {word(e + 0x90):x}" + "".join(f" {each:x}" for each in now["angles"].get(e, (0, 0, 0))) + f" {byte(e + 0xF8)} {byte(its + 0x36C)} {int(e in now['gone'])}")
            uc.mem_write(e + 0xF8, b"\0")
        both = []
        for offset, all_of in ((0x20, now["bombs"]), (0x60, now["missiles"])):
            its, node = "", word(self.vortex + offset)
            while node:
                its += f" {all_of.index(word(node))}"
                node = word(node + 4)
            both.append(its)
        out.append("draws" + ",".join(both))

    def do(self, what, *given):
        its, e = self.vortex, self.entity
        if what == "new":
            guest.call(0x51A474, guest.ALLOCATOR)
            made = uc.reg_read(guest.R[0])
            out.append(" ".join(guest.said(made + 0x84 + 4 * i) for i in range(6)) + f" {word(made + 0x9C)} {word(made + 0xA0):x}")
        elif what == "settings":
            guest.put(self.its_own + 0x9C, *given)
        elif what == "shots":
            count = given[0]
            six = lambda values: list(zip(*[iter(values)] * 6))   # noqa: E731
            now.update(bombs=[], missiles=[], angles={}, gone=set())
            guest.put(self.level + 0x210, 0)
            guest.put(self.level + 0x250, 0)
            made = self.shots(six(given[1:1 + 6 * count]))
            now["bombs"] = made or [0]                   # so that what comes next is missiles
            now["missiles"] = self.shots(six(given[2 + 6 * count:]))
            now["bombs"] = made
        elif what == "around":
            draws, there, how, level, model, now["shape"], colliders, grab = given[:8]
            now["tag"] = (self.tree, NAMES[0x732494]) if draws else None
            now["target"] = self.target if there else 0
            guest.put(self.target + 0x154, self.ball if how else 0)
            uc.mem_write(self.ball + 0x284, bytes([how]))
            guest.put(self.level + 0x4D8, self.space if level else 0)
            guest.put(e + 0x160, self.model if model else 0)
            guest.put(e + 0x1A0, self.parts if colliders else 0)
            guest.put(e + 0x184, self.grab if grab else 0)
            x, y, z, radius, aside = given[8:13]
            one = bits(1)
            guest.put(self.reach + 0x34, one, 0, 0, x, 0, one, 0, y, 0, 0, one, z, 0, 0, 0, one)
            guest.put(self.shape + 0x4C, radius)
            guest.put(self.shape + 4, one, 0, 0, aside, 0, one, 0, 0, 0, 0, one, 0, 0, 0, 0, one)
            self.stand_at(e, given[13:16])
            self.stand_at(self.target, given[16:19])
            now["joints"][self.model, "C01_Mouth_SKN"] = (*given[19:], 0, 0, 0, one)
        elif what == "kinds":
            last = self.its_kinds + 0x38
            guest.put(last, 0)
            for i, text in enumerate(given[1:]):
                guest.put(last, kind := room(0x70))
                guest.new_name(kind + 8, text.encode())
                guest.put(kind + 0x10, bits(i + 1.0))
                last = kind + 0x6C
        elif what == "things":
            now["colliders"] = []
            for whose, *_ in zip(*[iter(given[1:])] * 5):
                handle, one = room(0xC), room(0x90)
                guest.put(handle, 0, 1000, one)
                guest.put(one + 4, handle, 0 if whose == 0 else self.levels if whose == 1 else self.parts_of[whose - 2])
                now["colliders"].append(one)
        elif what == "side":
            self.stand_at(e, given[:3])
            now["target"] = self.target if given[3] else 0
            self.stand_at(self.target, given[4:])
            guest.call(0x5CBFAC, self.its_own, e)
            out.append(guest.said(uc.reg_read(guest.R[0])))
        elif what == "begins":
            guest.put(its + 0x14, 7)
            guest.call(0x447788, its)
            out[:] = [f"listens {int(word(its + 0xA4) != 0)}, {word(its + 0x14)}"]
            self.says()
        elif what == "ended":
            guest.new_name(self.action + 0x20, given[0].encode())
            guest.put(its + 0x14, given[1])
            guest.call(0x4469D4, its, self.told)
            out.append(f"stays {uc.reg_read(guest.R[0]) & 0xFF}, {word(its + 0x14)}")
        elif what == "goes_off_itself":
            if given[0] < len(now["bombs"]):
                uc.mem_write(now["bombs"][given[0]] + 0x2C4, b"\1")
        elif what == "step":
            guest.put(e + 0x12C, self.its_life if given[1] else 0)
            for i, bomb in enumerate(now["bombs"]):
                guest.call(0x20EE08, bomb + 0x204)
                guest.put(bomb + 0x204 + 4, bits(i + 10.0))
                guest.put(bomb + 0x204 + 0x64, now["bomb"])
            now.update(asked="", hold="")
            uc.reg_write(S0, given[0])
            guest.call(0x447270, its)
            out[:] = [each for each in out if not each.startswith("faces")]   # `attack` says it, too
            self.says()
            out.extend(each for each in (now["asked"], now["hold"]) if each)
        elif what == "ends":
            guest.call(0x447120, its)
            out[:] = [f"{each}" for each in out if each != "no longer"] + [f"listens {int(word(its + 0xA4) != 0)}"]
            self.says()
        elif what == "grabbed":
            now["target"] = self.target if given[0] else 0
            guest.put(self.target + 0x12C, self.life_of_her if given[1] else 0)
            guest.put(0x78E4AC + 0x1A0, given[2])
            guest.call(0x3DB64C, self.its, 158, 0)
        done = out[:]
        out.clear()
        return done


def requests(rng):
    a, own = rng.choice, random.Random(rng.getstate()[1][0])
    most = lambda yes=8: int(rng.random() * 100 < 100 - yes)   # noqa: E731

    def joint():
        if rng.random() < 0.1:
            return [bits(rng.uniform(-1.5, 1.5)) if i % 4 < 3 else bits(rng.uniform(-500, 500)) for i in range(12)]
        angle, tilt, size = rng.uniform(-4, 4), a((0, 0, rng.uniform(-1, 1))), a((1, 1, 1.2))
        s, c, st, ct = math.sin(angle) * size, math.cos(angle) * size, math.sin(tilt), math.cos(tilt)
        rows = (c * ct, -s, c * st), (s * ct, c, s * st), (-st * size, 0, ct * size)
        return [bits(each) for row in rows for each in (*row, rng.uniform(-150, 150))]

    yield ("new",)
    for _ in range(40):
        yield "settings", rng.randrange(1, 5), bits(a((800, 800, rng.uniform(100, 3000))))
        yield "kinds", (count := a((0, 1, 3, 3, 3, 3, 4, 5))), *([LEFT, MIDDLE, RIGHT] if count == 3 else [a((LEFT, MIDDLE, RIGHT, "other")) for _ in range(count)])
        yield "side", *(bits(rng.uniform(-900, 900)) for _ in range(3)), most(), *(bits(rng.uniform(-900, 900)) for _ in range(3))
        shots = lambda count, spread: [each for _ in range(count) for each in (*(bits(rng.uniform(-spread, spread)) for _ in range(2)), bits(a((0, rng.uniform(-40, 40)))), bits(rng.uniform(5, 60)), int(rng.random() < 0.1), int(rng.random() < 0.1))]   # noqa: E731, B023
        spread = a((250, 600))
        yield "shots", (bombs := a((0, 1, 2, 5))), *shots(bombs, spread), (missiles := a((0, 1, 2, 5))), *shots(missiles, spread)
        yield ("begins",)
        for _ in range(3):
            whose = [a((0, 1, 2, 3, 3, 3, 4)) for _ in range(rng.randrange(12))]
            yield "things", len(whose), *(each for one in whose for each in (one, a((0x20, 0x20, 0x20, 0x20, 0x10, 0x30, 1)), bits(rng.uniform(-700, 700)), bits(rng.uniform(-700, 700)), bits(rng.uniform(20, 200))))
            x = rng.uniform(-900, 900)
            yield ("around", most(25), most(), a((0, 0, 0, 1, 1, 2, 4, 5)), most(4), most(4), a((1, 1, 1, 1, 1, 1, 1, 1, 0, 2)), most(4), most(4), *(bits(rng.uniform(-200, 200)) for _ in range(2)), bits(a((0, 30))), bits(rng.uniform(50, 400)), bits(a((0, 0, rng.uniform(-200, 200)))),
                   bits(x), bits(rng.uniform(-300, 300)), 0, bits(x + a((400, -400, 0, rng.uniform(-900, 900), rng.uniform(-900, 900)))), bits(rng.uniform(-300, 300)), 0, *joint())
            for _ in range(rng.randrange(1, 9)):
                if own.random() < 0.15:              # a bomb of hers on its way
                    yield "goes_off_itself", own.randrange(3)
                yield "step", bits(a((1 / 60, 1 / 30, 1 / 30, rng.uniform(0.001, 0.1)))), most()
        for _ in range(2):
            yield "ended", a((*ACTIONS, "l2r", "l2r", "r2l", "r2l", "relax")), rng.randrange(5)
        yield ("ends",)
        yield "grabbed", most(), most(), bits(rng.uniform(1, 200))


def main():
    rng = random.Random("diggernaut_vortex")
    lasers.ours = subprocess.Popen([os.environ["MSR_PROGRAM"]], stdin=subprocess.PIPE, stdout=subprocess.PIPE, text=True)
    now["bomb"] = 0x10
    count = 0
    for _ in range(12):
        theirs = Original()
        for line in requests(rng):
            if line[0] in ("settings", "kinds", "shots", "around", "things", "goes_off_itself"):   # ours has them first: it is asked what the circle touches
                lasers.send(*line)
                theirs.do(*line)
                continue
            wanted, got = theirs.do(*line), lasers.send(*line)
            count += 1
            draws = next((each.split(",") for each in wanted if each.startswith("draws")), ("draws", ""))
            found.update([line[0]] + ["draws bombs"] * (draws[0] != "draws" and line[0] == "step") + ["draws missiles"] * (draws[1] != "" and line[0] == "step")
                         + [each if each.startswith("machine plays") or each in ACTIONS else " ".join(each.split()[:4 if each.startswith("takes") else 2]) for each in wanted if each.split()[0] in ("machine", "stays", "hurts", "goes", "asks", "takes", *ACTIONS)]
                         + ["missile gone"] * any(each.startswith("missile") and each.endswith(" 1") for each in wanted))
            if wanted != got:
                wrong = next((n for n, (one, two) in enumerate(zip(wanted, got)) if one != two), min(len(wanted), len(got)))
                raise SystemExit(f"request {count}: {line}, line {wrong}\n  original " + "\n           ".join(wanted[max(0, wrong - 2):wrong + 3]) + "\n  ours     " + "\n           ".join(got[max(0, wrong - 2):wrong + 3]))
    print(dict(found)) if os.environ.get("MSR_SAY") else None
    for case in ("draws bombs", "draws missiles", "missile gone", "hurts it", "hurts her", "asks for", *(f"takes hold with {each}" for each in (LEFT, MIDDLE, RIGHT)), "stays 0,", "stays 1,", "l2rinit", "r2linit",
                 *(f"machine plays {each}" for each in ("l2r", "r2l", "l2rend", "r2lend"))):
        if not sum(often for each, often in found.items() if each == case or each.startswith(case + " ")) >= 20:
            raise SystemExit(f"hardly any case of {case}")
    print(f"{count} requests alike")


if __name__ == "__main__":
    main()
