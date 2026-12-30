#!/usr/bin/env python3
"""What the game keeps of the player while a Metroid drains her, ours (src/game/world/held_player.h, ball_movement.h) against the original's: who has hold of her (0x1437CC), that she is drained, panics the first time and is
spared for a little (0x253C50, 0x59FF8C), the time since nobody has hold of her and that the wind of the Metroid Queen has blown (0x254300), how that wind takes her along (0x2DD6F0), what a new level sets back (0x1438B8), and that the ball takes another collider, at once or when there is room for it (0x185804,
0x33D1DC with 0x32A114). Who the player is, her parts, what she plays, the ball's place, its colliders and a wall are drawn. All that is kept is compared after each call, bit by bit.

Stood in for: who the player is (0x1A5654), which of her actions plays (0x19E888, 0x1BECA4) and that one starts (0x1E1FF8), that her input is ignored (0x145164), that she stops, the colliders' part (0x19DEA4, 0x203FCC),
taking a collider, and whether there is room, for which ours is asked, so that both are told of the same. The blackboard: whether the flag is set (0x253B80) is answered, and that its section is looked for (0x1C5428) shows
that it would be set. Coming out of the water (0x15C97C) is `triggers`'. Run by the test ledger (docs/testing.md), which sets MSR_PROGRAM."""
import collections
import os
from pathlib import Path
import random
import struct
import subprocess
import sys

sys.path.insert(0, str(Path(__file__).resolve().parent))
import sub_areas as guest  # noqa: E402
from sub_areas import uc, word  # noqa: E402

S0 = guest.arm.UC_ARM_REG_S0
GAME, KEPT = guest.GAME, guest.GAME + 0x100
COLLIDERS = ("Character", "CharacterAbsorbing")
# Functions that nothing here calls, in the place of those that are asked through a table: she stops, there is room, take a collider, the usual one.
STOPS, HAS_ROOM, TAKES, USUAL = 0x2B951C, 0x2B9520, 0x2B9524, 0x2B9528
bits = lambda value: struct.unpack("<I", struct.pack("<f", value))[0]          # noqa: E731
byte = lambda at: uc.mem_read(at, 1)[0]                                         # noqa: E731
now, said, found = {}, [], collections.Counter()
ours = None


def send(*line):
    print(*(each if isinstance(each, str) else f"{each:x}" for each in line), file=ours.stdin, flush=True)
    answer = []
    while (its := ours.stdout.readline()) not in (".\n", ""):
        answer.append(its.rstrip("\n"))
    return answer


def room(count):
    at = guest.allocate(count)
    uc.mem_write(at, bytes(count))
    return at


def note(text):
    said.append(text)
    return 0


def has_room():
    if guest.arg(2) & 0xFFFF != 1:
        raise SystemExit("room among other layers")
    is_there, *at = [int(each, 16) for each in send("room", now["shapes"].index(guest.arg(3)))[0].split()]
    guest.put(guest.arg(1), *at)
    found["there is room" if is_there else "there is no room"] += 1
    return is_there


def flag_is_wanted():
    now["was"] = 1
    return 0


def come_out():
    if word(KEPT + 0x24) != 1 or guest.arg(1):
        raise SystemExit("it comes out of the water in another way")
    guest.put(KEPT + 0x24, 0)
    found["out of the water"] += 1
    return 0


def plays():
    stack = word(uc.reg_read(guest.arm.UC_ARM_REG_SP))
    if uc.reg_read(S0) != bits(-1.0) or stack:
        raise SystemExit("an action is started in another way")
    return note(f"plays {guest.said(guest.arg(1))} {guest.arg(2):x} {guest.arg(3) - (guest.arg(3) >> 31 << 32)}") or 1


def deaf():
    if guest.arg(2):
        raise SystemExit("she is stopped by it")
    now["deaf"] = guest.arg(1)
    return 0


def goes_on(part):
    tree, name = guest.arg(0), guest.said(guest.arg(1))
    return int(tree != 0 and (name in now["plays"] if part else name == now["plays"]))


for each in (0x1C5428, 0x1B3180):
    uc.hook_del(guest.HOOKS.pop(each))
for at, its in {0x1A5654: lambda: now["player"], 0x19E888: lambda: goes_on(False), 0x1BECA4: lambda: goes_on(True), 0x1E1FF8: plays, 0x145164: deaf, 0x253B80: lambda: now["was"], 0x1C5428: flag_is_wanted, 0x15C97C: come_out,
                0x19DEA4: lambda: now["colliders"][COLLIDERS.index(guest.said(guest.arg(1)))], 0x203FCC: lambda: 0, STOPS: lambda: note(f"stops {guest.arg(1)}"), HAS_ROOM: has_room,
                TAKES: lambda: guest.put(now["ball"] + 0x1BC, guest.arg(1)) or 0, USUAL: lambda: now["colliders"][0]}.items():
    guest.CALLED[at] = its
    guest.HOOKS[at] = uc.hook_add(guest.UC_HOOK_CODE, guest.at_call, begin=at, end=at)


def begin():
    guest.begin()
    for at, text in {0x7085F0: b"impact", 0x758AA4: b"larvapanic", 0x758AA0: b"PlayerHasBeenAbsorbedPreviously", 0x708AAC: b"PLAYER", 0x707FD0: b"Character", 0x707FD4: b"CharacterAbsorbing"}.items():
        guest.new_name(at, text)
    walker, ball = room(0x1D0), room(0x1D0)
    moves, table = room(0x500), room(0x140)
    guest.put(moves, table)
    guest.put(moves + 8, walker)
    guest.put(table + 0xCC, STOPS)
    rolls, table = room(0x500), room(0x140)
    guest.put(rolls, table)
    guest.put(rolls + 8, ball)
    uc.mem_write(rolls + 0x1C4, b"\1\0")
    guest.put(table + 0xD4, HAS_ROOM)
    guest.put(table + 0xFC, USUAL, TAKES)
    guest.put(ball + 0x1A0, room(0x60))
    guest.put(ball + 0x154, rolls)
    life, animation = room(0x100), room(0x100)
    guest.put(handle := room(12), 0, 1000, ball)
    guest.put(GAME + 0xF4, handle)
    colliders, shapes = [], []
    for _ in COLLIDERS:
        colliders.append(its := room(0x90))
        shapes.append(shape := room(0x90))
        guest.put(its + 0x74, shape)
    now.update(walker=walker, entity=ball, ball=rolls, moves=moves, life=life, animation=animation, input=room(0x40), holder=room(0x20), colliders=colliders, shapes=shapes, player=0, plays="", was=0, deaf=0)


def do(what, *given):
    said.clear()
    if what == "player":
        who, parts, stands, has_tree, now["plays"] = given
        now["player"] = (0, now["walker"], now["entity"])[who]
        for each in (now["walker"], now["entity"]):
            for bit, at, part in ((1, 0x150, "moves"), (2, 0x130, "life"), (4, 0x15C, "animation"), (8, 0x13C, "input")):
                guest.put(each + at, now[part] if parts & bit else 0)
            guest.put(now["life"] + 8, now["player"])
        uc.mem_write(now["moves"] + 0x1B0, bytes([stands]))
        guest.put(now["animation"] + 0x30, has_tree and room(4))
    elif what == "kept":
        holds, free, panics, since, drained, time, now["was"] = given
        guest.put(KEPT + 0x30, now["holder"] if holds else 0, free)
        uc.mem_write(KEPT + 0x38, bytes([panics]))
        guest.put(KEPT + 0x40, since)
        uc.mem_write(KEPT + 0x44, bytes([drained]))
        guest.put(GAME + 0x1860, time)
        now["deaf"] = 0
    elif what == "game":
        waters, *flags, after_her, blows, blown_for = given
        guest.put(KEPT + 0x24, waters)
        uc.mem_write(KEPT + 0x2C, bytes(flags))
        guest.put(KEPT + 0x48, after_her & 0xFFFFFFFF)
        uc.mem_write(KEPT + 0x4C, bytes([blows]))
        guest.put(KEPT + 0x50, blown_for)
    elif what == "ball":
        guest.put(now["entity"] + 0x70, given[0])
        guest.put(now["entity"] + 0x80, given[1])
        guest.put(now["entity"] + 0x90, 0)
        its = now["colliders"][given[4]]
        guest.put(now["ball"] + 0x1BC, its)
        guest.put(now["ball"] + 0x240, its)
        guest.put(now["ball"] + 0x4CC, 0)
    elif what == "holder":
        guest.call(0x1437CC, KEPT, now["holder"] if given[0] else 0)
    elif what == "hold":
        guest.call(0x253C50, KEPT, given[0])
    elif what == "free":
        uc.reg_write(S0, given[0])
        guest.call(0x254300, KEPT)
    elif what == "wind":
        moves, frame = now["ball"] if given[0] else now["moves"], room(0x114)
        guest.put(moves + 0x128, *given[1:4])
        guest.put(frame + 0x6C, *given[4:7])
        uc.reg_write(S0, given[8])
        guest.call(0x2DD6F0, moves, frame, given[7])
        note("blown" + "".join(f" {each:x}" for each in (*guest.words(moves + 0x128, 3), *guest.words(frame + 0x6C, 3))))
        found["blown along"] += word(frame + 0x6C) != given[4]
    elif what == "forget":
        guest.call(0x1438B8, KEPT)
    elif what == "find":
        guest.call(0x33D1DC, now["ball"])
    guest.call(0x59FF8C, KEPT)
    put_off = uc.reg_read(guest.R[0])
    who, free = guest.words(KEPT + 0x30, 2)
    signed = lambda at: struct.unpack("<i", uc.mem_read(at, 4))[0]              # noqa: E731
    number = lambda one: now["colliders"].index(one) + 1 if one else 0          # noqa: E731
    m, e = now["ball"], now["entity"]
    return said + [f"held {int(who != 0)} {free:x} {byte(KEPT + 0x38)} {word(KEPT + 0x40):x} {byte(KEPT + 0x44)} put off {put_off} was {now['was']} deaf {now['deaf']}",
                   f"game {signed(KEPT + 0x24)} {byte(KEPT + 0x2C)} {byte(KEPT + 0x2D)} {byte(KEPT + 0x2E)} {signed(KEPT + 0x48)} wind {byte(KEPT + 0x4C)} {word(KEPT + 0x50):x}",
                   f"ball {number(word(m + 0x1BC))} {number(word(m + 0x240))} {number(word(m + 0x4CC))} at {word(e + 0x70):x} {word(e + 0x80):x} {word(e + 0x90):x}"]


def requests(rng):
    a, u = rng.choice, rng.uniform
    time = u(1, 50)
    for _ in range(20):
        if rng.random() < 0.6:
            yield "player", a((0, 1, 1, 1, 2, 2, 2)), a((15, 15, 15, 7, 14, 13, 11)), a((0, 1, 1)), a((0, 1, 1, 1)), a(("larvapanic", "larvapanic", "impact", "impactback", "relax"))
        if rng.random() < 0.6:
            time += u(0, 1)
            yield "kept", a((0, 1)), bits(u(0, 3)), a((0, 0, 1)), bits(a((-1.0, -1.0, time, time - 0.5, time + 0.5))), a((0, 1)), bits(time), a((0, 0, 1))
        if rng.random() < 0.3:
            yield "game", a((0, 0, 1, 2, 5)), a((0, 1)), a((0, 1)), a((0, 1)), a((-1, 0, 1, 3)), a((0, 1, 1)), bits(a((0.0, 2.0, u(0, 2), u(0, 2), u(2, 9))))
        if rng.random() < 0.6:
            x, y, side, off = u(-300, 300), u(-300, 300), a((-1, 1)), a((u(5, 60), u(30, 90), 500))
            near, far = sorted((x + side * off, x + side * (off + 200)))
            yield "ball", bits(x), bits(y), bits(a((25.0, 40.0))), bits(a((10.0, 20.0))), a((0, 1)), *map(bits, (near, y - 200, far, y + 200))
        yield a((("holder", 0), ("holder", 1), ("holder", 1), ("hold", 0), ("hold", 1), ("hold", 1), ("free", bits(a((1 / 30, 1 / 60)))), ("forget",), ("find",), ("find",)))
        if rng.random() < 0.6:
            way = lambda most: bits(a((0.0, u(-most, most), u(-most, most))))          # noqa: E731
            yield "wind", a((0, 1)), way(700), way(700), way(9), way(9), way(9), way(9), a((0, 1, 1)), bits(a((1 / 30, 1 / 60)))


def main():
    global ours
    rng = random.Random("held player")
    ours = subprocess.Popen([os.environ["MSR_PROGRAM"]], stdin=subprocess.PIPE, stdout=subprocess.PIPE, text=True)
    count = 0
    for _ in range(int(os.environ.get("TURNS", 300))):
        begin()
        first = [("player", 1, 15, 1, 1, "relax"), ("kept", 0, 0, 0, bits(-1.0), 0, bits(1.0), 0), ("game", 0, 0, 0, 1, 0, 0, 0), ("ball", bits(0.0), bits(0.0), bits(25.0), bits(10.0), 0, *map(bits, (900, 900, 950, 950)))]
        for i, line in enumerate((*first, *requests(rng))):
            wanted = do(*line)
            sent = [each & 0xFFFFFFFF if isinstance(each, int) else each for each in line]
            got = send(*sent)
            count += 1
            found[line[0]] += 1
            for each in wanted:
                words = each.split()
                found[words[0]] += words[0] in ("plays", "stops")
                found["put off"] += each.startswith("held") and words[8] == "1"
                found["waits for room"] += words[0] == "ball" and words[3] != "0"
            if wanted != got and i >= len(first) - 1:      # all is set by then
                raise SystemExit(f"request {count}: {line}" + "".join(f"\n  original {a}\n  ours     {b}" for a, b in zip(wanted, got) if a != b) + f"\n  {wanted}\n  {got}")
    cases = ("holder", "hold", "free", "forget", "find", "plays", "stops", "put off", "waits for room", "there is room", "there is no room", "out of the water", "blown along")
    if min(found[each] for each in cases) < 20:
        raise SystemExit(f"hardly any of something: {found}")
    print(f"{count} requests alike: " + ", ".join(f"{found[each]} {each}" for each in cases))


if __name__ == "__main__":
    main()
