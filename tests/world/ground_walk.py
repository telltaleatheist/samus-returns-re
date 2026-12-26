#!/usr/bin/env python3
"""How a creature gets onto its path along the ground, ours (src/game/world/ground_walk.h, enemy_movement.h, ai_component.h) against the original's: its AI has the path made from
where it stands (0x2590FC with 0x5A0AD4, 0x5A303C, 0x5A0A68, 0x5AFD78, 0x1EB9FC), its movement looks for the nearest line (0x2BB460, 0x2BB8B0 with 0x6BE890, 0x5CDC24, 0x522B90, 0x5B9458),
at the corners at both ends of that (0x2B8C50), goes past them onto curves and lines (0x2B88A0, 0x2B99E8, 0x2BC46C, 0x5A9018), and turns round (0x2B9300, 0x2BABA8). Creatures of all three
classes among made-up polygons, as in `ways`, and on drawn paths: closed, open, with a single point or none, and with corners on one another. All that ours keeps is compared after each call, bit by bit.

Stood in for: what `enemy_movement` names, and the search for the level's polygons (0x181D80), which are read once. Not in ours: that one whose action has the tag "Turn" listens to its end.
Run by the test ledger (docs/testing.md), which sets MSR_PROGRAM."""
import math
import os
from pathlib import Path
import random
import subprocess
import sys

sys.path.insert(0, str(Path(__file__).resolve().parent))
import nav_ways as ways  # noqa: E402
import enemy_movement as alone  # noqa: E402
from enemy_movement import bits, byte, found, guest, room, uc, word  # noqa: E402

for each in (0x1EB9FC, 0x1D9E7C):                                              # `ways` has no creature
    uc.hook_del(guest.HOOKS.pop(each))
alone.NAMES |= {0x708564: "Ignore Generate Navigable Path", 0x708ECC: "Turn"}
AT = {0x5A0AD4: "path looked for", 0x2BB8B0: "nearest line looked for", 0x2BB6E4: "stays on a curve", 0x2BB984: "no line", 0x2B9A64: "back onto a curve", 0x2B9B08: "onto a curve",
      0x2BAC5C: "turned toward", 0x2B8954: "back from a curve", 0x2B897C: "off a curve", 0x2B89D8: "past an inner corner", 0x2B9340: "turned on a curve", 0x2B8ACC: "upright past a corner",
      0x2B8EF0: "begins at an inner corner behind", 0x2B90A8: "begins at an inner corner", 0x25919C: "ground", 0x25917C: "walls", 0x259200: "a path"}
for each in AT:
    uc.hook_add(guest.UC_HOOK_CODE, lambda _uc, at, *_: found.update([AT[at]]), begin=each, end=each)
NAN = float("nan")


class Original(alone.Original):
    def do(self, what, *given):
        if what == "mesh":
            self.file = bytes.fromhex(given[0])
            return []
        if what == "new":
            super().do(what, *given)
            ways.read(self.file)
            search = room(0x1304)
            guest.call(0x181D80, search)
            guest.put(search, ways.MESH, ways.MESH)
            guest.put(0x76F238, search)
            guest.put(self.ai + 8, self.entity)
            for at in (0x4C, 0x7C):
                guest.put(self.ai + at, 0, 0, 0, 10, 0x0F01, guest.ALLOCATOR)
            guest.put(self.ai + 0x1B8, bits(-1.0), 0)
            guest.put(0x799D3C, 0, 0, bits(1.0))
            guest.put(handle := room(12), 0, 1000, point := room(0x9C))
            self.point = point
            guest.put(self.life + 0x30, handle)
            guest.put(self.entity + 0x12C, self.life)
            guest.new_name(point + 0x84, b"")
            guest.put(collider := room(0x90), 0x3E0000)
            self.collider = collider
            return list(self.state())
        m, ai = self.its, self.ai
        if what == "walker":
            follows, along, upright, side, high, has, route, *most = given
            alone.said.clear()
            uc.mem_write(self.ai_settings + 0x99, bytes([follows]))
            uc.mem_write(self.settings + 0xDB, bytes([along, upright]))
            guest.put(self.collider + 0x74, shape := room(0x54))
            guest.put(shape + 0x20, high)
            guest.put(self.collider + 0x78, side ^ 1 << 31, side ^ 1 << 31, side, side)
            guest.put(m + 0x1BC, self.collider if has else 0)
            guest.new_name(self.point + 0x84, route.encode() if route != "-" else b"")
            guest.put(ai + 0x2B8, *most)
        elif what == "stands":
            has, *contact = given
            alone.said.clear()
            guest.put(m + 0xA0, self.handle if has else 0)
            guest.put(m + 0xA8, *contact[:3])
            guest.put(m + 0xC0, *contact[3:])
        elif what == "path":
            alone.said.clear()
            closed, count, *rest = given
            points = rest[count + 1:]
            uc.mem_write(ai + 0x68, bytes([closed]))
            guest.put(ai + 0x4C, at := room(6 * len(points) + 12), len(points) // 2, len(points) // 2)
            for i in range(0, len(points), 2):
                guest.put(at + 6 * i, *points[i:i + 2], 1)
            guest.put(ai + 0x7C, at := room(4 * count + 4), count, count)
            guest.put(at, *rest[:count])
        elif what == "along":
            alone.said.clear()
            back, left, gone, side, keeps, angle = given
            uc.mem_write(m + 0x2E8, bytes([back]))
            guest.put(m + 0x2EC, left, gone)
            guest.put(self.animation + 0x128, side)
            uc.mem_write(ai + 0x881, bytes([keeps]))
            guest.put(m + 0x27C, angle)
        elif what in ("find_path", "take_path", "past", "turn", "angle"):
            alone.said.clear()
            guest.call({"find_path": 0x2590FC, "take_path": 0x2BB460, "past": 0x2B88A0, "turn": 0x2B9300, "angle": 0x2BC46C}[what], ai if what == "find_path" else m)
        elif what == "toward":
            alone.said.clear()
            guest.put(at := room(8), *given)
            guest.call(0x2BABA8, m, at)
        else:
            return super().do(what, *given)
        return alone.said + list(self.state())

    def outside(self, what):
        """What nothing asks for: to go past a corner without a path by its settings, or on from a line that isn't there. And on a curve without a line near it the original goes by one that lies
        before its list."""
        if what not in ("past", "turn", "toward", "take_path", "find_path"):
            return False
        along, on_curve = byte(self.settings + 0xDB), byte(self.its + 0x278)
        if what in ("past", "turn", "toward"):
            return word(self.its + 0x274) >= word(self.ai + 0x50) > 0 or what == "past" and not along
        if not on_curve:
            return False
        lines = word(self.ai + 0x50) - 1 + byte(self.ai + 0x68)
        return not along or what == "take_path" and (lines <= 0 or any((word(self.entity + at) & 0x7FFFFFFF) > 0x7F800000 for at in (0x70, 0x80)))

    def state(self):
        yield from super().state()
        m, ai = self.its, self.ai
        x = lambda *all: " ".join(f"{word(m + each):x}" for each in all)       # noqa: E731
        line = word(m + 0x274)
        yield (f"walk {byte(m + 0x25C)} {word(m + 0x26C)} {word(m + 0x270)} {line - (line >> 31 << 32)} {byte(m + 0x278)} {byte(m + 0x2E8)} lines "
               + x(0x260, 0x264, 0x268, 0x27C, 0x280, 0x284, *range(0x288, 0x2E8, 4), 0x2EC, 0x2F0))
        points = word(ai + 0x4C)
        yield (f"path {byte(ai + 0x68)} {byte(ai + 0x880)} {byte(m + 0x35C)} {word(ai + 0x1B8):x} |"
               + "".join(" {:x} {:x} {}".format(*guest.words(points + 12 * i, 3)) for i in range(word(ai + 0x50))))


def some_path(rng):
    """Closed or not, each line's length, and its corners: often on a grid, so that lines go on straight, back and at right angles."""
    count = rng.choice((0, 1, 2, 2, 3, 4, 5, 8))
    size, grid = rng.choice((1.0, 100.0)), rng.random() < 0.5
    points, at = [], [0.0, 0.0]
    for _ in range(count):
        points.append(tuple(at))
        at = [each + (rng.choice((-1, 0, 0, 1, 1)) if grid else rng.uniform(-1, 1)) * size for each in at]
    if points and rng.random() < 0.03:
        points[rng.randrange(count)] = (NAN, 0.0)
    closed = int(rng.random() < 0.4)
    lengths = [math.dist(points[i], points[(i + 1) % count]) for i in range(count if closed else max(count - 1, 0))]
    return ("path", closed, len(lengths), *map(bits, lengths), count, *(bits(each) for at in points for each in at)), points, size


def requests(rng):
    a = rng.choice
    corners, faces, boxes = ways.made_up(rng, [], 0)
    while not ways.walls(corners, faces):
        corners, faces, boxes = ways.made_up(rng, [], 0)
    routes = ways.some_routes(rng, corners, faces) if rng.random() < 0.7 else []
    yield "mesh", ways.written(corners, faces, boxes, routes).hex()
    yield ("new", a((0, 1, 2)), a((0, 1)), bits(300), 0, a((0, 1)), a((0, 1, 2, 3, 4)), "relax", "-", "-", "-", "-", bits(-1.0), 0, 0, 0, bits(50), bits(300), 0, 0, 0, 0)
    yield "within", "-"
    tags = [tag for tag in ("Ignore_Generate_Navigable_Path", "Ignore_Gravity", "Refused") if rng.random() < 0.1]
    yield "there", 1, 1, 0, a((0, 1, 1, 1)), 1, 1, 0, bits(100), bits(1 / 30), bits(1.0), *tags
    if rng.random() < 0.8:
        yield ("pre_begin_play",)
        yield ("begin_play",)
    for _ in range(3):
        grounds = [each[1:] for each in ways.some_grounds(rng, corners, faces, routes, 100.0, 1)]
        route, x, y, middle_x, middle_y, up_x, up_y, radius, _, after, before = grounds[0]
        high = bits(rng.choice((0.0, 0.0, rng.uniform(-30, 30))))
        yield "walker", a((0, 1, 1, 1, 1, 2)), a((0, 1, 1)), a((0, 0, 0, 1)), radius, high, a((0, 1, 1, 1)), route, after, before
        yield "stands", a((0, 1, 1, 1, 1, 1)), x, y, 0, up_x, up_y, 0
        yield poke(rng, middle_x, middle_y)
        made = rng.random() < 0.5
        points, size = None, 100.0
        if made:
            yield ("find_path",)
        else:
            path, points, size = some_path(rng)
            yield path
            yield ("take_path",)
        for _ in range(12):
            what = a(("past", "past", "past", "past", "turn", "turn", "toward", "along", "along", "again", "again", "calls", "angle"))
            if what == "along":
                numbers = [a((0.0, 0.0, rng.uniform(0, 2) * size)) for _ in range(2)]
                if rng.random() < 0.05:
                    numbers[rng.randrange(2)] = NAN
                yield (what, a((0, 0, 1)), *map(bits, numbers), a((0, 1, 2)), int(rng.random() < 0.05), bits(rng.uniform(-4, 4)))
            elif what == "toward":
                yield (what, *(bits(NAN if rng.random() < 0.04 else rng.uniform(-1, 1)) for _ in range(2)))
            elif what == "calls":
                if rng.random() < 0.2:
                    yield what, a(("Idle", "Walking", "Walking", "Side", "Flying"))
            elif what == "again":
                if points:
                    near = list(a(points))
                    if rng.random() < 0.6:
                        near = [each + rng.uniform(-0.7, 0.7) * size for each in near]
                    yield poke(rng, *map(bits, near))
                elif rng.random() < 0.3:
                    yield poke(rng, *map(bits, ways.some_place(rng, corners, faces)))
                if made and rng.random() < 0.3:
                    yield ("find_path",)
                yield ("take_path",)
            else:
                yield (what,)


def poke(rng, x, y):
    """In the air or not, and where: as `enemy_movement` has it, with all else at rest."""
    if rng.random() < 0.02:
        x = bits(NAN)
    angle = lambda: bits(rng.uniform(-math.pi, math.pi))                       # noqa: E731
    turned = rng.choice(((0, bits(math.pi / 2), 0), (0, bits(-math.pi / 2), 0), (0, 0, 0), (angle(), angle(), angle())))
    return ("poke", rng.randrange(2), 0, 0, 0, 1, 1, 1, 1, 0, 0, 0, 0, bits(1.0), 0, 0, bits(1.0), 0, 0, 0, 0, 0, bits(1.0), x, y, 0, *turned, 0, 0)


def main():
    rng = random.Random("ground walk")
    ours = subprocess.Popen([os.environ["MSR_PROGRAM"]], stdin=subprocess.PIPE, stdout=subprocess.PIPE, text=True)

    def send(*line):
        print(*(each if isinstance(each, str) else f"{each:x}" for each in line), file=ours.stdin, flush=True)
        answer = []
        while (its := ours.stdout.readline()) not in (".\n", ""):
            answer.append(its.rstrip("\n"))
        return answer

    theirs, count = Original(), 0
    for _ in range(1500):
        past = []
        for line in requests(rng):
            past.append(line)
            if line[0] == "within":
                send(*line)
                continue
            if theirs.outside(line[0]):
                found["left out"] += 1
                continue
            wanted, got = theirs.do(*line), send(*line)
            count += 1
            found[line[0]] += 1
            for kind in range(5):
                found[f"corner {kind} ahead"] += len(wanted) > 2 and wanted[-2].split()[2] == str(kind)
            if wanted != got:
                pairs = [(a, b) for a, b in zip(wanted, got) if a != b] or [(wanted, got)]
                raise SystemExit(f"request {count}: {past[-4:]}\n  original {pairs[0][0]}\n  ours     {pairs[0][1]}")
    print(f"{count} requests alike: " + ", ".join(f"{found[each]} {each}" for each in (*AT.values(), *(f"corner {kind} ahead" for kind in range(1, 5)))))
    if min(found[each] for each in (*AT.values(), *(f"corner {kind} ahead" for kind in range(1, 5)))) < 50:
        raise SystemExit("hardly any of something")


if __name__ == "__main__":
    main()
