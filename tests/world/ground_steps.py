#!/usr/bin/env python3
"""How a creature walks on its path along the ground, ours (src/game/world/enemy_movement.h, ground_walk.h) against the original's: whole steps (0x2B7530) on it (0x2B9BAC, 0x2BBB34,
0x5A9248, 0x5A9138), as far as the ground goes and around its corners (0x2B76DC with what `ground_walk` has), what it shows (0x3B0AE4, 0x32A308), that it turns round (0x2BC504, 0x2B9300), and
it turns to who plays (0x2BC69C, 0x2BABA8, and how one that is seen from the side stands then, 0x5B31E8), and before it has a path (0x2BBE28 with all that `enemy_contacts` has), where it may not go past the path's ends (0x2B9730, 0x5A2B78, 0x5A16A0). Creatures of drawn boxes among drawn boxes, on drawn paths of
long and short lines, closed and open, on two legs or not. All that ours keeps is compared after each call, bit by bit.

As a block changes a polygon that its path goes by it looks for its ground again (0x2BB3F8, 0x2B9820), and one that is given a path as it turns round looks for its line once more at the action's end (0x2BAC8C).

Stood in for: what `enemy_contacts` names, and the list of those who hear of an action's end (0x3519B4, 0x353148).
Not in it: one that is seen from the side (0x5B30E8, 0x371FBC), which `side_steps` has.
Run by the test ledger (docs/testing.md), which sets MSR_PROGRAM."""
import math
from pathlib import Path
import random
import subprocess
import os
import sys

sys.path.insert(0, str(Path(__file__).resolve().parent))
import enemy_contacts as contacts  # noqa: E402
from enemy_contacts import bits, box, byte, file_of, found, guest, has, poke, room, said, uc, word  # noqa: E402

guest.CALLED[0x1BBCD4] = lambda: int(guest.said(guest.arg(2)) in theirs.actions)
guest.CALLED[0x3519B4] = lambda: theirs.listen(1)
guest.CALLED[0x353148] = lambda: theirs.listen(0)


def ordered():
    at = guest.arg(1)
    if guest.arg(2) or byte(at + 0x10) != 1 or byte(at + 0x18) or byte(at + 0x38):
        raise SystemExit("another order to its navigation")
    said.append(f"ordered {word(at + 0x28)} " + " ".join(f"{each:x}" for each in guest.words(at + 4, 3)))
    return 0


guest.CALLED[0x1E2360] = ordered
guest.HOOKS[0x1E2360] = uc.hook_add(guest.UC_HOOK_CODE, guest.at_call, begin=0x1E2360, end=0x1E2360)
for each in (0x3519B4, 0x353148):
    guest.HOOKS[each] = uc.hook_add(guest.UC_HOOK_CODE, guest.at_call, begin=each, end=each)
AT = {0x2B9BAC: "steps on the path", 0x2BBE28: "steps to the ground", 0x2B7888: "off a curve", 0x2B7AA0: "at an outer corner", 0x2B7A04: "at an inner corner", 0x2B7AFC: "straight on", 0x2B7B88: "at the end",
      0x2B7ADC: "on around the corner", 0x2B9300: "turned", 0x2B97AC: "kept on its path", 0x2BC69C: "turned to her", 0x5A9138: "stands as the ground does", 0x3B0CF8: "forward", 0x3B0E0C: "back"}
for each in AT:
    uc.hook_add(guest.UC_HOOK_CODE, lambda _uc, at, *_: found.update([AT[at]]), begin=each, end=each)
NAN = float("nan")
NAMES = ("rest", "walk", "back", "walkinit", "backinit", "walkend", "backend")


class Original(contacts.Original):
    actions, listens = (), 0

    def listen(self, on):
        self.listens = on
        return 0

    def begin(self):
        super().begin()
        one = bits(1.0)
        guest.put(0x799D00, one, one, one, 0, one, 0)           # the rest of the class's directions, 0x617FF0
        guest.put(0x75AED8, 3)
        guest.put(0x75AEFC, 0, one)

    def do(self, what, *given):
        if what == "new":
            super().do(what, *given)
            guest.put(self.ai + 0x1B8, bits(-1.0))
            self.listens = 0
            return list(self.state())
        if what not in ("walks", "path", "take_path", "along", "faces", "by", "action_ends"):
            return super().do(what, *given)
        said.clear()
        m, ai, s = self.its, self.ai, self.settings
        if what == "walks":
            upright, turned, leaves, past, *names = given
            self.actions = names[7:]
            uc.mem_write(s + 0xDB, bytes([1, upright]))
            guest.put(s + 0x40, turned)
            uc.mem_write(self.ai_settings + 0x54, bytes([leaves]))
            guest.put(self.ai_settings + 0x58, past)
            for i, name in enumerate(names[:7]):
                guest.new_name(s + 0x48 + 4 * i, name.encode() if name != "-" else b"")
        elif what == "path":
            closed, count, *rest = given
            points = rest[count + 1:]
            uc.mem_write(ai + 0x68, bytes([closed]))
            guest.put(ai + 0x4C, at := room(6 * len(points) + 12), len(points) // 2, len(points) // 2)
            for i in range(0, len(points), 2):
                guest.put(at + 6 * i, *points[i:i + 2], 1)
            guest.put(ai + 0x7C, at := room(4 * count + 4), count, count)
            guest.put(at, *rest[:count])
        elif what == "by":
            guest.put(ai + 0x94, given[0])
            uc.mem_write(ai + 0x98, b"".join(each.to_bytes(2, "little") for each in given[1:]))
        elif what == "action_ends":
            said.append(f"told {self.listens}")
            found["looked for its line again"] += self.listens
            if self.listens:
                guest.call(0x2BAC8C, m)
        elif what == "along":
            back, left, gone, side, keeps, angle = given
            uc.mem_write(m + 0x2E8, bytes([back]))
            guest.put(m + 0x2EC, left, gone)
            guest.put(self.animation + 0x128, side)
            guest.put(m + 0x27C, angle)
        elif what == "faces":
            her = room(0x1C8)
            guest.put(her + 0x70, given[0])
            guest.put(her + 0x80, given[1])
            guest.put(handle := room(12), 0, 1000, her)
            guest.put(at := word(contacts.finds.THE_GAME) + 0xFC, handle)
            guest.put(self.entity + 0x19C, room(0x100))
            guest.put(ai + 8, self.entity)
            guest.call(0x2BC69C, m)
            guest.put(at, 0)
            guest.put(self.entity + 0x19C, 0)
            stands = []
            for way in (0x5A9138, 0x5B31E8):
                guest.call(way, m)
                stands += [f"{uc.reg_read(contacts.alone.S0 + i):x}" for i in range(3)]
            said.append("stands " + " ".join(stands))
        else:
            guest.call(0x2BB460, m)
        return said + list(self.state())

    def lost(self):
        """Its path was made anew on a curve, and its line is one past the path's last: the original reads on in its memory then (FIX in GroundPath::line)."""
        lines = word(self.ai + 0x50) - 1 + byte(self.ai + 0x68)
        return byte(self.its + 0x278) and not 0 <= word(self.its + 0x274) < lines

    def state(self):
        lines = list(super().state())
        m, ai = self.its, self.ai
        x = lambda *all: " ".join(f"{word(m + each):x}" for each in all)       # noqa: E731
        line = word(m + 0x274)
        points = word(ai + 0x4C)
        at = next(i for i, each in enumerate(lines) if each.startswith("kept "))
        lines[at:at] = [f"walk {byte(m + 0x25C)} {word(m + 0x26C)} {word(m + 0x270)} {line - (line >> 31 << 32)} {byte(m + 0x278)} {byte(m + 0x2E8)} lines "
                        + x(0x260, 0x264, 0x268, 0x27C, 0x280, 0x284, *range(0x288, 0x2E8, 4), 0x2EC, 0x2F0),
                        f"path {byte(ai + 0x68)} {byte(ai + 0x880)} {byte(m + 0x35C)} {word(ai + 0x1B8):x} |"
                        + "".join(" {:x} {:x} {}".format(*guest.words(points + 12 * i, 3)) for i in range(word(ai + 0x50)))]
        return lines


theirs = contacts.theirs = Original()


def some_path(rng):
    """A row of lines of drawn turns, as ground has them: mostly to the right, straight on now and then, long and short."""
    a, u = rng.choice, rng.uniform
    x, y, of = u(-400, 0), u(-200, 200), a((0, 0, math.pi / 2, u(-3, 3)))
    points = [(x, y)]
    for _ in range(rng.randrange(1, 7)):
        far = a((25, 60, 150, 400))
        x, y = x + far * math.cos(of), y + far * math.sin(of)
        points.append((x, y))
        of += a((0, math.pi / 2, -math.pi / 2, -math.pi / 2, u(-1.4, 1.4), u(-1.4, 1.4), u(-2.6, 2.6)))
    if rng.random() < 0.2:                                       # all round a block, or the inside of a room
        w, h = a((90, 200, 500)), a((90, 200, 500))
        points = [(0, 0), (0, h), (w, h), (w, 0)]
        if w > 90 and h > 90 and rng.random() < 0.4:             # in a room that is narrower than the creature the original goes round without an end
            points.reverse()
        return 1, points
    return 0, points


def requests(rng):
    a, u = rng.choice, rng.uniform
    walls = [box(b"floor", b"GENERIC", 3000, 100, 0, -350), box(b"wall", b"GENERIC", 100, 400, 500, -200)]
    yield "level", file_of(*walls).hex()
    yield contacts.new(0, a((2, 2, 2, 2, 1, 3)), a((300, 300, 900, 1500)), a((0, 1, 1, 1)))
    wide, high = a((40, 80)), a((40, 80, 120))
    yield "body", file_of(box(b"Character", b"CHARACTER_ENEMY", wide, high, 0, a((0, 0, high / 4)))).hex(), 0, 1, a((0, 1)), 1, bits(65)
    yield "within", "-"
    yield ("player", *[0] * 10, file_of(box(b"hit", b"GENERIC", 1, 1)).hex(), 0)
    names = [each if rng.random() < 0.8 else "-" for each in NAMES]
    upright = a((0, 0, 1))
    yield ("walks", upright, a((0, 1, 2, 3, 3)), a((0, 0, 1)), bits(a((0, 30, -20))), *names, *(each for each in NAMES if rng.random() < 0.8))
    walks = [f"Plays_{each}" for each in NAMES]
    yield contacts.there()
    yield ("pre_begin_play",)
    yield ("begin_play",)
    odd = False
    for turn in range(4):
        tags = [tag for tag in ("Ignore_Turn", "Has_A_Turn", "Has_A_Turn", "Refused", "Turn", "Ignore_Movement", "Ignore_Cant_Fall", "To_Run", "Names_Other", "Keeps", "Ignore_Rotation", "Flying", *walks) if rng.random() < 0.12]
        yield contacts.there(*dict.fromkeys(tags), far=a((0, 800, 20)))
        closed, points = some_path(rng)
        if rng.random() < 0.05:
            points = points[:1]
        count = len(points) if closed else len(points) - 1
        yield ("path", closed, count, *(bits(math.dist(points[i], points[(i + 1) % len(points)])) for i in range(count)), len(points), *(bits(each) for at in points for each in at))
        polygons = [rng.randrange(9) for _ in range(rng.randrange(4))]
        yield "by", len(polygons), *polygons
        i = rng.randrange(max(count, 1))
        one, other = points[i], points[(i + 1) % len(points)]
        share, off = u(0, 1), u(0, 40)
        x, y = (p + (q - p) * share + u(-1, 1) * off for p, q in zip(one, other))
        angles = a(((0, math.pi / 2, 0), (0, -math.pi / 2, 0), (0, 0, 0), (u(-3, 3), u(-3, 3), u(-3, 3))))
        to = u(-math.pi, math.pi)
        air = a((0, 0, 0, 0, 1))
        yield poke(x, y, (u(-300, 300), u(-600, 100), 0) if air else (0, 0, 0), air, 0, a((0, 1, 1)), angles, (math.cos(to), math.sin(to), 0), (a((1, -1)), 0, 0), a((0, 1)))
        yield ("how", 0, a((0, 0, 0, 0, 1)), a((1, 1, 1, 0)), *[0] * 6)
        yield ("take_path",)
        side = a((1, -1))
        for step in range(14):
            odd = turn == 3 and step == 13
            if rng.random() < 0.25:
                to = u(-math.pi, math.pi)
                side = a((1, -1))
                yield "ask_to_go", 7, *map(bits, (NAN if odd and rng.random() < 0.3 else a((1, -1, math.cos(to))), a((0, math.sin(to))), 0)), *map(bits, (NAN if odd and "Ignore_Rotation" not in tags and rng.random() < 0.3 else side, 0, 0)), bits(NAN if odd and rng.random() < 0.3 else a((0, 1, 1, 0.5)))
            if rng.random() < 0.4:
                turned = a((0, 0, 0, 0.5, math.pi))
                yield "motion", bits(math.cos(turned)), bits(math.sin(turned)), bits(u(-9, 9)), bits(u(-9, 9)), bits(NAN if odd and rng.random() < 0.4 else u(-40, 60))
            if rng.random() < 0.15 and not odd:
                yield "faces", bits(x + u(-300, 300)), bits(y + u(-300, 300))
            if rng.random() < 0.1:
                yield ("action_ends",)
                yield contacts.there(*dict.fromkeys(tag for tag in tags + [a(walks), "Has_A_Turn"] if rng.random() < 0.7))
            if rng.random() < 0.1 and not odd:
                yield "changes", 0, rng.randrange(9)
            yield "step", contacts.STEP if rng.random() < 0.9 else a((0, bits(1 / 60), bits(0.05)))
        if turn < 3:                                             # and by the floor, or a little above it
            yield poke(u(-400, 300), -300 + high / 2 + u(-high / 4, 12), air=a((0, 0, 1)))
            yield "changes", 1, 0


def narrow_room():
    """A creature in a closed room that is narrower than itself, where the original goes round without an end: ours alone."""
    points = [(90, 0), (90, 90), (0, 90), (0, 0)]
    yield "level", file_of(box(b"floor", b"GENERIC", 3000, 100, 0, -350)).hex()
    yield contacts.new(0, 2, 300, 1)
    yield "body", file_of(box(b"Character", b"CHARACTER_ENEMY", 200, 200)).hex(), 0, 1, 1, 1, bits(65)
    yield "within", "-"
    yield ("player", *[0] * 10, file_of(box(b"hit", b"GENERIC", 1, 1)).hex(), 0)
    yield ("walks", 0, 0, 0, 0, *NAMES, *NAMES)
    yield contacts.there()
    yield ("pre_begin_play",)
    yield ("begin_play",)
    yield ("path", 1, 4, *[bits(90)] * 4, 4, *(bits(each) for at in points for each in at))
    yield poke(45, 0, (0, 0, 0), 0, 0, 1, (0, math.pi / 2, 0), (1, 0, 0), (1, 0, 0), 1)
    yield ("take_path",)
    yield "ask_to_go", 7, *map(bits, (1, 0, 0, 1, 0, 0, 1))
    yield "motion", bits(1), 0, 0, 0, bits(40)
    yield "step", contacts.STEP


def main():
    rng = random.Random("ground steps")
    ours = subprocess.Popen([os.environ["MSR_PROGRAM"]], stdin=subprocess.PIPE, stdout=subprocess.PIPE, text=True)
    count, last = 0, []
    print("shows_walk", file=ours.stdin)
    for _ in range(900):
        for line in requests(rng):
            last = [*last[-5:], line]
            if line[0] == "faces" and not word(theirs.its + 0x274) < word(theirs.ai + 0x50) - 1 + byte(theirs.ai + 0x68):   # of a line that isn't there the original reads what lies beside
                continue
            if bits(NAN) in line[1:] and byte(theirs.its + 0x278):   # on a curve the original's sine never ends with one
                break
            print(*(each if isinstance(each, str) else f"{each:x}" for each in line), file=ours.stdin, flush=True)
            wanted, got = theirs.do(*line), []
            while (its := ours.stdout.readline()) not in (".\n", ""):
                got.append(its.rstrip("\n"))
            count += 1
            if wanted != got:
                pairs = [(a, b) for a, b in zip(wanted, got) if a != b] or [(wanted, got)]
                raise SystemExit(f"request {count}: {last[1:]}\n  original {pairs[0][0]}\n  ours     {pairs[0][1]}\n{wanted[:4]}\n{got[:4]}")
            if line[0] == "take_path" and theirs.lost():
                found["lost on a curve"] += 1
                break
            for each in wanted:
                if each[:5] == "plays":
                    found["plays " + each.split("'")[1]] += line[0] == "step"
            found["moved on a curve"] += line[0] == "step" and byte(theirs.its + 0x278)
    for line in narrow_room():
        print(*(each if isinstance(each, str) else f"{each:x}" for each in line), file=ours.stdin, flush=True)
        while (its := ours.stdout.readline()) != ".\n":
            if not its:
                raise SystemExit("ours ended in the narrow room")
    cases = (*AT.values(), "moved on a curve", "looked for its line again", *contacts.LOOKED, *("plays " + each for each in (*NAMES, "other", "turn180")))
    print(f"{count} requests alike: " + ", ".join(f"{found[each]} {each}" for each in cases))
    if min(found[each] for each in cases) < 40:
        raise SystemExit("hardly any of something")


if __name__ == "__main__":
    main()
