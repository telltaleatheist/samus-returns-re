#!/usr/bin/env python3
"""Where Samus comes back to before a boss and after it, ours (src/game/world/boss_checkpoints.h) against the original's: as a script says where a fight may begin (0x3A3B4C), as one begins with a boss that has all
its life (0x3A3CE4), as a boss dies (0x3A412C) and as she is put at a start point (0x14C0C0, whole, for one without a script and a camera). The names, whether she lives and what was set aside are drawn.

Stood in for: that the game is kept (0x1802E0: `checkpoint` has that; here it is what it is asked for), that a board is emptied (0x1433CC), its section (0x1C5428) and the text in it (0x1D1240, 0x1D1318, 0x1E4CD4,
0x1E4C84), the sorting of its entries (0x1D412C) and who the player is (0x1A5654). Run by the test ledger (docs/testing.md), which sets MSR_PROGRAM."""
import collections
import os
from pathlib import Path
import random
import struct
import subprocess
import sys

sys.path.insert(0, str(Path(__file__).resolve().parent))
import sub_areas as guest  # noqa: E402

uc, word = guest.uc, guest.word
ASIDE = guest.GAME + 0x628
now, out, found = {}, [], collections.Counter()


def bits(value):
    return struct.unpack("<I", struct.pack("<f", value))[0]


def room(count):
    at = guest.allocate(count)
    uc.mem_write(at, bytes(count))
    return at


def text(at):
    return guest.text_at(word(at)).decode()


def keeps():
    if guest.arg(0) != guest.GAME:
        raise SystemExit("another game is kept")
    everything, writes, before, to = guest.words(uc.reg_read(guest.arm.UC_ARM_REG_SP), 4)
    out.append(f"keeps '{text(guest.arg(1))}' at '{text(guest.arg(2))}' {guest.arg(3)} {everything} {writes} from {before} to {to}")
    return 1


def empties():
    if guest.arg(0) != ASIDE:
        raise SystemExit("another board is emptied")
    now["aside"] = None                                          # its sections stay
    return 0


def section():
    if (guest.arg(0), word(guest.arg(1))) != (ASIDE, guest.hash_of(b"PLAYER")):
        raise SystemExit("another section is asked for")
    guest.put(now["section"] + 8, int(now["aside"] is not None), 4)
    return now["section"]


def is_written():
    now["aside"] = guest.text_at(guest.arg(1)).decode()
    return 0


STANDS = {0x1802E0: keeps, 0x1433CC: empties, 0x1C5428: section, 0x1D1240: lambda: 0, 0x1D1318: lambda: uc.mem_write(guest.arg(1), now["aside"].encode() + b"\0") or 0, 0x1E4CD4: is_written,
          0x1E4C84: lambda: 0, 0x1D412C: lambda: 0, 0x1A5654: lambda: now["player"]}
for each, its in STANDS.items():
    if each in guest.HOOKS:
        uc.hook_del(guest.HOOKS.pop(each))
    guest.CALLED[each] = its
    guest.HOOKS[each] = uc.hook_add(guest.UC_HOOK_CODE, guest.at_call, begin=each, end=each)


class Original:
    def __init__(self):
        guest.begin()
        for literal, its in ((0x3A3CD0, b""), (0x3A3CE0, b"AfterExitBossBattle"), (0x3A40DC, b"BeforeEnterBossBattle"), (0x3A40C4, b"StartPoint"), (0x5A47D8, b"PLAYER")):
            guest.new_name(word(literal), its)
        self.its = room(0x60)
        guest.put(0x76F328, self.its)
        for at in (0, 0x14, 0x28):
            guest.put(self.its + at + 0x10, 0xFFFFFFFF)
        now["player"], self.life = room(0x1C8), room(0x60)
        guest.put(now["player"] + 0x130, self.life)
        now["section"], now["aside"] = room(0x5C), None
        guest.put(now["section"] + 4, entry := room(48))
        guest.put(entry, guest.hash_of(b"StartPoint"), 0, ord("s"))
        self.point, self.entity = room(0x5C), room(0x1C8)
        guest.put(self.point + 8, self.entity)
        guest.put(self.point + 0x40, 0xFFFFFFFF, 0, 0, 0, 0, 0xFFFFFFFF)

    def do(self, what, *given):
        names = [guest.name(b"" if each == "-" else each.encode()) for each in given if isinstance(each, str)]
        if what == "life":
            uc.mem_write(self.life + 0x51, bytes([given[0]]))
            guest.put(self.life + 0x38, given[1])
        elif what == "aside":
            now["aside"] = given[0]
        elif what == "near":
            self.call(0x3A3B4C, self.its, *names)
        elif what == "began":
            self.call(0x3A3CE4, self.its, names[0])
        elif what == "died":
            self.call(0x3A412C, self.its, 1)
        elif what == "arrived":
            guest.new_name(self.entity + 0x3C, b"" if given[0] == "-" else given[0].encode())
            self.call(0x14C0C0, self.point, 0)
        done = [*out, f"'{text(self.its)}' '{text(self.its + 0x14)}' '{text(self.its + 0x28)}' {uc.mem_read(self.its + 0x4C, 1)[0]} aside {'none' if now['aside'] is None else now['aside']}"]
        out.clear()
        return done

    @staticmethod
    def call(address, *given):
        guest.put(guest.STACK_TOP - 64, *given[4:], *[0] * (4 - len(given[4:])))
        guest.call(address, *given[:4])


def requests(rng):
    starts, afters, groups = ("ST_A", "ST_B", "-"), ("ST_A_Out", "ST_B_Out", "-"), ("SG_A", "SG_B", "SG_C")
    a = rng.choice
    yield "life", 1, bits(99)
    for _ in range(12):
        what = a(("near", "near", "near", "began", "began", "began", "arrived", "arrived", "died", "life", "aside", "aside"))
        if what == "near":
            yield what, a(starts), a(afters), *(a((*groups, "-")) for _ in range(3))
        elif what == "began":
            yield what, a((*groups, *groups, "-"))
        elif what == "arrived":
            yield what, a((*starts, *afters, "ST_C"))
        elif what == "life":
            yield what, a((1, 1, 1, 1, 0, 2)), bits(a((99, 50, 1, 0)))
        elif what == "aside":
            yield what, a((*starts[:2], "StartPoint0", "ST_C"))
        else:
            yield (what,)


def main():
    rng = random.Random("boss_checkpoints")
    ours = subprocess.Popen([os.environ["MSR_PROGRAM"]], stdin=subprocess.PIPE, stdout=subprocess.PIPE, text=True)

    def send(*line):
        print(*(each if isinstance(each, str) else f"{each:x}" for each in line), file=ours.stdin, flush=True)
        said = []
        while (its := ours.stdout.readline()) not in (".\n", ""):
            said.append(its.rstrip("\n"))
        return said

    count = 0
    for _ in range(400):
        theirs, asked = Original(), []
        send("new")
        for line in requests(rng):
            asked.append(line)
            wanted, got = theirs.do(*line), send(*line)
            count += 1
            if wanted != got:
                raise SystemExit(f"request {count}: {asked}\n  original {wanted}\n  ours     {got}")
            found[f"{line[0]}: keeps {len(wanted) - 1}"] += 1
    for case in ("near: keeps 0", "near: keeps 1", "near: keeps 2", "began: keeps 0", "began: keeps 1", "arrived: keeps 0", "arrived: keeps 1"):
        if found[case] < 20:
            raise SystemExit(f"hardly any case of {case}: {found}")
    print(f"{count} requests alike: " + ", ".join(f"{case} {times}" for case, times in sorted(found.items())))


if __name__ == "__main__":
    main()
