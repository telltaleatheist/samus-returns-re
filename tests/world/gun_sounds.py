#!/usr/bin/env python3
"""What a shot of each gun sounds like where it ends, ours (src/game/combat/gun_sounds.cpp) against the original's: at a wall, on someone whom it hurts, on someone whom it does no harm and on what can't
be hurt (+0x74 to +0x80 of the tables of the power, ice, wave, plasma and spazer beam and of the missiles, with 0x254360 and 0x5CC1C0), with the files that a creature's settings name (all
that ours has, each class by its table: 0x5BA5E8, 0x5BA7B0, 0x5C28D0, 0x5CA5CC, 0x5CA6F4) and those of doors and their shields (0x5B00E0, 0x5BF49C). Drawn kinds, places, times and numbers; the
random numbers are each side's own, from the same seed, and the next one after each call is compared too.

Before that, what a creature walks along (+0x99 of its settings, none, the ground or all walls) as each class has it when it is made, which no file says.

Stood in for: beginning a sound (sounds_noted.py), and what class a part is of. Run by the test ledger (docs/testing.md), which sets MSR_PROGRAM."""
import collections
import os
from pathlib import Path
import random
import subprocess
import sys

sys.path[:0] = [str(Path(__file__).resolve().parent), str(Path(__file__).resolve().parents[2] / "tools")]
from effects_noted import bits  # noqa: E402
import reflection  # noqa: E402
import sounds_noted  # noqa: E402
import sub_areas as guest  # noqa: E402
from sub_areas import uc  # noqa: E402

GUNS = 0x6CCD80, 0x6CBCD0, 0x6CC7C4, 0x6CDBBC, 0x6CDDE4, 0x6CBDF4, 0x6CFAFC
MAKES = 0x19E928
NEED_MORE = {"CCharClassGawronAIComponent", "CCharClassTsumuriAIComponent"}      # made only once the lists of the whole game are there
NUMBERS, DOOR, SHIELD, OTHER = 0x78FAC4, 0x790B34, 0x790CB8, 0x790778
THREE, NOBODY, NOTHING, A_DOOR, A_SHIELD, A_THING, CREATURES = 0x80, 0, 1, 2, 3, 4, 5
TABLES = {"ManicMinerBot": 0x6DFA5C, "Dummy": 0x6DB18C, "Queen": 0x6DB314, "Ridley": 0x6DC3FC, "BabyHatchling": 0x6DF900, "Omega": 0x6DB2A8, "Zeta": 0x6DA244, "Alpha": 0x6DB100, "Ramulken": 0x6DDAC4, "BaseAlpha": 0x6DE26C, "ArachnusBall": 0x6DF494, "Arachnus": 0x6DD998, "AutrackBlack": 0x6DF528, "Autrack": 0x6DCC54, "BlobThrower": 0x6DF04C, "BlockingPlant": 0x6DF960, "": 0x6D5C08, "BehaviorTree": 0x6DF5B0, "Boss": 0x6DA094,
          "Robot": 0x6DB3CC, "ChuteLeech": 0x6DE9AC, "Drivel": 0x6DC10C, "DrivelStronger": 0x6DFD88, "FleechSwarm": 0x6DF0D4, "Gamma": 0x6DB1EC, "Glowfly": 0x6DCD98, "Gravitt": 0x6DCDF8, "GravittAdamant": 0x6DFDE8, "Gullugg": 0x6DCE58, "Gunzoo": 0x6DC21C, "Hornoad": 0x6DCEB8, "HornoadStronger": 0x6DFF40, "Moheek": 0x6DC378, "Moto": 0x6DA120, "MotoStronger": 0x6DF658, "Autoad": 0x6DC0AC,
          "RockIcicle": 0x6DEB1C, "Halzyn": 0x6DC2A4, "Gawron": 0x6DC16C, "Tsumuri": 0x6DD03C, "WallfireFlameBlack": 0x6E0248, "WallfireFlame": 0x6DFB98,
          "Wallfire": 0x6DDB74, "WallfireBlack": 0x6DFB38, "AutoadBlack": 0x6DEFEC, "Metroid": 0x6DCF40}
found = collections.Counter()


def room(count):
    at = guest.allocate(count)
    uc.mem_write(at, bytes(count))
    return at


def original(tables, gun, what, kinds, seed, uncovers, now, hurt_at, lasts, volume, whom, *at):
    its, here, entity, part, ai, settings, game = room(0x50), room(12), room(0x1C8), room(0x90), room(0x100), room(0x124), room(0x1900)
    guest.put(0x76F314, game)
    guest.put(game + 0x1468, uncovers)
    guest.put(game + 0x1860, now)
    guest.put(its, GUNS[gun])
    guest.put(its + 0x24, hurt_at)
    guest.put(NUMBERS + 0x48, lasts, volume)
    guest.put(here, *at)
    guest.put(part, {A_DOOR: DOOR, A_SHIELD: SHIELD}.get(whom, OTHER))
    guest.CALLED[0x1E9878] = lambda: part if whom != NOTHING else 0
    if whom >= CREATURES:
        guest.put(entity + 0x16C, ai)
        guest.put(ai + 0x28, settings)
        guest.put(settings, tables[whom - CREATURES])
    guest.call(0x101000 | 1, seed)
    guest.call(guest.word(GUNS[gun] + 0x74 + 4 * what), its, kinds, here, entity if whom else 0)
    said = sounds_noted.said()
    guest.call(0x103580 | 1)
    return [*said, f"gun {guest.word(its + 0x24):x} next {uc.reg_read(guest.R[0]):x}"]


def check_what_they_follow(ours):
    classes = reflection.Reader(reflection.Image(os.environ["MSR_CODE_BIN"]))
    classes.read()
    create = {each["name"]: each["create"] for each in classes.classes}
    guest.CALLED[MAKES] = lambda: room(guest.arg(0))
    if MAKES in guest.HOOKS:
        uc.hook_del(guest.HOOKS[MAKES])
    guest.HOOKS[MAKES] = uc.hook_add(guest.UC_HOOK_CODE, guest.at_call, begin=MAKES, end=MAKES)
    for name, follows in ours.items():
        if name in NEED_MORE:
            continue
        guest.call(create[name], 0)
        if (theirs := uc.mem_read(uc.reg_read(guest.R[0]) + 0x99, 1)[0]) != follows:
            sys.exit(f"{name} follows {follows}, the original's {theirs}")


def main():
    for at, its in {0x1E9878: lambda: 0, 0x1EB828: lambda: int(guest.word(guest.arg(0)) == guest.arg(1))}.items():
        guest.CALLED[at] = its
        if at not in guest.HOOKS:
            guest.HOOKS[at] = uc.hook_add(guest.UC_HOOK_CODE, guest.at_call, begin=at, end=at)
    sounds_noted.listen(0x103580, 0x307608)
    guest.begin()
    for at, text in {0x708170: b"DEFAULT", 0x7082EC: b"FLESH_IMPACT", 0x708F8C: b"WALL_IMPACT", 0x708D10: b"SHIELD_IMPACT", 0x749FF4: b"weapons/ice_hit_01.wav", 0x749FF8: b"weapons/ice_hit_02.wav",
                     0x749FFC: b"weapons/ice_hit_03.wav", 0x7049F8: b""}.items():
        guest.new_name(at, text)
    ours = subprocess.Popen([os.environ["MSR_PROGRAM"]], stdin=subprocess.PIPE, stdout=subprocess.PIPE, text=True)
    follows = {name: int(what) for name, what in (each.split(":") for each in ours.stdout.readline().split())}
    check_what_they_follow(follows)
    tables = [TABLES[each.removeprefix("CCharClass").removesuffix("AIComponent")] for each in follows]
    empty = guest.top
    rng = random.Random("gun sounds")
    for turn in range(9000):
        now = rng.uniform(0, 500)
        given = [rng.randrange(len(GUNS)), rng.randrange(4), rng.choice((0, 1, THREE, THREE | 1, 4, rng.randrange(1 << 24))), rng.randrange(1, 1 << 30), rng.randrange(3), bits(now),
                 bits(now - rng.choice((0, 0.3, 0.7, 5))), bits(rng.choice((0.7, 0.7, 0.2))), bits(rng.choice((0.2, 0.6))), rng.choice((NOBODY, NOTHING, A_DOOR, A_SHIELD, A_THING, *range(CREATURES, CREATURES + len(tables)))),
                 *(bits(rng.uniform(-9000, 9000)) for _ in range(3))]
        guest.top = empty
        theirs = original(tables, *given)
        print(*(f"{each:x}" for each in given), file=ours.stdin, flush=True)
        mine = []
        while (its := ours.stdout.readline()) not in (".\n", ""):
            mine.append(its.rstrip("\n"))
        if mine != theirs:
            sys.exit(f"turn {turn}, {given}: differs\n  theirs " + "\n         ".join(theirs) + "\n  ours   " + "\n         ".join(mine))
        found.update(each.split(": ")[1].split(" ")[0] for each in theirs[:-1])
        found["silent"] += len(theirs) == 1
    if len(found) != 26 or min(found.values()) < 8:
        sys.exit(f"{len(found)} files, or too few of one: {dict(found)}")
    print(f"{len(tables)} classes of creatures; " + ", ".join(f"{count} {what.removeprefix('weapons/').removesuffix('.wav')}" for what, count in sorted(found.items())))


main()
