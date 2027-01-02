"""Counts how often each instruction with a condition goes either way in functions of the original, for a comparison that has to fail when its cases hardly reach something:
branches, and moves, compares and loads that only a condition lets happen. The code is followed from where a function begins, so the numbers after it are never taken for code.

    ways = Branches(uc, (0x312470, 0x312728), (0x5ADA48, 0x5ADA64))       # each from its first byte to the one after its last
    ...
    ways.check(50, never={0x312484: "why this never fails or never holds", (0x312500, 0x312520): "the same for a stretch, its last byte left out"})"""
import collections
import struct

from unicorn import UC_HOOK_CODE, arm_const as arm

ALWAYS = 14
HOLDS = (lambda n, z, c, v: z, lambda n, z, c, v: not z, lambda n, z, c, v: c, lambda n, z, c, v: not c, lambda n, z, c, v: n, lambda n, z, c, v: not n, lambda n, z, c, v: v, lambda n, z, c, v: not v,
         lambda n, z, c, v: c and not z, lambda n, z, c, v: not c or z, lambda n, z, c, v: n == v, lambda n, z, c, v: n != v, lambda n, z, c, v: not z and n == v, lambda n, z, c, v: z or n != v)
CONDITIONS = "eq ne hs lo mi pl vs vc hi ls ge lt gt le".split()


def with_condition(uc, first, last):
    """Where a function has instructions with a condition."""
    found, seen, waiting = [], set(), [first]
    while waiting:
        at = waiting.pop()
        while first <= at < last and at not in seen:
            seen.add(at)
            its, = struct.unpack("<I", uc.mem_read(at, 4))
            condition = its >> 28
            if condition < ALWAYS:
                found.append(at)
            if its >> 24 & 0xF == 0xA:               # a branch
                waiting.append(at + 8 + ((its & 0xFFFFFF ^ 0x800000) - 0x800000) * 4)
            ends = its >> 24 & 0xF == 0xA or its & 0x0FFFFFF0 == 0x012FFF10 or its & 0x0E108000 == 0x08108000 or its & 0x0C10F000 == 0x0410F000
            if ends and condition >= ALWAYS:
                break
            at += 4
    return sorted(found)


class Branches:
    def __init__(self, uc, *functions):
        self.uc, self.count, self.all = uc, collections.Counter(), []
        for first, last in functions:
            for at in with_condition(uc, first, last):
                condition = struct.unpack("<I", uc.mem_read(at, 4))[0] >> 28
                self.all.append((at, condition))
                uc.hook_add(UC_HOOK_CODE, self.reached, HOLDS[condition], at, at)

    def reached(self, uc, at, _size, holds):
        flags = uc.reg_read(arm.UC_ARM_REG_CPSR) >> 28
        self.count[at, bool(holds(flags >> 3 & 1, flags >> 2 & 1, flags >> 1 & 1, flags & 1))] += 1

    def check(self, least, never={}):
        """Ends the test with every instruction that went one of its ways fewer than `least` times, but for those of `never`."""
        ones = {at for at in never if not isinstance(at, tuple)}
        stretches = [at for at in never if isinstance(at, tuple)]
        both = lambda at: min(self.count[at, True], self.count[at, False])      # noqa: E731
        rare = [f"{at:#x} {CONDITIONS[condition]}: held {self.count[at, True]} times, not {self.count[at, False]} times"
                for at, condition in self.all if both(at) < least and at not in ones and not any(first <= at < last for first, last in stretches)]
        told = [f"{at:#x} went both ways, though it is named as one that never does" for at in ones if both(at) > 0]
        if rare or told:
            raise SystemExit("hardly any case of:\n  " + "\n  ".join(rare + told))
        return sum(both(at) >= least for at, _ in self.all)
