#!/usr/bin/env python3
"""A glowfly's AI, ours (src/game/world/glowfly_ai.h, glowfly_parts.h) against the original's: the settings of its attack (0x411CA8), that attack (0x397744, 0x39729C, 0x397240, 0x3971BC, 0x5BB350),
which of its two holes it gets to first and where on its path that is (0x3D8908), whether it is there (0x29B6F4 with 0x3D8850), what comes of a push (0x367094, 0x367BA4), of a fall (0x367F54) and of
a blow (0x5C4DBC), whether it freezes (0x3B7590), which action it walks with (0x397CD8), and three nodes of its behavior tree: how far a place is along its path (0x290A48), whether it sees its target
(0x28FE2C) and its action after a hit (0x28D204, 0x28D038). And when its bomb's touch sets it off at once (0x367DB0, 0x367C44, 0x3679A8), each condition of that both ways often enough (branches.py). Paths, places, angles, times and actions are drawn. Of a place none is a NaN, as the original then never ends.

Stood in for: what `tsumuri` names, whether it sees its target (0x5A39D4) or has an action (0x203F64), that action's frame (0x1D8444), its burst (0x3670EC: that it does), its turn (0x2BC504), the way along the ground itself (0x2590FC),
a value by its name (0x5A5E88), and what others do about the same: 0x258084, 0x2F3530, 0x3B0AE4. The burst's wave and light, and which holes there are: `glowfly_burst`; its drop and its effects: `glowfly_in_play`. Whether two shapes touch (0x1FBB34) is drawn.
Run by the test ledger (docs/testing.md), which sets MSR_PROGRAM."""
import collections
import math
import os
from pathlib import Path
import random
import subprocess
import sys

sys.path.insert(0, str(Path(__file__).resolve().parent))
import tsumuri  # noqa: E402
from branches import Branches  # noqa: E402
from tsumuri import MOVES, PRESET, S0, attack_choice, bits, byte, guest, now, out, room, uc, word  # noqa: E402

AI, PUZZLE, SETTINGS, VTABLE = 0x785E60, 0x786084, 0x785C1C, 0x6DA6D4
NAMES = {0x708270: b"explode", 0x707E88: b"attackturn180", 0x708ECC: b"Turn", 0x708F88: b"walk", 0x72D56C: b"attackrun", 0x708B3C: b"push", 0x708164: b"death", 0x707E58: b"Attack", 0x7081F8: b"DROP", 0x72DAD4: b"Melee Hit Reaction", 0x707F50: b"Buried", 0x708B78: b"relax"}
STEP, TOUCHES, AT_ONCE = 0x367DB0, 0x367C44, 0x3679A8
DIES = guest.RETURN + 0x9C0
NEVER = {0x367DF0: "no light here", (0x367DF4, 0x367ECC): "the same", 0x367C98: "its handle to the bomb is there", 0x367C9C: "the same", 0x367CD8: "what has the bomb is there", (0x367CE4, 0x367CF0): "as before", (0x367CFC, 0x367D24): "as before",
         (0x367D38, 0x367D60): "the game's maker of spaces", (0x367EFC, 0x367F0C): "its handle to its ice is there", 0x3679C8: "it drops nothing here", 0x3679E4: "the same", (0x3679FC, 0x367AC0): "no effects here",
         0x367ACC: "no script here", 0x367B10: "it has its life, or it wouldn't burst"}
found = collections.Counter()


def bursts():
    uc.mem_write(guest.arg(0) + 0x8E0, b"\1")
    return 0


def walks():
    uc.mem_write(guest.arg(1), bytes([2 if now["walks"] else 1]))
    guest.new_name(guest.arg(2), b"walk" if now["walks"] else b"relax")
    return 0


def length(from_, to):                               # of a line, as the game keeps it
    guest.put(line := room(0x10), *map(bits, (*from_, *to)))
    guest.call(0x5CDBFC, line)
    return uc.reg_read(S0)


def place():
    guest.put(guest.arg(2), *now["place"])
    return 1


def touches():
    uc.mem_write(guest.arg(0), bytes([now["touch"]]))
    return 0


STANDS = {0x19E888: lambda: int(guest.said(guest.arg(1)) == now["playing"]), 0x1BECA4: lambda: 0, 0x203F64: lambda: int("Has_" + guest.said(guest.arg(1)) in now["tags"][0]), 0x3670EC: bursts,
          0x2BC504: lambda: out.append(f"turns round {guest.arg(1)}") or 0, 0x2590FC: lambda: 0, 0x258084: lambda: 0, 0x2F3530: lambda: 0, 0x3B0AE4: walks, 0x5A5E88: place, 0x1BE718: lambda: now["screen"],
          DIES: lambda: out.append(f"dies {guest.arg(1)} {guest.arg(2)}") or 0, 0x25B630: lambda: 0, 0x203FCC: lambda: 0, 0x1FDFD0: lambda: 0, 0x1F7364: lambda: guest.arg(0), 0x1FBB34: touches,
          0x593180: lambda: now.update(left=uc.reg_read(S0)) or 0, 0x5A39D4: lambda: now["sees"], 0x1D8444: lambda: 0}
for each, its in STANDS.items():
    if each in guest.HOOKS:
        uc.hook_del(guest.HOOKS.pop(each))
    guest.CALLED[each] = its
    guest.HOOKS[each] = uc.hook_add(guest.UC_HOOK_CODE, guest.at_call, begin=each, end=each)


class Original(tsumuri.Original):
    def __init__(self):
        super().__init__()
        for at, text in NAMES.items():
            guest.new_name(at, text)
        self.ai = ai = room(0x9B4)
        guest.call(0x25C504, ai)
        guest.put(ai, VTABLE)
        guest.put(ai + 8, self.entity)
        old, self.settings = self.settings, room(0x1E8)
        its = self.settings
        uc.mem_write(its, bytes(uc.mem_read(old, 0x124)))
        self.explode_so, self.explode = its + 0x154, ai + 0x8E8
        guest.call(0x42C950, self.explode_so)
        guest.put(ai + 0x28, its)
        guest.put(ai + 0x814, its)
        guest.put(ai + 0x8E4, its)
        guest.call(0x397BB0, self.explode)
        guest.put(self.explode + 8, self.entity)
        guest.put(self.explode + 0xC, self.explode_so)
        guest.put(self.explode + 0x28, self.explode_so)
        guest.put(ai + 0x938, handle := room(0xC))
        guest.put(handle, 0, 1, self.moves)
        guest.put(self.moves, 0x6DA570)
        guest.put(self.moves + 0x28, moves_so := room(0xF0))
        guest.put(self.moves + 0x3E0, moves_so)
        self.moves_so, self.frozen, self.node = moves_so, room(0xA0), room(0x40)
        guest.put(self.frozen + 8, self.entity)
        guest.put(self.node + 0xC, self.entity)
        self.life2 = room(0x100)
        guest.put(0x785D34, self.letters("attacktaunt"))
        now["is"] = {self.explode_so: (SETTINGS, attack_choice.SETTINGS), ai: (AI, PUZZLE, 0x79A674), self.moves: (MOVES, 0x7915EC), self.her_moves: (attack_choice.SAMUS, 0x7915EC)}

    def do(self, what, *given):
        ai, entity, moves, hers, its = self.ai, self.entity, self.moves, self.hers, self.explode
        if what == "new":
            guest.put(self.settings + 0x130, *given)
            guest.call(0x411CA8, self.settings)
            so = self.explode_so
            preset = word(word(so + 8))
            now["is"][preset] = (PRESET,)
            out.append(f"'{guest.said(so + 0x24)}' '{guest.said(so + 0x20)}' {byte(so + 0x28)} {byte(so + 0x29)} {byte(so + 0x50)} {byte(so + 0x51)} {word(so + 0x30)}")
            out.append("numbers " + " ".join(f"{word(so + at):x}" for at in (0x2C, 0x48, 0x54, 0x58, 0x5C, 0x60, 0x64, 0x74, 0x78, 0x7C, 0x84, 0x88, 0x8C, 0x90)))
            out.append(f"preset {word(so + 0xC)} " + " ".join(f"{word(preset + at):x}" for at in (0x18, 0x1C, 0x20, 0x28, 0x2C, 0x30, 0x34, 0x38, 0x3C))
                       + f" {byte(preset + 0xC)} {byte(preset + 0x40)} {byte(preset + 0x41)} {word(preset + 0x44)} {byte(preset + 0x4C)}")
        elif what == "around":
            how, frozen, *numbers, playing, tags = given
            here, there, angles, touch, her_touch, (speed, seen_for) = numbers[:3], numbers[3:6], numbers[6:9], numbers[9:12], numbers[12:15], numbers[15:]
            now["playing"], now["target"], now["sees"], now["screen"] = playing if how & 1 else None, hers, how >> 2 & 1, how >> 3 & 1
            now["tags"][0].clear()
            now["tags"][0].update(tags.split(",") if how & 1 else [])
            for offset, part in ((0x16C, ai), (0x148, moves), (0x158, moves), (0x15C, self.animations[0] if how & 1 else 0), (0x1B4, self.frozen), (0x12C, self.life2), (0x138, self.life2), (0x140, 0)):
                guest.put(entity + offset, part)
            uc.mem_write(self.frozen + 0x44, bytes([frozen]))
            guest.put(hers + 0x148, self.her_moves if how & 2 else 0)
            guest.put(hers + 0x14C, self.her_moves if how & 2 else 0)
            guest.put(moves + 0xA0, self.collider if how & 16 else 0)
            guest.put(moves + 0xA8, *touch)
            guest.put(self.her_moves + 0xA0, self.collider if how & 32 else 0)
            guest.put(self.her_moves + 0xA8, *her_touch)
            uc.mem_write(ai + 0x2E, bytes([how >> 6 & 1]))
            uc.mem_write(self.moves_so + 0xDB, b"\1")
            guest.put(moves + 0x12C, speed)
            guest.put(ai + 0x7F4, seen_for)
            for whose, at in ((entity, here), (hers, there)):
                for offset, value in zip((0x70, 0x80, 0x90), at):
                    guest.put(whose + offset, value)
                guest.put(whose + 0xBC, 3)
            guest.put(entity + 0xA4, *angles, *[bits(1)] * 3)
        elif what == "path":
            return super().do(what, *given)
        elif what == "goes":
            onward, back, line, x, y, gone = given
            uc.mem_write(moves + 0x25C, bytes([onward]))
            uc.mem_write(moves + 0x2E8, bytes([back]))
            guest.put(moves + 0x274, line)
            guest.put(moves + 0x260, x, y)
            guest.put(moves + 0x2F0, gone)
        elif what == "holes":
            uc.mem_write(ai + 0x988, bytes([given[0]]))
            guest.put(ai + 0x97C, *given[1:4])
            guest.put(ai + 0x98C, *given[4:])
            guest.call(0x3D8908, ai)
            out.append(f"knows {byte(ai + 0x9B0)}" + (f" line {word(ai + 0x99C)} along {word(ai + 0x9A0):x}" if byte(ai + 0x9B0) else ""))
        elif what == "touch":
            how, delta, light, dead, tag = given
            others, actions = set(now["tags"][0]), word(entity + 0x15C)
            now["tags"][0].clear()
            now["tags"][0].update({tag.replace("_", " ")} if how & 16 else ())
            guest.put(entity + 0x15C, self.animations[0] if how & 16 else 0)
            life = self.life2
            guest.put(life, table := room(0x90))
            guest.put(table + 0x88, DIES)
            guest.put(entity + 0x12C, life if how & 4 else 0)
            uc.mem_write(life + 0x51, bytes([dead]))
            guest.put(ai + 0x930, 0)
            guest.put(ai + 0x934, light)
            uc.mem_write(ai + 0x21D, b"\0\1")
            for at, part in ((0x8D8, self.frozen), (0x8DC, self.collider if how & 2 else 0)):
                guest.put(ai + at, handle := room(0xC))
                guest.put(handle + 8, part)
            guest.put(hers + 0x14C, self.her_moves)
            guest.put(self.her_moves + 0x240, self.collider if how & 1 else 0)
            now["touch"], now["left"], now["parts"] = how >> 3 & 1, bits(-1.0), {}
            uc.reg_write(S0, delta)
            guest.call(STEP, ai)
            out.append(f"light {word(ai + 0x934):x} left {now['left']:x} ignored {byte(ai + 0x21D)} {byte(ai + 0x21E)}")
            uc.mem_write(ai + 0x21D, b"\0\0")
            uc.mem_write(life + 0x51, b"\0")
            guest.put(entity + 0x12C, life)
            guest.put(entity + 0x15C, actions)
            now["tags"][0].clear()
            now["tags"][0].update(others)
        elif what == "past":
            guest.call(0x29B6F4, self.node)
            out.append(f"past {uc.reg_read(guest.R[0])}")
        elif what in ("begins", "step", "stepped", "ends"):
            now["hears"], now["parts"] = [], {}
            if what == "step":
                uc.reg_write(S0, given[0])
                uc.mem_write(self.moves_so + 0xDB, bytes([given[1]]))
            guest.call({"begins": 0x397744, "step": 0x39729C, "stepped": 0x3971BC, "ends": 0x397240}[what], its, *(given if what == "stepped" else ()))
            uc.mem_write(self.moves_so + 0xDB, b"\1")
            out.append(f"turns {byte(its + 0x34)} for {word(its + 0x2C):x} {word(its + 0x30):x} listens {int(word(its + 0x24) != 0)}")
        elif what == "may":
            none = room(0x94)
            guest.call(0x2EC3FC, none)
            guest.put(none + 0x90, word(self.explode_so + 0x90))
            guest.put(its + 0xC, none)
            guest.put(its + 0x28, none)
            asked = room(0x30)
            guest.call(0x2E3E90, asked, entity, ai + 0x1DC)
            guest.call(0x5BB350, its, asked, 0)
            out.append(f"may {uc.reg_read(guest.R[0]) & 0xFF}")
            guest.put(its + 0xC, self.explode_so)
            guest.put(its + 0x28, self.explode_so)
        elif what == "event":
            uc.mem_write(ai + 0x920, bytes([given[0]]))
            guest.put(ai + 0x924, given[1])
            guest.call(0x367BA4, ai, given[2], 0)
            out.append(f"was bursting {byte(ai + 0x920)}")
        elif what == "pushed":
            uc.mem_write(ai + 0x920, b"\0")
            guest.call(0x367094, ai, hers)
            out.append(f"was bursting {byte(ai + 0x920)}")
        elif what == "ground":
            uc.mem_write(moves + 0x82, bytes([given[0]]))
            uc.mem_write(self.life2 + 0x51, bytes([2 * given[1]]))
            for at in (0x881, 0x49, 0x880):
                uc.mem_write(ai + at, b"\0")
            guest.call(0x367F54, ai)
            out.append(f"keeps {byte(ai + 0x881)} {byte(ai + 0x49)} {byte(ai + 0x880)}")
        elif what == "struck":
            uc.mem_write(self.life2 + 0xD4, b"\0")
            guest.call(0x5C4DBC, self.settings, entity)
            out.append(f"struck {uc.reg_read(guest.R[0])} {byte(self.life2 + 0xD4)}")
        elif what == "freezes":
            uc.mem_write(ai + 0x8E0, bytes([given[0]]))
            guest.call(0x3B7590, self.frozen, room(0x80))
            out.append(f"hit {int(uc.reg_read(guest.R[0]) == 7)}")
        elif what == "walks":
            state, shows, name = room(0x24), room(4), room(4)
            guest.put(state + 0xC, entity)
            uc.mem_write(state + 0x18, bytes([given[0]]))
            guest.new_name(state + 0x1C, b"walk")
            guest.new_name(state + 0x20, b"run")
            now["walks"] = given[1]
            guest.call(0x397CD8, state, shows, name)
            out.append(f"walks '{guest.said(name)}'")
        elif what == "in_path":
            now["place"] = given[:3]
            guest.new_name(self.node + 0x1C, b"vPlace")
            guest.put(self.node + 0x20, given[3], given[4])
            guest.call(0x290A48, self.node)
            out.append(f"in path {uc.reg_read(guest.R[0])}")
        elif what == "sees":
            guest.put(self.node + 0x1C, 0, *[0] * 6, 3)
            guest.call(0x28FE2C, self.node)
            out.append(f"sees {uc.reg_read(guest.R[0])}")
        elif what == "impact":
            node = room(0x28)
            guest.put(node + 0xC, entity)
            for at, name in ((0x18, b"front"), (0x1C, b"back"), (0x20, b"")):
                guest.new_name(node + at, name)
            guest.put(self.life2 + 0xA4, *given[:3])
            guest.put(moves + 0x48, *given[3:])
            guest.call(0x28D204, node)
            guest.call(0x28D038, node)
            out.append(f"impact {uc.reg_read(guest.R[0])}")
        if byte(ai + 0x8E0):
            out.append("bursts")
        uc.mem_write(ai + 0x8E0, b"\0")
        done = out[:]
        out.clear()
        return done


def main():
    rng = random.Random("glowfly")
    a = rng.choice
    ours = subprocess.Popen([os.environ["MSR_PROGRAM"]], stdin=subprocess.PIPE, stdout=subprocess.PIPE, text=True)

    def send(*line):
        print(*(each if isinstance(each, str) else f"{each & 0xFFFFFFFF:x}" for each in line), file=ours.stdin, flush=True)
        said = []
        while (its := ours.stdout.readline()) not in (".\n", ""):
            said.append(its.rstrip("\n"))
        return said

    def requests():
        yield "new", *(bits(a(each)) for each in ((200.0, 60.0), (2.0, 0.05), (4.0, 0.05), (1.0, 0.0)))
        for _ in range(8):
            points, at, way = [], [0.0, 0.0], a((0, 1, 2, 3))
            for _ in range(a((1, 2, 3, 3, 4, 5, 6))):
                points.append(tuple(at))
                angle, far = way * math.pi / 2 + a((0, 0, 0.3, 0.9)), a((30, 100, 200))
                at = [at[0] + far * math.cos(angle), at[1] + far * math.sin(angle)]
                way += a((0, 1, -1))
            lines = len(points) - 1
            closed = len(points) > 2 and rng.random() < 0.3
            count = len(points) if closed else lines
            yield "path", int(closed), len(points), *(bits(each) for at in points for each in at), *(length(points[i], points[(i + 1) % len(points)]) for i in range(count))

            def beside(most=20.0):
                i = rng.randrange(max(lines, 1))
                share = a((0.0, 1.0, rng.uniform(0, 1), rng.uniform(0, 1)))
                (x, y), (to_x, to_y) = points[i], points[min(i + 1, lines)]
                return bits(x + share * (to_x - x) + a((0, 0, most, -most))), bits(y + share * (to_y - y) + a((0, 0, most, -most))), 0
            for _ in range(4):
                how = sum(bit * (rng.random() < share) for bit, share in ((1, 1), (2, 0.9), (4, 0.6), (8, 0.7), (16, 0.7), (32, 0.7), (64, 0.5)))
                angles = a(((0, math.pi / 2, 0), (0, -math.pi / 2, 0), (math.pi / 2, math.pi / 2, 0), (-math.pi / 2, math.pi / 2, 0), (math.pi, -math.pi / 2, 0)))
                tags = ",".join(each for each in ("Turn", "Attack", "Has_attackrun") if rng.random() < 0.5) or "-"
                yield ("around", how, a((0, 0, 0, 1, 2)), *beside(), *beside(100.0), *map(bits, angles), *beside(), *beside(), bits(a((0.0, 0.0, 5.0, -5.0, -0.0005))), bits(a((0.0, 0.5, 1.0, 3.0, -1.0))),
                       a(("relax", "explode", "push", "run")), tags)
                line = rng.randrange(max(count, 1))
                yield "goes", a((0, 1)), a((0, 0, 1)), line, *beside(0.0)[:2], bits(rng.uniform(0, 200))
                yield "holes", a((0, 1, 1)), *beside(a((20.0, 39.0, 60.0))), *beside(a((20.0, 60.0)))
                yield ("past",)
                for _ in range(2):
                    yield "touch", sum(bit for bit in (1, 2, 4, 8, 16) if rng.random() < 0.9), bits(1 / 30), bits(a((-1.0, -1.0, -1.0, 0.0, 0.1, -0.01, math.nan))), a((1, 1, 1, 0, 2)), a(("none", "none", "none", "Melee_Hit_Reaction", "Buried"))
                yield ("begins",)
                for _ in range(3):
                    yield "step", bits(a((1 / 60, 0.03, 1.5))), a((0, 1, 1, 1))
                yield "stepped", a((1, 2, 3, 6, 6))
                yield (a(("ends", "past")),)
                yield ("may",)
                yield "event", a((0, 1)), a((0, 7, 30)), a((193, 193, 193, 147, 5))
                yield ("pushed",)
                yield "ground", a((0, 1, 1)), a((0, 0, 1))
                yield ("struck",)
                yield "freezes", a((0, 1))
                yield "walks", a((0, 1)), a((0, 1, 1))
                yield "in_path", *beside(), bits(a((50.0, 100.0, 200.0, 400.0))), a((0, 1))
                yield ("sees",)
                yield "impact", *(bits(a((-1.0, 0.0, 0.6))) for _ in range(2)), 0, *(bits(a((-1.0, 0.0, 1.0))) for _ in range(2)), 0

    ways = Branches(uc, (STEP, STEP + 404), (TOUCHES, TOUCHES + 352), (AT_ONCE, AT_ONCE + 424))
    count = 0
    for _ in range(40):
        theirs = Original()
        for line in requests():
            wanted, got = theirs.do(*line), send(*line)
            count += 1
            found.update(line[0] + ": " + each for each in wanted)
            found["it knows its hole"] += line[0] == "holes" and "line" in wanted[0]
            if wanted != got:
                raise SystemExit(f"request {count}: {line}\n  original {wanted}\n  ours     {got}")
    for case, least in {"it knows its hole": 400, "past: past 1": 200, "past: past 0": 200, "begins: plays attackturn180 0 0": 100, "step: plays walk 2 0": 50, "step: plays explode 2 0": 100, "step: turns round 0": 50,
                        "stepped: bursts": 200, "may: may 1": 100, "may: may 0": 100, "event: bursts": 200, "event: plays explode 2 30": 20, "pushed: was bursting 1": 100, "ground: plays explode 1 0": 200,
                        "struck: struck 3 1": 200, "freezes: hit 1": 300, "walks: walks 'walk'": 100, "walks: walks 'run'": 200, "in_path: in path 1": 200, "in_path: in path 0": 200, "sees: sees 1": 200,
                        "impact: plays front 0 0": 200, "impact: plays back 0 0": 100}.items():
        if found[case] < least:
            raise SystemExit(f"hardly any case of {case} ({found[case]})")
    conditions = ways.check(20, NEVER)
    print(f"{count} requests alike: it knows its hole {found['it knows its hole']} times and is past it {found['past: past 1']} times; each of {conditions} conditions of its touch both ways")


if __name__ == "__main__":
    main()
