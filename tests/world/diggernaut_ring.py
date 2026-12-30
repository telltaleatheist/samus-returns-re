#!/usr/bin/env python3
"""The ring around the Diggernaut's head in its last stage, ours (src/game/world/diggernaut_ring.h) against the original's: how it turns and rests, where its contacts are and when their light goes (0x3DCF68, 0x3DC9E0); the lightning that
warns and comes and goes, and where the camera's joint has the ring (0x3D9854); the bombs that it draws in (0x3D8F60); what one does that goes off there (0x3DD86C, 0x3DAAA8, 0x3DC30C); what its action says (0x3DB64C: the bombs' marks, that
the camera begins, that Samus turns to it); how it gets up (0x3D9618), and its end (0x3DCC0C). Joints, bombs around the ring, times and what is there already are drawn.

Stood in for: as in `diggernaut_ai`, with a model and effects: a material's color (0x586048, 0x5E0D98, 0x586214, 0x5861A8), an effect by its name and what it is told (0x26A488, 0x1C5C40, 0x17FF4C, 0x57D9B0, 0x57D998), where a joint is (0x19DFBC), a sound that ends (0x5933E0), the
game's camera (0x1802CC: none), which way someone faces (0x1D7200), that it dies (its life's vtable +0x88), and what all bosses do as they hear something of their action or died (0x258084, 0x2E9274).
Run by the test ledger (docs/testing.md), which sets MSR_PROGRAM."""
import collections
import math
import os
from pathlib import Path
import random
import struct
import subprocess
import sys

sys.path.insert(0, str(Path(__file__).resolve().parent))
import diggernaut_ai  # noqa: E402
from diggernaut_ai import attack_choice, bits, byte, guest, now, out, real, room, uc, word  # noqa: E402
from unicorn import arm_const  # noqa: E402

BOMB = 0x7931A4
NAMES = {0x73366C: "MP_ManicMtl00_21", 0x733644: "MP_ManicMtl00_15", 0x733648: "MP_ManicMtl00_07", 0x73364C: "MP_ManicMtl00_16", 0x733650: "MP_ManicMtl00_12", 0x733654: "MP_ManicMtl00_09", 0x733658: "MP_ManicMtl00_18", 0x73365C: "MP_ManicMtl00_13",
         0x733660: "MP_ManicMtl00_08", 0x733664: "MP_ManicMtl00_17", 0x733668: "MP_ManicMtl00_14", 0x733684: "headdamage", 0x733688: "headlightning", 0x73368C: "headexplosion", 0x733690: "headlightningfail", 0x733694: "drillbombleft",
         0x733698: "drillbombright", 0x73369C: "headbombup", 0x7336A0: "headbombleft", 0x7336A4: "headbombright"}
EFFECTS = ("headbombup", "headbombright", "headbombleft", "headlightning", "headexplosion", "headlightningfail", "elecrays", "drillbombleft", "drillbombright")
MATERIALS = tuple(f"MP_ManicMtl00_{i:02}" for i in (7, 8, 9, 12, 13, 14, 15, 16, 17, 18, 21))
RINGS = ("headringsmall", "headringbig", "headringdc")
DARKENS = (0xC1C, 0xC24, 0xC20, 0xC28, 0xC30, 0xC2C)
SIXTH = 1.0471976
LIT = bits(0.0), bits(0.9), bits(1.0), bits(1.0)
CHANGES = (0.0, 0), (1.35, 1), (5.25, 0), (9.15, 1), (13.05, 0), (16.95, 1), (20.85, 0), (23.4, 0)       # what the original works out as it starts, as the color above
diggernaut_ai.TAGS = (*diggernaut_ai.TAGS, "Manic Miner Bot Stop Head Rotation")
found = collections.Counter()


def color():
    its = [real(each) for each in guest.words(guest.arg(3), 4)]
    if guest.arg(2):
        raise SystemExit("another of the material's colors")
    now["colors"][guest.said(guest.arg(1))] = [bits(min(1.0, max(0.0, each))) for each in its]
    now["changes"].pop(guest.said(guest.arg(1)), None)
    return 1


def has_color():
    guest.put(guest.arg(3), *now["colors"][guest.said(guest.arg(1))])
    return 1


def changes(at):
    now["changes"][guest.said(guest.arg(1))] = [*(bits(min(1.0, max(0.0, real(each)))) for each in guest.words(at, 4)), uc.reg_read(arm_const.UC_ARM_REG_S0)]
    return 1


def effect():
    return now["effects"].get(guest.said(guest.arg(1)), {}).get("at", 0)


def switched(name, on, restarts):
    if name in now["effects"]:
        its = now["effects"][name]
        its["first"] |= bool(restarts or (on and not its["on"]))
        its["on"] = bool(on)
    return 0


def told(what):
    def its():
        for each in now["effects"].values():
            if each["at"] == guest.arg(0):
                each[what] = guest.words(guest.arg(1), 3)
        return 0
    return its


def sound():
    diggernaut_ai.sound()
    if now["heard"]:
        guest.put(guest.arg(0), now["playing"], 7)
    return guest.arg(0)


def joint():
    guest.put(guest.arg(2), *now["joints"][guest.said(guest.arg(1))])
    return 1


def ends():
    out.append(f"ends a sound {uc.reg_read(arm_const.UC_ARM_REG_S0):x}")
    return 0


FREED, ROOM, DIES = 0x7300, 0x7310, 0x7320           # functions of tables, beside those of alpha_ai
STANDS = {0x586048: color, 0x5E0D98: has_color, 0x586214: lambda: changes(guest.arg(3)), 0x5861A8: lambda: changes(word(uc.reg_read(attack_choice.attack.SP))), 0x26A488: effect, 0x1C5C40: lambda: switched(guest.said(guest.arg(1)), guest.arg(2), guest.arg(3)), 0x17FF4C: lambda: switched(guest.said(guest.arg(1)), 1, 0) if guest.arg(2) else 0,
          0x57D9B0: told("place"), 0x57D998: told("angles"), 0x19DFBC: joint, 0x593378: sound, 0x5933E0: ends, 0x1802CC: lambda: 0,
          FREED: lambda: 0, ROOM: lambda: room(guest.arg(1)), DIES: lambda: out.append(f"dies {guest.arg(1)} {guest.arg(2)}") or 0, 0x258084: lambda: 0, 0x2E9274: lambda: 0}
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
        guest.put(0x787D00, *LIT, *(each for at, on in CHANGES for each in (bits(at), on)))
        guest.put(0x733540, len(CHANGES))
        a = self.its
        uc.mem_write(a + 0xB31, b"\1" * 6)
        guest.put(a + 0xBA4, 0xFFFFFFFF)
        guest.put(own := room(0x30), 0)
        guest.put(own + 0x20, ROOM, FREED)
        guest.put(giver := room(4), own)
        guest.put(a + 0xBBC, giver)
        guest.put(lives := room(0x100), 0)
        guest.put(lives + 0x88, DIES)
        guest.put(self.its_life, lives)
        guest.put(self.settings + 0x7B0, bits(220.0))
        for offset, name in ((0x7B8, b"spark1"), (0x7BC, b"spark2"), (0x7C0, b"turns")):
            guest.new_name(self.settings + offset, name)
        guest.put(playing := room(8), playing, 7)
        for name, its in (("headringsmall", b"small"), ("headringbig", b"big")):
            guest.new_name(self.controls[name] + 0x24, its)
        for name in RINGS:
            guest.put(word(self.controls[name] + 0x14) + 0xC, *(bits(row == column) for row in range(3) for column in range(4)))
        guest.put(self.entity + 0x160, self.model)
        guest.put(self.entity + 0x60, self.level)
        self.effects = room(0x200)
        guest.put(self.entity + 0x194, self.effects)
        now.update(effects={}, changes={}, colors={each: [bits(1.0)] * 4 for each in MATERIALS}, joints={}, heard=0, playing=playing)

    def ring(self):
        a = self.its
        w = lambda *all: " ".join(f"{word(a + each):x}" for each in all)          # noqa: E731
        out.append(f"ring {byte(a + 0xB24)} {w(0xB2C)} " + " ".join(str(byte(a + 0xB31 + i)) for i in range(6)))
        out.append("places " + w(*range(0xB38, 0xB98, 4)))
        out.append(f"turned {w(0xB98, 0xB9C)} {byte(a + 0xBA0)} {w(0xBA4, 0xC10, 0xC18)}")
        out.append("darkens " + w(*DARKENS))
        out.append(f"heard {int(word(a + 0xC3C) != 0)}")
        node, bombs = word(a + 0xBB4), []
        while node:
            bombs.append(str(now["entities"].index(word(node))))
            node = word(node + 4)
        if len(bombs) != word(a + 0xBB0):
            raise SystemExit("its list of bombs is broken")
        out.append(" ".join(["bombs", *bombs]))
        for each in RINGS:
            at = word(self.controls[each] + 0x14)
            out.append(f"{each} {word(at + 4):x} " + " ".join(f"{each:x}" for each in guest.words(at + 0xC, 12)))
        out.append(" ".join(["effects", *(f"{name} {its['on']:d} {its['first']:d} " + " ".join(f"{each:x}" for each in (*its["place"], *its["angles"])) for name, its in now["effects"].items())]))
        out.extend(f"change {name} " + " ".join(f"{each:x}" for each in now["changes"][name]) for name in MATERIALS if name in now["changes"])
        out.append("colors " + " ".join(f"{each:x}" for name in MATERIALS for each in now["colors"][name]))

    def do(self, what, *given):
        a = self.its
        if what == "ringed":
            pass
        elif what == "effects":
            there, on, now["heard"], *lights = given
            guest.put(a + 0xBF0, *lights)
            now["effects"] = {}
            for i, name in enumerate(EFFECTS):
                if there >> i & 1:
                    guest.put(at := room(0x1D8), 0)
                    guest.put(at + 8, 0x0609F001)
                    now["effects"][name] = {"at": at, "on": bool(on >> i & 1), "first": False, "place": (0, 0, 0), "angles": (0, 0, 0)}
        elif what == "joints":
            now["joints"] = {"small": given[:12], "big": given[12:24]}
            for i, name in enumerate(RINGS[:2]):
                guest.put(word(self.controls[name] + 0x14) + 0xC, *given[24 + 12 * i:36 + 12 * i])
            guest.put(word(self.controls["headringdc"] + 0x14) + 4, given[48])
        elif what == "ring":
            began, clock, step, *there = given[:9]
            uc.mem_write(a + 0xB24, bytes([began]))
            guest.put(a + 0xB2C, clock)
            guest.put(a + 0xBA4, step)
            uc.mem_write(a + 0xB31, bytes(there))
            angle, rests, stopped, dies, bursts, *darkens = given[9:]
            guest.put(a + 0xB98, angle, rests)
            uc.mem_write(a + 0xBA0, bytes([stopped]))
            guest.put(a + 0xC10, dies)
            guest.put(a + 0xC18, bursts)
            for offset, value in zip(DARKENS, darkens, strict=True):
                guest.put(a + offset, value)
        elif what == "depth":
            guest.put(self.target + 0x90, given[0])
        elif what == "laid":
            its = now["entities"][given[0]]
            guest.call(0x3D8F60, a, its)
            out.append("lies " + " ".join(f"{word(its + each):x}" for each in (0x70, 0x80, 0x90)))
        elif what == "event":
            kind, moves, x = given
            guest.put(self.target + 0x150, moves and self.part)
            guest.put(self.target + 0x70, x)
            guest.call(0x3DB64C, a, kind, 0)
            guest.put(self.target + 0x150, 0)
        elif what == "died":
            guest.call(0x3DCC0C, a, 0)
        elif what == "shown":
            self.shows()
            self.ring()
        else:
            if what == "bombs":
                guest.put(a + 0xBB0, 0, 0, 0)
            done = super().do(what, *given)
            if what == "bombs":
                for bomb, body in zip(now["bombs"], now["entities"]):
                    guest.put(body + 0x148, bomb)
                    now["is"][bomb] = (BOMB,)
            return done
        done = out[:]
        out.clear()
        return done


def turned(rng, angle, at):
    """A matrix whose third column goes that way in the picture's plane."""
    size = rng.choice((1, 1, 1.3, 0.8))
    lean = rng.choice((0, 0, 0.05))
    rows = [[rng.uniform(-1, 1), rng.uniform(-1, 1), size * math.cos(angle)], [rng.uniform(-1, 1), rng.uniform(-1, 1), size * math.sin(angle)], [rng.uniform(-1, 1), rng.uniform(-1, 1), lean]]
    return [bits(each) for row, own in zip(rows, at) for each in (*row, own)]


def requests(rng, random_of):
    a = rng.choice
    chance = lambda of: rng.random() < of                                                             # noqa: E731
    yield ("settings", *(bits(1000.0) for _ in range(6)), bits(1.5), bits(a((8, 2))), *(2 for _ in range(6)), *(bits(1.0) for _ in range(7)), bits(1.0), 0)
    yield ("renew",)
    yield ("ringed",)
    yield ("shown",)
    for _ in range(25):
        yield "seconds", *(each for _ in diggernaut_ai.ACTIONS for each in (1, bits(a((1, 3.3)))))
        x, y = rng.uniform(-900, 900), rng.uniform(-900, 900)
        yield "place", *map(bits, (x, y, a((0, 30.0)), 300, 400, 100, 200))
        yield "her", 1
        yield "depth", bits(a((0.0, 50.0, rng.uniform(-200, 200))))
        yield "effects", a((0x1FF, 0x1FF, rng.randrange(0x200))), rng.randrange(0x200), a((0, 1)), *(bits(a((0.0, 1.0, rng.random(), 1.5))) for _ in range(8))
        # Where the ring and its contacts are, the small one's behind the big one's or between them.
        middle = x + rng.uniform(-50, 50), y + rng.uniform(-50, 50), rng.uniform(-100, 100)
        big = rng.uniform(-math.pi, math.pi)
        small = big + a((0, 0, 2, 4, 1, 3)) * SIXTH + a((0, 0.05, -0.2, 0.34, 0.36, rng.uniform(-0.5, 0.5)))
        yield ("joints", *turned(rng, small, (middle[0] + rng.uniform(-9, 9), middle[1], middle[2])), *turned(rng, big, middle), *turned(rng, rng.uniform(-3, 3), (1, 2, 3)), *turned(rng, rng.uniform(-3, 3), (4, 5, 6)),
               bits(a((0, 0, 0.0005, 1, 1, 1, 0.3))))
        left = [a((0, 1, 1, 1, 1, 1)) for _ in range(6)]
        if chance(0.5):                              # only one is left of each, and which goes with which
            left = [0] * 6
            left[rng.randrange(3)] = left[3 + rng.randrange(3)] = 1
        yield ("ring", a((0, 1)), bits(a((0, rng.uniform(0, 24), rng.uniform(0, 24)))), a((0xFFFFFFFF, *range(8))), *left, bits(a((0, rng.uniform(0, 6.3), a(range(7)) * SIXTH, a(range(7)) * SIXTH - 0.01))), bits(a((0, 0, 0, 0.01, 1.2))),
               a((0, 0, 1)), bits(a((0, 0, 0, 0.3, 0.01))), bits(a((0, 0, 0.15, 0.01))), *(bits(a((0, 0, 0.3, 0.01))) for _ in range(6)))
        yield ("is", a((2, 2, 1)), bits(500.0), bits(a((0, 3, 40))), 0, 0, a((1, 1, 1, 0)), a((1, 1, 1, 0)), 0, a((0, 1, 1, 2)), a((2, 2, 2, 2, 2, 1, 0)))
        yield "layers", *(0x100 for _ in diggernaut_ai.ROWS)
        yield "says", 1, 0, 0
        yield "step", bits(1 / 60)                   # it learns where its contacts are
        yield ("shown",)
        bombs = []
        for _ in range(rng.randrange(1, 6)):
            way, far = big + a((0, 2, 4, 4, 1)) * SIXTH + a((0, 0, 0.1, 0.31, 0.33, -0.31, rng.uniform(-1, 1))), a((50, 150, 200, 261, 263, rng.uniform(1, 400)))
            bombs.append((1, 1, 0, bits(middle[0] + far * math.cos(way)), bits(middle[1] + far * math.sin(way))))
        yield "bombs", *(each for bomb in bombs for each in bomb)
        for i in range(len(bombs)):
            yield "says", a((1, 1, 1, 1, 0)), 0, 0
            yield "laid", i
        for _ in range(12):
            yield "says", a((1, 1, 1, 0x21, 0x21, 0, 3, 5)), a((0, 2, 2, 2, 1)), a((0, 0, 0, 0, 2))
            what = rng.random()
            if what < 0.35:
                random_of()
                yield "hit", a((0x10, 0x10, 0x10, 0x10, 4)), bits(20.0), a((0, 0, 3, len(diggernaut_ai.ROWS))), rng.randrange(len(bombs) + 1), 0
            elif what < 0.55:
                yield "event", a((122, 122, 123, 69, 99, 99, 98)), a((0, 1, 1)), bits(a((x - 100, x + 100, x)))
            elif what < 0.58:
                yield ("died",)
            yield "step", bits(a((1 / 60, 1 / 60, 1 / 60, 0.25, 1.1)))
            yield ("shown",)
        if chance(0.15):
            yield ("renew",)
            yield ("shown",)


def main():
    rng = random.Random("diggernaut_ring")
    ours = subprocess.Popen([os.environ["MSR_PROGRAM"]], stdin=subprocess.PIPE, stdout=subprocess.PIPE, text=True)

    def send(*line):
        print(*(each if isinstance(each, str) else f"{each:x}" for each in line), file=ours.stdin, flush=True)
        said = []
        while (its := ours.stdout.readline()) not in (".\n", ""):
            said.append(its.rstrip("\n"))
        return said

    def draws():
        now["random"] = [int(send("random", rng.randrange(1, 1 << 31))[0])]

    count = 0
    for _ in range(80):
        theirs = Original()
        send("new")
        last, before = [], {}
        for line in requests(rng, draws):
            wanted, got = theirs.do(*line), send(*line)
            count += 1
            last = (last + [line])[-6:]
            its = {each.split()[0]: each for each in wanted}
            found.update(" ".join(each.split()[:2]) for each in wanted if each.split()[0] in ("sounds", "dies", "ends"))
            if line[0] == "laid":
                found["drawn in"] += its["lies"].split()[1:3] != [f"{each:x}" for each in before["bombs"][5 * line[1] + 4:5 * line[1] + 6]]
            if line[0] == "shown" and "ring" in before and last[-2][0] == "step" and any(each[0] == "hit" for each in last[-3:-2]):
                was, is_now = before["ring"].split()[3:], its["ring"].split()[3:]
                found["contact lost"] += was != is_now
                found["last contact"] += was != is_now and "1" not in is_now
            if "ring" in its:
                before["ring"] = its["ring"]
            if line[0] == "bombs":
                before["bombs"] = line
            if wanted != got:
                which = [i for i, (one, other) in enumerate(zip(wanted, got)) if one != other]
                raise SystemExit(f"request {count}: {last}\n" + "\n".join(f"  original {wanted[i]}\n  ours     {got[i]}" for i in which) + f"\n {wanted[len(got):]} {got[len(wanted):]}")
    for case, least in (("drawn in", 300), ("contact lost", 60), ("last contact", 8), ("dies 1", 20), ("sounds turns", 50), ("sounds spark1", 15), ("sounds spark2", 15), ("ends a", 50)):
        if found[case] < least:
            raise SystemExit(f"hardly any case of {case}: {found}")
    print(f"{count} requests alike, {found['drawn in']} bombs drawn in, {found['contact lost']} contacts lost, {found['last contact']} times the last, {found['dies 1']} deaths")


if __name__ == "__main__":
    main()
