#!/usr/bin/env python3
"""How a Gamma flees into a valve, ours (src/game/world/gamma_valve.h, gamma_ai.h, src/game/behavior/gamma_behaviors.h) against the original's: which valves it knows (0x313E38), whether it wants one and why (0x312E3C with 0x5B2808),
which it can get to and which it chooses (0x5AD9A4, 0x310CCC), that it goes in at the wall and what the next one comes with (0x311130), that its action's end has it gone (0x311D4C with 0x30FF0C), with how much life one comes and to how much it
recovers (0x5E5814, 0x3118F4), the valve's own part (0x381898, 0x3817B4) and the node that has it go there: its begin, what it hears, how long it waits in the valve, its end (0x28B3A8, 0x28B1C4, 0x28ADD4, 0x28B2B8). Places, lives, times and what
the blackboard has are drawn.

Stood in for: as in `gamma_ai`, and the behavior tree's numbers (0x1DB0F8), what is on the screen (0x1BE718), the parts by their names (0x1E9878), the entity of a name (0x1C5E0C), the life part's own setting of its life (vtable +0x80, which `life` has), that
another cave is chosen (0x2A4234, which `arenas` has: noted), that the Gamma is taken away (0x1D71EC: noted) that an action is held (0x1E1F48: noted) and which of the blackboard's sections is the level's.
Not compared: the node's way to the wall, without a target here; the camera after the fight. `gamma_004_flees` and its like play those.
Run by the test ledger (docs/testing.md), which sets MSR_PROGRAM."""
import collections
import os
from pathlib import Path
import random
import subprocess
import sys

sys.path.insert(0, str(Path(__file__).resolve().parent))
import gamma_ai  # noqa: E402
from gamma_ai import BOSS, GAMMA, MOVES, attack_choice, bits, byte, guest, now, out, real, room, uc, word  # noqa: E402

VALVE, GROUP, LIFE = 0x78D698, 0x79A818, 0x7F00       # two classes, and the stand-in of a function of a table
TREE = {0x72C690: "fGotoValveLifePct", 0x72C68C: "fGotoValveTime", 0x72C688: "fGotoValveSamusLife", 0x72C694: "fGotoValveRepeatTime"}
NAMES = {**TREE, 0x72C6C8: "VALVE", 0x708D70: "SPAWNGROUP", 0x72C6CC: "use", 0x744720: "delay", 0x744724: "use", 0x708230: "", 0x718D20: "Params"}
KEPT = ("Arena_Cave_ValveUsed", "Arena_Cave_IgnoreTargetLife", "Arena_Cave_Life", "Arena_Cave_UseIntro")
found, after, held = collections.Counter(), [], {}


def number_of_tree():
    if (its := now["tree"].get(guest.said(guest.arg(2)))) is None:
        return 0
    guest.put(guest.arg(3), its)
    return 1


def set_life():
    its = guest.arg(0)
    guest.put(its + 0x38, bits(min(max(real(uc.reg_read(attack_choice.S0)), 0), real(word(its + 0x34)))))
    return 0


def text_made():                                       # "Arena_%s_..."
    uc.mem_write(guest.arg(0), guest.text_at(guest.arg(1)).replace(b"%s", guest.text_at(guest.arg(2))) + b"\0")
    return 0


STANDS = {0x1DB0F8: number_of_tree, 0x1BE718: lambda: now["on_screen"], 0x1C5E0C: lambda: now["entities"].get(guest.said(guest.arg(1)), 0), 0x2A4234: lambda: after.append(f"another cave for {guest.said(guest.arg(1))}") or 0,
          0x1D71EC: lambda: after.append("goes") or 0, 0x1C5428: lambda: guest.SECTION, 0x1035B8: text_made, 0x2C1148: lambda: 0, 0x1802CC: lambda: 0, 0x1826E8: lambda: 0, 0x1E1F48: lambda: held.update({guest.arg(0): guest.arg(1)}) or 0, 0x2499C8: lambda: 0, LIFE: set_life}
for each in (0x312E3C, 0x1D1240, 0x1D1318):
    if each in guest.HOOKS:
        uc.hook_del(guest.HOOKS.pop(each))
for each, its in STANDS.items():
    if each in guest.HOOKS:
        uc.hook_del(guest.HOOKS.pop(each))
    guest.CALLED[each] = its
    guest.HOOKS[each] = uc.hook_add(guest.UC_HOOK_CODE, guest.at_call, begin=each, end=each)


class Original(gamma_ai.Original):
    def __init__(self):
        super().__init__()
        for at, text in NAMES.items():
            guest.new_name(at, text.encode())
        uc.mem_write(guest.SECTION, bytes(0x60))
        for its_list in (4, 0x1C):
            guest.put(guest.SECTION + its_list + 0xC, 10, 0x0F01, guest.ALLOCATOR)
        guest.call(0x1D13D4, guest.SECTION + 0x34)
        guest.put(table := room(0x100) + 0x80, LIFE)
        self.lives = room(0x100), room(0x100)
        for its in self.lives:
            guest.put(its, table - 0x80)
        self.group = room(0x1D8)
        guest.put(self.lives[0] + 0x30, of := room(12))
        guest.put(of + 8, point := room(0x9C))
        guest.put(point + 0x38, of := room(12))
        guest.put(of + 8, group := room(0x1C8))
        self.valves = [room(0x1C8) for _ in range(3)]
        self.parts, self.model, self.shown = [room(0x4C) for _ in self.valves], room(0x34), room(0xF0)
        now["entities"] = {f"V{i}": each for i, each in enumerate(self.valves)}
        now["parts"] = {(group, "SPAWNGROUP"): self.group, **{(whole, "VALVE"): part for whole, part in zip(self.valves, self.parts)}}
        now["is"] = {self.gamma: (BOSS, GAMMA), self.its_moves: (MOVES,), self.group: (GROUP,), **{each: (VALVE,) for each in self.parts}}
        for whole, part in zip(self.valves, self.parts):
            guest.put(part + 8, whole)
        self.goes = room(0x20)
        guest.put(self.goes + 0xC, self.entity)
        self.action, self.ended = room(0xF8), room(8)
        guest.put(self.ended, 1, self.action)

    def do(self, what, *given):
        a, entity = self.gamma, self.entity
        if what == "fight":
            (arena, x, has_target, her_x, her_life, most, left, reason, none_for, ignores, inside, frozen, attacks, flies, comes_with, chosen, *numbers) = given
            uc.mem_write(guest.SECTION + 8, bytes(4))
            guest.put(self.goes + 0x18, 0, 0)
            held.clear()
            guest.new_name(self.group + 0xC8, b"Cave" if arena else b"")
            guest.put(entity + 0x70, x, 0, 0, 0, 0)
            guest.put(self.target + 0x70, her_x)
            now["target"] = self.target if has_target else 0
            guest.put(entity + 0x12C, self.lives[0])
            guest.put(self.target + 0x12C, self.lives[1] if has_target == 1 else 0)
            guest.put(self.lives[0] + 0x34, most, left)
            guest.put(self.lives[1] + 0x34, bits(99), her_life)
            uc.mem_write(a + 0xCF1, bytes([reason]))
            guest.put(a + 0xD04, none_for, attacks)
            uc.mem_write(a + 0xD7C, bytes([ignores, 0]))
            guest.put(a + 0x97C, inside)
            uc.mem_write(a + 0xCCC, bytes([frozen]))
            guest.put(a + 0xE14, comes_with)
            now["tags"][0].clear()
            now["tags"][0].update({"Flying"} if flies else ())
            now["tree"] = {name: value for name, has, value in zip(TREE.values(), numbers[:8:2], numbers[1:8:2]) if has}
            guest.put(a + 0xD38, 0, *[0] * 16)
            for part in self.parts:
                guest.new_name(part + 0x44, b"")
                uc.mem_write(part + 0x48, b"\0")
            for i, at in enumerate(numbers[8:]):
                guest.put(self.valves[i] + 0x70, at)
                guest.put(self.valves[i] + 0x15C, self.animations[1])
                uc.mem_write(self.parts[i] + 0x48, b"\1")
                guest.call(0x313E38, a, name := room(4))
                uc.mem_write(name, f"V{i}".encode() + b"\0")
                guest.call(0x313E38, a, name)
            guest.put(a + 0xD34, word(a + 0xD3C + 4 * chosen) if chosen < word(a + 0xD38) else 0)
            out.append(f"knows {word(a + 0xD38)}")
        elif what == "wants":
            uc.reg_write(attack_choice.S0, given[0])
            guest.call(0x312E3C, a)
            out.append(f"wants {byte(a + 0xCF0)} for {byte(a + 0xCF1)} not for {word(a + 0xD04):x}")
        elif what == "choose":
            guest.call(0x310CCC, a, given[0])
        elif what == "into":
            guest.put(off := room(4), given[0])
            guest.call(0x311130, a, 0, off)
            out.append(f"into {uc.reg_read(guest.R[0])} {word(off):x}")
            for part in self.parts:
                out.append(f"part '{guest.said(part + 0x44)}' {byte(part + 0x48)}")
        elif what == "ended":
            guest.new_name(self.action + 0x20, given[0].encode())
            guest.call(0x311D4C, a, self.ended)
            out.append(f"stays {uc.reg_read(guest.R[0])} in it {byte(a + 0xD7D)}")
        elif what == "comes_with":
            uc.reg_write(attack_choice.S0, given[0])
            guest.call(0x5E5814, a)
            guest.call(0x3118F4, a)
            out.append(f"life {word(self.lives[0] + 0x38):x} of {uc.reg_read(attack_choice.S0):x}")
        elif what == "part":
            ends, named, kept, was_on, shown = given
            part, whole = self.parts[0], self.valves[0]
            self.show(whole, shown)
            guest.put(whole + 0x15C, self.animations[1])
            guest.new_name(part + 0x44, b"Arena_Cave_UseIntro" if named else b"")
            uc.mem_write(part + 0x48, bytes([was_on]))
            if kept:
                self.keep("Arena_Cave_UseIntro", kept - 1)
            if ends == "step":
                uc.reg_write(attack_choice.S0, bits(1 / 60))
                guest.call(0x381898, part)
            else:
                guest.new_name(self.action + 0x20, ends.encode())
                guest.call(0x3817B4, part, self.ended)
                out.append(f"stays {uc.reg_read(guest.R[0])}")
            out.append(f"part '{guest.said(part + 0x44)}' {byte(part + 0x48)}")
        elif what == "node":
            does, waits, waited, value, shown = given
            self.show(entity, shown)
            if waits < 2:
                uc.mem_write(self.goes + 0x18, bytes([waits]))
                guest.put(self.goes + 0x1C, waited)
            if does == "run":
                had, now["target"] = now["target"], 0
                uc.reg_write(attack_choice.S0, value)
                guest.call(0x28ADD4, self.goes)
                now["target"] = had
                out.append(f"it is {uc.reg_read(guest.R[0])}")
            else:
                guest.call({"begin": 0x28B3A8, "hears": 0x28B1C4, "ends": 0x28B2B8}[does], self.goes, value)
            out.append(f"waits {byte(self.goes + 0x18)} {word(self.goes + 0x1C):x} not for {word(a + 0xD04):x} {word(a + 0xD08)}")
            out.append("held " + " ".join(str(held.get(each, 0)) for each in self.animations))
        if after:                                        # and that the next comes out of a valve, but for the first time (`arenas`)
            self.keep("Arena_Cave_UseIntro", int(any(each[:24] == "kept Arena_Cave_UseIntro" for each in self.kept())))
        out.extend(after)
        after.clear()
        chosen = word(a + 0xD34)
        out.append(f"to {self.valves.index(word(chosen + 8)) if chosen and word(chosen + 8) else 'none'}")
        said = out + self.kept()
        out.clear()
        return said

    def show(self, whole, how):
        """0: it has no model; 1: it is on the screen; 2: beside it; 3: its model is out of view."""
        now["on_screen"] = int(how != 2)
        guest.put(whole + 0x160, self.model if how else 0)
        guest.put(self.model + 0x30, self.shown)
        uc.mem_write(self.shown + 0xEC, bytes([how == 3]))

    def keep(self, name, value):
        guest.put(flag := room(4), value)
        guest.put(section := room(4), guest.SECTION_ID)
        guest.call(0x1DB19C, guest.GAME + 0x4A8, section, guest.new_name(room(4), name.encode()), flag)

    def kept(self):
        names, said = {guest.hash_of(text.encode()): text for text in KEPT}, []
        for at in guest.rows(guest.SECTION + 4, 12):
            its_hash, offset, kind = guest.words(at, 3)
            value = word(guest.SECTION + 0x34 + 0x14) + offset
            said.append(f"kept {names[its_hash]} {byte(value) if kind & 0xFF == 0x62 else f'{word(value):x}'}")
        return sorted(said)


def requests(rng, distance):
    a, u = rng.choice, rng.uniform
    odd = lambda value: a((value,) * 15 + (float("nan"),))        # noqa: E731
    valves = [u(-3000, 3000) for _ in range(a((0, 1, 2, 2, 3)))]
    x = a((u(-3000, 3000), *(each + a((-1, 1)) * (distance + a((0, 0, 0, 4.9, -4.9, 5.1, -5.1, 60, -60))) for each in valves for _ in range(2))))
    most = a((600, 900, 1e-8))
    pct, time, hers = u(0, 1), a((0, u(0, 60))), a((0, u(1, 99)))
    values = [(a((0, 1, 1)), odd(a((pct, pct, -1)))), (a((0, 1, 1)), odd(a((time, -1)))), (a((0, 1)), odd(hers)), (a((0, 1, 1)), u(0, 5))]
    yield ("fight", a((0, 1, 1, 1)), bits(x), a((0, 1, 1, 1, 2)), bits(a((x, u(-3000, 3000), u(-3000, 3000), *valves))), bits(odd(a((hers, u(0, 99))))), bits(most), bits(odd(most * a((0, pct, u(0, 1), u(0, 1), 1)))), a((0, 0, 0, 1, 2)),
           bits(odd(a((0, 0, 1 / 60, u(0, 2))))), a((0, 0, 1)), bits(odd(a((time, u(0, 60))))), a((0, 0, 1)), a((0, 1)), a((0, 0, 1)), bits(a((-1, -1, u(0, 900)))), a((0, 1, 2, 9, 9)), *(part for has, value in values for part in (has, bits(value))),
           *map(bits, valves))
    for _ in range(8):
        what = a(("wants", "wants", "choose", "into", "into", "ended", "comes_with", *(("part", "part") if valves else ()), "node", "node", "node"))
        if what == "wants":
            yield what, bits(odd(a((1 / 60, 1))))
        elif what == "choose":
            yield what, a((0, 1, 1))
        elif what == "into":
            yield what, bits(500)
        elif what == "ended":
            yield what, a(("usevalve", "frozenusevalve", "climbup1m"))
        elif what == "comes_with":
            yield what, bits(a((-1, 0, u(0, 900), u(0, 1200))))
        elif what == "part":
            yield what, a(("step", "step", "use", "delay")), a((0, 1, 1)), a((0, 1, 2)), a((0, 1)), a((0, 1, 1, 1, 2, 3))
        else:
            does = a(("begin", "hears", "hears", "run", "run", "ends"))
            yield what, does, a((0, 1, 2)), bits(u(0, 3)), {"hears": a((24, 24, 24, 27)), "run": bits(1 / 60)}.get(does, 0), a((1, 2, 3))


def main():
    rng = random.Random("gamma_valves")
    ours = subprocess.Popen([os.environ["MSR_PROGRAM"]], stdin=subprocess.PIPE, stdout=subprocess.PIPE, text=True)

    def send(*line):
        print(*(each if isinstance(each, str) else f"{each:x}" for each in line), file=ours.stdin, flush=True)
        said = []
        while (its := ours.stdout.readline()) not in (".\n", ""):
            said.append(its.rstrip("\n"))
        return said

    count = 0
    for _ in range(100):
        theirs = Original()
        distance = real(word(theirs.settings + 0x2B8))
        for _ in range(30):
            for line in requests(rng, distance):
                wanted, got = theirs.do(*line), send(*line)
                count += 1
                found.update(" ".join(each.split()[:4 if each[:5] == "wants" else 3 if each[:5] in ("it is", "held ") else 2]) for each in wanted)
                found["valve waits"] += line[0] == "part" and any(each.startswith("plays delay") for each in wanted)
                if wanted != got:
                    raise SystemExit(f"request {count}: {line}\n  original {wanted}\n  ours     {got}")
    for case in ("wants 0 for 0", "wants 1 for 1", "wants 1 for 2", "wants 0 for 1", "to none", "to 0", "to 1", "to 2", "into 0", "into 2", "into 4", "plays use", "plays usevalve", "plays frozenusevalve", "another cave", "goes", "valve waits", "stays 0",
                 "stays 1", "it is 2", "it is 6", "waits 0", "waits 1", "held 0 0", "held 1 0", "held 1 1", *(f"kept {each}" for each in KEPT)):
        if found[case] < 50:
            raise SystemExit(f"hardly any case of {case}: {found[case]}")
    print(f"{count} requests alike, {found['plays usevalve'] + found['plays frozenusevalve']} times into a valve")


if __name__ == "__main__":
    main()
