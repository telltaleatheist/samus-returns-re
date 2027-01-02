#!/usr/bin/env python3
"""Four functions that no other comparison reaches, ours against the original's: the two colors that each material of Samus's suit
goes between, at once or in some seconds (0x404920, src/game/world/samus_model.cpp); who hears of what an entity's actions set off
(0x3515D8, src/game/world/animation_component.cpp); whether there is an entity by a name that a node of a tree has or that a value
holds (0x28CE34, src/game/behavior/value_behaviors.cpp); and that her Aeion is filled while it is shown to her, which the game
keeps (0x4984F8, src/game/menus/ingame_menu_aeion.cpp).

Stood in for on both sides: a material's color (0x586048, 0x586214), the text of a value (0x5A5F88), the search for an entity
(0x1C5E0C), the part that has her Aeion (0x144C58, 0x168724) and the map (0x1F68A4, 0x1CCF2C). The blackboard is the real one. In
the original also a part by its name (0x1E9878) and its class (0x1EB828).

Run by the test ledger (docs/testing.md), which sets MSR_PROGRAM."""
import os
from pathlib import Path
import random
import subprocess
import sys

sys.path.insert(0, str(Path(__file__).resolve().parent))
from life import bits, guest, room, uc, word  # noqa: E402
from branches import Branches  # noqa: E402

SUIT, HEARS, EXISTS, FILLS = (0x404920, 908), (0x3515D8, 356), (0x28CE34, 300), (0x4984F8, 792)
S0 = guest.arm.UC_ARM_REG_S0
GIVEN_BACK = guest.RETURN + 0x900
LISTENS = 0x79ABD4                                   # the class of those that hear
HANDLES = "a handle has its place and its count"
NEVER = {(0x351608, 0x351610): "a part has its entity", (0x35162C, 0x351654): "none of another class has that name", (0x3516B0, 0x351714): HANDLES, (0x351660, 0x351698): HANDLES, 0x3515E8: "one that heard is there as long as its entity is",
         0x498560: "a section is made where there is none", (0x498598, 0x49859C): "a section has its own id", (0x498614, 0x498618): "the same", (0x49865C, 0x498778): "a list finds its room",
         (0x4987BC, 0x4987C4): "the map is there, or the original reads through null", (0x4987D8, 0x4987E0): "the same"}
now, out = {}, []


def say(text, answer=0):
    out.append(text)
    return answer


def color(how):
    return lambda: say(f"{how} {'hers' if guest.arg(0) == now['drawn'] else 'another'} {guest.said(guest.arg(1))} {guest.arg(2)} " + " ".join(f"{each:x}" for each in guest.words(guest.arg(3), 4))
                       + (f" {uc.reg_read(S0):x}" if how == "goes" else ""))


def value():
    say(f"looks up {guest.said(guest.arg(1))}")
    if now["holds"] is None:
        return 0
    guest.name_text(guest.arg(2), now["holds"].encode())
    return 1


for at, its in {0x586048: color("is"), 0x586214: color("goes"), 0x5A5F88: value, 0x1C5E0C: lambda: say(f"finds {guest.said(guest.arg(1))} {word(guest.arg(2)) & 0xFF}", now["there"]),
                0x1E9878: lambda: now["part"] if guest.said(guest.arg(1)) == "CALLBACKS" else 0, 0x1EB828: lambda: int(guest.arg(1) == LISTENS), GIVEN_BACK: lambda: 0,
                0x144C58: lambda: now["aeion"], 0x168724: lambda: say(f"fills to {uc.reg_read(S0):x} {guest.arg(1)}"), 0x1F68A4: lambda: say(f"cell {guest.arg(1)} {guest.arg(2)}", now["cell"] if guest.arg(0) == now["map"] else 0),
                0x1CCF2C: lambda: say("updates it" if [guest.arg(i) for i in range(3)] == [now["map"], now["cell"], now["board"]] else "updates another")}.items():
    if at in guest.HOOKS:
        uc.hook_del(guest.HOOKS.pop(at))
    guest.CALLED[at] = its
    guest.HOOKS[at] = uc.hook_add(guest.UC_HOOK_CODE, guest.at_call, begin=at, end=at)
uc.hook_del(guest.HOOKS.pop(0x1C5428))                  # a board's section: here the original's own


def suit(seconds, *colors):
    part, held = room(0x300), room(0x1B4)
    now["drawn"] = room(0x40)
    guest.put(part + 0x30, held)
    guest.put(held + 0xF0, now["drawn"])
    guest.put(one := room(0x20), *colors)
    uc.reg_write(S0, seconds)
    guest.call(SUIT[0], part, one, one + 0x10)


def hears(has_entity_part):
    part = room(0x140)
    guest.put(part + 8, room(0x1C8))
    now["part"] = room(0x40) if has_entity_part else 0
    for _ in range(2):                               # the second time it knows
        guest.call(HEARS[0], part)
        its = word(part + 0xB0)
        out.append(f"hears {'nobody' if not its or not word(its + 8) else 'it' if word(its + 8) == now['part'] else 'another'}")


def exists(there, name, value_name, holds):
    now.update(there=there, holds=None if holds == "-" else holds.strip("~"))
    guest.new_name(0x7049F8, b"")
    guest.put(0x705100, 6)                           # as its start-up function sets it
    node = room(0x34)
    guest.name_text(node + 0x1C, name.strip("~").encode()) if name != "~" or there else guest.put(node + 0x1C, 0, 0, 0, 0, 0xFFFFFFFF)   # without any text, too
    guest.put(node + 0x30, word(0x7049EC) + 4) if value_name == "~" else guest.new_name(node + 0x30, value_name.encode())
    guest.call(EXISTS[0], node)
    out.append(f"exists {uc.reg_read(guest.R[0])}")


def fills(was, locked, kept, packed, most):
    menu, aeion, maps = room(0x600), room(0x40), room(0x200)
    now.update(aeion=aeion, map=room(0x40), cell=room(0x40), board=guest.GAME + 0x4A8)
    guest.put(0x705100, 6)
    for at, text in ((0x708508, b"ID"), (0x708C04, b"s000_surface"), (0x7079C4, b"AeionAdquired")):
        guest.new_name(at, text)
    guest.put(aeion + 0x30, most)
    guest.put(menu + 0x550, handle := room(0xC))
    guest.put(handle + 8, maps)
    guest.put(maps + 0x1D8, now["map"])
    guest.call(0x114D0C, now["board"])
    section = word(word(0x708C04) + 0x10)
    guest.put(at := room(4), section)
    if was != "none":
        guest.put(given := room(4), {"no": 0, "yes": 1, "number": 0x12345678}[was])
        guest.call(0x1DB19C if was in ("no", "yes") else 0x1DB444, now["board"], at, 0x7079C4, given)
    guest.call(0x1C5428, now["board"], at)
    its = uc.reg_read(guest.R[0])
    uc.mem_write(its + 0x58, bytes([kept]))
    package = room(0x58)
    guest.put(its, package if packed else 0)
    uc.mem_write(now["board"] + 0x7C, bytes([locked]))
    guest.call(FILLS[0], menu)
    rows = [guest.words(word(its + 4) + 12 * i, 3) for i in range(word(its + 8))]
    row = next((each for each in rows if each[0] == word(word(0x7079C4) + 0x10)), None)
    out.append(f"speed {word(menu + 0x1A8):x} rows {len(rows)} changed {uc.mem_read(its + 0x58, 1)[0]} {uc.mem_read(package + 0x54, 1)[0]} " + ("none" if row is None else
               f"{chr(row[2] & 0xFF)} {word(word(its + 4 + 0x30 + 0x14) + row[1]) & (0xFF if row[2] & 0xFF == ord('b') else 0xFFFFFFFF):x}"))


def main():
    rng = random.Random("few parts")
    a = rng.choice
    ours = subprocess.Popen([os.environ["MSR_PROGRAM"]], stdin=subprocess.PIPE, stdout=subprocess.PIPE, text=True)
    ways = Branches(uc, *((at, at + size) for at, size in (SUIT, HEARS, EXISTS, FILLS)))
    count = 0
    for turn in range(800):
        guest.begin()
        guest.call(0x603B8C)                         # the names that code compares with
        what = ("suit", "hears", "exists", "fills")[turn % 4]
        if what == "suit":
            given = [bits(a((0, 0.5, 1, -1, float("nan"), rng.random()))), *(bits(rng.random()) for _ in range(8))]
            suit(*given)
        elif what == "hears":
            given = [rng.randrange(2)]
            hears(*given)
        elif what == "fills":
            given = [a(("none", "no", "yes", "number")), int(rng.random() < 0.3), rng.randrange(2), rng.randrange(2), bits(rng.uniform(0, 2000))]
            fills(*given)
        else:
            given = [rng.randrange(2), a(("door", "other", "~")), a(("value", "~")), a(("gate", "~", "-"))]
            exists(*given)
        print(what, *(each if isinstance(each, str) else f"{each:x}" for each in given), file=ours.stdin, flush=True)
        said = []
        while (its := ours.stdout.readline()) not in (".\n", ""):
            said.append(its.rstrip("\n"))
        if what == "suit":                           # one material after another: in which order is not to be seen
            said.sort(), out.sort()
        if said != out:
            raise SystemExit(f"{what} {given}\n  original {out}\n  ours     {said}")
        count += 1
        out.clear()
    print(f"{count} requests alike, {ways.check(20, NEVER)} conditions either way")


if __name__ == "__main__":
    main()
