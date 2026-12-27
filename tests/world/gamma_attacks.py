#!/usr/bin/env python3
"""The attacks of a Gamma Metroid, ours (src/game/world/gamma_attacks.h, gamma_ai.h) against the original's: the settings of all that are ported, and their presets (0x3E90C4), which one comes first of those
that may begin (0x312BE8 with 0x5A1DA8, after 0x25794C has kept the last ones), whether its ram, its two stings and its electric floor may begin (0x5C0934, 0x5AEA8C, 0x5A48A0, 0x5BB040), with which action a
sting begins (0x5C2074) and what is kept of it (0x310C78), and what the electric floor does in a step (0x3970E0, 0x396FDC). States, numbers and places are drawn.

Stood in for: as in `gamma_ai`; whether the way of its ram is free (0x5B7A10: yes; `alpha_ram` has it), and whether her collider touches the electric floor (0x1FBB34: drawn), and what plays (0x5B3498).
Run by the test ledger (docs/testing.md), which sets MSR_PROGRAM."""
import collections
import os
from pathlib import Path
import random
import subprocess
import sys

sys.path.insert(0, str(Path(__file__).resolve().parent))
import gamma_ai  # noqa: E402
from gamma_ai import attack_choice, bits, byte, guest, now, out, room, uc, word  # noqa: E402

S0, PRESET, FREE, TOUCH, ALL = attack_choice.S0, 0x77C4A0, 0x5B7A10, 0x1FBB34, 0x3E90C4
# Each attack's place in the AI and in the settings, in their order there.
ATTACKS = ((0xE30, 0x31C), (0xFE4, 0x530), (0xFFC, 0x5C8), (0x1058, 0x788), (0x10D8, 0xA84), (0x10F0, 0xB10), (0x110C, 0xBAC))
RAM, STING, UNBLOCKABLE, ELECTRIFY = range(4)
MAY = (0x5C0934, 0x5AEA8C, 0x5A48A0, 0x5BB040)
GIVEN = (0x210, 0x214, 0x218, 0x21C, 0x228, 0x22C, 0x230, 0x234, 0x238)
STINGS = ("-", "attackstinginit", "attackstinginitlonger", "attackstinginitshorter")
found = collections.Counter()


class Every:
    def __contains__(self, _):
        return True


def stand_in(at, its):
    if at in guest.HOOKS:
        uc.hook_del(guest.HOOKS.pop(at))
    guest.CALLED[at] = its
    guest.HOOKS[at] = uc.hook_add(guest.UC_HOOK_CODE, guest.at_call, begin=at, end=at)


def touches():
    guest.put(guest.arg(0), int(now["touches"]))
    return guest.arg(0)


class Original(gamma_ai.Original):
    def __init__(self):
        super().__init__()
        stand_in(FREE, lambda: 1)
        stand_in(TOUCH, touches)
        self.plays = room(4)
        stand_in(0x5B3498, lambda: self.plays)
        guest.put(0x76F218, room(0x200))             # what all share for the electric ground: nobody is at it
        self.hers_moves, self.hers_shape = room(0x500), room(0x90)
        guest.put(self.hers_moves + 0x240, self.hers_shape)
        for each in (0x148, 0x14C):
            guest.put(self.target + each, self.hers_moves)
        guest.new_name(0x708218, b"electrify")
        guest.put(self.its_moves + 0x28, room(0x200))
        guest.put(self.its_moves, 0x6CD91C)          # its own, where `gamma_ai` has a made up one
        everything = Every()
        now["is"].update({self.hers_moves: everything, self.gamma: everything, self.its_moves: everything, **{self.settings + at: everything for _, at in ATTACKS}})
        for offset, _ in ATTACKS:
            guest.put(self.gamma + offset + 8, self.entity)

    def do(self, what, *given):
        a, its, entity, moves = self.gamma, self.settings, self.entity, self.its_moves
        if what == "settings":
            uc.mem_write(its + 0x1C0, bytes([given[0]]))
            for offset, value in zip(GIVEN, given[1:], strict=True):
                guest.put(its + offset, value)
            guest.put(its + 0x60, bits(300), bits(600))       # what is near and what is far: without them nothing has a chance
            uc.hook_del(guest.HOOKS.pop(ALL))
            guest.put(PRESET + 8, 0x390094)          # what makes a preset
            guest.call(ALL, its)
            stand_in(ALL, guest.CALLED[ALL])
            for i, (attack, at) in enumerate(ATTACKS):
                at += its
                guest.put(a + attack + 0xC, at)
                if i != RAM:
                    guest.put(a + attack + 0x10, at, at)
                else:
                    guest.put(a + attack + 0x174, at)
                out.append(f"'{guest.said(at + 0x24)}' '{guest.said(at + 0x20)}' '{guest.said(at + 0x70)}' " + " ".join(str(byte(at + each)) for each in (0x28, 0x29, 0x50, 0x51)) + "".join(
                    f" {word(at + each):x}" for each in (0x2C, 0x48, 0x4C, 0x54, 0x58, 0x5C, 0x60, 0x64, 0x68, 0x6C, 0x74, 0x78, 0x7C, 0x80)))
                for preset in guest.words(word(at + 8), word(at + 0xC)):
                    out.append("preset " + " ".join(f"{word(preset + each):x}" for each in (0x18, 0x1C, 0x20, 0x24, *range(0x28, 0x40, 4), 0x44)) + f" {byte(preset + 0xC)} {byte(preset + 0x40)} {byte(preset + 0x41)}")
                if i not in (RAM, ELECTRIFY):
                    out.append("minds " + " ".join(str(byte(at + each)) for each in range(0x84, 0x89)))
            text = lambda which, *offsets: " ".join(f"'{guest.said(its + ATTACKS[which][1] + each)}'" for each in offsets)          # noqa: E731
            number = lambda which, *offsets: " ".join(f"{word(its + ATTACKS[which][1] + each):x}" for each in offsets)              # noqa: E731
            out.append(f"ram {text(RAM, 0x84, 0x88, 0x8C, 0xA4, 0xE0, 0xE4)} {number(RAM, *range(0x90, 0xA4, 4), *range(0xA8, 0xB4, 4), *range(0xB8, 0xE0, 4), 0xE8)}")
            out.append(f"sting {number(STING, 0x8C)} {text(STING, 0x90, 0x94)}")
            out.append(f"electrify {number(ELECTRIFY, 0x84, 0x88, 0x8C, 0x90, 0x98, 0x9C)} {text(ELECTRIFY, 0x94)}")
            out.append(f"landing {number(5, 0x8C, 0x90)} {text(5, 0x94, 0x98)}")
        elif what == "chances":
            for i, (_, at) in enumerate(ATTACKS):
                guest.new_name(its + at + 0x70, given[i].strip("-").encode())
                preset = word(word(its + at + 8))
                guest.put(preset + 0x28, *[given[7 + i]] * 3)
        elif what == "made":
            guest.call(0x25794C, a, a + ATTACKS[given[0]][0], 1)
        elif what == "order":
            mask, now["random"] = given[0], [given[1]]
            guest.call(0x2E3E90, asked := room(0x30), entity, a + 0x1DC)
            nodes = [i for i in range(len(ATTACKS)) if mask >> i & 1]
            at = [room(8) for _ in nodes]
            for i, (node, which) in enumerate(zip(at, nodes)):
                guest.put(node, a + ATTACKS[which][0], at[i + 1] if i + 1 < len(at) else 0)
            guest.put(asked + 0x1C, len(at), at[0] if at else 0, at[-1] if at else 0)
            guest.call(0x312BE8, a, asked, 0)
            node, order, places = word(asked + 0x20), "", [a + attack for attack, _ in ATTACKS]
            while node:
                order += str(places.index(word(node)))
                node = word(node + 4)
            out.append(f"order {order or '-'} of {word(asked + 0x1C)} drawn {1 - len(now['random'])}")
        elif what == "begun":
            guest.new_name(a + 0xE18, given[1].strip("-").encode())
            guest.new_name(self.plays, given[2].encode())
            guest.put(entity + 0x15C, self.animations[0])
            guest.call(0x310C78, a, a + ATTACKS[given[0]][0])
            out.append(f"last '{guest.said(a + 0xE18)}'")
        elif what == "sting":
            last, longer, shorter, now["random"] = given[0], given[1], given[2], [given[3]]
            at = its + ATTACKS[STING][1]
            guest.new_name(a + 0xE18, last.strip("-").encode())
            guest.new_name(at + 0x90, longer.strip("-").encode())
            guest.new_name(at + 0x94, shorter.strip("-").encode())
            guest.call(0x5C2074, at, entity)
            out.append(f"begins with '{guest.said(uc.reg_read(guest.R[0]))}'")
        elif what == "may":
            which, flags, held, free_for, not_flying, hold, look, x, her_x, her_y = given
            flag = lambda i: flags >> i & 1          # noqa: E731
            for i, (at, size) in enumerate(((a + 0xCCC, 1), (a + 0xCEC, 1), (a + 0xCED, 1), (a + 0xCEE, 1), (a + 0x1A0, 1), (a + 0x2E, 1), (moves + 0x81, 1))):
                uc.mem_write(at, bytes([flag(i)]))
            now["tags"][0].clear()
            now["tags"][0].update({"Flying"} if flag(7) else ())
            guest.new_name(a + 0x8B8, guest.said(its + ATTACKS[which][1] + 0x24).encode() if flag(8) else b"")
            guest.put(a + 0xDA8, 0 if flag(9) else 0xFFFFFFFF)
            uc.mem_write(a + 0xD20, bytes([flag(9)]))
            guest.put(a + 0x1A4, 0)
            guest.put(a + 0x7F4, bits(5))
            guest.put(a + 0x1C4, 0)
            now["target"], now["touches"] = self.target, flag(11)
            guest.put(entity + 0x184, holds := room(0xFC) if held else 0)
            if held:
                guest.put(holds + 0xD4, free_for)
                if held > 1:
                    guest.put(holds + 0x38, handle := room(0xC))
                    guest.put(handle + 8, entity)
            guest.put(its + ATTACKS[STING][1] + 0x8C, hold)
            guest.put(moves + 0x358, not_flying)
            guest.put(moves + 0x48, look, 0, 0)
            for whom, places in ((entity, (x, 0)), (self.target, (her_x, her_y))):
                guest.put(whom + 0x70, places[0])
                guest.put(whom + 0x80, places[1])
                guest.put(whom + 0x90, 0)
            guest.put(entity + 0x1A0, self.colliders)
            guest.new_name(self.row, b"electrify")
            guest.put(self.row + 0x18, self.body)
            guest.call(0x2E3E90, asked := room(0x30), entity, a + 0x1DC)
            uc.mem_write(asked + 0x11, bytes([flag(10)]))
            now["random"] = [0] * 4
            guest.call(MAY[which], a + ATTACKS[which][0], asked, 0)
            out.append(f"may {which} {uc.reg_read(guest.R[0]) & 0xFF}")
            guest.put(entity + 0x184, 0)
        elif what == "electric":
            begins, frozen, on, since, lasts, delta = given
            at = a + ATTACKS[ELECTRIFY][0]
            uc.mem_write(a + 0xCCC, bytes([frozen]))
            uc.mem_write(at + 0x18, bytes([on]))
            guest.put(at + 0x1C, since)
            guest.put(its + ATTACKS[ELECTRIFY][1] + 0x98, lasts)
            if begins:
                guest.call(0x3970E0, at)
            uc.reg_write(S0, delta)
            guest.call(0x396FDC, at)
            out.append(f"on {byte(at + 0x18)} for {word(at + 0x1C):x} taken {byte(word(0x76F218) + 0x164)}")
            uc.mem_write(word(0x76F218) + 0x164, b"\0")
        done = out[:]
        out.clear()
        return done


def requests(rng):
    a = rng.choice
    yield "settings", a((0, 1)), *(bits(rng.uniform(0, 9)) for _ in GIVEN)
    for _ in range(12):
        yield "chances", *(a(("-", "-", "-", "one", "two")) for _ in ATTACKS), *(bits(a((1, 1, 1, 2, 0.5, 0, -1))) for _ in ATTACKS)
        for _ in range(8):
            if rng.random() < 0.6:
                yield "made", rng.randrange(len(ATTACKS))
            yield "order", rng.randrange(1 << len(ATTACKS)) & a((0x7F, 0x1F, 0x1F, 0x0F)), rng.randrange(1 << 31)
        for _ in range(8):
            yield "begun", a((STING, STING, STING, UNBLOCKABLE, RAM)), a(STINGS), a(STINGS[1:])
            yield "sting", a(STINGS), a((STINGS[2], STINGS[2], STINGS[2], "-")), a((STINGS[3], STINGS[3], STINGS[3], "-")), rng.randrange(1 << 31)
        for which in (RAM, STING, UNBLOCKABLE, ELECTRIFY) * 6:
            is_so = lambda bit, chance: int(rng.random() < chance) << bit                            # noqa: E731
            flags = (is_so(0, 0.15) | is_so(1, 0.1) | is_so(2, 0.1) | is_so(3, 0.1) | is_so(4, 0.95) | is_so(5, 0.9) | is_so(6, 0.1) | is_so(7, 0.95 if which == RAM else 0.05) | is_so(8, 0.3) | is_so(9, 0.8)
                     | is_so(10, 0.8) | is_so(11, 0.9))
            x = rng.uniform(-500, 500)
            side = a((1, 1, -1))
            yield ("may", which, flags, a((0, 0, 1, 2)), bits(a((0, 10, 60))), bits(a((3.9, 4, 4.1, 9, 9))), bits(a((50, 50, 0))), bits(side), bits(x), bits(x + a((1, 1, 1, -1, 0)) * side * a((100, 250, 319, 330))),
                   bits(rng.uniform(-60, 60)))
        for _ in range(6):
            yield "electric", int(rng.random() < 0.3), int(rng.random() < 0.2), int(rng.random() < 0.8), bits(rng.uniform(0, 3)), bits(rng.uniform(0, 3)), bits(a((1 / 30, 1 / 60)))


def main():
    rng = random.Random("gamma_attacks")
    ours = subprocess.Popen([os.environ["MSR_PROGRAM"]], stdin=subprocess.PIPE, stdout=subprocess.PIPE, text=True)

    def send(*line):
        print(*(each if isinstance(each, str) else f"{each:x}" for each in line), file=ours.stdin, flush=True)
        said = []
        while (its := ours.stdout.readline()) not in (".\n", ""):
            said.append(its.rstrip("\n"))
        return said

    count = 0
    for _ in range(60):
        theirs = Original()
        send("new")
        for line in requests(rng):
            wanted, got = theirs.do(*line), send(*line)
            count += 1
            if line[0] != "settings":
                found.update(f"order {each.split()[1][0]} of {'more' if each.split()[3] > '1' else 'one'}" if each[:5] == "order" else each[:4] if each[:3] == "on " else each for each in wanted)
            if wanted != got:
                raise SystemExit(f"request {count}: {line}\n  original " + "\n           ".join(wanted) + "\n  ours     " + "\n           ".join(got))
    for case in (*(f"may {which} {may}" for which in range(4) for may in (0, 1)), *(f"order {which} of more" for which in range(5)), "order 5 of one", "order 6 of one", *(f"begins with '{each}'" for each in STINGS[1:]),
                 "on 0", "on 1", "plays attackelectrifyend 0"):
        if found[case] < 20:
            raise SystemExit(f"hardly any case of {case}: {found[case]}")
    print(f"{count} requests alike; the ram may {found['may 0 1']} times, the stings {found['may 1 1'] + found['may 2 1']}, the electric floor {found['may 3 1']}")


if __name__ == "__main__":
    main()
