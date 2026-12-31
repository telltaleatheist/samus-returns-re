"""Notes what the original does with the lock of the HUD's panels: that it locks them (0x480BD8) and which stay lit, unlocks them (0x47BD2C, and 0x47BD24 as she may use her abilities again), that her abilities
don't unlock them (0x49DFD0, asked for by 0x49DFC4), and that play with the HUD is asked for (0x470424). panels_noted.h does the same for ours. What each does to the menu, `hud_of_the_dump` compares."""
import collections

import sub_areas as guest
from sub_areas import uc, word

found = collections.Counter()
now = {"count": 0, "locked": 0, "lit": (1, 1, 1, 1), "dont": 0, "comes": 0, "plays": False}   # plays: the HUD is there already, and nothing comes of it that it is asked for


def begin(can_be_locked=True):
    """Another lock each time, as a new level or player is made."""
    count = now["count"]
    now.update(count=count + 1, locked=int(can_be_locked and count & 1), lit=tuple(count >> i & 1 for i in range(1, 5)), dont=int(count % 3 == 1), comes=0)


def locks():
    lit = *(guest.arg(i) & 0xFF for i in (1, 2, 3)), word(uc.reg_read(guest.arm.UC_ARM_REG_SP)) & 0xFF
    now.update(locked=1, lit=lit)
    found[lit] += 1
    return 0


def unlocks():
    now.update(locked=0, lit=(1, 1, 1, 1))
    found["unlocked"] += 1
    return 0


def by_abilities():
    found["asked by her abilities"] += 1
    return now["dont"]


def leaves():
    now["dont"] = guest.arg(1) & 0xFF
    return 0


def comes():
    now["comes"] = int(not now["plays"])
    found["comes"] += 1
    return 0


STANDS = {0x480BD8: locks, 0x47BD2C: unlocks, 0x47BD24: unlocks, 0x49DFC4: by_abilities, 0x49DFD0: leaves, 0x470424: comes}


def listen():
    for at, its in STANDS.items():
        if at in guest.HOOKS:
            uc.hook_del(guest.HOOKS.pop(at))
        guest.CALLED[at] = its
        guest.HOOKS[at] = uc.hook_add(guest.UC_HOOK_CODE, guest.at_call, begin=at, end=at)


def said():
    line = f"panels {now['locked']} {''.join(map(str, now['lit']))} {now['dont']}" + " comes" * now["comes"]
    now["comes"] = 0
    return line
