"""Differential tests: a function of the original and ours on the same inputs, their results and memory compared.

    @differential(0x002FD694, takes=["pointer"], returns="u32", sources=["src/crt/c_string.cpp"], glue='''...''')
    def strlen_002FD694(rng):
        yield Case(Block(b"text\\0"))

docs/testing.md says how to write one. What is wrong here shows in the inputs or in our answers, so this file counts for no
test by itself."""
import hashlib
import random
import sys

from harness import floats, native, original, registry
from harness.layout import Layouts
from harness.memory import Array, Block, Case, Global, Memory, Name, Object, Pointers, ProgramText, needs_layouts   # noqa: F401 (for the tests)

TAKES = ("pointer", "u32", "f32")
# What a function returns, and the bits of it that count; f32x3 is a class of three floats, which comes back in s0 to s2.
RETURNS = {"void": 0, "bool": 0xFF, "u8": 0xFF, "u16": 0xFFFF, "u32": 0xFFFFFFFF, "pointer": None, "u64": (1 << 64) - 1,
           "f32": (1 << 32) - 1, "f32x2": (1 << 64) - 1, "f32x3": (1 << 96) - 1, "f32x4": (1 << 128) - 1}


def _hash(*parts):
    return hashlib.sha256(repr(parts).encode()).hexdigest()[:20]


def _shown(value, returns, memory):
    if returns == "pointer":
        return memory.where(value) if value else "null"
    if returns.startswith("f32"):
        return " ".join(f"0x{value >> 32 * i & 0xFFFFFFFF:08X}" for i in range(int(returns[4:] or 1)))
    return str(value)


def _content(value, memory, within=()):
    """What the fingerprint says of a value that a case or an addition names: the value itself when it is plain; a block or an
    object by its place in the case's memory, whose content is counted there, or by its own content when it has none. Its
    Python address, another in every process, never."""
    if isinstance(value, (Block, Object)):
        if value in memory._of:
            return "at", memory.pointer(value)[0]
        if any(value is v for v in within):
            return "within", next(i for i, v in enumerate(within) if v is value)
        return type(value).__name__, _content(sorted(vars(value).items()), memory, (*within, value))
    if isinstance(value, (list, tuple)):
        parts = [_content(v, memory, within) for v in value]
        return value if all(a is b for a, b in zip(parts, value)) else parts
    if isinstance(value, dict):
        parts = {_content(k, memory, within): _content(v, memory, within) for k, v in value.items()}
        return value if all(a is b and parts[a] is value[b] for a, b in zip(parts, value)) else parts
    if isinstance(value, (set, frozenset)):   # their order is another in every process
        return "set", sorted(repr(_content(v, memory, within)) for v in value)
    if " at 0x" in repr(value) and not isinstance(value, (str, bytes)):
        raise RuntimeError(f"it is given a {type(value).__name__}, which has no content the ledger can compare: give plain values, blocks or objects")
    return value


class Differential:
    def __init__(self, name, cases, address, takes, returns, sources, glue, additions):
        self.name, self.cases, self.address, self.takes = name, cases, address, takes
        self.returns, self.sources, self.glue, self.additions = returns, sources, glue, additions

    def _arguments(self, case, memory):
        """The arguments as the original and ours take them."""
        if len(case.arguments) != len(self.takes):
            raise RuntimeError(f"a case has {len(case.arguments)} arguments; the function takes {len(self.takes)}")
        pairs = []
        for value, kind in zip(case.arguments, self.takes):
            pairs.append(memory.pointer(value) if kind == "pointer" else (floats.of(value),) * 2 if kind == "f32" else (int(value) & 0xFFFFFFFF,) * 2)
        return tuple(a for a, _ in pairs), [b for _, b in pairs]

    def _call_ours(self, case, memory, arguments):
        if memory.names and not any(hasattr(a, "answers_names") for a in self.additions):
            raise RuntimeError("the case has names, which take additions=[Names()] (harness.names)")
        for addition in self.additions:
            addition.before_ours(self._ours.library, case)
        value = self._ours(*arguments)
        for addition in self.additions:
            addition.read_ours(self._ours.library, case, value if self.returns == "pointer" else None)
        after = memory.after()
        if self.returns == "pointer":
            try:
                value = memory.there(value)
            except RuntimeError:
                raise RuntimeError("ours returned a pointer to something that isn't the case's") from None
        else:
            value &= RETURNS[self.returns]
        return value, after, [a.after_ours(self._ours.library, case) for a in self.additions]

    def key(self):
        """What a pass stands for: the original's side, the inputs, and what ours answers to them. Runs our side only."""
        files = dict.fromkeys([original.__file__, *(sys.modules[type(a).__module__].__file__ for a in self.additions)])
        return {"original": _hash(original.version(), *(registry.python_text(f) for f in files)), **self.answers()}

    def build(self):
        """Our side as a library, for the test's cases. Calls nothing of it."""
        self._cases = list(self.cases(random.Random(self.name)))
        if not self._cases:
            raise RuntimeError("the test has no cases")
        glue = "\n".join([*(a.glue for a in self.additions), self.glue])
        sources = [*self.sources, *(s for a in self.additions for s in a.sources if s not in self.sources)]
        self._layouts = Layouts(self.name, glue) if needs_layouts(self._cases) else None
        return native.library(self.name, sources, glue, self._layouts.table() if self._layouts else "")

    def answers(self):
        """The inputs, and what ours answers to them."""
        path = self.build()
        if self._layouts:
            self._layouts.load(path)
        self._ours = native.Function(path, self.takes, self.returns if self.returns.startswith("f32") else "u64")
        inputs, answers, self._runs = hashlib.sha256(), hashlib.sha256(), []
        for i, case in enumerate(self._cases):
            memory = case.memory = Memory(case, self._layouts)
            theirs, mine = self._arguments(case, memory)
            try:
                answer = self._call_ours(case, memory, mine)
            except RuntimeError as why:
                raise RuntimeError(f"case {i} of {len(self._cases)}: {why}") from None
            finally:
                memory.restore()
            try:
                given = _content(sorted(case.given.items()), memory)
                more = [_content(m, memory) for m in filter(None, (a.key(case) for a in self.additions))]
                _content(answer[2], memory)
            except RuntimeError as why:
                raise RuntimeError(f"case {i} of {len(self._cases)}: {why}") from None
            inputs.update(repr((theirs, memory.start, given)).encode())
            answers.update(repr(answer).encode())
            for m in more:
                answers.update(repr(m).encode())
            self._runs.append((theirs, memory.start, answer))
        return {"inputs": _hash(self.address, self.takes, self.returns, inputs.hexdigest()), "answers": answers.hexdigest()[:20]}

    def run(self):
        """After key(): the original on the same inputs. Returns what differs, None when nothing does, and a note."""
        emulator = original.Original()
        for addition in self.additions:
            addition.attach(emulator)
        for i, (case, (arguments, start, ours)) in enumerate(zip(self._cases, self._runs)):
            for addition in self.additions:
                addition.before_original(emulator, case)
            integers = [a for a, kind in zip(arguments, self.takes) if kind != "f32"]
            words, singles, after = emulator.call(self.address, integers, [a for a, kind in zip(arguments, self.takes) if kind == "f32"], start)
            value = sum(s << 32 * n for n, s in enumerate(singles)) if self.returns.startswith("f32") else words[0] | words[1] << 32
            value &= RETURNS[self.returns] if self.returns != "pointer" else 0xFFFFFFFF
            for addition in self.additions:
                value, after = addition.read_original(emulator, case, value, after)
            theirs = value, case.memory.unkept(after), [a.after_original(emulator, case) for a in self.additions]
            if theirs != ours:
                shown = ", ".join(f"0x{a:08X}" for a in arguments)
                return f"case {i} of {len(self._cases)}, arguments {shown}: {self._difference(case, theirs, ours)}", ""
        return None, f"{len(self._cases)} cases"

    def _difference(self, case, theirs, ours):
        memory = case.memory
        if theirs[0] != ours[0]:
            return f"the original returned {_shown(theirs[0], self.returns, memory)}, ours {_shown(ours[0], self.returns, memory)}"
        for at in sorted(theirs[1].keys() & ours[1].keys()):
            a, b = len(theirs[1][at]), len(ours[1][at])
            if a != b:
                return f"the original allocated {a} bytes for {memory.where(at)}, ours {b}"
        places = [(at + i, a, b) for at in theirs[1] if at in ours[1] for i, (a, b) in enumerate(zip(theirs[1][at], ours[1][at])) if a != b]
        if places:
            at, a, b = places[0]
            return f"{len(places)} bytes of memory differ, the first in {memory.where(at)}: the original left 0x{a:02X}, ours 0x{b:02X}"
        if len(theirs[1]) != len(ours[1]):
            return f"what the original left leads to {len(theirs[1]) - 1} globals and allocated blocks, ours to {len(ours[1]) - 1}"
        what, a, b = next((type(x).__name__, a, b) for x, a, b in zip(self.additions, theirs[2], ours[2]) if a != b)
        return f"{what}: the original's {a}, ours {b}"


def differential(address, *, takes, returns, sources=(), glue, additions=()):
    """Registers the decorated function, which yields the test's cases from a random.Random of its own."""
    if returns not in RETURNS or not set(takes) <= set(TAKES):
        raise ValueError(f"takes is a list of {', '.join(TAKES)}; returns is one of {', '.join(RETURNS)}")

    def register(cases):
        registry.add(Differential(cases.__name__, cases, address, list(takes), returns, list(sources), glue, list(additions)))
        return cases
    return register
