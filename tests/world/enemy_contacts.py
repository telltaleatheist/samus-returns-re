#!/usr/bin/env python3
"""What stops a creature in the air, ours (src/game/world/enemy_movement.h) against the original's: whole steps (0x2B7530, 0x2BACF0, 0x2BA2B0 and all they call, as in `enemy_movement`)
with the mover's two goes, against the player and against the level (0x2B80C4, 0x5B4F3C, 0x5A9960), what it does with each contact and each round (0x2B705C, 0x2BC08C, 0x2B9584), where
it may not go (0x2BA748, with what its navigation's standing mode says: 0x3FC2E0), that it turns round (0x2BC504, 0x25B61C), what it shows where it is stopped (0x2B8050), and the shape of the point that made it (0x38AC48), and that it looks for its ground again as a block changes (0x2BB3F8, 0x2B9820). Creatures of drawn
boxes fly, fall and land among drawn boxes and circles, with a player about. All that ours keeps is compared after each step, bit by bit. Then boxes fall on a floor: none is under it afterwards.
And those that walk on walls begin among such boxes and circles: which one they stand on then, and how (0x2BC998 with 0x2B71E4, 0x1F2B28, 0x5A9138).

Stood in for: the action's tags (0x1ED38C, 0x5B33F8), the start of one (0x1E1FF8), whether there is one of a name (0x203F64, 0x1BBCD4) and whether it plays (0x19E888), the action at the end of a fall (0x353AF8). Not in it: one that walks on a path, which `ground_steps` has. That its attack part hears of contacts (0x258400, 0x259568) is compared after each step.
Run by the test ledger (docs/testing.md), which sets MSR_PROGRAM."""
import os
import math
from pathlib import Path
import random
import struct
import subprocess
import sys

sys.path[:0] = [str(Path(__file__).resolve().parent), str(Path(__file__).resolve().parents[1] / "collision")]
import enemy_movement as alone  # noqa: E402
from enemy_movement import NAMES, bits, byte, found, guest, has, room, said, uc, word  # noqa: E402
import finds  # noqa: E402
import moves  # noqa: E402
import space  # noqa: E402

NAMES |= {0x7085CC: "Ignore Turn", 0x708538: "Ignore Cant Fall", 0x75AEE8: "Ignore Character Player Collision", 0x707FDC: "CharacterPlayerCollision", 0x708ED8: "turn180"}
for each in (0x2B80C4, 0x2BC504, 0x2BA748, 0x19E928):                                    # the last is in `colliders` too
    uc.hook_del(guest.HOOKS.pop(each))
guest.CALLED[0x203F64] = lambda: int(has("Has A Turn"))
guest.CALLED |= {0x1D1534: lambda: 1, 0x1ED054: lambda: 0}      # a file has colliders; nobody hears that they change
for each in (0x203F64, 0x1D1534, 0x1ED054, 0x1C5428):           # the last is the level's again
    guest.HOOKS[each] = uc.hook_add(guest.UC_HOOK_CODE, guest.at_call, begin=each, end=each)
STEP = bits(1 / 30)
LOOKED = ("looked for its ground again, and is in the air now", "looked for its ground again, and there is some")


def at_touch(*_):
    collider = word(word(guest.arg(1)) + 8)
    layers = word(collider + 0x88) & 0xFFFF
    found["contacts with her"] += layers == 0x10
    found["contacts with the point's edge"] += collider == theirs.edge


uc.hook_add(guest.UC_HOOK_CODE, at_touch, begin=0x2B705C, end=0x2B705C)
PLACES = {0x2BAAD0: "kept off her", 0x2BAAF8: "kept where it is"}     # in 0x2BA748
PLACES[0x3FC400] = "ended where it went to"                          # in 0x3FC2E0
for each in PLACES:
    uc.hook_add(guest.UC_HOOK_CODE, lambda _uc, at, *_: found.update([PLACES[at]]), begin=each, end=each)


def box(name, layer, wide, high, x=0, y=0, kind=b""):
    return name + b"\0" + kind + b"\0\0" + layer + b"\0\1AABOX2D\0" + struct.pack("<5f", x, y, 0, wide, high)


def circle(name, layer, radius, x=0, y=0):
    return name + b"\0\0\0" + layer + b"\0\1CIRCLE\0" + struct.pack("<4f", x, y, 0, radius)


def file_of(*rows):
    return b"MSCD" + bytes(4) + struct.pack("<I", 1) + b"layer\0" + struct.pack("<I", len(rows)) + b"".join(rows)


class Original(alone.Original):
    edge = 0

    def begin(self):
        """In a level, whose memory begins anew with each."""
        self.level = moves.Original(self.walls, space.file_of([], []))
        for each in self.level.colliders:
            guest.call(0x1B44D4, self.level.space(0), each)
        guest.call(0x1D2248, self.level.space(0))
        for at, text in ((word(0x5AFDF8), b"Character"), (word(0x32B91C), b"smartobject")):
            guest.new_name(at, text)
        guest.put(0x799D18, 0, bits(-1.0), 0, bits(1.0), 0, 0, bits(-1.0), 0, 0, 0, 0, bits(1.0))     # the class's directions, 0x618038
        guest.put(0x76F320, room(0x1900))
        guest.put(word(finds.THE_GAME) + 0xFC, 0)
        self.rows, self.turns = [], None

    def colliders_of(self, hexed):
        """A file's, by the original's reader of a level's."""
        its = room(0x600)
        guest.put(its + 0xC, guest.name(b"s0_test"))
        guest.put(its + 0x4E0, 0, 0, 0, 10, 0x0F01, guest.ALLOCATOR)
        guest.put(its + 0x4FC, 0, 0, 0, 10, 0x0F01, guest.ALLOCATOR)
        guest.load(bytes.fromhex(hexed))
        guest.call(0x157C80, its, guest.ARGUMENTS)
        return [word(word(handle) + 8) for handle in space.rows(its + 0x4FC, 4)]

    def do(self, what, *given):
        if what == "level":
            self.walls = bytes.fromhex(given[0])
            return []
        if what == "new":
            return super().do(what, *given)
        said.clear()
        m, e, s = self.its, self.entity, self.settings
        if what == "body":
            data, turn, rounds, stops, scenery, tolerance = given
            guest.put(self.ai_settings, 0x6D5C08)
            guest.put(self.ai + 8, e)
            guest.put(e + 0x190, room(0x1EC))
            guest.call(0x361D58, colliding := room(0x94))
            guest.put(colliding + 8, e)
            guest.new_name(at := room(4), b"its.bmscd")
            guest.put(colliding + 0x28, part := room(0x54))
            guest.call(0x1912A8, part + 0x30, word(at))
            uc.mem_write(part + 0x44, b"\1\0")
            guest.load(bytes.fromhex(data))
            guest.call(0x35E1A0, colliding)
            guest.put(e + 0x1A0, colliding)
            guest.put(s + 0x40, turn)
            guest.put(s + 0xE0, rounds)
            uc.mem_write(s + 0xE4, bytes([stops, scenery]))
            guest.put(s + 0xE8, tolerance)
            guest.call(0x32A114, m)
        elif what == "player":
            there, safe, seconds, x, y, z, *size, high, data, hittable = given
            her, life, moving = room(0x1C8), room(0xC0), room(0x244)
            guest.put(life + 0x48, safe, seconds)
            for at, value in ((0x70, x), (0x80, y), (0x90, z), (0xCC, size[0]), (0xD0, size[1]), (0xD4, size[2]), (0xD8, high), (0x12C, life), (0x14C, moving), (0xBC, 7)):
                guest.put(her + at, value)
            guest.put(moving + 0x240, self.colliders_of(data)[0] if hittable else 0)
            guest.put(handle := room(12), 0, 1000, her)
            guest.put(word(finds.THE_GAME) + 0xFC, handle if there else 0)
        elif what == "within":
            guest.put(point := room(0x9C), 0, 0, maker := room(0x1C8))
            guest.new_name(maker + 0x3C, b"maker")
            self.edge = 0
            if given[0] != "-":
                guest.call(0x38AC48, point, word(self.colliders_of(given[0])[0] + 0x74))
                self.edge = word(point + 0x7C)
            guest.put(handle := room(12), 0, 1000, point)
            guest.put(self.life + 0x30, handle)
        elif what == "goal":                                    # its navigation, with the standing mode and where that goes, or none
            guest.put(e + 0x19C, 0)
            if given[0]:
                guest.put(navigation := room(0x64))
                guest.put(navigation + 0x60, mode := room(0xA0))
                guest.put(mode, 0x6DBF3C)
                guest.put(mode + 0x10, *given[1:])
                guest.put(e + 0x19C, navigation)
        elif what == "how":
            keeps, turns, limited, *numbers = given
            uc.mem_write(m + 0x80, bytes([keeps]))
            uc.mem_write(self.tree + 0x149, bytes([turns]))
            uc.mem_write(m + 0x21D, bytes([limited]))
            guest.put(m + 0x150, *numbers[:3])
            guest.put(m + 0x134, *numbers[3:])
        elif what == "electric":                                # whether a blow with the Lightning Armor on pushed it, and from now on
            was = byte(m + 0x3DC)
            uc.mem_write(m + 0x3DC, bytes([given[0]]))
            found["pushed by an electric blow"] += given[0]
            return [f"electric {was}"]
        elif what == "changes":                                 # a block opens or closes that polygon of the level's, and whether its AI hears of all
            uc.mem_write(self.ai_settings + 0xD8, bytes([given[0]]))
            guest.put(self.ai + 8, e)
            was, air = byte(self.ai + 0x880), byte(m + 0x81)
            uc.mem_write(self.ai + 0x880, b"\0")
            guest.call(0x2BB3F8, self.ai, given[1], given[1] & 1)
            if byte(self.ai + 0x880):
                found["looked for its ground again" + (", and is in the air now" if byte(m + 0x81) > air else ", and there is some" if word(m + 0xA0) else "")] += 1
            uc.mem_write(self.ai + 0x880, bytes([was | byte(self.ai + 0x880)]))
            return said + list(self.state())
        elif what == "on_walls":
            guest.put(e + 0x16C, self.ai)
            uc.mem_write(self.ai_settings + 0x99, b"\2")
            guest.call(0x34E150 if self.kind else 0x2BC998, m)
            uc.mem_write(self.ai_settings + 0x99, b"\0")
            said.append(f"stands {word(m + 0x260):x} {word(m + 0x264):x} {word(m + 0x2C0):x} {word(m + 0x2C4):x} {byte(m + 0x278)} {byte(m + 0x35C)}")
            return said + list(self.state())
        else:
            if what == "step" and word(e + 0x190):
                uc.mem_write(word(e + 0x190) + 0x189, b"\0\0")
            return super().do(what, *given)
        return list(self.state())

    def state(self):
        yield from super().state()
        for what, at in (("kept", 0xA0), ("smart", 0x178)):
            at += self.its
            handle = word(at)
            collider = word(handle + 8) if handle else 0
            yield f"{what} {space.said(collider + 0x28) if collider else 'none'}" + space.bits(word(at + 0x30), *(guest.words(at + 8, 10 - 1) if collider else ()), *((word(at + 0x2C),) if collider else ()))
        attack = word(self.entity + 0x190)
        met, wall = (byte(attack + 0x189), byte(attack + 0x18A)) if attack else (0, 0)
        found["heard of a contact"] += met
        found["heard of a wall"] += wall
        yield f"turned {word(self.ai + 0x810):x} met {met}{wall}"


theirs = Original()
FLIES, FALLS = 3, 2                                             # states; 1 and 4 are idle and side
NO_NAMES = ("glide", "-", "-", "-", "-")


def new(kind, state, motion=300, own_speed=1):
    return ("new", kind, own_speed, bits(motion), 0, 1, state, *NO_NAMES, bits(-1), bits(0.5), bits(0.5), 0, bits(50), bits(300), 0, 0, 0, 0)


def there(*tags, far=800, delta=STEP, life=1):
    return "there", 1, 1, 0, 1, 1, life, bits(1), bits(far), delta, bits(1), *tags


def poke(x, y, speed=(0, 0, 0), air=1, ground=0, gravity=1, angles=(0, 0, 0), way=(1, 0, 0), look=(1, 0, 0), much=0):
    return ("poke", air, ground, 0, 0, 1, 1, gravity, 0, 0, *map(bits, (*speed, *way, *look, much, 0, 0, 1, x, y, 0, *angles)), 0, 0)


def requests(rng):
    a, u = rng.choice, rng.uniform
    layers = (b"GENERIC", b"GENERIC", b"GENERIC", b"AI", b"GENERIC|AI", b"CHARACTER_ENEMY")
    size = lambda: a((40, 100, 300, u(20, 400)))                                    # noqa: E731
    spots = [(rng.randrange(-8, 9) * 50, rng.randrange(-8, 9) * 50) for _ in range(12)]
    walls = [circle(b"round_%d" % i, a(layers), size() / 2, *at) if i % 3 == 2 else box(b"wall_%d" % i, a(layers), size(), size(), *at) for i, at in enumerate(spots)]
    hers = a(spots)
    walls.append(a((box(b"her", b"CHARACTER_PLAYER", 90, 170, *hers), circle(b"her", b"CHARACTER_PLAYER", 85, *hers))))
    walls.append(box(b"floor", b"GENERIC", 3000, 100, 0, -500))
    yield "level", file_of(*walls).hex()
    kind, state = a((0, 0, 1, 2)), a((FLIES, FLIES, FLIES, FALLS, FALLS, 1, 4))
    flies = state == FLIES
    yield new(kind, state, a((300, 900)), a((0, 1, 1)))
    yield there(*(("Flying",) if flies else ()))
    wide, high = a((40, 80)), a((40, 80, 120))
    its = [box(b"Character", b"CHARACTER_ENEMY", wide, high, 0, a((0, high / 2)))]
    if rng.random() < 0.9:
        its.append(box(b"against", b"CHARACTER_ENEMY", wide + 10, high + 10, 0, 0, b"CharacterPlayerCollision"))
    yield ("body", file_of(*its).hex(), rng.randrange(4), a((1, 2, 2, 3)), a((0, 1)), a((0, 1, 1, 1)), bits(a((65, 5, 300))))
    yield "within", a(("-", file_of(box(b"edge", b"GENERIC", 500, 60, *a(spots))).hex()))
    yield ("pre_begin_play",)
    yield ("begin_play",)
    for turn in range(4):
        x, y = hers
        yield ("player", *(a((1, 1, 1, 0)), a((0, 0, 0, 1)), bits(a((0, 0, 0, -1, 0.5))), bits(x), bits(y - 85), 0, bits(90), bits(170), bits(90), bits(a((85, 85, 0)))),
               file_of(box(b"hit", b"HITTABLE_PLAYER", 120, 60, x, y)).hex(), a((0, 1)))
        tags = [each for each in ("Ignore_Gravity", "Ignore_Turn", "Has_A_Turn", "Has_A_Turn", "Ignore_Character_Player_Collision", "Ignore_Collision", "Refused", "Ignore_Rail") if rng.random() < 0.2]
        yield there(*dict.fromkeys(tags + ["Flying"] * flies), far=a((0, 800, 20, 2)), life=a((1, 1, 1, 0)))
        x, y = a((hers, a(spots)))
        angle = lambda: a((0, 0.5, -0.5, 1.5, -1.5, math.pi, u(-3, 3)))              # noqa: E731
        x, y = x + u(-250, 250), y + u(-250, 250)
        yield poke(x, y, (u(-900, 900), u(-900, 900), 0) if rng.random() < 0.6 else (0, 0, 0), a((0, 1, 1)), a((0, 1)), a((0, 1, 1)), (angle(), angle(), 0))
        yield ("how", a((0, 1)), a((0, 0, 0, 1)), a((1, 1, 1, 0)), *(bits(a((0, 0, u(-500, 500)))) for _ in range(2)), 0, *(bits(a((0, 0, u(-300, 300)))) for _ in range(2)), 0)
        of, far, goes = u(-math.pi, math.pi), u(2, 40), a((0, 0, 1))
        yield "goal", goes, bits(x + far * math.cos(of)), bits(y + far * math.sin(of)), 0
        if goes:
            yield "ask_to_go", 7, bits(math.cos(of)), bits(math.sin(of)), 0, bits(1), 0, 0, bits(1)
        for _ in range(9):
            of = u(-math.pi, math.pi)
            other = u(-math.pi, math.pi)
            if rng.random() < 0.5:
                yield "ask_to_go", 7, bits(math.cos(of)), bits(math.sin(of)), 0, bits(math.cos(other)), bits(math.sin(other)), 0, bits(a((0, 1, 1, 0.5)))
            if rng.random() < 0.15:
                turned = a((0.5, math.pi, 3.0))
                yield "motion", bits(math.cos(turned)), bits(math.sin(turned)), *(bits(u(-9, 9)) for _ in range(2)), 0
            if rng.random() < 0.4:
                yield "electric", a((0, 1, 1))
            if rng.random() < 0.15:
                yield "changes", a((0, 1, 1, 1)), 7
            yield "step", a((STEP, STEP, STEP, bits(1 / 60), bits(0.05), 0))


def falling(rng):
    """One that falls on a floor from drawn heights, fast and slow, wide and small."""
    yield "level", file_of(box(b"floor", b"GENERIC", 20000, 100, 0, -50)).hex()
    yield new(rng.choice((0, 1, 2)), FALLS)
    yield there()
    yield ("body", file_of(box(b"Character", b"CHARACTER_ENEMY", 80, high := rng.choice((20, 80, 120)), 0, high / 2)).hex(), 0, rng.choice((1, 2)), rng.choice((0, 1)), 1, bits(65))
    yield "within", "-"
    yield ("player", *[0] * 10, file_of(box(b"hit", b"GENERIC", 1, 1)).hex(), 0)
    yield ("pre_begin_play",)
    yield ("begin_play",)
    yield poke(rng.uniform(-900, 900), rng.uniform(1, 900), (rng.choice((0, 300)), rng.choice((0, 0, -3000, 500)), 0))
    for _ in range(60):
        yield "step", STEP


def on_walls(rng):
    """One that walks on walls begins beside some, near enough on one side or more, or on none."""
    a, u = rng.choice, rng.uniform
    wide, high = a((40, 80)), a((40, 80, 120))
    reach = lambda half: half + a((u(-10, 49), u(-10, 49), u(51, 90)))               # noqa: E731
    walls = [box(b"under", b"GENERIC", u(100, 300), 100, u(-40, 40), -50 - reach(high / 2)), box(b"over", b"AI", u(100, 300), 100, u(-40, 40), 50 + reach(high / 2)),
             box(b"right", b"GENERIC", 100, u(100, 300), 50 + reach(high / 2), u(-40, 40)), circle(b"left", b"GENERIC", 100, -100 - reach(high / 2), u(-40, 40)), box(b"far", b"GENERIC", 100, 100, 5000, 0)]
    yield "level", file_of(*(each for each in walls if rng.random() < 0.5 or each is walls[-1])).hex()
    yield new(a((0, 0, 1)), a((0, 2)))
    yield there()
    yield ("body", file_of(box(b"Character", b"CHARACTER_ENEMY", wide, high)).hex(), 0, 1, 0, 1, bits(65))
    yield "within", "-"
    yield ("pre_begin_play",)
    yield poke(a((0, u(-9, 9))), a((0, u(-9, 9))), air=a((0, 1)), ground=a((0, 1)))
    yield ("on_walls",)


def main():
    rng = random.Random("enemy contacts")
    ours = subprocess.Popen([os.environ["MSR_PROGRAM"]], stdin=subprocess.PIPE, stdout=subprocess.PIPE, text=True)
    count = 0

    def go(lines):
        nonlocal count
        wanted = []
        for line in lines:
            print(*(each if isinstance(each, str) else f"{each:x}" for each in line), file=ours.stdin, flush=True)
            wanted, got = theirs.do(*line), []
            while (its := ours.stdout.readline()) not in (".\n", ""):
                got.append(its.rstrip("\n"))
            count += 1
            if wanted != got:
                raise SystemExit(f"request {count}: {line}\n  original {wanted}\n  ours     {got}")
            if line[0] == "step":
                m = theirs.its
                kept = next(each for each in wanted if each.startswith("kept ")).split()[1]
                for what, is_so in (("steps", True), ("on the ground", byte(m + 0x1B0)), ("stopped", byte(m + 0x21C) == 6), ("on a circle", kept.startswith("round")), ("turns", any("'turn180'" in each for each in wanted))):
                    found[what] += bool(is_so)
        return wanted

    for _ in range(700):
        go(requests(rng))
    for _ in range(400):
        go(on_walls(rng))
        m = theirs.its
        kept = word(m + 0xA0)
        found["on the wall " + (space.said(word(kept + 8) + 0x28) if kept and word(kept + 8) else "none")] += 1
    if min(found[f"on the wall {each}"] for each in ("under", "over", "right", "left", "none")) < 10:
        raise SystemExit(f"hardly any of something: {found}")
    for _ in range(24):
        go(falling(rng))
        height = struct.unpack("<f", uc.mem_read(theirs.entity + 0x80, 4))[0]
        if not byte(theirs.its + 0x1B0) or not -0.01 < height < 1:
            raise SystemExit(f"one that fell isn't on the floor: {height}")
        found["landed"] += 1
    if min(found[each] for each in ("on the ground", "stopped", "contacts with her", "contacts with the point's edge", "on a circle", "turns", "heard of a contact", "heard of a wall", "pushed by an electric blow", *LOOKED, *PLACES.values())) < 20:
        raise SystemExit(f"hardly any of something: {found}")
    print(f"{count} requests alike: " + ", ".join(f"{found[each]} {each}" for each in ("steps", "on the ground", "stopped", "contacts with her", "contacts with the point's edge", "on a circle", "turns", "heard of a contact", "heard of a wall", "pushed by an electric blow", *LOOKED, *PLACES.values(), "landed")))


if __name__ == "__main__":
    main()
