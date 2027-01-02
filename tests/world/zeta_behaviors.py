#!/usr/bin/env python3
"""How a Zeta Metroid goes from the floor to a wall and to the ceiling, and what the Grapple Beam does to it, ours (src/game/behavior/zeta_behaviors.h, src/game/world/zeta_ai.h) against the original's: the
nodes of its tree that ask what it is on (0x298ED8), how many attacks it made there and for how long it made none (0x29C444, 0x29C844) and whether the beam holds it (0x279E38), the place on the ceiling
that is drawn for it (0x29B7A4), the wait at an end of its arena (0x292D18, 0x292A4C, 0x292BE0, 0x292BC4), the run to a wall and up it (0x28ED38 with 0x28E678, 0x28DFF0 with 0x28E4D0, 0x28EBBC and 0x28E0C8, 0x28E08C,
0x28ECAC, 0x28EB34), the way off a wall (0x2927F0 with 0x291F38, 0x291DCC, 0x291E68, 0x292774, 0x29255C, 0x292668) and the turn on one (0x28CB38 with 0x28C46C, 0x28C43C, 0x28C894, 0x28CABC, 0x28CA34); and the
hold: it begins, she pulls and it ends (0x2FE2DC with 0x2FCE20, 0x2FC0C8 with 0x2FBA94, 0x2FEA48 with 0x2FEC4C), the fall and the stun (0x2FC894, 0x2FC048, 0x2FBC94), an action's event (0x2FC1C4) and each step
(0x2FF088 with 0x2FCB54). Places, actions with their lengths and ways, and what plays are drawn.

Stood in for: as in `zeta_ai`, and an action's search and start (0x1BBCD4, 0x1E1FF8), what plays (0x1D83EC, 0x19E888, 0x5B37F8) and how it moves its creature (0x5B3938), the order to its navigation (0x1E2360),
who is told of an action's end (0x3519B4, 0x353148) or of a step (0x2B90FC, 0x2BA5B8), the tree's step (0x27B414), its collider (0x1EB9FC), a number by its name (0x5A6294) and the writing of a place
(0x29CBA0), random numbers (0x103580: ours). That Samus lets go of it (0x2C8394) is seen in `zeta_climbs_in_play`. It has no balls of fire here as they end (0x2FE878): `zeta_fire` has those.
Run by the test ledger (docs/testing.md), which sets MSR_PROGRAM."""
import collections
import math
import os
from pathlib import Path
import random
import subprocess
import sys

sys.path.insert(0, str(Path(__file__).resolve().parent))
from branches import Branches  # noqa: E402
import zeta_ai  # noqa: E402
from zeta_ai import attack_choice, bits, guest, now, out, room, uc, word  # noqa: E402
from alpha_ai import byte, real  # noqa: E402
from attack import signed  # noqa: E402

S0 = attack_choice.S0
RUNS, TURNS, STANDS_THERE = ("walk1", "walk2", "runceiling", "backceiling", "turn2run"), ("turnwallupdown", "turnwalldownup"), 0x6E4794
CLIMBS = ("runground2wall", "runceiling2wall", "runwall2ceiling", "runwall2ground")
HELD = {0x743F10 + 4 * i: name for i, name in enumerate((
    "yankinit", "yank", "yankdrag", "yankbreak", "yankfallinit", "yank2exhausted", "yankfallendleft", "stunleft", "attackrecoveryleft", "attackrecoveryleftback", "yankfallendright", "stunright",
    "attackrecoveryright", "attackrecoveryrightback", "attackbouncingfireend", "exhausted", "exhaustedfirearcinit", "exhaustedfirearc", "exhaustedfirearcend"))}
ACTIONS = (*RUNS, *TURNS, *CLIMBS, *HELD.values(), "relax")
NAMES = {**HELD, 0x742E94: CLIMBS[0], 0x742E98: CLIMBS[1], 0x742E9C: "turn2run", 0x742CC0: CLIMBS[2], 0x742CC4: CLIMBS[3], 0x743238: TURNS[1], 0x74323C: CLIMBS[2], 0x743240: TURNS[0], 0x743244: CLIMBS[3],
         0x708354: "FullBody", 0x708EAC: "To Run", 0x708328: "Frame", 0x708824: "Maintain Frame", 0x707D40: "Action", 0x708230: ""}
# Vectors that the original makes as it starts.
VECTORS = {0x743434: (1, 0), 0x74343C: (-1, 0), 0x78CD9C: (0, 0, 0), 0x78CDA8: (1, 1, 1), 0x78CCCC: (0, 0, 1), 0x78CE28: (0, 0, 0), 0x78CC84: (0, 0, 0), 0x799E0C: (0, 0, 0), 0x799E18: (1, 1, 1), 0x79B908: (0, 0, 0)}
found = collections.Counter()


def finds():
    if guest.said(guest.arg(1)) != "FullBody" or guest.arg(3):
        raise SystemExit("an action is looked for otherwise")
    return now["actions"].get(guest.said(guest.arg(2)), (0,))[0]


def plays():
    name, flags, frame = guest.said(guest.arg(1)), guest.arg(2), signed(guest.arg(3))
    if name not in now["actions"] or name == now["plays"]:
        return 0
    out.append(f"plays {name} {uc.reg_read(S0):x} {flags:x}")
    # It goes on at the seconds of the one before; no action starts after its end.
    frame = min(now["frame"] if flags & 8 else frame, round(real(now["actions"][name][1]) * 30))
    now["own"].start(name, frame)
    now["over"] = frame == round(real(now["actions"][name][1]) * 30)
    return 1


def moves_so():
    parts, matrix = guest.words(uc.reg_read(attack_choice.attack.SP), 2)
    seconds, way = next(its[1:] for its in now["actions"].values() if its[0] == guest.arg(1))
    if guest.arg(2) != 1 or guest.arg(3) != 1 or uc.reg_read(S0) or uc.reg_read(S0 + 1) != seconds or word(parts) not in (2, 4):
        raise SystemExit("the way of an action is asked for otherwise")
    guest.put(matrix, *(bits(row == column) if column < 3 else way[row] if word(parts) == 2 else 0 for row in range(3) for column in range(4)))
    return matrix


def order():
    at = guest.arg(1)
    if guest.arg(2) != 1 or word(at + 0x28) != 1 or not byte(at + 0x18) or not byte(at + 0x38) or byte(at + 0x24):
        raise SystemExit("its navigation is told otherwise")
    now["goes"] = ["looks " + (" ".join(f"{each:x}" for each in guest.words(at + 4, 3)) if byte(at + 0x10) else "-"), f"goes {word(at + 0x14):x}", "to " + " ".join(f"{each:x}" for each in guest.words(at + 0x2C, 3))]
    return 0


def keeps():
    out.append("a place " + " ".join(f"{each:x}" for each in guest.words(guest.arg(2), 3)))
    return 0


def number():
    guest.put(guest.arg(2), now["number"])
    return 1


STANDS = {0x1BBCD4: finds, 0x1E1FF8: plays, 0x5B3938: moves_so, 0x1E2360: order, 0x29CBA0: keeps, 0x5A6294: number, 0x1D83EC: lambda: now["actions"][now["plays"]][0], 0x5B37F8: lambda: int(now["over"]),
          0x19E888: lambda: int(guest.said(guest.arg(1)) == now["plays"] and not (guest.arg(2) and now["over"])), 0x3519B4: lambda: now["hear"].append(guest.arg(1)) or 0,
          0x353148: lambda: now.update(hear=[each for each in now["hear"] if each != guest.arg(1)]) or 0, 0x2B90FC: lambda: 0, 0x2BA5B8: lambda: 0, 0x27B414: lambda: out.append("its tree goes on") or 0,
          0x1EB9FC: lambda: now["own"].collider, 0x2C8394: lambda: found.update(["she lets go"]) or 0, 0x258084: lambda: 0, 0x2E6F04: lambda: 0}
for each in (0x6A69D0, 0x6A68DC):                    # the original's own again
    uc.hook_del(guest.HOOKS.pop(each))
    guest.CALLED.pop(each)
for each, its in STANDS.items():
    if each in guest.HOOKS:
        uc.hook_del(guest.HOOKS.pop(each))
    guest.CALLED[each] = its
    guest.HOOKS[each] = uc.hook_add(guest.UC_HOOK_CODE, guest.at_call, begin=each, end=each)

NODES = {"up": (0x28ED88, 0x23C, 0x28E30C, 0x1B8, 4, {"begin": 0x28ED38, "run": 0x28DFF0, "abort": 0x28E08C, "ends": 0x28ECAC, "ended": 0x28EB34}, 0x22C),
         "down": (0x292828, 0xB4, 0x292430, 0x54, 3, {"begin": 0x2927F0, "run": 0x291DCC, "abort": 0x291E68, "ends": 0x292774, "ended": 0x29255C}, 0xA4),
         "turns": (0x28CB70, 0xB4, 0x28C908, 0x54, 3, {"begin": 0x28CB38, "run": 0x28C43C, "abort": 0x28C894, "ends": 0x28CABC, "ended": 0x28CA34}, 0xA4),
         "waits": (0x292F78, 0x44, 0, 0, 0, {"begin": 0x292D18, "run": 0x292A4C, "abort": 0x292BBC, "ends": 0x292BE0})}


uc.hook_del(guest.HOOKS.pop(0x2FE878))               # how it is tired no more, which zeta_ai stands in for
guest.CALLED.pop(0x2FE878)


class Original(zeta_ai.Original):
    def __init__(self):
        super().__init__()
        for at, text in NAMES.items():
            guest.new_name(at, text.encode())
        for at, value in VECTORS.items():
            guest.put(at, *map(bits, value))
        entity, a, m = self.entity, self.zeta, self.its_moves
        self.life, self.navigation, self.collider, self.ended, self.other = room(0x100), room(0x40), room(0x90), room(8), room(0xF8)
        guest.put(entity + 0x12C, self.life)
        guest.put(entity + 0x19C, self.navigation)
        for its in (entity, self.target):
            uc.mem_write(its + 0x1C4, b"\1")
        uc.mem_write(m + 0x18, b"\1")
        guest.put(self.target + 0x150, self.samus)
        guest.put(m + 0x28, moving := room(0x100))   # its movement's settings, of which only the names of its walks are asked for
        guest.put(moving, table := room(0x20))
        guest.put(table + 0x1C, 0x5BBD28)
        for i in range(7):
            guest.new_name(moving + 0x48 + 4 * i, b"walk%d" % i)
        guest.put(m + 0x168, *map(bits, (1, 1, 1)))  # it was made before the vector that it takes
        self.tree, self.mover = room(0x150), room(0xA0)
        guest.put(self.tree + 0x144, self.mover)
        guest.put(self.animations[0] + 0x30, self.tree)
        guest.put(self.ended, 1, self.other)
        self.nodes = {}
        for name, (make, size, begins, *_) in NODES.items():
            self.nodes[name] = its = room(size)
            guest.call(make, its)
            guest.put(its + 8, self.tree, entity)
            if begins:
                guest.call(begins, its)
        uc.mem_write(self.nodes["up"] + 0x54, b"\1\1")
        self.asks = [room(0x28) for _ in range(5)]
        for its in self.asks:
            guest.put(its + 0xC, entity)
        now.update(actions={}, hear=[], goes=["looks -", f"goes {bits(-7):x}", "to 0 0 0"], plays="relax", frame=0, over=False, number=0, own=self)
        guest.call(0x2FDB04, a)
        guest.call(0x2FBDFC, a)
        out.clear()

    def start(self, name, frame):
        now.update(plays=name, frame=frame, over=False)
        guest.put(self.mover + 0x84, now["actions"][name][0])

    def forget(self, who):
        """What the animation part does with who wants to hear no more."""
        now["hear"] = [each for each in now["hear"] if each != who]

    def show(self):
        a, m, w = self.zeta, self.its_moves, lambda at, count=1: " ".join(f"{each:x}" for each in guest.words(at, count))     # noqa: E731
        up, down, turns, waits = self.nodes.values()
        does = lambda at, none, name: f"{word(at + 0x4C) if word(at + 0x4C) != none else word(word(at + 0x20) + 8)} {word(at + name + 4)}"           # noqa: E731
        hears = lambda who, at: now["hear"].count(who + at)                                                                                        # noqa: E731
        held = word(a + 0xAB8) if word(a + 0xAB8) != 5 else word(word(a + 0xA8C) + 8)
        out.extend((f"at {now['frame']} of {now['plays']}", f"pushed {w(m + 0x15C, 3)}", f"leaving {w(m + 0x168, 3)}", f"for {w(m + 0x174)}", f"way {w(m + 0x1F8, 3)}", f"look {w(m + 0x204, 3)}",
                    f"speed {w(m + 0x128, 3)}", f"much {w(m + 0x210)}", *now["goes"], f"heard by {hears(up, 0x22C)}{hears(down, 0xA4)}{hears(turns, 0xA4)}{hears(a, 0xBA0)}",
                    f"held {held} {w(a + 0xB04)} {byte(a + 0xB08)} {w(a + 0xB0C)} {byte(a + 0x1304)} {w(a + 0x1308)} '{guest.said(a + 0xB00)}'", f"tired {byte(a + 0xBB0)} {w(a + 0xBB4)}",
                    f"up {does(up, 4, 0x1B8)} {byte(up + 0x55)} {byte(a + 0x1A0)} '{guest.said(up + 0x1B8)}'", f"foot {w(up + 0x7C, 3)}", f"end {w(up + 0x88, 3)}", f"climbs to {w(up + 0x70, 3)}",
                    f"down {does(down, 3, 0x54)} '{guest.said(down + 0x54)}'", f"turns {does(turns, 3, 0x54)} '{guest.said(turns + 0x54)}'", f"waits {w(waits + 0x18, 3)}", f"then {w(waits + 0x24, 3)}",
                    f"there {byte(waits + 0x30)}"))

    def do(self, what, *given):
        a, entity, moves = self.zeta, self.entity, self.its_moves
        answer = lambda says: out.append(f"{says} {uc.reg_read(guest.R[0]) & 0xFF}")                  # noqa: E731
        if what == "action":
            name, frames, *way, runs, keeps, frame = given
            seconds = bits(real(bits(frames)) / 30)
            its = room(0xF8)
            guest.put(its + 0x10, seconds)
            guest.new_name(its + 0x20, name.encode())
            now["actions"][name] = its, seconds, way
            now["says"] = {"To Run": [("Action", "s", b"relax\0"), ("Maintain Frame", "b", bytes([keeps])), ("Frame", "i", frame.to_bytes(4, "little"))]} if runs else {}
            out.append(" ".join(f"{each:x}" for each in (seconds, *way)))
        elif what == "around":
            matrix, arena, look, box, there, her = given[:12], given[12:16], given[16:19], given[19:21], given[21], given[22:]
            guest.put(entity + 0x64, *matrix)
            uc.mem_write(entity + 0xBC, b"\4")
            guest.put(a + 0xAE0, *arena)
            guest.put(moves + 0x48, *look)
            guest.put(self.collider + 0x78, box[0], 0, box[1], 0)
            for offset, value in zip((0x70, 0x80, 0x90), her):
                guest.put(self.target + offset, value)
            guest.put(self.target + 0xBC, 3)
            now["target"] = self.target if there else 0
        elif what == "plays":
            self.start(given[0], 0)
            now["over"], now["frame"] = bool(given[1]), given[1]
        elif what == "is":
            guest.put(moves + 0x3F0, *given[:2])
            uc.mem_write(self.life + 0x51, bytes([given[2]]))
            uc.mem_write(a + 0x1A0, bytes([given[3]]))
            uc.mem_write(self.nodes["waits"] + 0x30, bytes([given[4]]))
        elif what == "asks":
            before, on, on_wall, compare, here, number, named, since, seconds = given
            grappled, surface, many, long, _ = self.asks
            guest.call(0x279E38, grappled)
            answer("grappled")
            guest.put(surface + 0x1C, before, on, on_wall)
            guest.call(0x298ED8, surface)
            answer("on")
            guest.put(a + 0xAC8, here)
            guest.put(many + 0x1C, number)
            guest.new_name(many + 0x20, b"iWallMinAttacks" if named else b"")
            uc.mem_write(many + 0x24, bytes([compare]))
            now["number"] = named - 1 & 0xFFFFFFFF
            guest.call(0x29C444, many)
            answer("so many")
            guest.put(a + 0xAD4, since)
            guest.put(long + 0x1C, seconds)
            uc.mem_write(long + 0x20, bytes([compare]))
            guest.call(0x29C844, long)
            answer("so long")
            out.append(f"since {word(a + 0xAD4):x} {word(a + 0xAC4)} {word(a + 0xAC8)}")
        elif what == "stores":
            guest.new_name(self.asks[4] + 0x18, b"a place")
            guest.call(0x29B7A4, self.asks[4])
            answer("it is")
            out.reverse()                            # it writes the place before
        elif what == "node":
            which, how, ended, delta, *allowed = given
            its = self.nodes[which]
            for value in allowed:
                uc.mem_write(its + 0x54, bytes([value]))
            guest.new_name(self.other + 0x20, ended.encode())
            uc.reg_write(S0, delta)
            guest.call(NODES[which][5][how], its, self.ended if how == "ended" else 5)
            if how in ("run", "abort", "ended"):
                answer("stays" if how == "ended" else "it is")
            if how == "ended" and not uc.reg_read(guest.R[0]):
                self.forget(its + NODES[which][6])
            self.show()
        elif what == "tired":
            uc.mem_write(a + 0xBB0, bytes([given[0]]))
            guest.put(a + 0xBB4, given[1])
        elif what == "hold":
            how, ended, one, other = given
            guest.new_name(self.other + 0x20, ended.encode())
            uc.reg_write(S0, one)
            guest.call({"begins": 0x2FE2DC, "pulled": 0x2FC0C8, "ends": 0x2FEA48, "hears": 0x2FC1C4, "step": 0x2FF088, "ended": 0x2FC048}[how], a,
                       *{"hears": (one, 0), "step": (), "ended": (self.ended,)}.get(how, (self.target, one, other)))
            if how == "ended":
                answer("stays")
                if not uc.reg_read(guest.R[0]):
                    self.forget(a + 0xBA0)
            self.show()
        done = out[:]
        out.clear()
        return done


def fight(rng, theirs):
    """The requests of one creature; what the original did so far says where it goes on."""
    a, u = rng.choice, rng.uniform
    climbs = a(("up", "up", "down", "turns", "waits"))
    keeps, frame = a((0, 1)), rng.randrange(8)
    runs = a((0, 1, 1))
    for name in ACTIONS:                             # a turn reads through null without the way off the wall
        if name in RUNS + (CLIMBS if climbs != "turns" else ()) and rng.random() < 0.04:
            continue
        way = (u(-200, 200), u(-400, 400), u(-400, 400)) if rng.random() < 0.9 else (0, 0, 0)
        yield "action", name, a((3, 5, 6, 7, 12, 25, 45)), *map(bits, way), runs, keeps, frame
    left, bottom = u(-3000, 1000), u(-1000, 1000)
    arena = left, bottom, left + a((2200, 1300, 900)), bottom + u(600, 1200)

    def around(x=None):
        """On the floor, the ceiling or a wall, now and then not quite straight."""
        its, tilt = a((0, math.pi, math.pi / 2, -math.pi / 2)), a((0, 0, u(-0.3, 0.3)))
        if climbs in ("down", "turns"):
            its = a((math.pi / 2, math.pi / 2, -math.pi / 2, 0))
        side = a((1, -1))
        cos, sin = math.cos(its + tilt), math.sin(its + tilt)
        rows = (0, 0, side), (0, cos, 0), (-side, 0, 0)
        rows = [list(each) for each in rows]
        if abs(sin) > 0.5:                           # along a wall
            rows = [[0, side * cos, 0], [side, 0, sin], [0, sin, 0]]
        elif cos < 0:                                # on its back
            rows = [[0, sin, side], [0, cos, 0], [side, 0, 0]]
        at = u(left, arena[2]) if x is None else x, u(bottom, arena[3]), a((0, u(-50, 50)))
        looks = a(((1, 0, 0), (-1, 0, 0), (side, 0, 0), (0.6, 0.8, 0), (0, 0, 0)))
        half = u(50, 500)
        return ("around", *(bits(each) for row, place in zip(rows, at) for each in (*row, place)), *map(bits, arena), *map(bits, looks), bits(at[0] - half), bits(at[0] + half), a((0, 1, 1, 1, 1)),
                *map(bits, (a((u(left, arena[2]), at[0], at[0] + u(-900, 900))), u(bottom, arena[3]), a((0, 5)))))

    yield around()
    yield "is", a((0, 1, 2, 3)), a((1, 2, 2, 3)), 1, a((0, 1)), 0
    yield "plays", "relax", 0
    delta, on = bits(1 / 30), False
    for _ in range(40):
        what = a(("around", "plays", "is", "asks", "stores", *["node"] * 6, *["hold"] * 7, "stunned", "fires", "runs", "runs"))
        if what == "stunned":                        # it falls, lies and gets up
            side = a(("left", "right"))
            for one in (("hold", "begins", "-", 0, 0), ("hold", "ends", "-", 1 if now["target"] else 0, 0), ("hold", "ended", "yankfallend" + side, 0, 0), ("plays", "stun" + side, 0), around(),
                        ("hold", "step", "-", bits(a((1.0, 3.1))), 0), ("hold", "step", "-", bits(a((1.0, 3.1))), 0)):
                yield one
        elif what == "fires":                        # she lets go before the end, and its fountain of fire goes on
            for one in (("hold", "begins", "-", 0, 0), ("hold", "ends", "-", 0, 0), ("plays", a(("exhausted", "exhaustedfirearc")), 0), *[("hold", "step", "-", bits(a((0.5, 1.0, 1.7))), 0)] * 4):
                yield one
        elif what == "runs":
            if climbs == "up" and not on:            # to the foot of a wall and up
                on, floor, allowed = True, a((1, 1, 3)), a((0, 0, 1))
                yield "is", floor, floor, 1, 1, 0
                yield around()
                yield "node", "up", "begin", "relax", delta, allowed
                for off in (u(-40, 40), u(-9, 9), u(-9, 9)):
                    yield around(real(word(theirs.nodes["up"] + 0x7C)) + off)
                    yield "node", "up", "run", "relax", delta, allowed
                if rng.random() < 0.5:
                    yield "node", "up", "abort", "relax", delta, allowed
        elif what == "around":
            foot = real(word(theirs.nodes["up"] + 0x7C))
            goal = real(word(theirs.nodes["waits"] + 0x18))
            yield around(a((None, foot + a((0, u(-11, 11), u(-40, 40))), goal + a((0, u(-30, 30))))))
        elif what == "plays":
            yield what, a(("relax", a(ACTIONS[-20:]), now["plays"], now["plays"], "exhausted", "exhaustedfirearc", "stunleft", "stunright")), 0
            if rng.random() < 0.4:                   # and that to its end
                yield what, now["plays"], round(real(now["actions"][now["plays"]][1]) * 30)
        elif what == "is":
            yield what, rng.randrange(4), a((1, 2, 2, 3)), a((1, 1, 1, 1, 2)), a((0, 1)), a((0, 0, 1))
        elif what == "asks":
            here, since = rng.randrange(4), u(0, 5)
            yield (what, rng.randrange(4), rng.randrange(4), rng.randrange(3), rng.randrange(1, 6), here, a((here, rng.randrange(4))), rng.randrange(4), bits(since),
                   bits(a((since, since + a((-1, 1)) * a((0.0005, 0.002)), u(0, 5), float("nan")))))
        elif what == "stores":
            yield what, rng.randrange(1 << 31)
        elif what == "node":
            how, which = a(("run", "run", "run", "run", "abort", "ends", "ended", "ended")) if on else "begin", climbs      # as a tree asks: it begins what isn't on
            on = how != "ends"
            if which == "waits" and how == "ended":
                how = "run"
            name = guest.said(theirs.nodes[which] + NODES[which][3]) if NODES[which][3] else ""
            yield what, which, how, a((name or "relax", name or "relax", "relax")), delta, *((a((0, 0, 1)),) if which == "up" else ())
            if how == "begin" and which != "waits":
                yield what, which, "run", "relax", delta, *((a((0, 1)),) if which == "up" else ())
        else:
            how = a(("begins", "begins", "pulled", "pulled", "pulled", "ends", "hears", "step", "step", "step", "step", "ended", "ended"))
            one = {"pulled": a((0, 0, 1, 1, 2)), "ends": a((0, 1, 1)) if now["target"] else 0, "hears": a((73, 73, 24)), "step": bits(a((1 / 30, 0.15, 0.2, 1, 2.9, 3.1)))}.get(how, 0)
            yield what, how, a(("yankfallendleft", "yankfallendright", "yankfall")), one, a((0, 0, 1)) if how == "pulled" else 0


def with_tired(rng, lines):
    """The same, and now and then it is tired after its great attack, for so long yet, or isn't; mostly as Samus pulls at it."""
    a = rng.choice
    for line in lines:
        if line[0] == "hold" and line[1] in ("pulled", "ends", "step") and rng.random() < 0.4:
            yield "tired", a((1, 1, 1, 0)), bits(a((0, 0.1, 0.99, 1, 1.01, 2, 5)))
            if line[1] == "pulled" and rng.random() < 0.6:       # a step of a pull that goes on
                yield "hold", "begins", "-", 0, 0
                yield "hold", "pulled", "-", 1, 0
                yield "hold", "step", "-", bits(a((0.1, 0.19, 0.2, 0.3))), 0
                yield "hold", "pulled", "-", 0, a((0, 1))
        yield line


def main():
    rng, tired = random.Random("zeta_behaviors"), random.Random("tired")
    ways = Branches(uc, (0x2FC134, 0x2FC15C), (0x2FEACC, 0x2FEAE8), (0x2FF1F4, 0x2FF22C))       # a pull and its end while it is tired, and how long it stays so
    ours = subprocess.Popen([os.environ["MSR_PROGRAM"]], stdin=subprocess.PIPE, stdout=subprocess.PIPE, text=True)

    def send(*line):
        print(*(each if isinstance(each, str) else f"{each:x}" for each in line), file=ours.stdin, flush=True)
        said = []
        while (its := ours.stdout.readline()) not in (".\n", ""):
            said.append(its.rstrip("\n"))
        return said

    count = 0
    for _ in range(1000):
        theirs, last = Original(), []
        send("new")
        for line in with_tired(tired, fight(rng, theirs)):
            got = send(*line)
            if line[0] == "stores":
                now["random"][:] = [int(got.pop(0).split()[1], 16)]
            wanted = theirs.do(*line)
            count += 1
            last = (last + [line[:12] if line[0] != "action" else line[:2]])[-8:]
            found.update(" ".join(each.split()[:2]) for each in wanted if each.split()[0] in ("plays", "held", "grappled", "on"))
            if line[0] in ("node", "hold"):
                found.update(f"{line[1]} {line[2] if line[0] == 'node' else ''} {each}" for each in wanted if each.split()[0] in ("it", "stays", "its"))
            if wanted != got:
                wrong = [(one, other) for one, other in zip(wanted, got) if one != other]
                raise SystemExit(f"request {count}: {last}\n  original {wrong[0][0] if wrong else wanted}\n  ours     {wrong[0][1] if wrong else got}\n  whole {wanted}\n  ours  {got}")
    begun = [each for each in (*CLIMBS, *TURNS, "turn2run", *HELD.values()) if not each.startswith(("yank2", "yankfallend", "stun")) and each not in ("exhausted", "exhaustedfirearc")]
    for case in (*(f"held {each}" for each in range(1, 5)), *(f"plays {each}" for each in begun), "on 1", "grappled 1", "up run it is 5", "up run it is 6", "up abort it is 3", "down abort it is 3",
                 "down abort it is 7", "turns abort it is 3", "she lets go"):
        if found[case] < 15:
            raise SystemExit(f"hardly any case of {case}: {found[case]}")
    ways.check(20)
    print(f"{count} requests alike, {found['held 2']} while the beam holds it, {found['held 4']} while it lies")


if __name__ == "__main__":
    main()
