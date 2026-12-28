"""Notes what the original asks to be heard: of an entity (0x593378, 0x593220, 0x592A38) and that it ends (0x5933E0, 0x20EEBC), at a place (0x1B1CA8) and everywhere (0x16C948): the file, how loud, how
near and far, the pitch, and the rest that is given. sounds_noted.h does the same for ours; both give one line for each. That a sound begun so is heard as the original's is, `sound_player` and
`audio_component` compare."""
import sub_areas as guest
from sub_areas import uc, word, words

arm = guest.arm
asked = []
floats = lambda count: "".join(f" {uc.reg_read(arm.UC_ARM_REG_S0 + i):x}" for i in range(count))   # noqa: E731
stack = lambda i: word(uc.reg_read(arm.UC_ARM_REG_SP) + 4 * i)                                     # noqa: E731


def begins(line):
    """It is noted, and is heard until it is stopped."""
    asked.append(line)
    guest.put(its := guest.allocate(8), 1, 77)
    guest.put(guest.arg(0), its, 77)
    return guest.arg(0)


def stops():
    if (its := word(guest.arg(1))) and word(its + 4):                                                                   # else there is none that it could stop
        asked.append("stops" + floats(2))
        guest.put(its, 0, 0)
    return 0


def ends():
    asked.append(f"ends {guest.said(guest.arg(1))}{floats(1)}")
    return 0


def of_entity(first):
    """Behind the group: whether it loops, ends with the action, goes along, ends with the entity, and while it is far off."""
    return lambda: begins(" ".join([f"sound {guest.said(guest.arg(3))}{floats(5)}", *(str(stack(i) & 0xFF) for i in range(first, first + 5))]))


def follows():
    volume, pitch, near, far, fade_in = floats(5).split()
    return begins(f"sound {guest.said(guest.arg(2))} {volume} {near} {far} {pitch} {fade_in} {stack(1) & 0xFF} {stack(0) & 0xFF} 1 {stack(2) & 0xFF} 1")


STANDS = {0x593378: of_entity(1), 0x593220: of_entity(2), 0x592A38: follows,
          0x5933E0: stops, 0x20EEBC: ends,
          0x1B1CA8: lambda: begins(f"sound of {guest.said(stack(2))}: {guest.said(guest.arg(3))}{floats(5)} at" + "".join(f" {each:x}" for each in words(stack(0), 3)) + f" {stack(1)}"),
          0x16C948: lambda: begins(f"sound of {guest.said(stack(1))}: {guest.said(guest.arg(3))}{floats(3)} {stack(0)}")}


def listen(*others):
    """After the test's own stand-ins, whose places these take. `others`: what else then runs as the original has it, as 0x103580, the random numbers."""
    for at in others:
        if at in guest.HOOKS:
            uc.hook_del(guest.HOOKS.pop(at))
            guest.CALLED.pop(at)
    for at, its in STANDS.items():
        guest.CALLED[at] = its
        if at not in guest.HOOKS:
            guest.HOOKS[at] = uc.hook_add(guest.UC_HOOK_CODE, guest.at_call, begin=at, end=at)


def said():
    out = asked[:]
    asked.clear()
    return out
