#!/usr/bin/env python3
"""Ridley's attacks with his tail, ours (src/game/world/ridley_tail.h) against the original's: their settings (0x400B88, 0x4010C0, 0x400C90 and 0x400A38 in 0x3FF740, over what makes one, 0x43305C, 0x5171D0, 0x441B08,
0x430180), whether each may be chosen (0x5BD3A4, 0x5C8774, 0x5C1510, 0x5BCBCC), how far off its target may be (0x5C88D0, 0x5BCC64), what their actions' event 148 does: the wave of the advanced pricks (0x431540) and that
he gives up the circular one (0x3E08A0); how the sweep begins (0x3AF63C), how it ends past her or at the wall (0x3AF4E8 with 0x5A89B8) and what follows there (0x3AF3B4); that a sweep which is due goes first (0x349618) and
is due once only (0x348180); and that the wave is gone as his next stage begins (0x348544). Places, his room, her ball's floor and speed, his life, tags and settings are drawn.

Stood in for: as in `ridley_strikes`, and the joint (0x1BD000), what sends a wave (0x36F4A0), how one is turned (0x1D7200) and put away (0x1D71EC), and the start of an action (0x1E1FF8).
Not run: a wave that can't be made and the circular tail's height without a target, where the original reads through null.
Run by the test ledger (docs/testing.md), which sets MSR_PROGRAM."""
import collections
import os
import random
import subprocess

import ridley_strikes
from ridley_ai import SIDE, floats, words
from queen_combos import bits, byte, call, host, name_at, now, put, stand_in, text_in, uc, word

# Each attack: where it is in the AI and in the settings, what makes the settings, how many fields of its own they have, whether it may be, distances.
TAIL = {"pricks": (0xB38, 0x218, 0x43305C, 0, 0x5BD3A4, 0), "advanced": (0xB60, 0x2A8, 0x5171D0, 1, 0x5C8774, 0x5C88D0), "circle": (0xB88, 0x33C, 0x441B08, 3, 0x5C1510, 0), "sweep": (0xBB4, 0x3D8, 0x430180, 2, 0x5BCBCC, 0x5BCC64)}
OTHERS = {0x470: 0x42FFB0, 0x6D0: 0x42FFB0, 0x804: 0x430068, **{at: 0x3A49DC for at in (0x514, 0x5A4, 0x634, 0x774, 0x89C, 0x92C)}}   # the settings of his other attacks
STOMP = 0xD58
TUNABLE, IGNORES = 0x78E4AC, "Ridley Ignore Tail Sweep End"
ACTIONS = "attacktailsweepwall", "attacktailsweepturn", "attacktailsweepwallend"
found = collections.Counter()


def plays():
    found[f"plays {name_at(host.arg(1))}"] += 1
    host.out.append(f"plays {name_at(host.arg(1))} {floats(1)[0]:x} {host.arg(2):x}\n")
    return 1


def has():
    name = name_at(host.arg(1))
    if name == IGNORES:
        return now["ignores"]
    return now["down"] if name == "Ridley Lock To Ground" else now["tags"] >> 2 & 1 if name == "Ignore Attack" else 0


def joint():
    if name_at(host.arg(1)) != "C10_Tail_SKN" or not now["joint"]:
        return 0
    put(host.arg(2), *now["joint"])
    return 1


def sends():
    so = host.arg(0)
    row = lambda at, count: "".join(f" {each:x}" for each in words(so + at, count))  # noqa: E731
    host.out.append(f"sends {name_at(so + 0xD8)} '{name_at(so + 0x6C)}'{row(8, 1)} at{row(0x8C, 3)} side {word(so + 0x84):x} all {byte(so + 0x80)} floor {byte(so + 0x98)}{row(0x9C, 5)}{row(0xEC, 4)} '{name_at(so + 0xB8)}'"
                    f" from {int(word(so + 0xD0) != 0)} aeion {byte(so + 0xDC)} off {byte(so + 0xE4)}\n")
    now["wave"] = host.allocate(0x200)
    uc.mem_write(now["wave"], bytes(0x200))
    return now["wave"]


def turns():
    if host.arg(0) != now["wave"] or word(host.arg(1)) or word(host.arg(1) + 8):
        raise SystemExit("it turns something else")
    now["turned"] = word(host.arg(1) + 4)
    return 0


def goes():
    now["gone"] = host.arg(0) == now["wave"]
    return 0


for at, does in {0x1ED38C: has, 0x1BD000: joint, 0x36F4A0: sends, 0x1D7200: turns, 0x1D71EC: goes, 0x1E1FF8: plays, 0x5A9F00: lambda: now["spins"], 0x255EA8: lambda: 0}.items():
    stand_in(at, does)
NAMES = {0x73D128: "C10_Tail_SKN", 0x73D12C: "ridleytailprickshockwave", 0x73D124: "fDamageRidleyTailPricksAdvancedShockwave", 0x73C268: "airrelax", 0x73D4D0: "attacktailsweepturn", 0x73D4D4: "attacktailsweepwall",
         0x73D4D8: "attacktailsweepwallend", 0x73D4DC: "attacktailsweepwallendturn", 0x73D4E0: IGNORES}
for at, name in NAMES.items():
    if not word(at):
        call(0x1B2D94, at, text_in(host.SCRATCH, name.encode()))
    if name_at(at) != name:
        raise SystemExit(f"0x{at:X} is '{name_at(at)}'")
for at in (0x78AED4, 0x78AF60):                      # upward
    put(at, 0, bits(1), 0)


class Original(ridley_strikes.Original):
    def __init__(self):
        super().__init__()
        make = lambda size: (at := host.allocate(size), uc.mem_write(at, bytes(size)))[0]  # noqa: E731
        ai, own = self.ai, self.entity
        self.kept = {name: make(0xA4) for name in TAIL}
        self.action, self.ended = make(0xF8), make(8)
        for name, (at, _, _, _, _, _) in TAIL.items():
            its = self.kept[name]
            put(ai + at + 8, own, its, its)
            put(ai + at + 0x24, its)
            uc.mem_write(its + 0x28, b"\2")
            put(its + 0x88, bits(-1), bits(-1))
            for i in (0x20, 0x24):                   # its action and its name
                call(0x1B2D94, its + i, text_in(host.SCRATCH, b"NAMED"))
        put(own + 0x160, make(0x10))
        put(ai + 0x8B8, word(ridley_strikes.NONE) + 4)   # no attack is forced
        uc.mem_write(self.settings + 0x99, b"\1")
        now["wave"] = now["ignores"] = now["down"] = 0

    def stage_begins(self):
        """What it does but for the wave is compared in `ridley_strikes`."""
        now["gone"] = 0
        call(0x348544, self.ai)
        host.out.clear()
        now["pushed"], now["deaf"] = [], 0
        return f"gone {int(now['gone'])}\n"

    def do(self, what, *given):
        ai, own = self.ai, self.entity
        host.out.clear()
        if what == "settings":
            whole = host.allocate(0x9BC)
            uc.mem_write(whole, bytes(0x9BC))
            for at, makes in {**OTHERS, **{at: makes for _, at, makes, *_ in TAIL.values()}}.items():
                call(makes, whole + at)
            put(whole + 0x1E4, *given)
            call(0x3FF740, whole)
            for name, (_, at, _, own_fields, *_) in TAIL.items():
                at += whole
                host.out.append(f"{name} '{name_at(at + 0x24)}' '{name_at(at + 0x20)}' {' '.join(str(byte(at + each)) for each in (0x28, 0x29, 0x50, 0x51, 0x84))}"
                                f" {' '.join(f'{word(at + each):x}' for each in (0x2C, 0x48, 0x4C, 0x54, 0x58, 0x5C, 0x60, 0x64, 0x68, 0x6C, 0x74, 0x78, 0x7C, 0x80, 0x88, 0x8C))}"
                                f"{''.join(f' {word(at + 0x90 + 4 * i):x}' for i in range(own_fields))}\n")
                for preset in words(word(at + 8), word(at + 0xC)):
                    host.out.append(f"  {byte(preset + 0xC)} {byte(preset + 0x40)} {byte(preset + 0x41)} {' '.join(f'{word(preset + each):x}' for each in (*range(0x18, 0x40, 4), 0x44, 0x50, 0x54))}\n")
        elif what == "stands":
            (x, y, turned, x2, y2, z2, left, floor, right, target, state, now["tags"], now["down"], low, not_down, now["spins"], ball, way, air, touches, nx, ny, speed) = given
            for thing, at in ((own, (x, y, 0)), (self.samus, (x2, y2, z2))):
                for i, value in enumerate(at):
                    put(thing + 0x70 + 0x10 * i, value)
            put(own + 0xA4, 0, turned, 0)
            put(own + 0xBC, 3)
            put(ai + 0xA90, left, floor, right, bits(9000))
            now["samus"], now["state"] = self.samus if target else 0, state
            put(ai + 0xABC, low)
            put(ai + 0xACC, not_down)
            put(self.samus + 0x150, self.her_moves)
            put(self.samus + 0x154, self.ball if ball else 0)
            uc.mem_write(self.ball + 0x81, bytes([air]))
            uc.mem_write(self.ball + 0x284, bytes([way]))
            put(self.ball + 0xA0, self.ground if touches else 0)
            put(self.ball + 0xC0, nx, ny, 0)
            put(self.ball + 0x90, speed)
        elif what == "may":
            name, preset, now["may"], far, near, flies_at, *more = given
            put(self.settings + 0x1A8, flies_at)
            at, _, _, fields, may, reach = TAIL[name]
            put(self.kept[name] + 0x90, *more[:fields])
            put(self.asks + 4, far, near)
            answer = call(may, ai + at, self.asks, preset) & 1
            found[f"{name} may {answer}"] += now["may"]
            host.out.append(f"may {answer}\n")
            if reach:
                call(reach, ai + at, 0, self.out, self.out + 4)
                found[f"{name} from {word(self.out):x}"] += 1
                host.out.append(f"distances {word(self.out):x} {word(self.out + 4):x}\n")
        elif what == "gives_up":
            call(0x3E08A0, ai + TAIL["circle"][0])
        elif what == "wave":
            put(TUNABLE + 0x268, given[3])
            now["joint"], now["wave"], now["turned"] = given[:3] if given[4] else None, 0, 0
            put(ai + 0xB34, 0)
            call(0x431540, ai + TAIL["advanced"][0])
            if now["wave"]:
                found["sends"] += 1
                kept = word(ai + 0xB34)
                host.out.append(f"turned {now['turned']:x} kept {int(kept != 0 and word(kept + 8) == now['wave'])}\n")
            if given[5]:
                put(ai + 0x1C0, given[5])
                uc.mem_write(self.life + 0x51, b"\1")
                sent = host.out[:]
                host.out[:] = [*sent, self.stage_begins()]
        elif what == "sweep":
            now["ignores"] = given[2]
            put(self.kept["sweep"] + 0x90, *given[:2])
            at = ai + TAIL["sweep"][0]
            call(0x3AF63C, at)
            for _ in range(2):
                call(0x3AF4E8, at, floats=(bits(1 / 30),))
                host.out.append(f"stops {byte(at + 0x28)}\n")
            call(0x1B2D94, self.action + 0x20, text_in(host.SCRATCH, ACTIONS[given[3]].encode()))
            put(self.ended, 1, self.action)
            host.out.append(f"goes on {call(0x3AF3B4, at, self.ended) & 1}\n")
        elif what in ("order", "begun"):
            which, stage, left, share, forced_from, swept, presets, last, *names = given
            put(self.life + 0x34, left, left)
            put(self.records[2] + 0xC, share)
            put(self.settings + 0x204, forced_from)
            put(ai + 0x1C0, stage)
            uc.mem_write(ai + 0xB24, bytes([swept]))
            now["presets"] = [*self.records[:2], self.records[2] if presets == 3 else 0]
            uc.mem_write(ai + 0xAD1, b"\1")
            places = {name: ai + at for name, (at, *_) in TAIL.items()} | {"stomp": ai + STOMP}
            if what == "begun":
                call(0x348180, ai, places[which])
                found["is made"] += byte(ai + 0xB24) > swept
                host.out.append(f"swept {byte(ai + 0xB24)}\n")
                return self.took()
            nodes = [host.allocate(8) for _ in names]
            for i, name in enumerate(names):
                put(nodes[i], places[name], nodes[i + 1] if i + 1 < len(names) else 0)
            put(self.asks + 0x18, 0, len(names), nodes[0] if names else 0, nodes[-1] if names else 0, host.ALLOCATOR, 0)
            put(done := host.allocate(0x18), 0, places[last] if last != "none" else 0, 0, 0, 0, 0)
            put(self.done, 0, 0, done if last != "none" else 0, 0)
            put(self.asks + 0x14, self.done)
            call(0x349618, ai, self.asks, stage, 0)
            node, stays = word(self.asks + 0x20), []
            while node:
                stays.append({at: name for name, at in places.items()}[word(node)])
                node = word(node + 4)
            found["goes first"] += len(stays) < len(names)
            host.out.append(f"order {' '.join(stays)}\n")
        return self.took()


def requests(rng):
    a = rng.choice
    u = lambda low, high: bits(rng.uniform(low, high))  # noqa: E731
    for _ in range(5):
        yield "settings", *(u(100, 3000) for _ in range(4))
    for _ in range(12000):
        floor, left, right = rng.uniform(-900, 900), rng.uniform(-9000, -5000), rng.uniform(-3000, 0)
        x, low = rng.uniform(left, right), rng.uniform(300, 900)
        y = floor + a((low, low + 24, low + 26, rng.uniform(0, 1500)))
        x2 = a((x, x + rng.uniform(-900, 900), x + a((-1, 1)) * a((599, 601)), rng.uniform(left, right)))
        y2 = a((floor, floor + a((149, 151, 199, 201)), floor + rng.uniform(0, 900), y + a((-700, 300)) + a((-1, 1)), y))
        yield ("stands", bits(x), bits(y), a((bits(SIDE), bits(-SIDE), bits(SIDE), bits(-SIDE), 0, u(-3, 3))), bits(x2), bits(y2), u(-50, 50), bits(left), bits(floor), bits(right), target := a((0, 1, 1, 1, 1, 1, 1)), a((3, 3, 3, 3, 2)),
               a((0, 0, 0, 4)) | 1, a((0, 0, 1)), a((0, 0, u(0, 3))), a((0, u(0, 3), u(0, 3), bits(5))), a((0, 0, 0, 1)), a((0, 1, 1)), a((1, 2, 2, 4)), a((0, 0, 1)), a((0, 1, 1)),
               a((bits(0.94), bits(0.96), bits(-0.96), u(-1, 1))), a((bits(0.69), bits(0.71), bits(1), u(-1, 1))), a((0, bits(-0.0), u(-900, 900), u(-900, 900))))
        what = a(("may", "may", "may", "gives_up", "wave", "sweep", "sweep", "order", "order", "begun"))
        if what == "may":
            below, above = a(((-1, -1), (-1, 500), (500, -1), (0, 0))) if target else (-1, -1), a((u(100, 500), bits(300)))
            yield what, a([*TAIL, "circle", "circle"]), a((0, 1, 2)), a((0, 1, 1, 1, 1)), bits(below[0]), bits(below[1]), bits(low), above, a((u(-900, -100), bits(-700))), a((0, bits(-1), u(0, 3), bits(2)))
        elif what == "gives_up":
            yield (what,)
        elif what == "wave":
            yield what, u(-9000, 0), u(-900, 900), u(-50, 50), u(1, 200), a((0, 1, 1, 1, 1, 1)), a((0, 0, 1, 2))
        elif what == "sweep":
            yield what, a((u(100, 3000), bits(right - x), bits(x - left))), a((u(0, 900), bits(600))), a((0, 0, 0, 1)), a((0, 0, 1, 2))
        else:
            names = [each for each in (*TAIL, "stomp") if rng.random() < 0.6]
            rng.shuffle(names)
            share, life = rng.uniform(0.1, 0.9), rng.uniform(100, 6000)
            yield (what, a([*TAIL, "stomp", "sweep", "sweep", "sweep", "sweep"]), a((0, 1, 1, 1, 1, 2)), a((bits(life), bits(1000 / (1 - share) + 1), bits(1000 / (1 - share) - 1))), bits(share), a((bits(1000), u(0, 3000))), a((0, 0, 0, 1)),
                   a((3, 3, 3, 2)), a(("none", "none", "sweep", "stomp", "circle")), *names)


def main():
    ours = subprocess.Popen([os.environ["MSR_PROGRAM"]], stdin=subprocess.PIPE, stdout=subprocess.PIPE, text=True)
    original, asked, before = Original(), collections.Counter(), ""
    for what, *given in requests(random.Random("ridley_tail")):
        line = " ".join([what, *(each if isinstance(each, str) else f"{each:x}" for each in given)])
        print(line, file=ours.stdin, flush=True)
        said = []
        while (its := ours.stdout.readline()) not in (".\n", ""):
            said.append(its.rstrip("\n"))
        wanted = original.do(what, *given)
        if said != wanted:
            differs = [(one, other) for one, other in zip(wanted, said) if one != other]
            raise SystemExit(f"{sum(asked.values())} requests agree, after {before}\n and {line}:\n  the original: {differs[0][0] if differs else wanted}\n  ours:         {differs[0][1] if differs else said}")
        before = line if what == "stands" else before
        asked[what] += 1
    ours.stdin.close()
    if ours.wait():
        raise SystemExit(f"our program stopped with {ours.returncode}")
    wanted = (*(f"{name} may {answer}" for name in TAIL for answer in (0, 1)), "sends", "goes first", "is made", f"advanced from {bits(400):x}", f"advanced from {bits(-1):x}", "plays airrelax", "plays attacktailsweepturn",
              "plays attacktailsweepwall", "plays attacktailsweepwallend", "plays attacktailsweepwallendturn")
    if rare := [each for each in wanted if found[each] < 20]:
        raise SystemExit(f"hardly any case of {rare}: {dict(found)}")
    print(", ".join(f"{n} {what}" for what, n in asked.items()))


if __name__ == "__main__":
    main()
