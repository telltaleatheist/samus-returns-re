#!/usr/bin/env python3
"""In which order the Metroid Queen attacks, ours (src/game/world/queen_combos.h, queen_ai.h) against the original's: the combos that her script makes (0x319CC0, with 0x31965C, 0x319E48 and the
fields of a combo and of its attacks), by scripts made up here and by the one of your own dump (MSR_DUMP); which attack comes next in each of her stages (0x31BE2C); and what the end of an attack (0x3197DC), one that is
given up (0x31AB24), a hit of Samus (0x31A56C), time (0x31DF5C), a new start (0x31A994) and the end of the fight (0x31AB9C) make of it.

Stood in for: what the parents of her AI do at each of these, her states (0x31D070), who her target is (0x19E80C) and how many Power Bombs (0x1C895C), the kind of the part that hit (0x5B4BCC), what an action has (0x1ED38C),
and random numbers (0x103580: drawn). Of a hit only that a combo hears of it is ours yet. Below her script is what tests/script/script_calls.py says.
Run by the test ledger (docs/testing.md), which sets MSR_PROGRAM."""
import collections
import os
from pathlib import Path
import random
import struct
import subprocess
import sys

ROOT = Path(__file__).resolve().parents[2]
sys.path[:0] = [str(ROOT / "tests" / "script"), str(ROOT / "tools")]
import script_calls as host  # noqa: E402
import packs  # noqa: E402
from script_calls import S0, allocate, arg, call, put, text_at, text_in, uc, word  # noqa: E402

SCRIPT = "actors/characters/queen/scripts/queen.lc"
# The attacks as her list has them: where, and the name for a script.
ATTACKS = dict(zip((0xAC4, 0xADC, 0xB7C, 0xC1C, 0xCBC, 0xD5C, 0xDFC, 0xE9C, 0xEB0, 0xEC8, 0xEE0, 0xF3C, 0xF54, 0xF6C, 0xF84, 0xFA0, 0x1040, 0x10E0, 0x1180, 0x1220, 0x12C0, 0x12D8, 0x12F0, 0x1390, 0x1430), (
    "Crushing", "PlasmaArcFloor", "PlasmaArcFloor2Wall", "PlasmaArcCeiling", "PlasmaArcCeiling2Wall", "PlasmaArcWallUp", "PlasmaArcWallDown", "PlasmaBalls", "ShakingJump", "ShakingJumpCeiling", "Roar", "ShortAssault",
    "WalkFront", "WalkBack", "Nothing", "PlasmaArcFloorSingle", "PlasmaArcCeilingSingle", "PlasmaArcWallUpSingle", "PlasmaArcWallDownSingle", "PlasmaArcCeiling2WallSingle", "ShortAssaultAbuse", "CrushingAbuse",
    "PlasmaArcFloor2Wall_FloorDisappear", "PlasmaArcCeiling2Wall_CeilingDisappear", "PlasmaArcFloorSlow")))
NAMES, PLACES, NOTHING = list(ATTACKS.values()), list(ATTACKS), 14
now, found = {"random": [], "bombs": 0, "real": False}, collections.Counter()


def bits(value):
    return struct.unpack("<I", struct.pack("<f", value))[0]


def byte(at):
    return uc.mem_read(at, 1)[0]


hooks = {}


def stand_in(at, does):
    host.CALLED[at] = does
    if at not in hooks:
        hooks[at] = uc.hook_add(host.UC_HOOK_CODE, host.at_call, begin=at, end=at)


def stands_no_more(at):
    """The original's own again."""
    uc.hook_del(hooks.pop(at))
    del host.CALLED[at]


def bombs():
    uc.reg_write(S0, now["bombs"])
    return 0


for each in (0x2E6F04, 0x31D070, 0x2E6DD0, 0x2E7B58, 0x2E7284, 0x2E941C, 0x256B58, 0x6A6C40, 0x6A6B4C, 0x1ED38C):
    stand_in(each, lambda: 0)
stand_in(0x19E80C, lambda: now["samus"])
stand_in(0x1C895C, bombs)
stand_in(0x5B4BCC, lambda: 0x739E44)                 # "plasmaarc"
stand_in(0x103580, lambda: now["random"].pop(0) if now["random"] else 0)
for initializer in (0x5F1278, 0x5FB200, 0x663F90, 0x620A94, 0x630ADC, 0x5F9194, 0x6313AC):   # the parents' classes, then hers and those of her combos
    call(initializer)
for record in (0x799BBC, 0x79A674, 0x77C6D0, 0x78101C, 0x789F4C, 0x789E34, 0x789EC0):
    call(0x13CACC, record)
for at in (0x7049EC, 0x7049F8):
    if not word(at):
        call(0x1B2D94, at, text_in(host.SCRATCH, b""))
host.START = host.keep()


def name_at(at):
    return text_at(word(word(at)))


class Original:
    def new(self):
        host.new()
        self.ai, self.entity, self.samus, self.part, settings, things = call(0x319C7C, 6), *(allocate(size) for size in (0x200, 0x200, 0x40, 0x10F4, 0x100))
        for at, size in ((self.entity, 0x200), (self.samus, 0x200), (self.part, 0x40), (settings, 0x10F4), (things, 0x100)):
            uc.mem_write(at, bytes(size))
        now["samus"] = self.samus
        put(self.samus + 0x18C, things)
        put(self.ai + 8, self.entity)
        put(self.ai + 0xAC0, settings)
        put(settings + 0x10CC, bits(1100), bits(2900), bits(800))
        host.string_of("Queen", things + 0x5C)
        put(self.entity + 0x140, things)             # her script
        put(self.entity + 0x15C, things)             # what plays
        put(self.entity + 0x190, self.part)
        put(self.entity + 0x1A0, things)
        put(self.ai + 0x1A4, 0)

    def forget(self):
        """What she did, into a room for ten."""
        node = word(self.ai + 0x1E4)
        while node:
            node, gone = word(node + 0x10), node
            host.slot(word(self.ai + 0x1F0), 0x24, gone)
        put(self.ai + 0x1E0, 0, 0, 0)

    def of(self, attack):
        return PLACES.index(attack - self.ai) if attack else -1

    def names(self, at):
        return "".join(f" '{name_at(at + 4 + 4 * i)}'" for i in range(word(at)))

    def tree(self, one, depth):
        combo, after = word(one + 0x24), word(one + 0x20)
        host.out.append(f"{' ' * depth}{self.of(word(one + 8))} " + " ".join(f"{word(one + at):x}" for at in (0xC, 0x10, 0x14, 0x18)) + f" {byte(one + 0x1C)} {byte(one + 0x1D)}{self.names(one + 0x6C)}"
                        f" of {name_at(combo + 8) if combo else 'none'} after {self.of(word(after + 8)) if after else -2}\n")
        for i in range(word(one + 0x28)):
            self.tree(word(one + 0x2C + 4 * i), depth + 1)

    def trees(self):
        """After her fight the original has no list for a stage at all."""
        for stage in range(3):
            at = self.ai + 0x151C + 0x84 * stage
            count = word(at) if stage < word(self.ai + 0x1518) else 0
            host.out.append(f"stage {count}\n")
            for i in range(count):
                combo = word(at + 4 + 4 * i)
                host.out.append(f"combo {name_at(combo + 8)} {word(combo + 0x10):x} {byte(combo + 0x14)} {byte(combo + 0x15)}{self.names(combo + 0x18)}\n")
                self.tree(word(combo + 0xC), 1)

    def tells(self, may=()):
        ai = self.ai
        one = lambda attack: f"{name_at(word(attack + 0x24) + 8) if attack and word(attack + 0x24) else 'none'} {self.of(word(attack + 8)) if attack else -2}"  # noqa: E731
        combo = word(ai + 0x16A8)
        host.out.append(f"is {name_at(combo + 8) if combo else 'none'} at {one(word(ai + 0x16AC))} last {one(word(ai + 0x16B4))} {byte(ai + 0x16C0)} {byte(ai + 0x16C1)} {word(ai + 0x16C4):x} "
                        f"'{name_at(ai + 0x1778)}' {word(ai + 0x1A4):x} left {len(now['random'])} may{''.join(f' {self.of(each)}' for each in may)}\n")

    def do(self, what, *given):
        ai = getattr(self, "ai", 0)
        now["random"] = [int(each[1:], 16) for each in given if each.startswith("r")]
        host.out.clear()
        if what == "new":
            self.new()
        elif what == "file":
            host.file(given[0], bytes.fromhex(given[1]))
        elif what == "load":
            host.load(given[0], given[1], True)
            host.out[:] = [each for each in host.out if not each.startswith("opens ")]
        elif what == "tree":
            call(0x319CC0, ai)
            host.out[:] = [each.replace("load error: ", "report ").replace("call error: ", "report ") for each in host.out]
            self.trees()
        elif what == "choose":
            put(ai + 0x1C0, int(given[0], 16))
            now["bombs"] = int(given[1], 16)
            call(0x2E3E90, asked := allocate(0x30), self.entity, ai + 0x1DC)
            nodes = [(allocate(8), ai + PLACES[int(each)]) for each in given[2].split()]
            for i, (at, attack) in enumerate(nodes):
                put(at, attack, nodes[i + 1][0] if i + 1 < len(nodes) else 0)
            if nodes:
                put(asked + 0x1C, len(nodes), nodes[0][0], nodes[-1][0])
            call(0x31BE2C, ai, asked)
            may, node = [], word(asked + 0x20)
            while node:
                may.append(word(node))
                node = word(node + 4)
            found["another of hers" if may else "none may"] += 1
            if len(may) != word(asked + 0x1C):
                raise SystemExit("the original's list is damaged")
            self.tells(may)
        else:
            if what == "done":
                call(0x25794C, ai, ai + PLACES[int(given[0], 16)], 1)
            elif what == "ended":
                call(0x3197DC, ai, 0)
            elif what == "let go":
                call(0x31AB24, ai, int(given[0]))
            elif what == "hit":
                call(0x31A56C, ai, 0, allocate(0x60), floats=(bits(1),))
            elif what == "arcs":
                put(ai + 0x14D8, int(given[0]))
            elif what == "step":
                uc.mem_write(self.part + 0x2D, bytes([int(given[1])]))
                put(ai + 0x1A4, bits(1))
                call(0x31DF5C, ai, floats=(int(given[0], 16),))
                host.out.append(f"camera {word(ai + 0x1774):x}\n")
            elif what == "wants":
                call(0x1B2D94, ai + 0x1778, text_in(host.SCRATCH, given[0].encode() if given else b""))
            elif what == "renew":
                put(ai + 0x16BC, 1)
                put(ai + 0x14D8, 0)
                self.forget()                        # which her parents do
                put(ai + 0x1A4, 0)
                call(0x31A994, ai)
                host.out.append(f"ahead {word(ai + 0x16BC)}\n")
            elif what == "put away":
                call(0x31AB9C, ai)
                self.trees()
                put(ai + 0x16A8, 0, 0)               # there these still point to what is gone
                put(ai + 0x16B4, 0)
                put(ai + 0x16C4, 0)
                uc.mem_write(ai + 0x16C0, bytes(2))
            self.tells()
        done = "".join(host.out).splitlines()
        host.out.clear()
        return done


COMBOS = [f"{letter}{end}" for end in ("", "Abuse", "2") for letter in "ABCDEFGHIJ"]


def a_script(rng):
    """Stages of combos, each a tree. Now and then it asks for what isn't there."""
    a, lines, there = rng.choice, ["Queen = Queen or {}", "function Queen.CreateComboTree(ai)", "local c, x, y"], [[], [], []]
    number = lambda *of: f"{a(of):g}" if rng.random() < 0.5 else f"{rng.uniform(0, 3):.4f}"  # noqa: E731
    forbidden = lambda: ",".join(rng.sample(COMBOS, rng.randrange(1, 5))) if rng.random() < 0.9 else a(("", ",", "A,,B", "A,", ",C", " A"))  # noqa: E731
    # In some scripts all is of a few attacks, so that combos begin alike.
    names = rng.sample(NAMES, rng.randrange(2, 6)) if rng.random() < 0.5 else NAMES

    def fields(which, combo):
        for field, value, share in (("fProbability", number(0, 1, 5, -1), 0.6), ("bCheckPowerBomb", "true", 0.12), ("bCanRepeat", a(("true", "false")), 0.4 if combo else 0), ("m_sForbiddenCombos", f"'{forbidden()}'", 0.25),
                                    ("fTime", number(0, 0.01, 0.0101, 2), 0 if combo else 0.4), ("fNextAttackTimeMin", number(0, -1, 1), 0 if combo else 0.4), ("fNextAttackTimeMax", number(0, -1, 4), 0 if combo else 0.4),
                                    ("bAbortCombo", "true", 0 if combo else 0.4)):
            if rng.random() < share:
                lines.append(f"if {which} then {which}.{field} = {value} end")

    def grow(stage, combo, after, depth):
        for _ in range(a((0, 0, 1, 2, 3, 5)) if depth < 3 else 0):
            lines.append("do")
            lines.append(f"local v{depth} = ai:AddComboAttack({stage}, '{combo}', '{a(names)}', {after})")
            fields(f"v{depth}", False)
            grow(stage, combo, f"v{depth}", depth + 1)
            lines.append("end")

    for stage in range(3):
        for combo in rng.sample(COMBOS, a((0, 1, 3, 6, 9)) if stage else 9):
            there[stage].append(combo)
            lines += ["do", f"c = ai:CreateCombo({stage}, '{combo}')"]
            fields("c", True)
            first = a(names) if rng.random() < 0.96 else a(("crushing", "", "Nobody"))
            lines.append(f"x = ai:AddComboAttack({stage}, '{combo}', '{first}'{a(('', ', nil', ', c'))})")
            fields("x", False)
            grow(stage, combo, "x", 0)
            if rng.random() < 0.1:
                lines += [f"c = ai:CreateCombo({stage}, '{combo}')", f"y = ai:AddComboAttack({stage}, 'Nobody', '{a(names)}', x)", "if c then c.fProbability = 7 end"]
            lines.append("end")
    return "\n".join([*lines, "end"]).encode(), there


def play(rng, there, count):
    """She chooses, attacks and is done, over and over; what may come and what she is asked in between is drawn."""
    a = rng.choice
    drawn = lambda n: [f"r{a((rng.randrange(1 << 15), rng.randrange(1 << 31), 0x7FFF, 0)):x}" for _ in range(n)]  # noqa: E731
    stage = 0
    for _ in range(count):
        if rng.random() < 0.05:
            stage = a((0, 1, 2))
        if rng.random() < 0.05:
            yield "wants", *([a(there[stage] or COMBOS)] if rng.random() < 0.8 else [])
        who = range(25) if rng.random() < 0.6 else rng.sample(range(25), rng.randrange(26))
        yield "choose", f"{stage:x}", f"{bits(a((0, 0, 1, 3, 0.9))):x}", " ".join(map(str, who)), *drawn(3)
        for _ in range(a((0, 0, 1, 2))):
            yield a((("hit",), ("step", f"{bits(rng.uniform(0, 0.3)):x}", a("01")), ("arcs", a("01"))))
        kind = rng.random()
        if kind < 0.8:
            yield "let go", "0"
            if rng.random() < 0.3:
                yield ("hit",)
                yield "step", f"{bits(rng.uniform(0, 0.3)):x}", a("01")
            yield "ended", *drawn(2)
            if rng.random() < 0.7:
                yield "done", f"{a(range(25)):x}"
        elif kind < 0.9:
            yield "let go", "1"
        elif kind < 0.92:
            yield ("renew",)


def runs():
    rng = random.Random("queen_combos")
    for _ in range(60):
        source, there = a_script(rng)
        yield ("new",)
        yield "file", SCRIPT, source.hex()
        yield "load", SCRIPT.replace(".lc", ".lua"), "Queen"
        yield ("tree",)
        yield from play(rng, there, 120)
        yield ("put away",)
    now["real"] = True
    rom, wanted = packs.RomFs(os.environ["MSR_DUMP"]), packs.name_hash(SCRIPT)
    script = next(data[start:end] for path in rom.files if path.endswith(".pkg") for data in (rom.read(path),) for h, start, end in packs.read_pack(data) if h == wanted)
    yield ("new",)
    yield "file", SCRIPT, script.hex()
    yield "load", SCRIPT.replace(".lc", ".lua"), "Queen"
    yield ("tree",)
    yield from play(rng, ([], [], []), 3000)
    yield ("put away",)


def main():
    ours = subprocess.Popen([os.environ["MSR_PROGRAM"]], stdin=subprocess.PIPE, stdout=subprocess.PIPE, text=True, encoding="latin-1")
    original, asked, before = Original(), 0, []
    for line in runs():
        print("\t".join(line), file=ours.stdin, flush=True)
        said = []
        while (its := ours.stdout.readline()) not in (".\n", ""):
            said.append(its.rstrip("\n"))
        wanted = original.do(*line)
        before = [*before[-5:], " ".join(line)[:200]]
        if said != wanted:
            at = next((i for i, (one, other) in enumerate(zip(wanted, said)) if one != other), min(len(wanted), len(said)))
            raise SystemExit(f"request {asked}, after {before}:\n  the original: {wanted[at:at + 1]}\n  ours:         {said[at:at + 1]} (of {len(wanted)} and {len(said)} lines)")
        asked += 1
        found[line[0]] += 1
        if line[0] == "tree":
            of = "her own" if now["real"] else "made up"
            found[f"attacks {of}"] += sum(each.startswith(" ") for each in wanted)
            found[f"combos {of}"] += sum(each.startswith("combo") for each in wanted)
    ours.stdin.close()
    if ours.wait():
        raise SystemExit(f"our program stopped with {ours.returncode}")
    if min(found[each] for each in ("attacks her own", "combos her own", "none may", "another of hers", "attacks made up")) < 20:
        raise SystemExit(f"hardly any case: {found}")
    print(f"{asked} requests: " + ", ".join(f"{n} {what}" for what, n in found.items()))


if __name__ == "__main__":
    main()
