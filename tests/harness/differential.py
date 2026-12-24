"""Differential tests: a function of the original and ours on the same inputs, their results and memory compared.

    @differential(0x002FD694, takes=["pointer"], returns="u32", sources=["src/crt/c_string.cpp"], glue='''...''')
    def strlen_002FD694(rng):
        yield Case(Block(b"text\\0"))

docs/testing.md says how to write one."""
import hashlib
import random

from harness import native, original, registry

FILL = 0xA5                # what surrounds a test's blocks: a write there differs from the other side's
ZONE = 64
RETURNS = {"void": 0, "u8": 0xFF, "u16": 0xFFFF, "u32": 0xFFFFFFFF, "pointer": None}   # and the bits that count


class Block:
    """Memory a case gives the function, `at` bytes past a 32-byte boundary. Passing the block passes its address."""

    def __init__(self, data, at=0):
        self.data, self.at = bytes(data), at


class Case:
    """One call. Each argument is an integer, a block, a (block, offset) pair for a pointer into one, or None for a null
    pointer."""

    def __init__(self, *arguments):
        self.arguments = arguments

    def laid_out(self):
        """The arguments with each pointer as an offset, and the memory both sides start from."""
        memory, places, out = bytearray([FILL] * ZONE), {}, []
        for argument in self.arguments:
            block, offset = argument if isinstance(argument, tuple) else (argument, 0)
            if not isinstance(block, Block):
                out.append(block)
                continue
            if id(block) not in places:
                start = -(-len(memory) // 32) * 32 + block.at
                memory += bytes([FILL]) * (start - len(memory)) + block.data + bytes([FILL]) * ZONE
                places[id(block)] = start
            out.append(places[id(block)] + offset)
        return out, bytes(memory)


def _said(value, returns, base, size):
    if returns != "pointer":
        return value & RETURNS[returns]
    if value == 0:
        return "null"
    return f"memory + {value - base}" if 0 <= value - base <= size else "outside the case's memory"


def _hash(*parts):
    return hashlib.sha256(repr(parts).encode()).hexdigest()[:20]


def _difference(theirs, ours):
    if theirs[0] != ours[0]:
        return f"the original returned {theirs[0]}, ours {ours[0]}"
    at = next(i for i, (a, b) in enumerate(zip(theirs[1], ours[1])) if a != b)
    count = sum(a != b for a, b in zip(theirs[1], ours[1]))
    return f"{count} bytes of memory differ, the first at {at}: the original left 0x{theirs[1][at]:02X}, ours 0x{ours[1][at]:02X}"


class Differential:
    def __init__(self, name, cases, address, takes, returns, sources, glue):
        self.name, self.cases, self.address, self.takes = name, cases, address, takes
        self.returns, self.sources, self.glue = returns, sources, glue

    def key(self):
        """What a pass stands for: the original's side, the inputs, and what ours answers to them. Runs our side only."""
        laid_out = []
        for case in self.cases(random.Random(self.name)):
            arguments, memory = case.laid_out()
            if len(arguments) != len(self.takes):
                raise RuntimeError(f"a case has {len(arguments)} arguments; the function takes {len(self.takes)}")
            laid_out.append((arguments, memory))
        if not laid_out:
            raise RuntimeError("the test has no cases")
        ours = native.Ours(native.library(self.name, self.sources, self.glue), self.takes)
        self._laid_out, self._answers = laid_out, []
        for arguments, memory in laid_out:
            value, base, after = ours.call(arguments, memory)
            self._answers.append((_said(value, self.returns, base, len(memory)), after))
        return {"original": _hash(original.version(), registry.python_text(original.__file__)),
                "inputs": _hash(self.address, self.takes, self.returns, laid_out),
                "answers": _hash(self._answers)}

    def run(self):
        """After key(): the original on the same inputs. Returns what differs, None when nothing does, and a note."""
        emulator = original.Original()
        for i, ((arguments, memory), ours) in enumerate(zip(self._laid_out, self._answers)):
            words = [original.MEMORY + a if kind == "pointer" and a is not None else (a or 0) & 0xFFFFFFFF
                     for a, kind in zip(arguments, self.takes)]
            value, after = emulator.call(self.address, words, memory)
            theirs = (_said(value, self.returns, original.MEMORY, len(memory)), after)
            if theirs != ours:
                return f"case {i} of {len(self._answers)}, arguments {arguments}: {_difference(theirs, ours)}", ""
        return None, f"{len(self._answers)} cases"


def differential(address, *, takes, returns, sources, glue):
    """Registers the decorated function, which yields the test's cases from a random.Random of its own."""
    if returns not in RETURNS or not set(takes) <= {"pointer", "u32"}:
        raise ValueError("takes is a list of 'pointer' and 'u32'; returns is one of " + ", ".join(RETURNS))

    def register(cases):
        registry.add(Differential(cases.__name__, cases, address, list(takes), returns, list(sources), glue))
        return cases
    return register
