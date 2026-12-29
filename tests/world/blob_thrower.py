#!/usr/bin/env python3
"""The blob throwers, ours (src/game/world/blob_thrower_ai.h, and what bee_swarm.h has for them) against the original's: the paths that a script gives one (0x3B283C, 0x3B2C40, 0x3B2B88, 0x3B2798) and where they meet (0x3B23D0),
how its swarm comes out (0x3B30D4, 0x3B2540, 0x3B21B4, 0x3B2D08, 0x3B1FEC, 0x3B1E3C, 0x59FB9C, 0x522B90, 0x40B510, 0x40DBD8), spreads (0x40C7B4), is sent to the side that she is on (0x3B2E80, 0x3B25DC), goes over there
(0x40771C, 0x40DA30, 0x40D000), and what becomes of it when the thrower dies (0x3B2DE4). Drawn swarms along drawn paths, she runs from side to side, and now and then somebody hits the bees. After each request all is compared
that `bee_swarm` compares, and what the thrower keeps.

Stood in for, besides what that test says: the step that all AIs have (0x25B630), how an entity is made (0x1C8540) and its colliders go along with it (0x14B368), and the group of its spawn point. Not covered: a thrower that
has not all of its paths, which ours guards; when it attacks (0x5BCD2C), and with which action (0x5BCDD8), which `blob_thrower_in_play` sees. Run by the test ledger (docs/testing.md), which sets MSR_PROGRAM."""
import os
import random
import subprocess
import sys

import swarm_controller as swarms
from swarm_controller import bits, byte, found, guest, hexes, now, room, uc, word
import bee_swarm

THROWER, KIND = 0x6D7E18, room(8)
PHASES = ("the old path", "the path between", "the new path")


def named():
    self = now["world"]
    if guest.arg(0) == getattr(self, "group_entity", None) and swarms.said(guest.arg(1)) == "SPAWNGROUP":
        return self.group_part
    return swarms.part_named()


def second_name():
    uc.mem_write(guest.arg(2), now["second"].encode() + b"\0")
    return 1


def colliders_go_along():
    self = now["world"]
    for each in self.colliders:
        for i in range(3):
            guest.put(each + 0x40 + 0x10 * i, word(self.swarm + 0x70 + 0x10 * i))
    return 0


for at, its in {0x1E9878: named, 0x25B630: lambda: 0, 0x14B368: colliders_go_along, 0x1C8540: lambda: now["world"].swarm, 0x386B64: lambda: 0, 0x1B3278: lambda: guest.arg(0), 0x1B28E8: lambda: 0,
                **{each: lambda: KIND for each in (0x125F24, 0x1230A8, 0x1F3370)}}.items():
    swarms.stand_in(at, its)
if not word(0x76F260):
    guest.put(0x76F260, KIND)


class Thrower(bee_swarm.Bees):
    ai = 0

    def do(self, what, *given):
        c = guest.call
        if what == "path":                           # the level has it, and nobody lives on it yet
            self.paths[given[0]] = self.way(given[2])
            return []
        if what == "thrower":
            self.plant, self.ai, its, life, of_attack = room(0x1C8), room(0x930), room(0x1D0), room(0xBC), room(0x88)
            self.put_at(self.plant, given[:3])
            guest.put(self.plant + 0xBC, 7), guest.put(self.plant + 0x12C, life), guest.put(self.plant + 0x16C, self.ai)
            guest.new_name(0x708D70, b"SPAWNGROUP")
            guest.new_name(self.plant + 0x3C, b"a plant")
            guest.put(its + 0x128, *given[3:11])
            guest.put(self.ai, THROWER), guest.put(self.ai + 8, self.plant), guest.put(self.ai + 0x28, its), guest.put(self.ai + 0x8D8, its), guest.put(self.ai + 0x904, *[0xFFFFFFFF] * 4)
            guest.put(self.ai + 0x914 + 8, self.plant, of_attack, of_attack), guest.new_name(of_attack + 0x84, b"bees")
            point, point_entity, self.group_entity, self.group_part = room(0xA0), room(0x1C8), room(0x1C8), room(0x90)
            for at, entity in ((life + 0x30, point), (point + 0x38, self.group_entity)):
                guest.put(at, handle := room(0xC)), guest.put(handle, 0, 9, entity)
            guest.put(point + 8, point_entity)
            return []
        if what == "tells":
            side, path, attack = given
            now["given"], now["second"] = (path,), attack
            swarms.stand_in(0x1D1054, second_name)   # the streams of a swarm's settings are read by the original's own
            c({"left": 0x3B283C, "right": 0x3B2C40, "change": 0x3B2B88, "dead": 0x3B2798}[side], self.ai, room(4))
            uc.hook_del(guest.HOOKS.pop(0x1D1054)), guest.CALLED.pop(0x1D1054)
        elif what == "stands":
            self.put_at(self.samus, given)
        elif what == "lets":
            c(0x3B30D4, self.ai + 0x914)
        elif what == "thinks":
            swarms.real(given[0])
            c(0x3B2E80, self.ai)
        elif what == "dies":
            c(0x3B2DE4, self.ai, 0)
        return super().do(what, *given)

    def leads(self, line):
        lines = super().leads(line)
        if a := self.ai:
            has = word(a + 0x8DC)
            paths = " ".join(self.name_of(at) for at in (*guest.words(a + 0x8E8, 4), *guest.words(a + 0x8FC, 2), word(a + 0x8F8)))
            lines.append(f"thrower{hexes((int(bool(has) and word(has + 8) == self.swarm), *guest.words(a + 0x8E0, 2), *guest.words(a + 0x904, 4)))} {paths}{hexes(word(self.swarm + 0x70 + 0x10 * i) for i in range(3))}")
        return lines


def fly(course, rng, groups):
    a, flag, near = rng.choice, lambda chance=0.5: int(rng.random() < chance), rng.uniform
    apart = near(5, 60)
    course.say("bees", bits(near(300, 1200)), bits(a((1, 40, 150))), bits(near(5, 60)), bits(near(100, 900)), bits(near(150, 700)), bits(near(0, 300)), bits(a((0.6, 1.5, 6))),
               bits(apart), bits(near(20, 80)), bits(a((20, near(5, 120)))), bits(near(0, 150)), a((1, 2, 3, 6)), bits(a((0, 0.1, 0.5))), bits(near(500, 2500)),
               *(bits(near(-0.1, 1.2)) for _ in range(4)), bits(a((0, 0.15))), bits(a((0, 0.33))), 1, 3, 3)
    plant = [near(-200, 200), near(-50, 50), near(-20, 20)]

    def path(what, places):
        name = f"path{now['bank']}_{what}"
        line = [[bits(value) for value in each] for each in (places if flag(0.6) else places[::-1])]
        course.ask(" ".join(["path", name, f"4 1 {len(line):x}", *(f"{x:x}" for point in line for x in point)]), name, 4, [line])
        return name

    def places(low, high, bottom, top):              # from the plant outward
        xs = sorted(near(low, high) for _ in range(rng.randrange(2, 7)))
        return [[plant[0] + x, plant[1] + near(bottom, top), near(-20, 20)] for x in xs]
    left, right = places(-1400, -60, 200, 420), places(60, 1400, 200, 420)
    over = [each[:] for each in (a(left), *places(-300, 300, 300, 700)[:rng.randrange(6)], a(right))]
    for each in (over[0], over[-1]):
        each[1] += near(-60, 60)
    if flag(0.3):                                    # two places as near as each other
        over[:1 if flag() else 2] = [over[0][:]] * 2
    names = {"left": (path("left", left), path("left_attack", places(-1400, -60, -150, 100))), "right": (path("right", right), path("right_attack", places(60, 1400, -150, 100))),
             "change": (path("change", over), "-")}
    away = sorted(near(-1200, 1200) for _ in range(8))   # no path has more places
    names["dead"] = (path("dead", [[plant[0] + x, plant[1] + near(300, 600), 0] for x in away]), path("dead_attack", [[plant[0] + x, plant[1], 0] for x in away]))
    course.say("thrower", *map(bits, plant), bits(5), bits(a((300, near(50, 900)))), *map(bits, (near(-150, 0), near(-250, 150), near(-80, 80))), *map(bits, (near(0, 150), near(-250, 150), near(-80, 80))))
    course.say("made"), course.say("renew")
    for side in rng.sample(sorted(names), 4):
        course.ask(f"tells {side} {names[side][0]} {names[side][1]}", side, *names[side])
    delta, x, goes = a((1 / 30, 1 / 30, 1 / 60, 0.1)), near(-900, 900), 0
    now["plays"] = course.theirs.samus
    course.say("stands", bits(x), bits(0), 0)
    course.say("lets"), course.say("on"), course.say("begins")   # the swarm begins to play only once it is on its way
    c, lives, dies = course.theirs.controller, True, rng.randrange(20, 400)
    often = a((4, 15, 40, 80))
    for i in range(rng.randrange(120, 320)):
        if rng.randrange(often) == 0:
            goes = a((0, 0, 1, -1, 1 if x < plant[0] else -1)) * a((300, 900, 3000))
        x = max(-1500, min(1500, x + goes * delta))
        flight, phase, group, way = word(c + 0x190), word(c + 0xF8), word(c + 0xFC), word(c + 0xF4)
        if flight == 3 and phase != 1 and flag((0.04, 0, 0.3)[phase]):
            x = 2 * plant[0] - x
        if lives:
            course.say("thinks", bits(delta))
            if flight == 3 and word(c + 0x190) == 4:
                found["they stay after all"] += 1
            elif flight == 3 and phase == 1 and way != word(c + 0xF4):
                found["they turn back on the path between"] += 1
            elif flight == 3 and phase == 2 and word(c + 0xF8) == 0:
                found["they go over again at once"] += 1
            elif flight in (1, 2) and word(c + 0x190) == 3:
                found["they go over while they come out"] += 1
            flight, phase = word(c + 0x190), word(c + 0xF8)
            found["she is back before they have left"] += int(flight == 3 and phase == 0 and (x - plant[0]) * swarms.real_of(word(course.theirs.ai + 0x8E4)) < 0)
            found["while some attack"] += int(byte(c + 0x8D) and (x - plant[0]) * swarms.real_of(word(course.theirs.ai + 0x8E4)) < 0)
        course.say("steps", 1, bits(delta), bits(x), bits(plant[1] + near(0, 100)), 0, bits(-1e6))
        found[("", "comes out", "spreads", "", "as usual")[flight] or f"goes over, on {PHASES[phase]}"] += 1
        if flight == 3 and word(c + 0x190) == 4:
            node, line = word(c + 0xF0), word(word(word(c + 0x30) + 0x18) + 8)
            found["over, at the path's end" if node in (0, line - 1) else "over, as the next is there"] += 1
        if flag(0.02) and word(course.theirs.group() + 4):
            course.hit("hit", groups, [0x1, 0x1, 0x2, 0x2000, 0x20, 0x4])
            found["the first dies as they go over"] += int(flight == 3 and group != word(c + 0xFC))
            links = word(c + 0x74)
            if all(word(links + 0x18 * k) == 0xFFFFFFFF for k in range(word(c + 0x78))):
                found["all are dead"] += 1           # in the game the swarm is gone then
                return
        if lives and i == dies:
            lives = False
            found["the thrower dies as they go over" if flight == 3 else "the thrower dies"] += 1
            course.say("dies")


def main():
    rng = random.Random("blob thrower" + os.environ.get("SEED", ""))
    ours = subprocess.Popen([os.environ["MSR_PROGRAM"], "bees"], stdin=subprocess.PIPE, stdout=subprocess.PIPE, text=True)
    course = swarms.Course(rng, ours)
    now["flocks"] = False
    turns = int(os.environ.get("TURNS", 60))
    for _ in range(turns):
        makes, groups, _ = swarms.begin(course, rng, Thrower)
        if makes:
            fly(course, rng, groups)
    ours.stdin.close()
    if ours.wait():
        sys.exit(f"ours ended with {ours.returncode}")
    wanted = ("comes out", "spreads", "as usual", *(f"goes over, on {each}" for each in PHASES), "they turn back on the path between", "they go over again at once", "they go over while they come out",
              "while some attack", "she is back before they have left", "over, at the path's end", "over, as the next is there", "the first dies as they go over", "the thrower dies", "the thrower dies as they go over")
    print(f"{len(course.done)} requests: " + ", ".join(f"{each}: {count}" for each, count in sorted(found.items())))
    if turns >= 60 and (few := [each for each in wanted if found[each] < 3]):
        sys.exit(f"hardly any case of {few}")


if __name__ == "__main__":
    main()
