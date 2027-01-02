#!/usr/bin/env python3
"""How the Grapple Beam comes to be, ours (src/game/combat/guns.h, src/game/world/grapple_beam.h) against the original's: the gun makes its beam anew (0x2D5F84 with 0x2D62F4), and the beam the model that its pieces
are drawn with, and the room for them (0x39AB8C with 0x39932C).

Each runs in the original with what it calls stood in for: what makes an entity (0x1C8540) and has it go (0x1D71EC), a part by its name (0x1E9878) and of which class it is (0x1EB828), the files' folder (0x16C8BC,
0x16C864) and a model's file (0x1B17B8), the held model (0x154C14, 0x155628), its pass (0x19B1B4), whether it is shown (0x17334C) and lends its places to the large pool (0x17457C), and what the beam is derived from
(0x2E35EC). Of a handle that nobody holds any more only that it is given back is asked. Run by the test ledger (docs/testing.md), which sets MSR_PROGRAM."""
import os
from pathlib import Path
import random
import subprocess
import sys

sys.path.insert(0, str(Path(__file__).resolve().parent))
from life import bits, byte, guest, room, uc, word  # noqa: E402
from branches import Branches  # noqa: E402

MAKES, ENDS, PIECE, BEGINS = 0x2D5F84, 0x2D62F4, 0x39932C, 0x39AB8C
ACTOR, BEAM, SAYS_GUN = 0x708428, 0x1400 + 0x1B4, 0x2E8
LONGEST = 0x78F640 + 0x38 + 8                        # how far it reaches
SHOWS_FILE, GIVES_ROOM, GIVEN_BACK = (guest.RETURN + 0x900 + 0x10 * i for i in range(3))
A_BEAM, ANOTHER = 0x78F620, 0x792F00                  # classes
KEEPER, ROOM = "the files' keeper is there from the start", "there is always room for it"
HANDLES = "a handle has its place and its count"
NEVER = {(0x2D600C, 0x2D6080): HANDLES, (0x2D6080, 0x2D60DC): HANDLES, (0x2D6120, 0x2D61F4): HANDLES, (0x2D61F8, 0x2D62D4): HANDLES,
         (0x2D5FA0, 0x2D5FE8): "what knows the actors is there from the start",
         (0x2D60E0, 0x2D60E8): "it has just been made", 0x2D6328: "the one before is there until the end of the step",
         (0x399368, 0x399380): KEEPER, (0x3993D4, 0x3993F0): ROOM, 0x399410: "the model has a name", (0x399428, 0x399444): KEEPER,
         0x399468: "without its file the original reads through null", 0x399550: "the same",
         (0x399494, 0x39949C): "the scene's table has its places from the start", 0x3994D4: ROOM, 0x39958C: KEEPER, 0x3995D4: ROOM}
now, out = {}, []


def say(text, answer=0):
    out.append(text)
    return answer


def makes():
    return say(f"makes {guest.said(guest.arg(2))} {byte(guest.arg(3)):x}", now["made"])


def enters():
    return say(f"stands in {guest.arg(2)}" if guest.arg(0) == word(0x76F360) and guest.arg(1) == now["model"] else "another in a pass")


def model():
    now["model"] = guest.arg(0)
    guest.put(guest.arg(0) + 4, 0x1009F001)
    guest.put(guest.arg(0) + 0x10, now["table"])
    guest.put(guest.arg(0) + 0xF0, now["drawn"])
    return guest.arg(0)


for at, its in {0x1C8540: makes, 0x1D71EC: lambda: say("the one before goes" if guest.arg(0) == now["before"] else "another goes"), 0x1E9878: lambda: now["part"] if guest.said(guest.arg(1)) == "MOVEMENT" else 0,
                0x1EB828: lambda: int(now["class"] == guest.arg(1)), 0x16C8BC: lambda: say(f"looks in {guest.said(guest.arg(1))}"), 0x16C864: lambda: say("looks there no longer"),
                0x1B17B8: lambda: say(f"loads {guest.said(guest.arg(1))}", 1), 0x154C14: model, 0x155628: lambda: 0, 0x19B1B4: enters, 0x17334C: lambda: say(f"shown {guest.arg(1)}"),
                0x17457C: lambda: say(f"in the pool {guest.arg(1)}" if guest.arg(0) == now["drawn"] else "another in the pool"), 0x2E35EC: lambda: guest.arg(0), 0x18FDA0: lambda: guest.arg(0),
                SHOWS_FILE: lambda: 0, GIVES_ROOM: lambda: guest.allocate(guest.arg(1)), GIVEN_BACK: lambda: 0}.items():
    if at in guest.HOOKS:
        uc.hook_del(guest.HOOKS.pop(at))
    guest.CALLED[at] = its
    guest.HOOKS[at] = uc.hook_add(guest.UC_HOOK_CODE, guest.at_call, begin=at, end=at)


def handle(to, holders=1):
    guest.put(table := room(0xC), 0, 0, GIVEN_BACK)
    guest.put(at := room(0xC), table, holders, to)
    return at


def gun(before, made, part, of_class, held):
    """Whether there is one from before, whether it is made, has the part for how it flies, and that is a beam."""
    guest.new_name(ACTOR, b"grapplebeam")
    guest.new_name(0x70891C, b"MOVEMENT")
    guest.put(0x706AF4, 0x2E)                         # as 0x62D000 sets it
    guest.put(0x76F260, room(0x40))
    hers, its, flies = room(0x1C8), room(0x15C4), room(0x3AC)
    now.update(before=room(0x1C8), made=room(0x1C8) if made else 0, part=flies if part else 0)
    now["class"] = A_BEAM if of_class else ANOTHER
    guest.put(its + 0xC, hers)
    if before:
        guest.put(its + BEAM, handle(now["before"] if before == 1 else 0, 1 + held), handle(room(4), 1 + held))
    for at in (hers, now["made"]):
        if at and held:
            guest.put(at + 0x124, handle(at))
    guest.call(MAKES, its)
    whose = lambda at: word(word(at) + 8) if word(at) else 0      # noqa: E731
    beam = whose(its + BEAM)
    out.append(f"has {'none' if not beam else 'it' if beam == now['made'] else 'another'} {int(whose(its + BEAM + 4) == flies)} by {int(word(flies + SAYS_GUN) == its)} {int(whose(flies + SAYS_GUN + 4) == hers)}")


def piece(longest, alone):
    guest.put(LONGEST, longest)
    guest.put(0x76F2D8, room(0x80))
    guest.put(scene := room(0x220), *[0] * 4)
    guest.put(0x76F360, scene)
    guest.put(scene + 0x210, things := room(0x40))
    guest.put(allocator := room(4), its := room(0x24))
    guest.put(its + 0x20, GIVES_ROOM)
    guest.put(things + 4, allocator)
    guest.put(things + 0x10, room(4 * 16), 16, 16)
    if not alone:
        guest.put(things + 0x28, other := room(0x14), other)
    now.update(table=room(0x4C), drawn=room(0x40), model=0)
    guest.put(now["table"] + 0x48, SHOWS_FILE)
    guest.call(BEGINS, beam := room(0x3AC))
    count = word(beam + 0x3A8)
    rows = guest.words(word(beam + 0x3A4), count) if count else ()
    out.append(f"room for {count} empty {int(not any(rows))} has it {int(word(beam + 0x3A0) == now['model'])}")
    guest.call(PIECE, beam)
    out.append("once")


def main():
    rng = random.Random("grapple begins")
    ours = subprocess.Popen([os.environ["MSR_PROGRAM"]], stdin=subprocess.PIPE, stdout=subprocess.PIPE, text=True)
    ways = Branches(uc, (MAKES, MAKES + 876), (ENDS, ENDS + 148), (PIECE, PIECE + 732))
    count = 0
    for turn in range(400):
        guest.begin()
        if turn % 4:
            what, given = "gun", [rng.randrange(3), int(rng.random() < 0.8), int(rng.random() < 0.8), int(rng.random() < 0.7), rng.randrange(2)]
            gun(*given)
        else:
            what, given = "piece", [bits(rng.choice((1100, 1100, 400, 0, rng.uniform(0, 3000)))), rng.randrange(2)]
            piece(*given)
        print(what, *(f"{each:x}" for each in given), file=ours.stdin, flush=True)
        said = []
        while (its := ours.stdout.readline()) not in (".\n", ""):
            said.append(its.rstrip("\n"))
        if said != out:
            raise SystemExit(f"{what} {given}\n  original {out}\n  ours     {said}")
        count += 1
        out.clear()
    print(f"{count} requests alike, {ways.check(20, NEVER)} conditions either way")


if __name__ == "__main__":
    main()
