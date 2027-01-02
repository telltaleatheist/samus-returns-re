#!/usr/bin/env python3
"""What the Diggernaut attacks with and in which order, ours (src/game/world/diggernaut_drills.h, diggernaut_ai.h) against the original's: the list of its nine attacks with their presets (0x43FA74), with which action the whipping and the
turning of its drills and its turning lasers begin (0x5CBEC8, 0x5CBE3C, 0x5CBD90) and the rocks (0x5CBC94) out of what plays and by the side she is on, what they do as they begin and end (0x4435A4, 0x443548, 0x442FB0, 0x442F54), what follows each time an action of theirs has ended (0x443320,
0x442E1C) with the attack that they go over into (0x3DAFF0, 0x325124, 0x3D94F4), the waves of the drills in the floor (0x44299C) and that what shows them goes with the attack (0x442AD4), and in which order all are tried (0x3DBFD4, 0x5A1DA8). Of its
lasers, the vortex and the rocks only the settings are compared here (`diggernaut_lasers`, `diggernaut_vortex` and `diggernaut_rocks` have the rest).

Stood in for: as in `diggernaut_ai`, and what plays (0x5B3498), who is told of an action's end (0x3519B4) and no longer (0x353148), the start and the end of an attack by its part (0x2E674C, 0x326660), who may attack (0x5E19D4), where a joint
is (0x1BD000), what sends a wave (0x36F4A0) and makes an actor (0x1C8540: none), and random numbers (0x103580: drawn). What is seen where the drills strike is looked at in `diggernaut_drills_in_play`, and so is where the waves are.
Run by the test ledger (docs/testing.md), which sets MSR_PROGRAM."""
import collections
import os
from pathlib import Path
import random
import subprocess
import sys

sys.path.insert(0, str(Path(__file__).resolve().parent))
import diggernaut_ai  # noqa: E402
from diggernaut_ai import BOSS, DIGGERNAUT, attack_choice, bits, byte, guest, now, out, room, uc, word  # noqa: E402

AI, PRESET, MAY, ENDS, STARTS, MAY_START = attack_choice.AI, attack_choice.PRESET, *range(0x7400, 0x7410, 4)
PLAIN, PLAIN_SETTINGS = 0x6E0704, 0x2EC3FC
# Their names, places in the machine and in its settings, and for those that ours has the class and how it and its settings are made.
ATTACKS = (("WHIPPINGDRILLS", 0xC44, 0x194, 0x6DFC90, 0x518820), ("ROTATINGDRILLS", 0xC6C, 0x23C, 0x6DFC44, 0x518724), ("CRUSHINGDRILLS", 0xC90, 0x2C0, 0x6DFBF8, 0x5186A8), ("ROTATINGLASER1", 0xCA8, 0x348, PLAIN, 0x518514),
           ("ROTATINGLASER2", 0xCF8, 0x3E4, PLAIN, 0x518514), ("MULTIPLEPIERCINGLASER", 0xD48, 0x480, PLAIN, 0x5461D0), ("ABSORPTIONVORTEX", 0xD78, 0x508), ("ROCKTHROWING", 0xE20, 0x5AC, PLAIN, 0x5172BC), ("ROCK+LASER", 0xE94, 0x67C, PLAIN, 0x5172BC))
WHIPS = ("attackwhippingdrillsl2rinit", "attackwhippingdrillsl2r", "attackwhippingdrillsl2rend", "attackwhippingdrillsl2rturn", "attackwhippingdrillsr2linit", "attackwhippingdrillsr2l", "attackwhippingdrillsr2lend", "attackwhippingdrillsr2lturn")
PLAYED = ("-", "relax", "attackrockthrowing", "attackrotatingdrills", "attackwhippingdrillsl2r", "attackwhippingdrillsr2l")
NAMES = {0x7320C8: "attackwhippingdrillsl2r", 0x7320CC: "attackwhippingdrillsr2l", 0x7320D0: "attackrotatingdrills", 0x7320D4: "attackrotatingdrills2rotlaser", 0x7320D8: "attackrockthrowing", 0x7320DC: "attackrockthrowing2rotlaser",
         0x732678: "manicminerbotcrushing", 0x732670: "L01_Drill_SKN", 0x732674: "R01_Drill_SKN", 0x73267C: "fDamageManicMinerBotCrushingDrillsSonicWave", 0x708300: "floorshockwave", 0x732E00: "attackrotatingdrills", 0x732E04: "attackrotatingdrillsend",
         0x731EE4: "attackwhippingdrillsl2r", 0x731EE8: "attackwhippingdrillsl2r2rotdrills", 0x731EEC: "attackwhippingdrillsr2l", 0x731EF0: "attackwhippingdrillsr2l2rotdrills", 0x731EF4: "attackrockthrowing", 0x731EF8: "attackrockthrowing2rotdrills",
         0x7322AC: "attackrotatingdrills", 0x7322B0: "attackrotatingdrills2whippingleft", 0x7322B4: "attackrotatingdrills2whippingright", 0x7322B8: "attackrockthrowing", 0x7322BC: "attackrockthrowing2whippingleft", 0x7322C0: "attackrockthrowing2whippingright",
         0x731D00: "attackwhippingdrillsl2r", 0x731D04: "attackwhippingdrillsl2r2rock", 0x731D08: "attackwhippingdrillsr2l", 0x731D0C: "attackwhippingdrillsr2l2rock", 0x731D10: "attackrotatingdrills", 0x731D14: "attackrotatingdrills2rock"}
found = collections.Counter()


def plays():
    out.append(f"plays {guest.said(guest.arg(1))} {uc.reg_read(attack_choice.S0):x} {guest.arg(2):x}")
    return 1


def attacks():
    out.append(f"attacks {guest.said(guest.arg(1))} {uc.reg_read(attack_choice.S0):x} {guest.arg(2):x}")
    return now["starts"]


def sends():
    wave = guest.arg(0)
    out.append(f"wave '{guest.said(wave + 0xD8)}' '{guest.said(wave + 0x6C)}' {byte(wave + 0x98)} " + " ".join(f"{word(wave + each):x}" for each in (8, 0x84, 0x9C, 0xA0, 0xA4, 0xA8, 0xAC)))
    return 0


STANDS = {0x1E1FF8: plays, 0x5B3498: lambda: now["own"].plays, 0x3519B4: lambda: out.append("listens") or 0, 0x353148: lambda: out.append("no longer") or 0, MAY: lambda: int(guest.arg(0) in now["who"]), ENDS: lambda: out.append("ends") or 0,
          STARTS: attacks, MAY_START: lambda: 1, 0x1BD000: lambda: 0, 0x36F4A0: sends, 0x1C8540: lambda: 0, 0x19E80C: lambda: now["target"], 0x1D71EC: lambda: out.append("goes") or 0}
for each, its in STANDS.items():
    if each in guest.HOOKS:
        uc.hook_del(guest.HOOKS.pop(each))
    guest.CALLED[each] = its
    guest.HOOKS[each] = uc.hook_add(guest.UC_HOOK_CODE, guest.at_call, begin=each, end=each)


class Original(diggernaut_ai.Original):
    def __init__(self):
        super().__init__()
        a, its = self.its, self.settings
        for at, text in NAMES.items():
            guest.new_name(at, text.encode())
        self.plays, self.ended, self.other = room(4), room(8), room(0xF8)
        guest.put(self.ended, 1, self.other)
        now["is"][a] = BOSS, DIGGERNAUT, AI
        now.update(own=self, who=(), starts=1, random=[])
        guest.put(self.entity + 0x190, self.part)
        guest.put(a + 0x1EC, 4, guest.ALLOCATOR)     # the list of what it did
        guest.new_name(a + 0x8B8, b"")
        guest.put(0x77C4A0 + 8, 0x390094)            # what makes a preset
        guest.put(starts := room(0x100), *guest.words(0x6DDEB4, 0x40))
        guest.put(starts + 0x80, STARTS, MAY_START, ENDS)
        guest.put(self.part, starts)
        self.tables = {}
        for _, attack, at, *made in ATTACKS:
            guest.call(made[1] if made else PLAIN_SETTINGS, its + at)
            if at == 0x508:                          # this one is only made in a place of its own
                guest.call(0x51A474, guest.ALLOCATOR)
                uc.mem_write(its + at, bytes(uc.mem_read(uc.reg_read(guest.R[0]), 0xA4)))
            guest.put(table := room(0x50), *guest.words(made[0] if made else PLAIN, 0x11))
            guest.put(table + 0x24, MAY)
            guest.put(a + attack, table, 0, self.entity, its + at)
            if made and made[0] != PLAIN:            # of its lasers only the settings are asked for here
                guest.put(a + attack + 0x10, its + at)
            now["is"][its + at] = attack_choice.SETTINGS,
        guest.put(a + 0x818, len(ATTACKS), *(a + attack for _, attack, *_ in ATTACKS))

    def tells(self):
        a = self.its
        out.append(f"is {byte(a + 0xBA8)} {byte(a + 0xBA9)} {word(a + 0xB14):x} {word(a + 0xB18):x} {word(a + 0xC44 + 0x14)}")

    def do(self, what, *given):
        a, its = self.its, self.settings
        if what == "attacks":
            guest.put(its + 0x60, bits(300), bits(600))
            guest.put(its + 0x750, *given[:3])
            guest.put(its + 0x75C, *given[9:16])
            guest.put(its + 0x798, *given[3:9])
            guest.call(0x43FA74, its)
            for _, _, at, *_ in ATTACKS:
                at += its
                out.append(f"'{guest.said(at + 0x24)}' '{guest.said(at + 0x20)}' {byte(at + 0x28)} {byte(at + 0x29)} {byte(at + 0x50)} {byte(at + 0x51)}" + "".join(f" {word(at + each):x}" for each in (0x2C, 0x48, 0x4C, 0x54, 0x58, 0x5C, 0x60, 0x64, 0x74, 0x78, 0x7C, 0x80)))
                for preset in guest.words(word(at + 8), word(at + 0xC)):
                    now["is"][preset] = (PRESET,)
                    out.append("preset" + "".join(f" {word(preset + each):x}" for each in (*range(0x18, 0x40, 4), 0x44, 0x50, 0x54)) + "".join(f" {byte(preset + each)}" for each in (0xC, 0x40, 0x41, 0x4C)))
            out.append(f"{word(its + 0x194 + 0xA4)} {word(its + 0x2C0 + 0x84):x} " + " ".join(guest.said(its + 0x194 + each) for each in range(0x84, 0xA4, 4)))
            for at in (its + 0x348, its + 0x3E4):
                out.append(" ".join(guest.said(at + each) for each in range(0x84, 0x94, 4)) + f" {word(at + 0x94)} {word(at + 0x98)}")
            out.append(f"{guest.said(its + 0x480 + 0x84)} {word(its + 0x508 + 0xA0):x}")
            for at in (its + 0x5AC, its + 0x67C):
                out.append(" ".join(guest.said(at + each) for each in (*range(0x84, 0xA4, 4), 0xC4, 0xC8, 0xCC)) + f" {word(at + 0xA4)} {byte(at + 0xB4)}" + "".join(f" {word(at + each):x}" for each in (0xA8, 0xAC, 0xB0, 0xB8, 0xBC, 0xC0)))
        elif what == "stands":
            there, x, hers, name = given
            now["target"] = self.target if there else 0
            uc.mem_write(self.entity + 0xBC, b"\3")
            uc.mem_write(self.target + 0xBC, b"\3")
            guest.put(self.entity + 0x70, x)
            guest.put(self.target + 0x70, hers)
            guest.new_name(self.plays, name.strip("-").encode())
        elif what == "action":
            uc.mem_write(a + 0xB1C, bytes(given[1:]))    # which arm it has lost
            guest.call({0: 0x5CBEC8, 1: 0x5CBE3C, 3: 0x5CBD90, 4: 0x5CBD90, 7: 0x5CBC94, 8: 0x5CBC94}[given[0]], its + ATTACKS[given[0]][2], self.entity)
            uc.mem_write(a + 0xB1C, bytes(2))
            out.append(f"begins with {guest.said(uc.reg_read(guest.R[0]))}")
        elif what == "state":
            for at, value in zip((0xBA8, 0xBA9), given[:2]):
                uc.mem_write(a + at, bytes([value]))
            guest.put(a + 0xB14, given[2], given[3])
            guest.put(a + 0x1C0, given[4])
        elif what == "begins":
            which, count = given
            guest.put(a + 0xC44 + 0x14, count)
            guest.call((0x4435A4, 0x442FB0)[which], a + ATTACKS[which][1])
            self.tells()
            guest.call((0x443548, 0x442F54)[which], a + ATTACKS[which][1])
        elif what == "ended":
            which, name, count, now["starts"], now["who"], now["random"] = *given[:4], self.those(given[4]), list(given[5:])
            guest.new_name(self.other + 0x20, name.encode())
            guest.put(a + 0xC44 + 0x14, count)
            guest.call((0x443320, 0x442E1C)[which], a + ATTACKS[which][1], self.ended)
            out.append(f"stays {uc.reg_read(guest.R[0]) & 0xFF} drawn {len(given) - 5 - len(now['random'])}")
            self.tells()
            said = out[:]
            for i, ends in enumerate((0x443548, 0x442F54)):   # whichever began listens no more
                guest.call(ends, a + ATTACKS[i][1])
            out[:] = said
        elif what == "strikes":
            guest.put(0x78E4AC + 0x190, given[0])
            guest.put(self.entity + 0x160, self.model)
            guest.call(0x44299C, a + ATTACKS[2][1])
            guest.put(self.entity + 0x160, 0)
        elif what == "struck":
            guest.put(ref := room(0xC), 0, 1000, self.other if given[0] == 2 else 0)
            guest.put(a + ATTACKS[2][1] + 0x14, ref if given[0] else 0)
            guest.call(0x442AD4, a + ATTACKS[2][1])
            kept = word(a + ATTACKS[2][1] + 0x14)
            out.append(f"keeps {int(kept != 0 and word(kept + 8) != 0)}")
        elif what == "done":
            guest.put(guest.GAME + 0x1860, given[0])
            guest.call(0x25794C, a, a + ATTACKS[given[1]][1], 1)
        elif what == "order":
            now["who"], now["random"] = self.those(given[0]), list(given[1:])
            guest.call(0x2E3E90, asked := room(0x30), self.entity, a + 0x1DC)
            guest.call(0x256CC4, a, asked, 0)
            their, node, order = {a + attack: i for i, (_, attack, *_) in enumerate(ATTACKS)}, word(asked + 0x20), ""
            while node:
                order += str(their[word(node)])
                node = word(node + 4)
            out.append(f"order {order} drawn {len(given) - 1 - len(now['random'])}")
        done = out[:]
        out.clear()
        return done

    def those(self, who):
        return [self.its + attack for i, (_, attack, *_) in enumerate(ATTACKS) if who >> i & 1]


def requests(rng):
    a = rng.choice
    yield "attacks", bits(rng.uniform(0.1, 3)), rng.randrange(1, 5), rng.randrange(1, 5), *(each for _ in range(3) for each in a(((2, 2), (2, 3), (1, 4)))), *(bits(rng.uniform(100, 3000)) for _ in range(7))
    chance = lambda: rng.randrange(1 << 31)          # noqa: E731
    for _ in range(300):
        x = rng.uniform(-900, 900)
        yield "stands", a((0, 1, 1, 1, 1)), bits(x), bits(a((x, x - 1, x + 1, x - 700, x + 700, float("nan")))), a(PLAYED)
        yield "action", 0, 0, 0
        yield "action", 1, 0, 0
        yield "action", a((3, 4)), 0, 0
        yield "action", a((7, 8)), a((0, 0, 1)), a((0, 0, 1))
        preset = a((0, 0, 0, 1, 2))
        yield "state", a((0, 1, 1)), a((0, 1, 1)), a((0, 1, 2, 3, 0xFFFFFFFF)), a((0, 1, 2, 3)), preset
        yield "begins", a((0, 1)), rng.randrange(4)
        yield "done", bits(rng.uniform(0, 100)), a((0, 1, *range(9)))
        for _ in range(3):
            who = a((511, rng.randrange(512), (0b10001011, 0b101010000, 0b1100100)[preset], 3, 0b11 if preset == 0 else 4, 1 << rng.randrange(9), 0))
            yield "order", who, *(chance() for _ in range(12))
        which = a((0, 0, 1))
        yield ("ended", which, a((WHIPS[1], WHIPS[5], WHIPS[1], WHIPS[5], WHIPS[3], WHIPS[0], "attackrotatingdrills") if which == 0 else ("attackrotatingdrills", "attackrotatingdrills", "attackrotatingdrillsinit")), rng.randrange(4), a((0, 1, 1)), who,
               *(chance() for _ in range(12)))
    for _ in range(5):
        yield "strikes", bits(rng.uniform(1, 200))
        for shows in range(3):                       # nothing, something gone since, something
            yield "struck", shows


def main():
    rng = random.Random("diggernaut_drills")
    ours = subprocess.Popen([os.environ["MSR_PROGRAM"]], stdin=subprocess.PIPE, stdout=subprocess.PIPE, text=True)

    def send(*line):
        print(*(each if isinstance(each, str) else f"{each:x}" for each in line), file=ours.stdin, flush=True)
        said = []
        while (its := ours.stdout.readline()) not in (".\n", ""):
            said.append(its.rstrip("\n"))
        return said

    count = 0
    for _ in range(10):
        theirs = Original()
        send("new")
        last = []
        for line in requests(rng):
            wanted, got = theirs.do(*line), send(*line)
            count += 1
            last = (last + [line])[-8:]
            found.update(" ".join(each.split()[:3 if each.startswith("begins") else 2]) for each in wanted if each.split()[0] in ("plays", "begins", "attacks", "listens", "no", "stays", "ends", "wave"))
            if line[0] == "order":
                found[f"first is {wanted[0].split()[1][:1]}"] += 1
            if wanted != got:
                raise SystemExit(f"request {count}: {last}\n  original " + "\n           ".join(wanted) + "\n  ours     " + "\n           ".join(got))
    for case in ("listens", "no longer", "ends", "stays 0", "stays 1", "wave 'floorshockwave'", *(f"plays {each}" for each in (WHIPS[2], WHIPS[3], WHIPS[6], WHIPS[7], "attackrotatingdrillsend")), *(f"first is {each}" for each in range(9)),
                 *(f"begins with {each}" for each in (WHIPS[0], WHIPS[4], "attackrotatingdrillsinit", *(f"{first}2whipping{side}" for first in ("attackrotatingdrills", "attackrockthrowing") for side in ("left", "right")),
                                                      "attackwhippingdrillsl2r2rotdrills", "attackwhippingdrillsr2l2rotdrills", "attackrockthrowing2rotdrills", "attackrotatinglaserstage1init", "attackrotatinglaserstage2init", "attackwhippingdrillsl2r2rotlaser", "attackwhippingdrillsr2l2rotlaser",
                                                      "attackrotatingdrills2rotlaser", "attackrockthrowing2rotlaser", "attackrockthrowinginit", "attackrockthrowingleftinit", "attackrockthrowingrightinit", "attackwhippingdrillsl2r2rock", "attackwhippingdrillsr2l2rock",
                                                      "attackrotatingdrills2rock"))):
        if found[case] < 20:
            raise SystemExit(f"hardly any case of {case}: {found[case]}")
    print(f"{count} requests alike, {found['ends']} times over into another attack")


if __name__ == "__main__":
    main()
