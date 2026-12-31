#!/usr/bin/env python3
"""Ridley's fire, ours (src/game/world/ridley_fire.h) against the original's. His balls: how the attack begins and ends (0x3AEBD4, 0x3AEB58) and what its action's events make of it: that he looks at her,
shoots and lets go (0x3AE730 with 0x59C0BC, 0x3163C0), where the balls go and how fast, one, three or five of them (0x3AE378 with 0x246584, 0x3AE940). The sweep: how often he goes over (0x3AF198), how far
from her he is to be (0x5BC87C) and how that changes (0x3AF0FC), what comes after each (0x3AECF8) and what he spits (0x3AEEBC). What a ball does when it meets a wall or somebody, above what a Zeta's does:
the sounds (0x3BA49C, 0x3BA554), how it turns her (0x3BA600), and of the sweep's (0x41AC14, 0x41AC3C) the wave along the floor, its effects, that it does so once and until when it stays, what it keeps
ready (0x41AB94) and how it begins anew (0x41ABFC). Places, her movements, his room and the settings are drawn; the names are what the game makes as it starts (0x658194, 0x658494, 0x68130C, 0x660568).

Stood in for: classes (0x1EB828), his target (0x19E80C), what the parents do, which `ridley_strikes`, `zeta_fire` and `projectiles` have, what is made (0x1C8540) and how it is put somewhere (0x1D73E0,
0x1D7200), what is in a ball's way (0x36B2B0), the joint (0x19DFBC), which action begins (0x1E1FF8), her jumps (0x5A9F00, 0x1FAA48), random numbers (0x103580: drawn), what sends a wave (0x36F4A0),
effects and sounds. Whether the Baby is about to drain him (0x5B2990) is drawn; it is compared in `ridley_strikes`. Not run: whom a ball hurts, which is seen in play; the sweep's ball without his head, where the original makes one that stays at the origin; when he chooses each is in `ridley_strikes`.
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
import effects_noted  # noqa: E402
import sounds_noted  # noqa: E402
from life import S0, bits, byte, guest, out, room, uc, word  # noqa: E402

BALLS, SWEEP = 0xBE0, 0xCF8                           # in his AI
TUNABLES = 0x78E4AC
ON, OFF, SHOOTER, READY = (guest.RETURN + 0x980 + 4 * i for i in range(4))
KINDS = "ridleyfireball", "ridleyfireballbig", "ridleyfiresweepball"
EFFECTS = "one/fx/fire.bcptl", "another/fx/wave.bcptl"
found, now = collections.Counter(), {}
row = lambda values: "".join(f" {value:x}" for value in values)                             # noqa: E731
real = lambda value: struct.unpack("<f", struct.pack("<I", value))[0]                       # noqa: E731


def say(line, answer=0):
    out.append(line)
    return answer


def made():
    if byte(guest.arg(3)) != 0x1F:
        raise SystemExit("a shot is made otherwise")
    entity, moves = room(0x1C8), room(0x408)
    guest.put(moves, table := room(0x140), 0, entity)
    guest.put(table, *[READY] * 0x50)                # but for this it is only told things
    guest.put(table + 0xF0, SHOOTER)
    guest.put(entity + 0x148, moves)
    now["shots"].append({"entity": entity, "moves": moves, "name": guest.said(guest.arg(2)), "gone": 0})
    return entity


def goes():
    next(each for each in now["shots"] if each["entity"] == guest.arg(0))["gone"] = 1
    return 0


def joint():
    if guest.said(guest.arg(1)) != "C01_Head_SKN" or not now["mouth"] or not guest.arg(0):
        return 0
    x, y, z = now["mouth"]
    one = bits(1)
    guest.put(guest.arg(2), one, 0, 0, x, 0, one, 0, y, 0, 0, one, z, 0, 0, 0, one)
    return 1


def put_there():
    for i, value in enumerate(guest.words(guest.arg(1), 3)):
        guest.put(guest.arg(0) + 0x70 + 0x10 * i, value)
    return 0


def turned(on):
    def do():
        control = word(guest.arg(0) + 0x14)
        if (real(word(control + 4)) > 0) != on:
            guest.put(control + 4, bits(1.0 if on else 0.0))
            out.append(f"neck turned {'on' if on else 'off'}")
        return 0
    return do


def sends():
    so = guest.arg(0)
    out.append(f"sends {guest.said(so + 0xD8)} '{guest.said(so + 0x6C)}'{row([word(so + 8)])} at{row(guest.words(so + 0x8C, 3))} side {word(so + 0x84):x} all {byte(so + 0x80)} floor {byte(so + 0x98)}"
               f"{row(guest.words(so + 0x9C, 5))}{row(guest.words(so + 0xEC, 4))} '{guest.said(so + 0xB8)}' from {int(word(so + 0xD0) != 0)} aeion {byte(so + 0xDC)} off {byte(so + 0xE4)}")
    if guest.arg(1) != now["ball"]:
        raise SystemExit("somebody else sends it")
    return 0


def ahead():
    if guest.arg(2) != 1:
        raise SystemExit("not one is kept ready")
    now["ahead"] = guest.said(guest.arg(1))
    return 0


STANDS = {0x1EB828: lambda: 1, 0x19E80C: lambda: now["target"], 0x2B208C: lambda: 0, 0x2B201C: lambda: 0, 0x1C8540: made, 0x1D73E0: put_there, 0x1D71EC: goes,
          0x1D7200: lambda: guest.put(guest.arg(0) + 0xA4, *guest.words(guest.arg(1), 3)) or 0, 0x1E9878: lambda: word(guest.arg(0) + 0x148), 0x36B2B0: lambda: now["inside"] and now["shots"][-1]["name"] != KINDS[2], 0x19DFBC: joint,
          0x1E1FF8: lambda: say(f"plays {guest.said(guest.arg(1))} {uc.reg_read(S0):x} {guest.arg(2):x}"), 0x5A9F00: lambda: now["spins"], 0x1FAA48: lambda: now["spins"], 0x103580: lambda: now["random"],
          0x5B2990: lambda: now["drain"], 0x36F4A0: sends, 0x17C6B0: ahead, 0x3A0D34: lambda: 0, 0x3A0EA4: lambda: 0, ON: turned(True), OFF: turned(False), READY: lambda: 0,
          SHOOTER: lambda: guest.put(guest.arg(0) + 0x178, guest.arg(1)) or 0}


class Original:
    def __init__(self):
        guest.begin()
        for at, its in STANDS.items():
            if at in guest.HOOKS:
                uc.hook_del(guest.HOOKS.pop(at))
            guest.CALLED[at] = its
            guest.HOOKS[at] = uc.hook_add(guest.UC_HOOK_CODE, guest.at_call, begin=at, end=at)
        effects_noted.listen(), sounds_noted.listen()
        for initializer in (0x658194, 0x658494, 0x68130C, 0x660568):
            guest.call(initializer)
        for at, text in ((0x708978, "neck"), (0x70891C, "MOVEMENT"), (0x708170, "DEFAULT"), (0x708300, "floorshockwave"), (0x7049F8, "")):
            guest.new_name(at, text.encode())
        for at in (0x76F260, 0x76F218, 0x76F340):    # who makes actors, effects and sounds
            guest.put(at, room(0x100))
        uc.mem_write(0x706AF0, b"\x1F")              # how a shot is made
        self.ai, self.his, self.hers, self.moves, self.samus, self.ball = room(0x1000), room(0x1C8), room(0x1C8), room(0x408), room(0x408), room(0x408)
        self.model, self.animation, self.neck, self.control = room(0x100), room(0x100), room(0x7C), room(0x58)
        self.settings = {BALLS: room(0xA4), SWEEP: room(0x98)}
        guest.put(self.ai + 8, self.his)
        guest.put(self.his + 0x16C, self.ai)
        guest.put(self.his + 0x15C, self.animation)
        guest.put(self.his + 0xBC, 1)
        for attack, its in self.settings.items():
            guest.put(self.ai + attack + 8, self.his, its, its, 0, 0, 0, 0, its)
        guest.put(self.ai + SWEEP + 0x30, bits(380), bits(380))
        guest.put(self.animation + 0x30, tree := room(0x100))
        guest.put(tree + 0x9C, controls := room(4), 1)
        guest.put(controls, self.neck)
        guest.put(table := room(0x80), *[0] * 32)
        guest.put(table + 0x60, ON, OFF)
        guest.put(self.neck, table, 0, part := room(0x10))
        guest.new_name(part + 4, b"neck")
        guest.put(self.neck + 0x14, self.control)
        guest.put(self.neck + 0x74, bits(10), bits(10))
        now.update(drain=0, shots=[], target=0, mouth=None, inside=0, spins=0, random=0, ball=0, ahead="")
        for text in ("attackfiresweepside", "airrelax", "", *EFFECTS):
            guest.name(text.encode())
        self.free = guest.top                        # each case takes the same memory again

    def shots(self):
        said = []
        for each in now["shots"]:
            its, moves = each["entity"], each["moves"]
            said.append(f"{each['name']} at{' its hit' if each['gone'] else row(word(its + at) for at in (0x70, 0x80, 0x90))} turned{row(guest.words(its + 0xA4, 3))} way{row(guest.words(moves + 0x30, 3))} speed {word(moves + 0x60):x} "
                        f"{word(moves + 0x2C8):x} his {int(word(moves + 0x178) == self.his)} gone {each['gone']}")
        now["shots"].clear()
        out.extend(sorted(said))

    def do(self, what, *given):
        ai, his, hers = self.ai, self.his, self.hers
        if what == "stands":
            x, y, z, turn, her_x, her_y, her_z, left, right, stands_for, high_for, as_, speed, now["spins"], way, steep, there = given
            for whom, place in ((his, (x, y, z)), (hers, (her_x, her_y, her_z))):
                for at, value in zip((0x70, 0x80, 0x90), place):
                    guest.put(whom + at, value)
            guest.put(his + 0xA4, 0, turn, 0)
            guest.put(ai + 0xA90, left)
            guest.put(ai + 0xA98, right)
            guest.put(ai + 0xAC0, high_for, stands_for)
            moves = (0, self.samus, self.ball)[as_]
            guest.put(hers + 0x148, moves)
            guest.put(hers + 0x150, self.samus if as_ == 1 else 0, self.ball if as_ == 2 else 0)
            for each in (self.samus, self.ball):
                guest.put(each + 0x90, speed)
            uc.mem_write(self.ball + 0x284, bytes([way]))
            guest.put(self.ball + 0xC0, steep, 0, 0)
            now["target"] = hers if there else 0
        elif what == "mouth":
            there, *place, now["inside"] = given
            guest.top = self.free
            guest.put(his + 0x160, self.model if there else 0)
            now["mouth"] = place
        elif what == "his_balls":
            flying, balls, speed, up, down, turn = given
            its = self.settings[BALLS]
            uc.mem_write(its + 0x28, bytes([flying]))
            guest.put(its + 0x90, up, down, turn, balls, speed)
        elif what == "balls":
            at, n = ai + BALLS, self.neck
            guest.call((0x3AEBD4, 0x3AE730, 0x3AEB58)[given[0]], at)
            out.append(f"looks {byte(at + 0x28)} level {byte(at + 0x29)} shot {byte(at + 0x2A)} at{row(guest.words(at + 0x2C, 3))} neck"
                       + row((word(n + 0x28), word(n + 0x2C), *guest.words(n + 0x40, 3), *guest.words(n + 0x68, 3), word(n + 0x78), word(n + 0x58))))
            self.shots()
        elif what == "sweep":
            does, *more = given
            at = ai + SWEEP
            if does == 0:
                guest.put(self.settings[SWEEP] + 0x90, *more[:2])
                now["random"] = more[2]
                uc.mem_write(ai + 0xAD1, b"\0")
                guest.call(0x3AF198, at)
                out.append(f"has swept {byte(ai + 0xAD1)}")
            elif does == 1:
                uc.reg_write(S0, more[0])
                guest.call(0x3AF0FC, at)
            elif does == 2:
                now["drain"] = more[1]
                found["about to be drained"] += more[1] > 0
                guest.new_name((action := room(0xF8)) + 0x20, (b"attackfiresweepside", b"airrelax")[more[0]])
                guest.put(ended := room(8), 1, action)
                guest.call(0x3AECF8, at, ended)
                out.append(f"goes on {uc.reg_read(guest.R[0]) & 0xFF}")
            else:
                guest.call(0x3AEEBC, at)
            out.append(f"sweeps {word(at + 0x28)} of {word(at + 0x2C)} far {word(at + 0x30):x} to {word(at + 0x34):x}")
            self.shots()
        elif what == "flies":
            self.down, drift, left, has_shooter, damage, *effect = given
            now["ball"], self.it = room(0x1C8), room(0x408)
            guest.put(self.it + 8, now["ball"])
            guest.put(self.it + 0x28, its := room(0x80))   # of neither kind of the Zeta's balls, so his own part is all that comes of it
            guest.put(now["ball"] + 0x11C, drift)
            guest.put(now["ball"] + 0xF4, left)
            guest.put(handle := room(0xC), 0, 100, his)
            guest.put(self.it + 0x178, handle if has_shooter else 0)
            guest.put(TUNABLES + 0x28C, damage)
            if self.down:
                guest.new_name(its + 0x78, effect[0].encode())
                guest.new_name(self.it + 0x354, b"")
                guest.put(self.it + 0x34C, its)
                guest.call(0x41AB94, self.it)
                if now["ahead"] != guest.said(self.it + 0x354):
                    raise SystemExit("another effect is kept ready")
                out.append(f"ahead {now['ahead']}")
        elif what == "meets":
            wall, *place = given
            guest.put(touch := room(0x60), 0)
            guest.put(touch + 8, *place)
            guest.put(origin := room(0x18), 0)
            if wall:
                guest.call(0x41AC3C if self.down else 0x3BA554, self.it, origin, origin + 12, touch)
            else:
                call_with_stack(0x41AC14 if self.down else 0x3BA49C, self.it, hers, origin, origin + 12, touch, 0)
            result = uc.reg_read(guest.R[0]) & 0xFF
            wave = [each for each in out if each.startswith("sends")]
            out.clear()
            out.append(f"ends {result}")
            if not self.down and not wall:
                guest.put(angles := room(0xC), 0, 0, 0)
                guest.call(0x3BA600, self.it, hers, touch, angles)
                out.append(f"turns {row(guest.words(angles, 3)) if uc.reg_read(guest.R[0]) & 0xFF else 'none'}")
            if self.down:
                out.append(f"burst {byte(self.it + 0x350)} left {word(now['ball'] + 0xF4):x}")
            out.extend(wave + sounds_noted.said() + effects_noted.said())
        elif what == "renews":
            guest.call(0x41ABFC, self.it)
            out.append(f"burst {byte(self.it + 0x350)}")
        done = out[:]
        out.clear()
        return done


def call_with_stack(address, *arguments):
    """As guest.call, with the fifth argument and those behind it on the stack."""
    def puts(_uc, _address, _size, _data):
        guest.put(uc.reg_read(guest.arm.UC_ARM_REG_SP), *arguments[4:])
    hook = uc.hook_add(guest.UC_HOOK_CODE, puts, begin=address, end=address)
    guest.call(address, *arguments[:4])
    uc.hook_del(hook)


def requests(rng):
    a, u = rng.choice, rng.uniform
    some = lambda *them: bits(a(them))                                                      # noqa: E731
    for _ in range(1500):
        left = u(-3000, 1000)
        right, side = left + 2600, a((1, -1))
        x, y = u(left + 200, right - 200), u(-500, 900)

        def stands():
            far = a((u(0, 1500), u(0, 1500), u(0, 80), u(-400, 0)))
            her_x = a((x + side * far, x + side * far, x + side * far, left + u(0, 800), right - u(0, 800)))
            return ("stands", bits(x), bits(y), bits(a((0, u(-50, 50)))), some(side * math.pi / 2, side * math.pi / 2, u(-1.6, 1.6)), bits(her_x), bits(y + a((0, 99, 101, u(-900, 200), u(100, 900)))), bits(a((0, u(-50, 50)))),
                    bits(left), bits(right), some(0, 0, 0, 0.4), some(0, 0.1, 2), a((0, 1, 1, 1, 1, 2, 2, 2)), some(0, u(-700, 700), u(-700, 700)), a((0, 0, 1)), a((0, 1, 2, 2)), some(0.5, 0.96, -0.96, 0.95, -0.95, u(-1, 1)),
                    int(rng.random() < 0.95))
        yield stands()
        yield "mouth", (mouth := int(rng.random() < 0.9)), bits(x + side * u(0, 300)), bits(y + u(-300, 300)), bits(u(-40, 40)), int(rng.random() < 0.1)
        yield "his_balls", a((0, 1, 2)), a((1, 1, 2, 3)), some(1250, 1300, u(100, 3000)), bits(u(-2, 0)), bits(u(0, 2)), bits(u(-1, 1))
        yield "balls", 0
        for _ in range(a((0, 1, 2, 3, 3, 3, 4))):
            if rng.random() < 0.3:
                yield stands()
            yield "balls", 1
        yield "balls", 2
        least = a((1, 3, 3, 5))
        yield stands()
        yield "sweep", 0, least, least + a((0, 0, 1, 2, 5)), rng.randrange(1 << 31)
        for _ in range(3):
            if rng.random() < 0.7:
                yield stands()
            for _ in range(a((1, 3, 9))):
                yield "sweep", 1, some(1 / 60, 1 / 30, u(0, 0.3))
            if mouth:
                yield "sweep", 3
            yield "sweep", 2, int(rng.random() < 0.15), a((0, 0, 0, 1, 2))
        down = a((0, 1))
        yield ("flies", down, some(1, 1, u(0, 2)), some(-1, -1, 0, 0.1, 5), int(rng.random() < 0.9), bits(u(1, 99)), *([a(EFFECTS)] if down else []))
        for _ in range(3):
            yield "meets", a((0, 1)), *(bits(u(-2000, 2000)) for _ in range(3))
            if down and rng.random() < 0.3:
                yield ("renews",)


def main():
    rng = random.Random("ridley_fire")
    ours = subprocess.Popen([os.environ["MSR_PROGRAM"]], stdin=subprocess.PIPE, stdout=subprocess.PIPE, text=True)
    count, last, theirs = 0, {}, Original()
    for each in requests(rng):
        print(*(one if isinstance(one, str) else f"{one:x}" for one in each), file=ours.stdin, flush=True)
        got = []
        while (its := ours.stdout.readline()) not in (".\n", ""):
            got.append(its.rstrip("\n"))
        wanted = theirs.do(*each)
        count += 1
        last[each[0]] = each
        found.update(" ".join(line.split()[:2]) if line.split()[0] in ("plays", "goes", "burst", "turns", "neck") else line.split()[0] for line in wanted)
        found[f"{sum(line.startswith(KINDS[0]) for line in wanted)} balls"] += 1
        found["gone"] += any(line.endswith("gone 1") for line in wanted)
        if wanted != got:
            raise SystemExit(f"request {count}: {last.get('stands')} {last.get('mouth')} {last.get('his_balls')} {each}\n  original " + "\n           ".join(wanted) + "\n  ours     " + "\n           ".join(got))
    for case in (*KINDS, "3 balls", "5 balls", "gone", "neck turned", "plays attackfiresweepside", "plays airrelax", "goes on", "about to be drained", "sends", "fired", "sound", "burst 0", "burst 1", "turns none", "ahead"):
        if found[case] < 20:
            raise SystemExit(f"hardly any case of {case}: {found}")
    print(f"{count} requests alike; " + ", ".join(f"{found[each]} with {each}" for each in KINDS) + f", {found['sends']} waves")


if __name__ == "__main__":
    main()
