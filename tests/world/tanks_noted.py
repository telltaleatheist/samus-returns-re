"""Samus's three Reserve Tanks for the tests of what they fill up. In the original its own objects of the game's player answer (0x5AC394, 0x5B8EA4, 0x5AC3F4, 0x5AC4D4, 0x5B8F4C, 0x5B2F44, 0x5BD170); only the blackboard's
keys are stood in for (0x5AC3FC, 0x1BB840), and what the HUD is told of one that is used is noted (0x49CE14, 0x18C994, 0x49D540, 0x49DF94). tanks_noted.h does the same for ours, which has no menu here: that each
one that is emptied was shown as used, this checks in the original alone. What the HUD does then, `reserve_tanks_of_the_dump` compares."""
import collections

import sub_areas as guest
from sub_areas import uc, word

AT = 0x160, 0x170, 0x184                         # of the game's object: of energy, of Aeion, of missiles
TABLES, HOLDS = (0x6D4E60, 0x6D289C, 0x6D84F0), 0x799030 + 0x38
LOCK, HAZARDS, HEAT = 0x180, 0x158, 0x15C
found = collections.Counter()
now = {"bits": 0, "told": []}


def is_on():
    which = AT.index(guest.arg(0) - guest.GAME)
    return now["bits"] >> 2 * which + (guest.arg(1) - guest.arg(0) - 8) // 4 & 1


def empties():
    which = AT.index(guest.arg(0) - guest.GAME)
    if now["told"].pop() != which:
        raise SystemExit("the original empties another tank than it shows as used")
    now["bits"] &= ~(2 << 2 * which)
    found[("energy", "Aeion", "missiles")[which]] += 1
    return 0


def used(which):
    def does():
        now["told"].append(which)
        return 0
    return does


def kind():
    found["of missiles" if guest.arg(1) & 0xFF else "of Super Missiles"] += 1
    return 0


STANDS = {0x5AC3FC: is_on, 0x1BB840: empties, 0x49CE14: used(0), 0x18C994: used(1), 0x49D540: used(2), 0x49DF94: kind}


def listen():
    for at, its in STANDS.items():
        if at in guest.HOOKS:
            uc.hook_del(guest.HOOKS.pop(at))
        guest.CALLED[at] = its
        guest.HOOKS[at] = uc.hook_add(guest.UC_HOOK_CODE, guest.at_call, begin=at, end=at)


def begin():
    """After the game's object was cleared: she has none."""
    now.update(bits=0, told=[])
    for at, table in zip(AT, TABLES):
        guest.put(guest.GAME + at, table)


def take(bits, *holds):
    """There and full, for each; whether that of Aeion is locked; in how many places of hazard and of heat she is, up to three; then how much they hold, with the Super Missiles, as bits."""
    now["bits"] = bits & 63
    uc.mem_write(guest.GAME + LOCK, bytes([bits >> 6 & 1]))
    guest.put(guest.GAME + HAZARDS, bits >> 7 & 3, bits >> 9 & 3)
    guest.put(HOLDS, *holds)


def said():
    return f"tanks {now['bits']:x} {uc.mem_read(guest.GAME + LOCK, 1)[0]}"


def drawn(rng, *holds):
    """What `take` is given: mostly there and full, seldom locked, or where it doesn't help."""
    bits = sum(1 << i for i in range(6) if rng.random() < 0.8) | (rng.random() < 0.15) << 6 | rng.choice((0, 0, 0, 0, 1, 2)) << 7 | rng.choice((0, 0, 0, 1, 2)) << 9
    return (bits, *holds)
