#!/usr/bin/env python3
"""The Metroid Queen's mouth, ours (src/game/world/queen_mouth.cpp) against the original's: her three states (0x31D070) with how each begins, ends and steps (0x31CF98, 0x31CCD0, 0x31CD04, 0x31CD6C, 0x31BC88, 0x31A6F8), what the
Grapple Beam tells her (0x31D210, 0x31B2E8, 0x31D648), whom she pushes away (0x31D8A0), the ball that she takes in (0x31AABC), what it is in for there (0x31AD1C), and what is seen of her inside (0x31CDD4); and that the ball is held in there and let go
of (0x306D4C).

Stood in for: what begins an action (0x1E1FF8, 0x353AF8), her target (0x19E80C), the camera (0x1802CC) with its controllers (0x18267C) and what they are told (0x3B9DB0, 0x1C6B84), that Samus lets go (0x2C8394), shakes (0x257D00), scripts (0x18406C),
colliders (0x17F5A0), Samus's life, the parts of models (0x3A8288), the ball's frame (0x1D8444: always 0), effects and sounds; an actor that is turned on, put and turned (0x1B9B64, 0x1D73E0, 0x1D7200); of the ball its input (0x2D7788), its way (0x3431A4)
and the abilities (0x3084C0, 0x308480, 0x5AD3EC, 0x306054, 0x307340). Not asked: the actions yankbreak and yankrecover, the shake, and which parts are shown.
Run by the test ledger (docs/testing.md), which sets MSR_PROGRAM."""
import collections
import os
import random
import subprocess

import queen_ai
from queen_combos import bits, byte, call, host, now, put, stand_in, stands_no_more, text_at, text_in, uc, word

GRAPPLE, BLOW = 0x707CFC, 0x708E48                   # the names of the two controllers
SCAN, SLOW, BEAMS, ARMOR = 0x708C6C, 0x708A80, 0x708250, 0x70824C
ABILITIES = {SCAN: "scan", SLOW: "slow", BEAMS: "beams", ARMOR: "armor"}
found, is_now = collections.Counter(), {}
for at in (0x31D070, 0x6A6C40, 0x6A6B4C):
    stands_no_more(at)


def says(text):
    host.out.append(text + "\n")
    return 0


def name_of(string):
    return text_at(word(string))


def plays():
    name = name_of(word(host.arg(1)))
    if name in ("yankrecover", "queeninside", "relax"):
        return 0
    found[name] += 1
    return says(f"plays {name} {host.arg(2):x} {uc.reg_read(host.S0):x}") + 1


def controller():
    return now["cameras"][0 if host.arg(1) == word(GRAPPLE) else 1] if now["cameras"] else 0


def hit():
    at = host.arg(1)
    is_now["hits"] = True
    found["hit"] += 1
    return says(f"hit {word(at + 4):x} {word(at + 0x64):x} {byte(at + 0xE)}{byte(at + 0xF)} by her {int(word(at + 8) == now['queen'])} {name_of(word(at + 0x68))}")


def calls():
    found["spits"] += 1
    return says("calls " + text_at(host.arg(0)))


def sets(name, value):
    def does():
        is_now[name] = value()
        return 0
    return does


def places():
    its, at = "inside" if host.arg(0) == now["inside"] else "ball", host.arg(1)
    is_now[its + " at"] = [word(at + 4 * i) for i in range(3)]
    if its == "ball":
        for i, place in enumerate((0x70, 0x80, 0x90)):
            put(now["ball's"] + place, word(at + 4 * i))
    return 0


def faces():
    is_now[("inside" if host.arg(0) == now["inside"] else "ball") + " turned"] = [word(host.arg(1) + 4 * i) for i in range(3)]
    return 0


def turns():
    if host.arg(0) != now["inside"]:
        raise SystemExit("the original turns another actor on or off")
    is_now["inside on"] = host.arg(1) & 1
    return 0


def ability(which):
    def does():
        its = ABILITIES[host.arg(1)] if which != "chosen" else ABILITIES.get(next((at for at in ABILITIES if word(at) == word(host.arg(1))), 0), "none")
        if which == "chosen":
            is_now["chosen"] = word(host.arg(1))
        elif which == "off":
            is_now["on " + its] = 0
        else:
            is_now[f"{which} {its}"] = host.arg(2) & 1
        return 0
    return does


def chosen():
    put(now["chosen"], is_now["chosen"])
    return now["chosen"]


queen_ai.host.CALLED[0x1E1FF8] = plays
OTHERS = {0x353AF8: lambda: 0, 0x1802CC: lambda: now["camera"], 0x18267C: controller, 0x3B9DB0: sets("watched", lambda: int(host.arg(1) == now["queen"])), 0x1C6B84: lambda: 0, 0x2C8394: lambda: 0, 0x257D00: lambda: 0,
          0x18406C: calls, 0x17F5A0: sets("solid", lambda: host.arg(1) & 1), 0x3A8288: lambda: 0, 0x1D8444: lambda: 0, 0x1E07F0: lambda: 0, 0x19B834: lambda: 0, 0x1B9B64: turns, 0x1D73E0: places,
          0x1D7200: faces, 0x2D7788: sets("ignores", lambda: 1), 0x1E1F48: lambda: 0, 0x3431A4: sets("way", lambda: 1), 0x3084C0: ability("may"), 0x308480: ability("there"), 0x5AD3EC: chosen, 0x306054: ability("chosen"), 0x307340: ability("off"),
          0x1E9878: lambda: now["abilities"], 0x1C84BC: lambda: 0, 0x1D83EC: lambda: now["action"]}
for at, does in OTHERS.items():
    stand_in(at, does)
call(0x638B6C)                                       # what is set before the game begins, with where the ball is put
LIFE_HIT = 0x7000
uc.mem_map(0x7000, 0x1000)
stand_in(LIFE_HIT, hit)
for at, name in {GRAPPLE: b"QUEENGRAPPLE", BLOW: b"SYNCRONIZEDBLOCK", SCAN: b"ScanningPulse", SLOW: b"PhaseDisplacement", BEAMS: b"EnergyWave", ARMOR: b"EnergyShield", 0x739DFC: b"fDamageQueenInside", 0x708230: b"yankbreak"}.items():
    call(0x1B2D94, at, text_in(host.SCRATCH, name))
host.START = host.keep()


class Original(queen_ai.Original):
    def __init__(self):
        super().__init__()
        make = lambda size: (at := host.allocate(size), uc.mem_write(at, bytes(size)))[0]  # noqa: E731
        self.cameras, self.tables = [make(0x200), make(0x200)], [make(0x40), make(0x40)]
        for each, table, its_class in zip(self.cameras, self.tables, (0x1C8F40, 0x1C9004)):
            put(each, table)
            put(table + 8, its_class)
        self.ball_part, self.inside, self.colliders, self.bomb, self.camera, self.chosen, self.aeion, self.its_abilities, self.held = (make(size) for size in (0x600, 0x200, 0x100, 0x200, 0x100, 0x10, 0x100, 0x100, 0x100))
        life = make(0x100)
        put(self.samus_life, life)
        put(life + 0x8C, LIFE_HIT)
        self.points = {name: self.pointer(at) for name, at in (("inside", self.inside), ("bomb", self.bomb), ("samus", self.samus))}
        put(self.ai + 0x177C, self.points["inside"])
        put(self.ball_part + 8, self.samus)
        put(self.samus + 0x13C, self.input)
        put(self.entity + 0x1A0, self.colliders)
        put(self.its_abilities, self.tables[0])
        put(self.its_abilities + 0xA0, self.pointer(self.aeion))
        now.update({"queen": self.entity, "inside": self.inside, "ball's": self.samus, "chosen": self.chosen})
        now["action"] = make(0x40)
        put(now["action"] + 0x20, word(0x7049EC) + 4)   # without a name
        stand_in(0x1EB828, lambda: host.arg(0))      # each is of the class that it is asked for
        put(self.ai + 0x16DC, 0)
        self.point = None

    def pointer(self, at):
        its = host.allocate(0xC)
        put(its, 0, 99, at)
        return its

    def state_soon(self):
        ai = self.ai
        asked, at = word(ai + 0xAB8), word(ai + 0xA8C)
        return asked if asked < 4 else word(at + 8) if at else 4

    def tell(self):
        ai, ball = self.ai, self.ball_part
        its = word(ball + 0x4A8)
        floats = lambda values: " ".join(f"{each:x}" for each in values)  # noqa: E731
        host.out.append(f"is {self.state_soon()} left {word(ai + 0x16E4):x} drags {byte(ai + 0x16E8)} {word(ai + 0x16EC):x} hurts {word(ai + 0x1780):x} in {word(ai + 0x1788):x} ahead {word(ai + 0x16BC)} camera {byte(self.cameras[0] + 0xA0)} "
                        f"{word(self.cameras[1] + 0x1A8):x} {is_now['watched']} solid {is_now['solid']} inside {is_now['inside on']} {floats(is_now['inside at'])} {floats(is_now['inside turned'])}\n")
        host.out.append(f"ball {int(its != 0)} {byte(ball + 0x4AC)}{byte(ball + 0x4AD)} down {word(ball + 0x4E8):x} at {floats(is_now['ball at'])} turned {floats(is_now['ball turned'])} ignores {is_now['ignores']} rolls {is_now['way']}"
                        f" chosen '{name_of(is_now['chosen'])}' before '{name_of(word(ball + 0x4DC))}'" + "".join(f" {name} {is_now['may ' + name]}{is_now['there ' + name]}{is_now['on ' + name]}" for name in ("scan", "slow", "armor")) + "\n")

    def do(self, what, *given):
        ai, its, own, samus, ball = self.ai, self.settings, self.entity, self.samus, self.ball_part
        host.out.clear()
        if what == "new":
            put(ai + 0xA88, 0, 0, 0, 0)
            uc.mem_write(ai + 0xA98, bytes(0x20))
            put(ai + 0xAB8, 4)
            uc.mem_write(ai + 0xABC, b"\0\0")
            for at, number in ((0x16F8, 1), (0x171C, 2), (0x1740, 3)):
                put(ai + at + 8, number)
            put(ball + 0x4DC, word(0x7049F8))
            put(ball + 0x4A8, 0)
            uc.mem_write(ball + 0x4AC, b"\0\0")
            put(ball + 0x4E8, 0)
            for each in self.cameras:
                uc.mem_write(each + 0x10, bytes(0x1F0))
            is_now.clear()
            is_now.update({"watched": 0, "solid": 1, "inside on": 0, "inside at": [0] * 3, "inside turned": [0] * 3, "ball at": [0] * 3, "ball turned": [0] * 3, "ignores": 0, "way": 1, "chosen": word(0x7049F8)})
            is_now.update({f"{one} {name}": 1 for one in ("may", "there", "on") for name in ABILITIES.values()})
            for at in (0x16E4, 0x16E8, 0x16EC, 0x16F0, 0x1780, 0x1784, 0x1788, 0x16BC, 0x16DC):
                put(ai + at, 0)
            call(0x31D070, ai)
        elif what == "numbers":
            uc.mem_write(its + 0x10BC, bytes([given[0]]))
            put(its + 0x10C0, *given[1:4])
            put(its + 0x10DC, *given[4:6])
            put(0x78E4AC + 0x23C, given[6])
            return []
        elif what == "stands":
            for of, at in ((own, given[:3]), (samus, given[3:6])):
                for place, value in zip((0x70, 0x80, 0x90), at):
                    put(of + place, value)
            is_now["ball at"] = list(given[3:6])
            who, air, life, bomb, camera, damage, ahead = given[6:]
            now["samus"] = samus if who & 1 else 0
            put(samus + 0x150, 0)
            put(samus + 0x154, ball if who & 2 else 0)
            put(samus + 0x15C, self.held if False else 0)
            uc.mem_write(ball + 0x81, bytes([air]))
            put(self.samus_life + 0x38, life)
            put(word(0x76F314) + 0x17EC, self.points["bomb"] if bomb else 0)
            put(word(0x76F314) + 0xF4, self.points["samus"] if who & 2 else 0)
            now["camera"], now["cameras"] = (self.camera, self.cameras) if camera else (0, None)
            uc.mem_write(self.cameras[0] + 0xA0, b"\0")
            put(self.cameras[1] + 0x1A8, bits(1))
            is_now["watched"] = 0
            put(ai + 0x16F0, damage)
            put(ai + 0x16BC, ahead)
        elif what == "abilities":
            has, which, aeion, on, way = given
            now["abilities"] = self.its_abilities if has else 0
            is_now["chosen"] = word((0x7049F8, SCAN, SLOW, ARMOR)[which])
            put(self.aeion + 0x34, aeion)
            for i, name in enumerate(("scan", "slow", "armor")):
                is_now["on " + name] = on >> i & 1
            uc.mem_write(ball + 0x284, bytes([way]))
            is_now["way"] = 0 if way == 2 else 1
            is_now["ignores"] = 0
        elif what == "pull":
            call(0x31D210, ai, samus)
        elif what == "stage":
            call(0x31B2E8, ai, samus, *given)
        elif what == "ends":
            call(0x31D648, ai, samus, *given)
        elif what == "push":
            put(self.held, given[1])
            call(0x31D8A0, ai, samus, self.held, floats=(given[0],))
            host.out.append(f"pushed {word(self.held):x}\n")
        elif what == "takes":
            call(0x31AABC, ai)
        elif what == "lets":
            call(0x306D4C, ball, 0)
        elif what == "step":
            call(0x6A6C40, ai + 0xA84, floats=given)
        self.tell()
        found[f"in state {self.state_soon()}"] += 1
        found["ball in"] += word(ball + 0x4A8) != 0
        done = "".join(host.out).splitlines()
        host.out.clear()
        return done


def requests(rng):
    a = rng.choice
    u = lambda low, high: bits(rng.uniform(low, high))  # noqa: E731
    for turn in range(400):
        yield ("numbers", a((1, 1, 1, 0)), u(0.2, 3), u(100, 300), u(0.5, 4), u(0.05, 0.6), u(1, 5), u(1, 40))
        yield ("new",)
        x, y = rng.uniform(-1200, 0), rng.uniform(11000, 12000)
        if turn % 4:                                 # stunned, and mostly with the ball in her
            yield ("pull",)
            yield "ends", 1
        for _ in range(rng.randrange(20, 60)):
            near = -300 if turn % 4 == 1 else a((-5, 0, 0.01, 40, 50, 60, 400, -400, rng.uniform(-1500, 300)))
            yield ("stands", bits(x), bits(y), bits(0), bits(x + 1099.84 + near), bits(a((11242, 11300, 11200, rng.uniform(11100, 11500)))), bits(0), 3 if turn % 4 == 1 and rng.random() < 0.97 else a((0, 1, 3, 3, 3, 3)), a((0, 0, 0, 1)), bits(a((0, 50, 50))), a((0, 0, 0, 1)), a((0, 1, 1, 1)),
                   bits(a((0, 0, 0, 99, 299, 301))), a((0, 0, 1, 2)))
            if rng.random() < 0.5:
                yield "abilities", a((0, 1, 1, 1)), rng.randrange(4), bits(a((0, 0, 30))), rng.randrange(8), a((1, 2))
            what = a(("pull", "stage", "stage", "ends", "push", "takes", "lets", *["step"] * 12)) if turn % 4 != 1 or rng.random() < 0.1 else "step"
            if what == "stage":
                yield what, *a(((1, 0), (1, 0), (2, 1), (0, 1), (0, 2), (0, 1)))
            elif what == "ends":
                yield what, a((0, 1, 1))
            elif what == "push":
                yield what, bits(a((1 / 30, 1 / 60, 0.1))), bits(a((0, 0, rng.uniform(-9, 9))))
            elif what == "step":
                yield what, bits(a((1 / 30, 1 / 30, 1 / 60, 0.1, 0.25)))
            else:
                yield (what,)


def main():
    ours = subprocess.Popen([os.environ["MSR_PROGRAM"]], stdin=subprocess.PIPE, stdout=subprocess.PIPE, text=True)
    original, asked, before = Original(), collections.Counter(), []
    for what, *given in requests(random.Random("queen_mouth")):
        line = " ".join([what, *(f"{each:x}" for each in given)])
        print(line, file=ours.stdin, flush=True)
        said = []
        while (its := ours.stdout.readline()) not in (".\n", ""):
            said.append(its.rstrip("\n"))
        wanted = original.do(what, *given)
        before = [*before[-3:], line]
        if said != wanted:
            raise SystemExit(f"{sum(asked.values())} requests agree, after {before}:\n  the original: {wanted}\n  ours:         {said}")
        asked[what] += 1
    ours.stdin.close()
    if ours.wait():
        raise SystemExit(f"our program stopped with {ours.returncode}")
    wanted = ("yankinit", "yankdrag", "yank", "stuninit", "stunend", "hit", "spits", "ball in", "in state 1", "in state 2", "in state 3")
    if rare := [each for each in wanted if found[each] < 20]:
        raise SystemExit(f"hardly any case of {rare}: {dict(found)}")
    print(", ".join(f"{n} {what}" for what, n in asked.items()))


if __name__ == "__main__":
    main()
