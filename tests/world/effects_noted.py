"""Notes what the original fires once (0x1A058C): the file, where, how turned, how fast and how large, and what who fired it changes afterwards: the scale (0x581A78), whether it may stay unseen
(0x5814E8), its sphere (0x5811E4) and its color (0x1B1694). effects_noted.h does the same for ours; both give one line for each effect. That firing and changing do what the original's do is
checked by tests/graphics/shared_effects.py and effect_in_pass.py."""
import struct

import sub_areas as guest
from sub_areas import uc, word, words

arm = guest.arm
BOUNDS_RADIUS, BOUNDS_CENTER = 0x4, 0x8
effects = []


def fires():
    uc.mem_write(held := guest.allocate(0x200), bytes(0x200))
    numbers = [uc.reg_read(arm.UC_ARM_REG_S0 + i) for i in range(10)]
    effects.append({"held": held, "name": guest.text_at(word(word(guest.arg(1)))).decode(), "at": numbers[:6], "speed": numbers[6], "scale": numbers[7:], "unseen": 1, "sphere": (0,) * 4, "color": ()})
    return held


def of(at):
    return next(each for each in effects if each["held"] == at)


def scales():
    """As that function does: nothing for one that is no more than 0.001 off, and a NaN isn't off."""
    its, new = of(guest.arg(0) - 0x14), words(guest.arg(1), 3)
    if any(abs(real(now) - real(was)) > 0.001 for was, now in zip(its["scale"], new)):
        its["scale"] = new
    return 0


def may_be_unseen():
    of(guest.arg(0) - 0x14)["unseen"] = guest.arg(1)
    return 0


def takes_sphere():
    at = guest.arg(1)
    of(guest.arg(0) - 0x14)["sphere"] = word(at + BOUNDS_RADIUS), *words(at + BOUNDS_CENTER, 3)
    return 0


def takes_color():
    if guest.arg(0):
        of(guest.arg(0))["color"] = words(guest.arg(1), 4)
    return 0


def listen():
    """After the test's own stand-ins, whose places these take."""
    for at, its in {0x1A058C: fires, 0x581A78: scales, 0x5814E8: may_be_unseen, 0x5811E4: takes_sphere, 0x1B1694: takes_color, 0x1A3BEC: lambda: guest.arg(0)}.items():
        guest.CALLED[at] = its
        if at not in guest.HOOKS:
            guest.HOOKS[at] = uc.hook_add(guest.UC_HOOK_CODE, guest.at_call, begin=at, end=at)


def said():
    out = []
    for each in effects:
        own_speed = word(each["held"] + 0xCC)                # who fires writes it once more, and whether it is one of its own
        if own_speed and (own_speed != each["speed"] or uc.mem_read(each["held"] + 0x10F, 1)[0] != (own_speed != 0x3F800000)):
            raise SystemExit("the original gives an effect another speed than it was fired with")
        numbers = [*each["at"], each["speed"], *each["scale"], each["unseen"], *each["sphere"], *each["color"]]
        out.append(" ".join(["fired", each["name"], *(f"{n:x}" for n in numbers)]))
    effects.clear()
    return out


def real(value):
    return struct.unpack("<f", struct.pack("<I", value))[0]


def bits(value):
    return struct.unpack("<I", struct.pack("<f", value))[0]
