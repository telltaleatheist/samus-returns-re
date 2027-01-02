#!/usr/bin/env python3
"""What hurts Ridley, how he looks as he loses his life and how he flies after Samus, ours (src/game/world/ridley_ai.h, src/game/behavior/ridley_behaviors.h) against the original's: what a hit does (0x34A8D8 with 0x3493E4)
and that he cries (0x34A65C), his colors by his life (0x349DE4), another in the same (0x5B2B78), his flash (0x348220, 0x347FB8), both in his step (0x34A15C), what two of his actions' events do (0x3486AC), that he stands where he is
(0x348454), what his attack part makes of a hit (0x3AE150 with 0x3AE0DC), how far from her he is to be (0x5C3CD4), his turn's action (0x5C3CA4), the box that the fight's camera shows (0x5C3D84), whether he goes by
his own speed (0x5B2944), and the flying chase (0x299734, 0x299D38). Places, numbers, colors and tags are drawn.

Stood in for: what the parents do at each of these, what an action has (0x1ED38C), the kind of a collider (0x5B4BCC) and his movement's (0x1EB9FC), whether a grab goes on (0x5A991C), a stage's share of his life
(0x5BABF4), the colors of a material (0x5E0D98, 0x586048, 0x586214), sounds (0x593378), the order to his navigation (0x1E2360), who her target is (0x19E80C) and random numbers (0x103580: drawn).
Not run: his turns between air and ground (0x349ABC, in `ridley_strikes`), and the Baby's draining and the grab's hold, which are in `ridley_grab`.
Run by the test ledger (docs/testing.md), which sets MSR_PROGRAM."""
import collections
import os
import random
import struct
import subprocess

from queen_combos import bits, byte, call, host, name_at, now, put, stand_in, text_in, uc, word

TAGS = ("Flying", "Landing", "Turn", "Attack", "Ridley Lock To Ground", "Ridley Allow Flying Chase Back", "Ignore Color Change", "Ridley Tail Attack")
KINDS = ("head", "chest", "firesweephead", "tail")
MATERIALS = ("MP_CharacterMtl00_01", "MP_CharacterMtl00_02", "MP_CharacterMtl00_03", "MP_RidleyMtl00_01")
NAMES_THERE = {0x708304: "Flying", 0x708794: "Landing", 0x708ECC: "Turn", 0x707E58: "Attack", 0x708ED8: "turn180", 0x73DC20: "airturn180", 0x73DDF8: "Ridley Lock To Ground", 0x73DA48: "Ridley Lock To Ground",
               0x73DA4C: "Ridley Allow Flying Chase Back", 0x73DE40: "Ignore Color Change", 0x71F25C: "Ignore Color Change", 0x73E02C: "Ridley Tail Attack", 0x73E030: "grab", 0x73E034: "grabloop", 0x73E038: "grabend",
               0x73DDFC: "head", 0x73DE00: "chest", 0x73DE04: "firesweephead", 0x73DE38: MATERIALS[0], 0x73DE3C: MATERIALS[2], 0x73DE44: MATERIALS[0], 0x73DE48: MATERIALS[1], 0x73DE4C: MATERIALS[2], 0x73DE50: MATERIALS[3]}
TUNABLE, SPEED, STANDS = 0x78B204, 0x70EBF8, 0x6E4794
AI_VTABLE = 0x6D263C
SIDE = 1.5707963
found = collections.Counter()


def has():
    name = name_at(host.arg(1))
    if name not in TAGS:
        raise SystemExit(f"the original asks for the tag '{name}', which isn't drawn")
    return now["tags"] >> TAGS.index(name) & 1


def floats(count):
    return [uc.reg_read(host.S0 + i) for i in range(count)]


def words(at, count):
    return struct.unpack(f"<{count}I", uc.mem_read(at, 4 * count))


def hexes(them):
    return " ".join(f"{each:x}" for each in them)


def color():
    held = now["mix"].get((name_at(host.arg(1)), host.arg(2)))
    if held:
        put(host.arg(3), *held)
    return int(bool(held))


def set_color():
    key = name_at(host.arg(1)), host.arg(2)
    if key in now["mix"]:
        now["mix"][key] = words(host.arg(3), 4)
    return 1


def change_color():
    key = name_at(host.arg(1)), host.arg(2)
    if key in now["mix"]:
        now["changes"].append(f"change {key[0]} {key[1]} {hexes(words(host.arg(3), 4))} {floats(1)[0]:x}\n")
    return 1


def sounds():
    end = uc.reg_read(host.SP)
    if name_at(word(end)):
        raise SystemExit("a sound at a joint")
    host.out.append(f"sound {name_at(host.arg(3))} {hexes(floats(5))} {' '.join(str(word(end + at) & 0xFF) for at in (4, 8, 12, 16, 20))}\n")
    put(host.arg(0), 0, 0)
    return 0


def order():
    at = host.arg(1)
    if word(at) != STANDS or word(at + 0x28) != 1 or not (byte(at + 0x10) and byte(at + 0x18) and byte(at + 0x38)):
        raise SystemExit("his navigation is told otherwise")
    host.out.append(f"stands {host.arg(2)} looks {hexes(words(at + 4, 3))} much {word(at + 0x14):x} at {hexes(words(at + 0x2C, 3))}\n")
    return 0


def base_hurts():
    hit, turns = host.arg(2), "-"
    if word(hit + 0x18):
        now["turner"] = word(hit + 0x18), word(hit + 0x14)
        turns = "?"
    host.out.append(f"hurts {word(hit + 0x64):x} {word(hit + 4):x} turns {turns}\n")
    return 1


for at, does in {0x1ED38C: has, 0x5E0D98: color, 0x586048: set_color, 0x586214: change_color, 0x593378: sounds, 0x1E2360: order, 0x326564: base_hurts, 0x5A991C: lambda: now["held"], 0x2E98E0: lambda: 0,
                 0x5B4BCC: lambda: now["kind"], 0x5B4F3C: lambda: 0, 0x2E97EC: lambda: 0, 0x258084: lambda: 0, 0x349ABC: lambda: 0, 0x1EB828: lambda: 1, 0x5B2808: lambda: now["tags"] & 1,
                 0x1EB9FC: lambda: now["collider"], 0x281FE8: lambda: 2, 0x282C7C: lambda: 0, 0x5A9264: lambda: now["state"],
                 0x5BABF4: lambda: now["presets"][host.arg(1)] if host.arg(1) < 3 else 0}.items():
    stand_in(at, does)
for at, name in NAMES_THERE.items():
    if not word(at):
        call(0x1B2D94, at, text_in(host.SCRATCH, name.encode()))
    if name_at(at) != name:
        raise SystemExit(f"0x{at:X} is '{name_at(at)}'")


class Original:
    def __init__(self):
        make = lambda size: (at := host.allocate(size), uc.mem_write(at, bytes(size)))[0]  # noqa: E731
        self.ai, self.entity, self.samus, self.settings, self.life, self.enemy, self.enemy_settings, self.moves = (make(size) for size in (0xD80, 0x200, 0x200, 0x9BC, 0x100, 0x100, 0x100, 0x300))
        self.plays, self.updater, self.held, self.hit, self.part, self.grab, self.asked, self.node, self.tree = (make(size) for size in (0x100, 0x300, 0x200, 0x100, 0x200, 0x100, 0x10, 0x60, 0x200))
        self.other, self.navigation, self.colliders, self.touched = (make(0x100) for _ in range(4))
        self.records = [make(0x20) for _ in range(3)]
        self.kinds, self.sounds, self.out = make(16), [make(8) for _ in range(2)], make(0x40)
        now["presets"] = self.records
        for i, each in enumerate(KINDS):
            call(0x1B2D94, self.kinds + 4 * i, text_in(host.SCRATCH, each.encode()))
        ai, own, its = self.ai, self.entity, self.settings
        put(ai, AI_VTABLE)
        put(ai + 8, own)
        put(ai + 0x814, its)
        put(ai + 0xA84, its)
        put(ai + 0xA88, self.other, self.touched)    # his two colliders
        put(ai + 0xAAC, bits(-1))
        uc.mem_write(ai + 0xAB8, b"\1\1")
        put(its + 0x30, 3)
        for i, name in enumerate((b"cry1", b"cry2")):
            call(0x1B2D94, its + 0x208 + 4 * i, text_in(host.SCRATCH, name))
        for i in range(3):
            for thing in (own, self.samus):
                put(thing + 0x64 + 20 * i, bits(1))
        put(own + 0x12C, self.life)
        put(own + 0x138, self.enemy)
        put(self.enemy + 0x28, self.enemy_settings)
        put(own + 0x148, self.moves)
        put(own + 0x158, self.moves, self.plays, self.updater)
        put(own + 0x16C, ai)
        put(own + 0x19C, self.navigation)
        put(self.plays + 0x30, self.tree)
        put(self.updater + 0x30, self.held)
        put(self.held + 0xF0, self.held)
        put(self.samus + 0x184, self.grab)
        put(self.part + 8, own)
        put(self.node, 0x6E37A8)
        put(self.node + 0xC, own)

    def tell(self):
        ai = self.ai
        host.out.extend(now["changes"])
        now["changes"].clear()
        host.out.append(f"is {word(self.entity + 0xA8):x} {byte(self.entity + 0x108)} loss {word(ai + 0xAE0):x} colors {hexes(words(ai + 0xAF4, 4))} {hexes(words(ai + 0xB14, 4))} times {hexes(words(ai + 0xB28, 3))}"
                        f" speed {word(ai + 0x7F0):x} mix {' '.join(hexes(each) for each in now['mix'].values())}\n")

    def do(self, what, *given):
        ai, own, its, hit = self.ai, self.entity, self.settings, self.hit
        host.out.clear()
        if what == "numbers":
            put(TUNABLE + 0x38, *given[:22])
            put(its + 0x9C, *given[22:24])
            put(its + 0x194, *given[24:30])
            put(self.records[0] + 0xC, 0)
            put(self.records[1] + 0xC, given[30])
            put(self.records[2] + 0xC, given[31])
            put(its + 0x1D4, *given[30:32])
            put(its + 0x210, *given[32:34])
            put(self.enemy_settings + 0x64, given[34])
            return []
        if what == "stands":
            at, turned, there, floor, now["tags"] = given[:3], given[3], given[4:7], given[7], given[8]
            for offset, one, other in zip((0x70, 0x80, 0x90), at, there):
                put(own + offset, one)
                put(self.samus + offset, other)
            put(own + 0xA4, 0, turned, 0)
            put(own + 0xBC, 3)
            put(own + 0xCC, *given[9:13])
            uc.mem_write(own + 0x108, b"\0")
            put(ai + 0xA94, floor)
            has_target, most, left, dead, stage, loss, cries, flashes, flashed, on_foot, now["state"], materials = given[13:25]
            now["samus"] = self.samus if has_target else 0
            now["collider"] = self.other if on_foot else self.touched
            put(self.life + 0x34, most, left)
            uc.mem_write(self.life + 0x51, bytes([2 if dead else 1]))
            put(ai + 0x1C0, stage)
            put(ai + 0xAE0, loss)
            put(ai + 0x7F0, bits(1))
            put(ai + 0xB28, cries, flashes, flashed)
            put(ai + 0xAE4, *given[25:29])
            put(ai + 0xB04, *given[29:33])
            put(ai + 0xAF4, *given[33:37])
            put(ai + 0xB14, *given[37:41])
            now["mix"] = {(name, which): given[41 + 4 * (2 * i + (which == 2)):][:4] for i, name in enumerate(MATERIALS) if materials >> i & 1 for which in (0, 2)}
            return []
        if what == "met":
            kinds, damage, touched, colliders, kind, now["held"], speed = given
            now["kind"] = self.kinds + 4 * kind
            uc.mem_write(hit, bytes(0x100))
            put(hit + 4, damage)
            put(hit + 0x20, self.touched if touched else 0)
            put(hit + 0x64, kinds)
            put(own + 0x184, self.grab)
            put(own + 0x1A0, self.colliders if colliders else 0)
            put(SPEED, speed)
            answer = call(0x34A8D8, ai, hit)
            found[f"met {answer}"] += 1
            host.out.append(f"met {answer} {word(hit + 4):x}\n")
        elif what == "cries":
            now["random"] = list(given)
            call(0x34A65C, ai, hit)
            found["cries"] += not now["random"]
        elif what == "shows":
            before = word(ai + 0xAE0)
            call(0x349DE4, ai, given[0])
            found["shows"] += word(ai + 0xAE0) != before
            found["fades"] += len(now["changes"]) > 0
        elif what == "flashes":
            call(0x348220, ai, floats=given)
        elif what == "steps":
            call(0x34A15C, ai, floats=given)
            found["flash ends"] += given[0] and not word(ai + 0xB2C)
        elif what == "tells":
            call(0x3486AC, ai, given[0], 0)
        elif what == "colors":
            before = dict(now["mix"])
            call(0x5B2B78, ai, own)
            found["colors another"] += now["mix"] != before
        elif what == "ignores":
            uc.mem_write(ai + 0x21D, bytes([given[0]]))
            call(0x348454, ai)
        elif what == "strikes":
            state, asked, now["held"], has_grab, kinds, damage = given
            uc.mem_write(self.grab + 0x48, bytes([state]))
            put(self.asked + 8, (0, own, self.samus)[asked])
            put(self.grab + 0x4C, self.asked if asked else 0)
            put(self.samus + 0x184, self.grab if has_grab else 0)
            put(own + 0x1A0, self.colliders)
            uc.mem_write(hit, bytes(0x100))
            put(hit + 4, damage)
            put(hit + 0x64, kinds)
            now["turner"] = None
            answer = call(0x3AE150, self.part, self.samus, hit, self.touched, 0)
            if now["turner"]:
                function, whose = now["turner"]
                call(function, whose, self.samus, hit, self.out)
                host.out[-1] = host.out[-1].replace("?", hexes(words(self.out, 3)))
                found["turns"] += 1
            host.out.append(f"answers {answer if answer == 7 else 0}\n")
            found[f"strikes {answer}"] += 1
        elif what == "asks":
            attacks, sweep = self.part, host.allocate(0x40)
            put(sweep + 0xC, its + (0x804, 0x774)[given[0] > 1])
            put(attacks + 0xD0, sweep if given[0] else 0)
            was = word(own + 0x190)
            put(own + 0x190, attacks)
            call(0x5C3CD4, its, own, self.out, self.out + 4)
            host.out.append(f"distances {hexes(words(self.out, 2))}\n")
            host.out.append(f"turns by {name_at(call(0x5C3CA4, its, own))}\n")
            call(0x5C3D84, its, own, self.out)
            host.out.append(f"box {hexes(words(self.out, 6))}\n")
            put(own + 0x190, was)
            host.out.append(f"by its speed {call(0x5B2944, ai)}\n")
        elif what == "chases":
            put(self.node + 0x18, *given[:7])
            put(self.node + 0x40, given[7])
            uc.mem_write(self.moves + 0x21C, bytes([given[8]]))
            call(0x299734, self.node, floats=(bits(1 / 30),))
            found["chases"] += len(host.out) > 0
            host.out.append(f"node {hexes(words(self.node + 0x18, 7))}\n")
        elif what == "ends":
            put(ai + 0x7F0, given[0])
            call(0x299D38, self.node, 3)
        self.tell()
        done = "".join(host.out).splitlines()
        host.out.clear()
        return done


def requests(rng):
    far = random.Random("more than all")
    a = rng.choice
    u = lambda low, high: bits(rng.uniform(low, high))  # noqa: E731
    some = lambda count, low, high: [u(low, high) for _ in range(count)]  # noqa: E731
    for i in range(20000):
        if rng.random() < 0.03 or not i:
            high, at_height, second = rng.uniform(300, 1500), rng.uniform(200, 900), rng.uniform(0.6, 0.95)
            yield "numbers", *some(22, 0, 3), *some(2, 100, 900), *some(4, 300, 1200), bits(high), bits(at_height), bits(second), u(0.2, second), *some(2, 0, 5), u(0.01, 0.3)
        x, y, floor = rng.uniform(-9000, 9000), rng.uniform(-900, 3000), rng.uniform(-500, 2500)
        x2 = x + a((0, 5, -5, rng.uniform(-900, 900), rng.uniform(-900, 900), rng.uniform(-3000, 3000)))
        y2 = floor + a((0, high, high + a((-1, 1)), rng.uniform(0, 2 * high)))
        turned = a((SIDE, -SIDE, SIDE, -SIDE, 0, rng.uniform(-3, 3)))
        most = rng.uniform(1000, 20000)
        loss, flashes = a((0, rng.uniform(0, 0.8))), a((0, 0, rng.uniform(0, 0.3), rng.uniform(0, 0.3)))
        tags = rng.randrange(256) & rng.randrange(256) if rng.random() < 0.7 else rng.randrange(256)
        yield ("stands", bits(x), bits(y), u(-50, 50), bits(turned), bits(x2), bits(y2), u(-50, 50), bits(floor), tags, *some(3, 50, 900), u(-50, 300), a((0, 1, 1, 1, 1)), bits(most),
               bits(most * a((1, rng.random(), rng.random(), rng.random()))), a((0, 0, 0, 0, 1)), a((0, 1, 2)), bits(loss), a((0, 0, u(0, 4))), bits(flashes), u(0, 1), a((0, 0, 0, 1)), a((2, 2, 3, 3, 5)),
               a((15, 15, 15, 15, 13, 7, 14)), *some(8, 0, 1), *some(8, 0, 1), *some(32, 0, 1))
        what = a(("met", "met", "met", "cries", "shows", "shows", "flashes", "steps", "steps", "steps", "tells", "ignores", "strikes", "strikes", "asks", "asks", "chases", "chases", "chases", "chases", "ends", "colors"))
        if what == "met":
            single = a((0x8000, 2, 8, 4, 0x1000, 0x10, 0x20, 0x40, 0x400000, 1))
            yield (what, a((single, single, single | 0x400, single | 0x80, single | 0x480, rng.randrange(1 << 32) & rng.randrange(1 << 32) & rng.randrange(1 << 32))), u(0, 900), a((0, 1, 1, 1, 1)),
                   a((0, 1, 1, 1, 1)), rng.randrange(4), a((0, 0, 1)), bits(a((1, 1, 0.3))))
        elif what == "cries":
            yield what, rng.randrange(1 << 31), rng.randrange(1 << 31)
        elif what == "shows":
            yield what, a((0, 1))
        elif what == "flashes":
            yield what, u(0.1, 0.4)
        elif what == "steps":
            yield what, bits(a((1 / 30, 1 / 30, 0, 0.2, 5)))
        elif what == "tells":
            yield what, a((44, 157, 157, 16))
        elif what == "ignores":
            yield what, a((0, 0, 1))
        elif what == "strikes":
            yield what, a((0, 1, 1, 2)), a((0, 1, 1, 2)), a((0, 0, 0, 1)), a((0, 1, 1, 1)), rng.randrange(1 << 32) & rng.randrange(1 << 32), u(0, 99)
        elif what == "chases":
            much = a((0, 1, 1, 0.999, 0.998, rng.random()))
            much = far.choice((much, much, much, much, much, 1.002, 1.5, -0.002, -1))    # more than all and less than nothing
            looks = a(((1, 0, 0), (-1, 0, 0), (0.6, 0.8, 0), (0, 0, 0)))
            goal = x + a((0, rng.uniform(-300, 300), rng.uniform(-900, 900), rng.uniform(-6000, 6000)))
            yield what, bits(much), *map(bits, looks), bits(goal), u(-900, 3000), u(-50, 50), a((1, 1, 2, 3)), a((1, 2, 3, 6))
        elif what == "ends":
            yield what, u(0, 4)
        elif what == "asks":
            yield what, a((0, 1, 1, 2))              # his attack: none, the sweep of fire, another
        else:
            yield (what,)


def main():
    ours = subprocess.Popen([os.environ["MSR_PROGRAM"]], stdin=subprocess.PIPE, stdout=subprocess.PIPE, text=True)
    original, asked, before = Original(), collections.Counter(), []
    now["changes"] = []
    for what, *given in requests(random.Random("ridley_ai")):
        line = " ".join([what, *(f"{each:x}" for each in given)])
        print(line, file=ours.stdin, flush=True)
        said = []
        while (its := ours.stdout.readline()) not in (".\n", ""):
            said.append(its.rstrip("\n"))
        wanted = original.do(what, *given)
        before = [*before[-1:], line]
        if said != wanted:
            differs = [(one, other) for one, other in zip(wanted, said) if one != other]
            raise SystemExit(f"{sum(asked.values())} requests agree, after {before}:\n  the original: {differs[0][0] if differs else wanted}\n  ours:         {differs[0][1] if differs else said}")
        asked[what] += 1
    ours.stdin.close()
    if ours.wait():
        raise SystemExit(f"our program stopped with {ours.returncode}")
    wanted = ("met 0", "met 2", "met 7", "cries", "shows", "fades", "flash ends", "turns", "strikes 1", "strikes 7", "chases", "colors another")
    if rare := [each for each in wanted if found[each] < 50]:
        raise SystemExit(f"hardly any case of {rare}")
    print(", ".join(f"{n} {what}" for what, n in asked.items()))


if __name__ == "__main__":
    main()
