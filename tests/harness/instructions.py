"""Our arithmetic against single instructions of the original, run where they stand in code.bin.

    @instructions(0x0012EEC0, "vcvt.s32.f32 s1, s0", takes={"s0": "f32"}, gives={"s1": "u32"}, glue='''...''')
    def to_s32(rng):
        yield bits(0x7FC00000),

`takes` names the registers the instruction reads and what they hold, in the order of our function's parameters; `gives`
is the one result. Each case is a tuple of values. "conditions" as a result is which of the ARM's conditions hold after a
compare, one bit each in the order of CONDITIONS; "zero" is whether `eq` holds."""
import hashlib
import random

from harness import floats, native, original, registry

CONDITIONS = {"eq": lambda n, z, c, v: z, "ne": lambda n, z, c, v: not z, "hs": lambda n, z, c, v: c, "lo": lambda n, z, c, v: not c,
              "mi": lambda n, z, c, v: n, "pl": lambda n, z, c, v: not n, "vs": lambda n, z, c, v: v, "vc": lambda n, z, c, v: not v,
              "hi": lambda n, z, c, v: c and not z, "ls": lambda n, z, c, v: not c or z, "ge": lambda n, z, c, v: n == v,
              "lt": lambda n, z, c, v: n != v, "gt": lambda n, z, c, v: not z and n == v, "le": lambda n, z, c, v: z or n != v}
SIZES = {"f32": 4, "u32": 4, "f64": 8, "conditions": 4, "zero": 4}


def _hash(*parts):
    return hashlib.sha256(repr(parts).encode()).hexdigest()[:20]


class Instructions:
    def __init__(self, name, cases, address, text, count, takes, gives, sources, glue):
        self.name, self.cases, self.address, self.text, self.count = name, cases, address, text, count
        self.takes, (self.result, self.kind), self.sources, self.glue = takes, *gives.items(), sources, glue

    def build(self):
        """Our side as a library."""
        return native.library(self.name, self.sources, self.glue)

    def key(self):
        cases = [tuple(floats.of(v, SIZES[kind]) if kind[0] == "f" else v & 0xFFFFFFFF for v, kind in zip(case, self.takes.values(), strict=True))
                 for case in self.cases(random.Random(self.name))]
        if not cases:
            raise RuntimeError("the test has no cases")
        ours = native.Function(self.build(), list(self.takes.values()), "u32" if self.result == "cpsr" else self.kind)
        self._cases, self._answers = cases, [ours(*case) for case in cases]
        return {"original": _hash(original.version(), registry.python_text(original.__file__), registry.python_text(__file__)),
                "inputs": _hash(self.address, self.count, self.takes, self.result, self.kind, cases), "answers": _hash(self._answers)}

    def run(self):
        from unicorn import arm_const as arm
        uc, registers = original.Original().uc, {name: getattr(arm, f"UC_ARM_REG_{name.upper()}") for name in (*self.takes, self.result)}
        for case, ours in zip(self._cases, self._answers):
            uc.reg_write(arm.UC_ARM_REG_FPSCR, original.FPSCR)
            for name, value in zip(self.takes, case):
                uc.reg_write(registers[name], value)
            uc.emu_start(self.address, self.address + 4 * self.count, count=self.count)
            theirs = uc.reg_read(registers[self.result])
            if self.kind == "conditions":
                flags = [bool(theirs >> bit & 1) for bit in (31, 30, 29, 28)]
                theirs = sum(bool(holds(*flags)) << i for i, holds in enumerate(CONDITIONS.values()))
            elif self.kind == "zero":
                theirs = theirs >> 30 & 1
            if theirs != ours:
                given = ", ".join(f"{name} = 0x{value:08X}" for name, value in zip(self.takes, case))
                return f"{self.text} with {given}: the original gives 0x{theirs:08X}, ours 0x{ours:08X}", ""
        return None, f"{len(self._answers)} cases"


def instructions(address, text, *, takes, gives, glue, sources=(), count=1):
    """text: the instructions as a disassembler shows them, for the reader and the message. count: how many there are."""
    def register(cases):
        registry.add(Instructions(cases.__name__, cases, address, text, count, dict(takes), dict(gives), list(sources), glue))
        return cases
    return register
