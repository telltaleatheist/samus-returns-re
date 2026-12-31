#!/usr/bin/env python3
"""How Ridley grabs Samus and how the Baby drains him, ours (src/game/world/ridley_grab.h, ridley_ai.h) against the original's: that his open claws take hold of her and don't hurt her (0x3AE150 with 0x3200F8), what the grab does
from step to step (0x320374 with 0x5A89B8): the hold asked of her part, the way to the end of his room, the blows there, and where he turns or stops without her; what comes after each of its actions (0x32016C); that the
Baby is about to drain him (0x34A65C, 0x5B2990), and his actions' events: the blow (6 of 0x3486AC), which of the four scenes is launched (94) and which effects end (174); what is around as he holds her and after it (0x347ED8, 0x34AE68),
and event 95, by which an action has a creature walk or fly (0x2B93FC). Places, numbers, tags, actions and what each part knows are drawn.

Stood in for: as in `ridley_ai` and `ridley_strikes`, and what an action plays (0x19E888), the ball's change to Samus (0x1A52D8), what is asked of her part (0x2BDBEC), the call of a script's function (0x18406C), an effect's switch
(0x1C5C40), what her life makes of a hit (its table's +0x8C) and the change of a movement's state (0x6A9920).
When he chooses the grab, how it begins and which attack goes first is in `ridley_strikes`; his colors on another (0x5B2B78) in `ridley_ai`. Not run: an event 95 without a name or with an unknown one, which no action has.
Run by the test ledger (docs/testing.md), which sets MSR_PROGRAM."""
import collections
import os
import random
import subprocess

import ridley_strikes
from ridley_ai import SIDE, bits, byte, call, host, name_at, now, put, stand_in, text_in, uc, word

INIT, WALL, OTHER = "attackgrabinit", "attackgrabwall", "relax"
CARRIES = ("grabridleysamusleftinit", "grabridleysamusrightinit", "grabridleysamusleft", "grabridleysamusright", "grabridleysamusleftend", "grabridleysamusrightend")
PLAYED = {0x73C7EC: INIT, 0x73C7F0: "attackgrab", 0x73C7F4: "attackgrabend", 0x73C7F8: "attackgrabturn", 0x73C7FC: WALL, 0x73C800: "attackgrabwallend", 0x73C804: "attackgrabwallendturn",
          **{0x73C808 + 4 * i: name for i, name in enumerate(CARRIES)}, 0x73DE08: "drainedinit", 0x73DE0C: "airdrainedinit", 0x73DE10: "Ridley Ignore Drained", 0x73DE14: "fDamageRidleyGrab", 0x75AEE4: "State"}
CLAWS, EFFECTS, STATES = ("grab", "grabloop", "grabend"), 0x78B3AC, ("Idle", "Walking", "Flying", "Side")
HIS = {"Flying": 1, "Ridley Ignore Drained": 2, "Ridley Tail Attack": 0}
found = collections.Counter()


def says(line, answer=0):
    host.out.append(line + "\n")
    return answer


def plays():
    return says(f"plays {name_at(host.arg(1))} {host.arg(2)}", 1)


def to_samus():
    name = word(uc.reg_read(host.SP))
    return says(f"to samus {host.arg(1)} {host.arg(2)} {host.arg(3)} '{name_at(name)}' {word(uc.reg_read(host.SP) + 4) & 0xFF}")


def asks():
    if host.arg(2) != now["entity"]:
        raise SystemExit("she is to be held by another")
    return says(f"asks {name_at(host.arg(1) + 8)}")


def script():
    return says(f"script {host.text_at(host.arg(0)).split('.')[1]} {'-' if host.text_at(host.arg(1)) != 'b' else host.arg(2)}")


def hits():
    hit = host.arg(1)
    if word(hit + 8) != now["entity"]:
        raise SystemExit("somebody else hits her")
    return says(f"hits {word(hit + 4):x} {name_at(hit + 0x68)} whatever {byte(hit + 0xD)}")


for at, does in {0x1ED38C: lambda: int(now["tags"] & HIS[name_at(host.arg(1))] > 0), 0x1E1FF8: plays, 0x19E888: lambda: int(name_at(host.arg(1)) == now["plays"]), 0x1A52D8: to_samus, 0x2BDBEC: asks, 0x18406C: script,
                 0x1C5C40: lambda: now["off"].append(name_at(host.arg(1))) or host.arg(2) and says("an effect on"), 0x6A9920: lambda: says(f"state {word(now['moves'] + 0x254)}"), 0x344918: lambda: 0,
                 0x1EB828: lambda: int(host.arg(0) != now["another"]), 0x5B4F3C: lambda: now["claws"].get(name_at(host.arg(1)), 0), 0x5E19D4: lambda: 0}.items():
    stand_in(at, does)
for at, name in {**PLAYED, 0x73E030: "grab", 0x73E034: "grabloop", 0x73E038: "grabend"}.items():
    if not word(at):
        call(0x1B2D94, at, text_in(host.SCRATCH, name.encode()))
    if name_at(at) != name:
        raise SystemExit(f"0x{at:X} is '{name_at(at)}'")
HIT_HER = host.RETURN + 0x7F0
stand_in(HIT_HER, hits)


class Original(ridley_strikes.Original):
    def __init__(self):
        super().__init__()
        make = lambda size: (at := host.allocate(size), uc.mem_write(at, bytes(size)))[0]  # noqa: E731
        if not word(EFFECTS):
            call(0x639E60)
        self.attack, self.its, self.kinds, self.record, self.effects = (make(size) for size in (0x30, 0x9C, 0x60, 0x20, 0x10))
        self.kind = {name: make(0x70) for name in (*CARRIES[:2], OTHER)}
        for name, at in self.kind.items():
            call(0x1B2D94, at + 8, text_in(host.SCRATCH, name.encode()))
        self.action = {name: make(0xF8) for name in (INIT, WALL, OTHER)}
        for name, at in self.action.items():
            call(0x1B2D94, at + 0x20, text_in(host.SCRATCH, name.encode()))
        self.claws = {name: make(0x100) for name in CLAWS}
        self.table, self.own_grab, self.her_grab, self.another = make(0x100), make(0x100), make(0x100), make(0x40)
        now.update(moves=self.moves, another=self.another, claws={}, off=[], plays="", entity=self.entity)
        put(self.attack + 8, self.entity)
        put(self.attack + 0x24, self.its)
        put(self.own_grab + 0x28, self.kinds)
        put(self.table + 0x8C, HIT_HER)
        put(self.her_life, self.table)
        put(self.settings + 0x1DC, bits(0.66), bits(0.33))
        put(self.records[1] + 0xC, bits(0.8))
        put(self.records[2] + 0xC, bits(0.55))

    def flags(self):
        return says("flags " + " ".join(str(byte(self.attack + at)) for at in range(0x28, 0x2D)))

    def do(self, what, *given):
        ai, own, hers, attack = self.ai, self.entity, self.samus, self.attack
        host.out.clear()
        if what == "stands":
            x, y, z, turned, x2, left, right, has_target, as_ball, on_floor, (*normal,) = *given[:10], given[10:13]
            now["tags"], animated, now["held"], has_grab, hers_too = given[13:18]
            for thing, at in ((own, (x, y, z)), (hers, (x2, y, z))):
                for i, value in enumerate(at):
                    put(thing + 0x70 + 0x10 * i, value)
            put(own + 0xA4, 0, turned, 0)
            put(own + 0xBC, 3)
            put(ai + 0xA90, left)
            put(ai + 0xA98, right)
            now["samus"] = hers if has_target else 0
            put(hers + 0x154, self.ball if as_ball else 0)
            put(self.ball + 0xA0, self.ground if on_floor else 0)
            put(self.ball + 0xC0, *normal)
            put(own + 0x15C, self.plays if animated else 0)
            put(own + 0x184, self.own_grab if has_grab else 0)
            put(hers + 0x184, self.her_grab if hers_too else 0)
            put(hers + 0x12C, self.her_life)
            return []
        if what == "grab":
            uc.mem_write(attack + 0x28, bytes(given[:5]))
            put(self.its + 0x90, *given[5:8])
            which, now["plays"] = given[8], given[9]
            last = self.kinds + 0x38 - 0x6C
            for bit, at in enumerate(self.kind.values()):
                if which >> bit & 1:
                    put(last + 0x6C, at)
                    last = at
            put(last + 0x6C, 0)
            return []
        if what == "steps":
            call(0x320374, attack, floats=(bits(1 / 30),))
        elif what == "ended":
            put(self.record, given[0], self.action[given[1]])
            found[f"ends {given[1]}"] += 1
            call(0x32016C, attack, self.record)
        elif what == "touches":
            layers, is_grab = given[:3], given[3]
            now["claws"] = {name: self.claws[name] for name, each in zip(CLAWS, layers) if each}
            for name, each in zip(CLAWS, layers):
                uc.mem_write(self.claws[name] + 0x88, (each & 0xFFFF).to_bytes(2, "little"))
            uc.mem_write(self.hit, bytes(0x100))
            put(self.hit + 4, bits(7))
            uc.mem_write(self.her_grab + 0x48, b"\0")
            put(self.part + 0xD0, attack if is_grab else self.another)
            put(own + 0x1A0, self.colliders)
            held, now["held"] = now["held"], 0
            answer = call(0x3AE150, self.part, hers, self.hit, self.touched, 0)
            now["held"] = held
            put(self.part + 0xD0, 0)
            found[f"touches {answer}"] += 1
            says(f"answers {answer if answer == 7 else 0}")
        elif what == "drains":
            does, stage, most, left, before = given
            put(ai + 0x1C0, stage)
            put(self.life + 0x34, most, left)
            uc.mem_write(ai + 0xAB8, bytes([before & 1, before >> 1]))
            uc.mem_write(self.her_life + 0x50, b"\0")
            put(ai + 0xB28, bits(1))
            if does == 0:
                call(0x34A65C, ai, self.hit)
                says(f"reacts {byte(self.her_life + 0x50)}")
            else:
                now["random"] = [5, 5]
                call(0x3486AC, ai, 94, 0)
                says(f"drained {byte(ai + 0xAB8)} {byte(ai + 0xAB9)} wants {word(ai + 0xAA4)} state {now['state']}")
            return self.took()
        elif what == "blow":
            put(0x78E4AC + 0x280, given[0])
            call(0x3486AC, ai, 6, 0)
        elif what == "ends_effects":
            now["off"] = []
            put(own + 0x194, self.effects if given[0] else 0)
            call(0x3486AC, ai, 174, 0)
            return [*self.took(), "off " + " ".join(sorted(now["off"]))]
        elif what == "holds":
            call((0x347ED8, 0x34AE68)[given[0]], ai)
        elif what == "goes_over":
            put(self.moves + 0x254, 5)
            uc.mem_write(self.moves + 0x258, b"\0\0")
            put(self.says, *[0] * 0x18)
            call(0x57CA80, self.says, 0x3D)
            call(0x1B2D94, self.name, text_in(host.SCRATCH, b"State"))
            call(0x1F7B8C, self.says, self.name, text_in(host.SCRATCH, given[0].encode()))
            call(0x2B93FC, self.moves, 95, self.says)
            return self.took()
        self.flags()
        return self.took()


def requests(rng):
    a, u = rng.choice, rng.uniform
    for _ in range(12000):
        left = u(-9000, 0)
        right, side = left + u(1200, 5000), a((1, -1))
        x = a((u(left, right), left + a((629, 631, 799, 801, 800)), right - a((629, 631, 799, 801, 800))))
        x2 = x + a((-1, 1)) * a((0, 99, 101, 399, 401, u(0, 3000)))
        normal = a(((0, 1, 0), (1, 0, 0), (0, -1, 0), (u(-1, 1), u(-1, 1), u(-1, 1))))
        yield ("stands", bits(x), bits(u(-900, 900)), bits(u(-9, 9)), a((bits(side * SIDE), bits(side * SIDE), 0, bits(u(-3, 3)))), bits(x2), bits(left), bits(right), int(rng.random() < 0.9), a((0, 1)), a((0, 1, 1)),
               *map(bits, normal), a((0, 0, 1, 2, 3)), int(rng.random() < 0.95), a((0, 0, 1)), int(rng.random() < 0.95), int(rng.random() < 0.9))
        yield ("grab", *(a(each) for each in ((0, 1, 1), (0, 0, 1), (0, 1), (0, 0, 1), (0, 0, 1))), bits(a((630, 1000))), bits(a((400, 1200))), bits(100), a((3, 3, 3, 7, 7, 1, 2, 4, 0)), a((*CARRIES, *CARRIES[2:4], OTHER)))
        for _ in range(a((1, 2, 3))):
            what = a(("steps", "steps", "steps", "steps", "ended", "ended", "touches", "drains", "drains", "blow", "ends_effects", "holds", "goes_over"))
            if what == "steps":
                yield (what,)
            elif what == "ended":
                yield what, a((1, 1, 1, 0)), a((INIT, INIT, WALL, WALL, OTHER))
            elif what == "touches":
                yield what, *(a((0, 0x100, 0x100, 0x300, 1, 0x20)) if rng.random() < 0.4 else 0 for _ in CLAWS), a((0, 1, 1, 1))
            elif what == "drains":
                most = u(1000, 20000)
                yield what, a((0, 1)), a((0, 1, 2, 2, 2, 2)), bits(most), bits(most * a((u(0, 1), u(0, 0.4), u(0, 0.2)))), a((0, 0, 1, 1, 2, 3))
            elif what == "blow":
                yield what, bits(u(1, 200))
            elif what in ("ends_effects", "holds"):
                yield what, a((0, 1, 1))
            else:
                yield what, a(STATES)


def main():
    ours = subprocess.Popen([os.environ["MSR_PROGRAM"]], stdin=subprocess.PIPE, stdout=subprocess.PIPE, text=True)
    original, asked, before = Original(), collections.Counter(), collections.deque(maxlen=4)
    for what, *given in requests(random.Random("ridley_grab")):
        line = " ".join([what, *(each if isinstance(each, str) else f"{each:x}" for each in given)])
        print(line, file=ours.stdin, flush=True)
        said = []
        while (its := ours.stdout.readline()) not in (".\n", ""):
            said.append(its.rstrip("\n"))
        wanted = original.do(what, *given)
        before.append(line)
        if said != wanted:
            raise SystemExit(f"{sum(asked.values())} requests agree, after {list(before)}:\n  the original: {wanted}\n  ours:         {said}")
        asked[what] += 1
        found.update(" ".join(each.split()[:2]) for each in wanted if each.split()[0] in ("plays", "script", "asks", "to", "hits", "state", "reacts", "answers"))
    ours.stdin.close()
    if ours.wait():
        raise SystemExit(f"our program stopped with {ours.returncode}")
    wanted = (*(f"plays {name}" for name in ("attackgrab", "attackgrabend", "attackgrabturn", WALL, "attackgrabwallend", "attackgrabwallendturn", *CARRIES[4:], "drainedinit", "airdrainedinit")), "to samus",
              *(f"asks {name}" for name in CARRIES[:2]), "script SetLowModelsVisibility", *(f"script LaunchRidleyDrained{which}{side}" for which in "AB" for side in ("Left", "Right")), "answers 7", "answers 0", "reacts 1",
              *(f"state {i}" for i in range(1, 5)))
    if rare := [each for each in wanted if found[each] < 40]:
        raise SystemExit(f"hardly any case of {rare}: {dict(found)}")
    print(", ".join(f"{n} {what}" for what, n in asked.items()))


if __name__ == "__main__":
    main()
