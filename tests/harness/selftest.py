"""The harness and the ledger on made-up tests, in a scratch copy of what they need: what makes a test due, what doesn't,
and what a test that goes wrong does to the rest. Run by the ledger as the test `harness`."""
import fcntl
import json
import os
from pathlib import Path
import shutil
import signal
import subprocess
import sys
import tempfile
import threading
import time
import unittest
from unittest import mock

ROOT = Path(__file__).resolve().parents[2]

# Three small functions of the original: strlen; the C library's clear (memory, bytes); and a Thumb one that copies 8
# bytes from its first argument to its second and returns 1.
OURS = """#include <cstdint>
#include <cstring>
uint32_t length(const char* s) { return static_cast<uint32_t>(std::strlen(s)); }
void clear(void* p, uint32_t n) { std::memset(p, 0, n); }
uint32_t copy_pair(const void* from, void* to) { std::memcpy(to, from, 8); return 1; }
"""
TESTS = '''"""Made-up tests."""
from harness.differential import Block, Case, differential
GLUE = """#include <cstdint>
uint32_t length(const char*); void clear(void*, uint32_t); uint32_t copy_pair(const void*, void*);
"""

@differential(0x002FD694, takes=["pointer"], returns="u32", sources=["src/ours.cpp"],
              glue=GLUE + 'extern "C" uint32_t ours(const char* s) { return length(s); }')
def length(rng):
    yield Case(Block(b"twelve bytes\\0"))

@differential(0x0015BCC4, takes=["pointer", "u32"], returns="void", sources=["src/ours.cpp"],
              glue=GLUE + 'extern "C" void ours(void* p, uint32_t n) { clear(p, n); }')
def clear(rng):
    for n in (0, 3, 16, 41):
        yield Case(Block(rng.randbytes(48), at=1), n)

@differential(0x001081D1, takes=["pointer", "pointer"], returns="u32", sources=["src/ours.cpp"],
              glue=GLUE + 'extern "C" uint32_t ours(const void* a, void* b) { return copy_pair(a, b); }')
def thumb_copy(rng):
    yield Case(Block(rng.randbytes(8)), Block(bytes(8)))
'''

# Objects, globals, floats and additions, on four more: one that writes 4 ones to its argument; one that stores its argument
# in a variable of the game's; one that asks the kernel for the time; and the test of whether a class derives from another.
TOY = """#pragma once
#include <cstdint>
namespace msr::toy {
struct Four {
    float a;      // +0x00
    float b[2];   // +0x04
    float d;      // +0x0C
};
struct Record {
    const Record* parent;   // +0x04
};
extern uint32_t g_kept;   // @ 0x00762C40
extern uint32_t g_beside;   // @ 0x00762C44
}
"""
OBJECTS = '''"""Made-up tests on objects."""
from harness.additions import Addition
from harness.differential import Array, Case, Global, Object, differential
GLUE = """#include "toy.h"
using namespace msr::toy;
uint32_t msr::toy::g_kept, msr::toy::g_beside;
"""

@differential(0x001B14E8, takes=["pointer"], returns="void", glue=GLUE + """
extern "C" void ours(Four* four) { *four = {1, {1, 1}, 1}; }""")
def ones(rng):
    yield Case(Object("Four"))
    four = Array("Four", [{"a": 5, "b": [6, 7]}, {}, {"d": 8}])
    yield Case((four, 1))
    yield Case((four, "a"))

@differential(0x001264A8, takes=["u32"], returns="void", glue=GLUE + """
extern "C" void ours(uint32_t value) { g_kept = value; }""")
def keeps(rng):
    yield Case(7, uses=[Global("g_kept", value=5)])
    yield Case(0, uses=[Global("g_kept", value=5)])

@differential(0x001D28A0, takes=["pointer", "pointer"], returns="bool", glue=GLUE + """
extern "C" bool ours(const Record* type, const Record* other) {
    for (; type; type = type->parent) if (type == other) return true;
    return false;
}""")
def derives(rng):
    top = Object("Record", parent=None)
    middle = Object("Record", parent=top)
    yield Case(middle, top)
    yield Case(middle, Object("Record", parent=middle))

class Clock(Addition):
    glue = "#include <cstdint>\\nstatic uint64_t clock_now; extern \\"C\\" void set_clock(uint64_t now) { clock_now = now; }"

    def attach(self, original):
        import unicorn
        from unicorn import arm_const as arm

        def answer(uc, number, _data):
            uc.reg_write(arm.UC_ARM_REG_R0, self.now & 0xFFFFFFFF)
            uc.reg_write(arm.UC_ARM_REG_R1, self.now >> 32)
            self.asked += 1
        original.uc.hook_add(unicorn.UC_HOOK_INTR, answer)

    def before_original(self, original, case):
        self.now, self.asked = case.given["now"], 0

    def after_original(self, original, case):
        return self.asked

    def before_ours(self, library, case):
        import ctypes
        library.set_clock(ctypes.c_uint64(case.given["now"]))

    def after_ours(self, library, case):
        return 1

@differential(0x001A3160, takes=[], returns="u64", additions=[Clock()], glue=GLUE + """
extern "C" uint64_t ours() { return clock_now; }""")
def ticks(rng):
    yield Case(now=0x123456789A)
'''
# The game's allocator: a function that allocates an object if there is none; one that frees one; the game's string set to
# a text (it frees the old one, and keeps a pointer to text of the program's own).
HEAP = '''"""Made-up tests on allocations."""
from harness.differential import Block, Case, Object, Pointers, ProgramText, differential
from harness.heap import Heap
GLUE = """#include <cstdint>
#include <cstring>
namespace msr::toy {
struct Big {
    static constexpr uint32_t k3dsSize = 0xBC;
    Big* first;       // +0x00
    void* second;     // +0x04
};
struct Holder {
    Big* big;         // +0x14
};
// vtable 0x006E6D44
struct Freed {
    virtual ~Freed() = default;
};
struct Text {
    char* text;       // +0x00
    int length;       // +0x04
    // +0x08 not kept, 4 bytes: the allocator
    unsigned hash;    // +0x10
};
template <class T> struct List {
    T* data;          // +0x00
    unsigned count;   // +0x04
    unsigned room;    // +0x08
    unsigned step;    // +0x0C
    // +0x10 not kept, 2 bytes: a flag, and the tag of its allocations
    // +0x14 not kept, 4 bytes, the allocator: ours uses new
};
using Bigs = List<Big*>;
}
using namespace msr::toy;
"""

@differential(0x001E3AE4, takes=["pointer"], returns="pointer", additions=[Heap()], glue=GLUE + """
extern "C" void* ours(Holder* holder) {
    if (!holder->big) {
        holder->big = new Big;
        holder->big->first = nullptr;
    }
    return holder->big;
}""")
def makes(rng):
    yield Case(Object("Holder", big=None))
    yield Case(Object("Holder", big=Object("Big")))

@differential(0x005239B8, takes=["pointer"], returns="void", additions=[Heap()], glue=GLUE + """
extern "C" void ours(Freed* it) { delete it; }""")
def frees(rng):
    yield Case(Object("Freed"))

@differential(0x0016E660, takes=["pointer", "pointer"], returns="void", additions=[Heap(keeps_text=True)], glue=GLUE + """
static unsigned crc(const char* p) {
    unsigned c = ~0u;
    for (; *p; ++p) { c ^= (unsigned char)*p; for (int i = 0; i < 8; ++i) c = c >> 1 ^ (c & 1 ? 0xEDB88320u : 0); }
    return c;
}
extern "C" void ours(Text* it, const char* text) {
    char* const copy = new char[std::strlen(text) + 1];
    std::strcpy(copy, text);
    delete[] it->text;
    it->text = copy;
    it->length = int(std::strlen(text));
    it->hash = crc(text);
}""")
def sets_text(rng):
    old = Block(b"before\\0")
    yield Case(Object("Text", text=None), Block(b"after\\0"))
    yield Case(Object("Text", text=old), Block(b"after\\0"))
    yield Case(Object("Text", text=None), ProgramText(0x006E92A4))

@differential(0x006B2DBC, takes=["pointer", "pointer"], returns="void", additions=[Heap()], glue=GLUE + """
extern "C" void ours(Bigs* it, Big* const* more) {
    if (it->count >= it->room) {
        it->room = (it->count / it->step + 1) * it->step;
        Big** const data = new Big*[it->room];
        for (unsigned i = 0; i < it->count; ++i) data[i] = it->data[i];
        delete[] it->data;
        it->data = data;
    }
    it->data[it->count++] = *more;
}""")
def appends(rng):
    a, b = Object("Big", first=None), Object("Big", first=None)
    for count, room, step in ((0, 0, 4), (2, 2, 4), (4, 4, 4), (1, 3, 0)):
        old = Pointers(([b, a, None, a] * 2)[:room]) if room else None
        yield Case(Object("List<msr::toy::Big *>", data=old, count=count, room=room, step=step), Pointers([b]))
'''
# Names: a function that sets an object's name from a text; one that takes an object apart, its name too, and frees it; the
# original's assignment itself is answered by the harness, so it isn't one to test here.
NAMES = '''"""Made-up tests on names."""
from harness.differential import Block, Case, Object, differential
from harness.heap import Heap
from harness.names import Names
GLUE = """#include "game/base/string_id.h"
namespace msr::toy {
struct Named {
    StringId name;    // +0x44
};
// vtable 0x006E7814
struct Gone {
    virtual ~Gone() = default;
    StringId name;    // +0x10
};
}
using namespace msr::toy;
"""

@differential(0x005E5D50, takes=["pointer", "pointer"], returns="void", additions=[Names()], glue=GLUE + """
extern "C" void ours(Named* it, const char* text) { it->name = msr::StringId(text); }""")
def renames(rng):
    for was in ("Walk", "", "Run"):
        for text in (b"Walk\\0", b"\\0"):
            yield Case(Object("Named", name=was), Block(text))

@differential(0x005520D8, takes=["pointer"], returns="void", additions=[Names(), Heap()], glue=GLUE + """
extern "C" void ours(Gone* it) { delete it; }""")
def goes(rng):
    yield Case(Object("Gone", name="Walk"))
    yield Case(Object("Gone"))
'''
# The game's interpolate (docs/arm-arithmetic.md), where a NaN that is made has another sign on an x86-64.
FLOATS = '''"""Made-up tests on floats."""
import platform
from harness.differential import Case, differential
from harness.floats import bits
GLUE = """#include "crt/arm_float.h"
#include <bit>
"""

@differential(0x00522904, takes=["f32", "f32", "f32"], returns="f32", glue=GLUE + """
extern "C" float ours(float a, float b, float t) {
    if (std::bit_cast<int32_t>(t) >= 0x3F800000) return b;
    if (t < 0.0f) return a;
    return msr::crt::canonical((1.0f - t) * a + b * t);
}""")
def between(rng):
    yield Case(1.0, 2.0, 0.25)
    yield Case(bits(0x7F800000), bits(0xFF800000), 0.5)

@differential(0x002FD694, takes=["pointer"], returns="u32", glue='extern "C" unsigned ours(const char* s) { return __builtin_strlen(s); }')
def length(rng):
    from harness.differential import Block
    yield Case(Block(b"twelve bytes\\0"))
'''
# What the harness reads of a class, or why it won't: (what stands in namespace msr, the words expected).
CLASSES = [
    ("struct A { int x;   // +0x04\n int y; };", "types.h:4: msr::A::y has no 3DS offset beside it"),
    ("struct A { int x;   // +0x04\n int y, z; };   // +0x08", "types.h:4: y and z share a line"),
    ("struct A { int x;   // +0x04\n unsigned y : 3; };   // +0x08", "types.h:4: msr::A has a bit-field"),
    ("struct A { int x;   // +0x04\n int& y; };   // +0x08", "types.h:4: msr::A has a reference"),
    ("struct A { int x;   // +0x04\n union { int y; float z; }; };   // +0x08", "types.h:4: msr::A has a member without a name"),
    ("struct A { int x;   // +0x04\n int y; };   // +0x06", "types.h:4: msr::A::y at +0x6 isn't aligned"),
    ("struct A { int x;   // +0x04\n // not kept: +0x08\n };", "types.h:4: what ours doesn't keep is said as"),
    ("struct A { int x;   // +0x04\n // +0x06 not kept, 2 bytes: a flag\n };", "types.h:3: in msr::A, what isn't kept at +0x6 overlaps x"),
    ("struct A { int x[2];   // +0x04\n int y; };   // +0x08", "types.h:3: in msr::A, y at +0x8 overlaps x, which ends at +0xC"),
    ("struct A {\n static constexpr uint32_t k3dsSize = 8;\n int x; };   // +0x08", "types.h:3: msr::A's members end at +0xC, past its k3dsSize 0x8"),
    ("struct Plain { int p; };\nstruct A { int x;   // +0x00\n Plain y; };   // +0x04", "types.h:5: msr::A::y is of a type the harness can't lay out"),
    ("struct Plain { int p; };\nstruct A : Plain {\n int x; };   // +0x04", "types.h:4: msr::A's base msr::Plain says nothing of where"),
    ("struct A {\n void (*f)(); };   // +0x00", "types.h:4: msr::A::f is of a type"),
    ("template <class T> struct A {\n T x;   // +0x00\n T* y; };   // +0x04\nstruct C : A<int> {};", [["x", 0, 0, "i", 4, 4], ["y", 4, 8, "p", 4, 8]]),
    ("template <class T> struct A {\n T x;   // +0x00\n int y; };   // +0x04\nstruct C : A<double> {};", "types.h:3: in msr::A<double>, y at +0x4 overlaps x"),
    ("struct A { int x; };   // +0x00\nstruct B { int y; };   // +0x00\nstruct C : A, B {\n int z; };   // +0x08", "types.h:5: msr::C has 2 bases"),
    ("struct A { virtual void g(); int x; };   // +0x04\n// vtable 0x006CC7A8, +0x04 0x006CC7B8\nstruct C : A {};",
     "types.h:5: msr::C has no base with virtual functions at +0x4"),
    ("struct A { int x; };   // +0x00\nstruct B { void* y; };   // +0x00\nstruct C : public A,   // +0x00\n protected B   // +0x04\n{\n char z[2]; };   // +0x08",
     [["x", 0, 0, "i", 4, 4], ["y", 4, 8, "p", 4, 8], ["z[0]", 8, 16, "i", 1, 1], ["z[1]", 9, 17, "i", 1, 1]]),
    ("struct Outer {\n struct In {\n bool on;   // +0x00\n float at;   // +0x04\n };\n In in[2];   // +0x08\n"
     " template <class T> void any(T t) { struct Local { int unseen; } l; (void)l; (void)t; }\n private:\n enum class E : uint8_t { a, b };\n E e{};   // +0x18\n"
     " Outer* next = nullptr; /* } */   // +0x1C\n};\nstruct C : Outer {};",
     [["in[0].on", 8, 0, "b", 1, 1], ["in[0].at", 12, 4, "f", 4, 4], ["in[1].on", 16, 8, "b", 1, 1], ["in[1].at", 20, 12, "f", 4, 4],
      ["e", 24, 16, "i", 1, 1], ["next", 28, 24, "p", 4, 8]]),
    ("struct A { int x; };   // +0x00\nstruct B { int y; };   // +0x00\ntemplate <class T> struct List {\n T* data;   // +0x00\n"
     " // +0x04 not kept, 1 byte: a tag\n // +0x08 not kept, 4 bytes, the allocator: ours uses new\n};\nstruct C {\n List<A> a;   // +0x00\n List<B> b;   // +0x0C\n};",
     [["a.data", 0, 0, "p", 4, 8], ["a.what isn't kept at +0x4", 4, 0, "-", 1, 0], ["a.what isn't kept at +0x8", 8, 0, "-", 4, 0],
      ["b.data", 12, 8, "p", 4, 8], ["b.what isn't kept at +0x4", 16, 8, "-", 1, 0], ["b.what isn't kept at +0x8", 20, 8, "-", 4, 0]]),
    ("struct A { int x; };   // +0x00\n// +0x04 not kept, 4 bytes: outside", "types.h:4: this belongs to no class that says where its members are"),
    ("struct A { int x; };   // +0x00\nstruct B {\n int y;\n // +0x04 not kept, 4 bytes: in a class without places\n};",
     "types.h:6: this belongs to no class that says where its members are"),
    ("struct C { int x;   // +0x00\n char** mine;   // ours alone: the original has no room for it\n int y; };   // +0x04", [["x", 0, 0, "i", 4, 4], ["y", 4, 16, "i", 4, 4]]),
    ("struct A { int x;   // +0x00\n int mine; };   // ours alone", "types.h:4: msr::A::mine has no 3DS offset beside it"),
    ("template <class T> struct Unused {\n T x;   // +0x00\n // +0x04 not kept, 4 bytes: nothing here makes one\n};\nstruct C { int x; };   // +0x00", [["x", 0, 0, "i", 4, 4]]),
]


class Scratch(unittest.TestCase):
    TESTS = TESTS
    PYTHON = "none"   # no x86-64 half

    @classmethod
    def setUpClass(cls):
        cls.scratch = tempfile.TemporaryDirectory()
        cls.addClassCleanup(cls.scratch.cleanup)
        cls.root = Path(cls.scratch.name).resolve()
        for file in ["tools/test_ledger.py", "tools/pc_tests.py", "shared/game_flags.txt", "CMakeLists.txt", "src/crt/arm_float.h", "src/game/base/string_id.h", "src/game/base/string_id.cpp",
                     *(f"tests/harness/{f.name}" for f in (ROOT / "tests/harness").iterdir() if f.suffix in (".py", ".cpp") and f.name != "test_harness.py")]:
            (cls.root / file).parent.mkdir(parents=True, exist_ok=True)
            shutil.copy(ROOT / file, cls.root / file)
        subprocess.run(["git", "init", "-q", cls.root], check=True)

    def setUp(self):
        shutil.rmtree(self.root / "tests/toy", ignore_errors=True)
        shutil.copy(ROOT / "tests/harness/original.py", self.root / "tests/harness/original.py")
        (self.root / "ledger.jsonl").unlink(missing_ok=True)
        self.write("src/ours.cpp", OURS)
        self.write("src/toy.h", TOY)
        self.write("tests/toy/test_toy.py", self.TESTS)

    def write(self, file, text):
        (self.root / file).parent.mkdir(parents=True, exist_ok=True)
        (self.root / file).write_text(text)

    def edit(self, file, old, new):
        text = (self.root / file).read_text()
        self.assertEqual(text.count(old), 1, old)
        self.write(file, text.replace(old, new))

    def ledger(self, *args):
        env = dict(os.environ, MSR_TEST_LEDGER=str(self.root / "ledger.jsonl"), MSR_X86_64_PYTHON=self.PYTHON)
        done = subprocess.run([sys.executable, self.root / "tools/test_ledger.py", *args], env=env, capture_output=True, text=True)
        return done.returncode, done.stdout + done.stderr

    def run_all(self, *args):
        return self.ledger("run", "--all", "--reason", "self-test", *args)

    def due(self):
        """{test: why} of what status says isn't run."""
        _, said = self.ledger("status")
        return dict(line.split(None, 2)[2].split(": ", 1) for line in said.splitlines() if line.startswith("NOT RUN"))


class WhatMakesATestDue(Scratch):
    def setUp(self):
        super().setUp()
        self.assertEqual(set(self.due()), {"length", "clear", "thumb_copy"})
        code, said = self.run_all()
        self.assertEqual(code, 0, said)
        self.assertEqual(self.due(), {})

    def test_a_pass_is_not_run_again(self):
        code, said = self.run_all()
        self.assertEqual(code, 0)
        self.assertIn("0 ok, 0 failed, 3 passed before", said)
        self.assertEqual(len((self.root / "ledger.jsonl").read_text().splitlines()), 3)
        self.assertIn("1 ok, 0 failed, 0 passed before", self.ledger("run", "length", "--force", "--reason", "x")[1])

    def test_edits_that_change_no_outcome(self):
        self.edit("src/ours.cpp", "uint32_t length", "// a comment\nint nobody_calls_this() { return 3; }\nuint32_t length")
        self.edit("src/ours.cpp", "std::memset(p, 0, n);", "for (uint32_t i = 0; i < n; ++i) static_cast<char*>(p)[i] = 0;")
        self.edit("tests/toy/test_toy.py", "Made-up tests.", "Other words.")
        self.edit("tests/toy/test_toy.py", "def length(rng):", "def length(rng):   # a comment")
        self.edit("tests/harness/original.py", "One call into the original", "Some other words")
        self.edit("tests/harness/worker.py", "def main():", "def nobody_calls_this():\n    pass\n\n\ndef main():")
        self.assertEqual(self.due(), {})

    def test_a_change_in_our_answers_reaches_only_its_test(self):
        self.edit("src/ours.cpp", "std::strlen(s)", "std::strlen(s) + 1")
        self.assertEqual(self.due(), {"length": "changed since it passed: answers"})
        code, said = self.run_all()
        self.assertEqual(code, 1)
        self.assertIn("the original returned 12, ours 13", said)
        self.assertIn("1 failed, 2 passed before", said)
        self.assertEqual(self.due(), {"length": "changed since it passed: answers"})   # a failure doesn't count as run
        self.write("src/ours.cpp", OURS)
        self.assertEqual(self.due(), {})

    def test_a_change_in_the_inputs_reaches_only_its_test(self):
        self.edit("tests/toy/test_toy.py", "twelve bytes", "12 bytes")
        self.assertEqual(self.due(), {"length": "changed since it passed: inputs, answers"})

    def test_a_change_in_the_originals_side_reaches_them_all(self):
        self.edit("tests/harness/original.py", "STACK_FILL = 0xCD", "STACK_FILL = 0xCE")
        self.assertEqual(self.due(), dict.fromkeys(("length", "clear", "thumb_copy"), "changed since it passed: original"))


class WhatStillBuilds(Scratch):
    """`builds`: what a change reaches, built and not run."""

    def setUp(self):
        super().setUp()
        self.write("src/deep.h", "inline int deep() { return 1; }\n")
        self.write("src/near.h", '#include "deep.h"\n')
        self.write("src/apart.h", "")
        self.write("src/ours.cpp", '#include "apart.h"\n' + OURS)
        self.edit("tests/toy/test_toy.py", "glue=GLUE + 'extern \"C\" void ours", "glue=GLUE + '#include \"near.h\"\\nextern \"C\" void ours")
        self.git("add", "-A")
        self.git("-c", "user.name=toy", "-c", "user.email=toy", "commit", "-q", "--allow-empty", "-m", "toy")

    def git(self, *command):
        subprocess.run(["git", "-C", self.root, *command], check=True)

    def builds(self, *args):
        code, said = self.ledger("builds", "--since", "HEAD", *args)
        self.assertFalse((self.root / "ledger.jsonl").exists())
        return code, said

    def test_only_what_the_change_reaches(self):
        code, said = self.builds()
        self.assertEqual(code, 0, said)
        self.assertIn("0 of 3 tests reached", said)
        self.write("src/no_test_has_it.h", "")
        self.assertIn("0 of 3 tests reached", self.builds()[1])
        self.edit("src/deep.h", "return 1", "return 2")   # by one test's glue, through another header
        code, said = self.builds()
        self.assertEqual(code, 0, said)
        self.assertIn("1 of 3 tests reached\n1 build, 0 don't", said)
        (self.root / "src/apart.h").unlink()              # by all three, through their source
        code, said = self.builds()
        self.assertEqual(code, 1, said)
        self.assertIn("3 of 3 tests reached", said)
        self.assertIn("0 build, 3 don't", said)

    def test_what_does_not_build_is_named_with_its_first_error(self):
        self.edit("src/ours.cpp", "return 1; }", "return 1 }")
        code, said = self.builds()
        self.assertEqual(code, 1, said)
        self.assertIn("DOES NOT BUILD  length: src/ours.cpp doesn't compile: src/ours.cpp:", said)
        self.assertIn("error: expected ';'", said)
        self.assertIn("0 build, 3 don't", said)

    def test_a_function_that_nothing_defines(self):
        self.edit("src/ours.cpp", "return 1; }", "extern int nobody(); return nobody(); }")
        code, said = self.builds()
        self.assertEqual(code, 1, said)
        self.assertIn("doesn't link", said)
        self.assertIn("nobody", said)

    def test_out_of_time(self):
        self.edit("src/ours.cpp", "return 1; }", "return 1; }   // changed")
        code, said = self.builds("--limit", "0")
        self.assertEqual(code, 1, said)
        self.assertIn("not built, out of time (--limit 0): clear, length, thumb_copy", said)


class WhatATestCatches(Scratch):
    def failed(self, words, *args):
        code, said = self.run_all(*args)
        self.assertEqual(code, 1, said)
        for word in words:
            self.assertIn(word, said)

    def test_a_write_past_the_end(self):
        self.edit("src/ours.cpp", "std::memset(p, 0, n);", "std::memset(p, 0, n + 1);")
        self.failed(["failed         clear: case 0 of 4", "1 bytes of memory differ", "2 ok, 1 failed"])

    def test_a_write_that_is_missing(self):
        self.edit("src/ours.cpp", "std::memcpy(to, from, 8);", "std::memcpy(to, from, 7);")
        self.failed(["failed         thumb_copy", "1 bytes of memory differ", "2 ok, 1 failed"])

    def test_code_that_does_not_compile(self):
        self.edit("src/ours.cpp", "return 1; }", "return 1 }")
        self.failed(["src/ours.cpp doesn't compile", "error:", "0 ok, 3 failed"])

    def test_a_crash_fails_one_test(self):
        self.edit("src/ours.cpp", "std::memcpy(to, from, 8);", "*reinterpret_cast<volatile int*>(8) = 1;")
        self.failed(["it crashed (SIGSEGV)", "2 ok, 1 failed"])

    def test_an_endless_loop_is_stopped(self):
        self.edit("src/ours.cpp", "std::memset(p, 0, n);", "volatile bool on = true; while (on) {}")
        self.failed(["failed         clear: killed: over the 4 s limit", "2 ok, 1 failed"], "--secs", "4")

    def test_the_memory_cap_covers_what_a_test_starts(self):
        self.edit("tests/toy/test_toy.py", "def clear(rng):", '''def clear(rng):
    import subprocess, sys
    hog = "import os, time; open('hog', 'w').write(str(os.getpid())); x = b'x' * 700_000_000; time.sleep(60)"
    subprocess.Popen([sys.executable, "-c", hog], start_new_session=True).wait()''')
        self.failed(["failed         clear: killed: ", "over the 0.5 GB cap", "2 ok, 1 failed"], "--mem-gb", "0.5")
        time.sleep(0.2)
        with self.assertRaises(ProcessLookupError):
            os.kill(int((self.root / "hog").read_text()), 0)

    def test_the_original_reaching_memory_that_is_not_there(self):
        self.edit("tests/toy/test_toy.py", "Block(bytes(8)))", "None)")
        self.edit("src/ours.cpp", "std::memcpy(to, from, 8);", "")
        self.failed(["the original stopped at 0x001081D2", "2 ok, 1 failed"])

    def test_the_original_writing_the_games_own_data(self):
        self.edit("tests/toy/test_toy.py", '"pointer", "pointer"', '"pointer", "u32"')
        self.edit("tests/toy/test_toy.py", "Block(bytes(8)))", "0x00771000)")
        self.edit("tests/toy/test_toy.py", "ours(const void* a, void* b) { return copy_pair(a, b); }", "ours(const void*, uint32_t) { return 1; }")
        self.failed(["of the game's own data at 0x00771000", "2 ok, 1 failed"])

    def test_refusals(self):
        for args, words in ((["run"], "name the tests to run"), (["run", "--all"], "need a --reason"), (["status", "lenght"], "no test is called lenght")):
            code, said = self.ledger(*args)
            self.assertNotEqual(code, 0)
            self.assertIn(words, said)
        self.assertFalse((self.root / "ledger.jsonl").exists())
        self.write("ledger.jsonl", json.dumps({"test": "clear", "result": "ok", "key": {}, "secs": 1800}) + "\n")
        self.assertIn("a run that long needs a --reason", self.ledger("run", "clear")[1])


class Failing(Scratch):
    def failed(self, *words):
        code, said = self.run_all()
        self.assertEqual(code, 1, said)
        for word in words:
            self.assertIn(word, said)


class Allocations(Failing):
    TESTS = HEAP

    def broken(self, old, new, *words):
        """A break in ours, and the words that must come."""
        self.edit("tests/toy/test_toy.py", old, new)
        self.failed(*words, "3 ok, 1 failed")

    def test_they_pass(self):
        code, said = self.run_all()
        self.assertEqual(code, 0, said)

    def test_the_wrong_content(self):
        self.broken("big->first = nullptr;", "big->first = nullptr; holder->big->second = nullptr;", "makes: case 0 of 2", "msr::toy::Holder::big's block::second (+0x4)")

    def test_the_wrong_pointer(self):
        self.broken("data[i] = it->data[i]", "data[i] = it->data[0]", "appends: case 1 of 4", "msr::toy::List<msr::toy::Big *>::data's block[1] (+0x0)")

    def test_too_much_room(self):
        self.broken("(it->count / it->step + 1) * it->step", "(it->count / it->step + 2) * it->step", "appends: case 0 of 4", "allocated 16 bytes", "ours 32")

    def test_the_wrong_size(self):
        self.broken("k3dsSize = 0xBC", "k3dsSize = 0xB8", "makes: ", "188 bytes on the 3DS, no whole number of msr::toy::Big, which has 184")

    def test_a_text_too_short(self):
        self.broken("new char[std::strlen(text) + 1]", "new char[std::strlen(text) + 2]", "sets_text: case 0 of 3", "the original allocated 6 bytes for msr::toy::Text::text's block at 0, ours 7")

    def test_another_text(self):
        self.broken("std::strcpy(copy, text);", "std::strcpy(copy, text); if (text[0] != 'a') copy[0] ^= 1;", "sets_text: case 2 of 3", "Text::text's block at 0: the original left")

    def test_nothing_freed(self):
        self.broken("{ delete it; }", "{ (void)it; }", "frees: case 0 of 1")

    def test_a_block_left_behind(self):
        self.broken("strcpy(copy, text);", "strcpy(copy, text); (void)::operator new(4);", "sets_text: case 0 of 3", "'blocks that nothing leads to': 1")

    def test_freed_twice(self):
        self.broken("delete[] it->text;", "delete[] it->text; delete[] it->text;", "sets_text: case 1 of 3: ours freed a block twice")

    def test_written_after_it_was_freed(self):
        self.broken("delete[] it->text;", "delete[] it->text; if (it->text) it->text[1] = 0;", "sets_text: case 1 of 3: ours wrote to block 0 after freeing it")

    def test_written_beside_a_block(self):
        self.broken("strcpy(copy, text);", "strcpy(copy, text); copy[std::strlen(text) + 1] = 0;", "sets_text: case 0 of 3: ours wrote beside a block of 6 bytes")


class NamesOfThings(Failing):
    TESTS = NAMES

    def broken(self, old, new, *words):
        self.edit("tests/toy/test_toy.py", old, new)
        self.failed(*words, "1 ok, 1 failed")

    def test_they_pass(self):
        code, said = self.run_all()
        self.assertEqual(code, 0, said)

    def test_another_name(self):
        self.broken("msr::StringId(text)", 'msr::StringId(*text ? "Run" : "")', "renames: case 0 of 6", "the first in msr::toy::Named::name (+0x44)")

    def test_a_use_too_many(self):
        self.broken("{ it->name =", "{ new (new char[8]) msr::StringId(text); it->name =", "renames: case 0 of 6", "Names: the original's {}, ours {'Walk': 1}")

    def test_a_name_left_behind(self):
        self.broken("{ delete it; }", "{ new (&it->name) msr::StringId; delete it; }", "goes: case 0 of 2", "Names: the original's {'Walk': -1}, ours {}")

    def test_the_addition_is_asked_for(self):
        self.broken("additions=[Names()]", 'sources=["src/game/base/string_id.cpp"]', "renames: ", "the case has names, which take additions=[Names()]")

    def test_the_entries_are_as_the_original_makes_them(self):
        """What names.py puts in the original's memory for a name, against what the original's own pool holds for it."""
        self.write("tests/toy/pool.py", '''import os, struct, sys
from pathlib import Path
sys.path[:0] = [str(Path(__file__).resolve().parents[1]), sys.argv[1]]
from harness.names import Names, NO_NAME
from harness.original import Original
import test_string_ids
real = test_string_ids.Original(Path(os.environ["MSR_CODE_BIN"]).read_bytes())
mine, names = Original(), Names()
names.attach(mine)
def entry(uc, at):
    text, length, a, b, hashed, uses = struct.unpack("<6I", uc.mem_read(at, 24))
    return bytes(uc.mem_read(text, length + 1)) if text else None, length, b, hashed, uses   # a: the allocator
assert entry(mine.uc, NO_NAME) == entry(real.uc, real.peek(real.POOL) + 4), "the empty id"
for text in (b"Walk", b"a", b"actors/items/one.bin"):
    real.step("m", 0, 0, text)
    real.step("m", 1, 0, text)
    names._make(text)
    a, b = entry(real.uc, real.peek(real.handles)), entry(mine.uc, names._make(text))
    assert a == b, (a, b)
''')
        done = subprocess.run([sys.executable, self.root / "tests/toy/pool.py", ROOT / "tests/base"], capture_output=True, text=True)
        self.assertEqual(done.returncode, 0, done.stderr)


class GivenByName(Scratch):
    """What a case names for its additions counts by its content."""
    TESTS = TESTS.replace("import Block, Case, differential", "import Block, Case, Object, differential") + """
class Any:
    pass
"""

    def given(self, what):
        self.edit("tests/toy/test_toy.py", 'yield Case(Block(b"twelve bytes\\0"))', "kept = [bytes(n) for n in range(7)]\n    text = Block(b'twelve bytes\\0')\n    yield Case(text, " + what + ")")
        return self.ledger("run", "length")

    def test_the_same_in_another_process(self):
        code, said = self.given("a=text, b=[(text, 3), Block(b'other', at=1)], c=Object('Any', x=Block(b'x')), d={'p': Block(b'in')}, e={'one', 'two', 'three'}, f=1.5")
        self.assertEqual(code, 0, said)
        self.assertNotIn("length", self.due())
        self.edit("tests/toy/test_toy.py", "b'in'", "b'on'")
        self.assertEqual(self.due()["length"], "changed since it passed: inputs")

    def test_what_has_no_content_is_refused(self):
        code, said = self.given("a=Any()")
        self.assertEqual(code, 1, said)
        self.assertIn("failed         length: case 0 of 1: it is given a Any, which has no content the ledger can compare", said)


class BothProcessors(Scratch):
    TESTS = FLOATS
    PYTHON = os.environ.get("MSR_X86_64_PYTHON", "none")   # through Rosetta, when one is named

    def setUp(self):
        super().setUp()
        if "x86-64 left out" in self.ledger("status")[1]:
            self.skipTest("nothing here runs as x86-64")

    def rows(self):
        return [(row["test"], row.get("half"), row["result"]) for row in map(json.loads, (self.root / "ledger.jsonl").read_text().splitlines())]

    def test_one_run_covers_both(self):
        code, said = self.run_all()
        self.assertEqual(code, 0, said)
        self.assertIn("2 ok, 0 failed, 0 passed before, 0 can't run\nas x86-64: 2 ok, 0 failed", said)
        self.assertEqual(self.rows(), [(t, half, "ok") for t in ("between", "length") for half in (None, "x86-64")])
        self.assertEqual(self.due(), {})

    def test_a_half_left_out_is_filled_in_later(self):
        self.PYTHON = "none"
        code, said = self.run_all()
        self.assertEqual(code, 0, said)
        self.assertIn("2 ok, 0 failed, 0 passed before, 0 can't run\nx86-64 left out: ", said)
        del self.PYTHON
        self.assertEqual(self.due(), {"between as x86-64": "it never ran", "length as x86-64": "it never ran"})
        code, said = self.run_all()
        self.assertIn("0 ok, 0 failed, 2 passed before, 0 can't run\nas x86-64: 2 ok, 0 failed", said)

    def test_a_nan_that_is_not_canonical(self):
        self.edit("tests/toy/test_toy.py", "msr::crt::canonical((1.0f - t) * a + b * t)", "(1.0f - t) * a + b * t")
        code, said = self.run_all()
        self.assertEqual(code, 1, said)
        self.assertIn("between as x86-64: case 1 of 2, arguments 0x7F800000, 0xFF800000, 0x3F000000: the original returned 0x7FC00000, ours 0xFFC00000", said)
        self.assertIn("2 ok, 0 failed, 0 passed before, 0 can't run\nas x86-64: 1 ok, 1 failed", said)
        self.assertEqual(self.due(), {"between as x86-64": "it failed"})

    def test_a_failure_as_arm64_leaves_the_other_half_unrun(self):
        self.edit("tests/toy/test_toy.py", "return b;", "return a;")
        self.edit("tests/toy/test_toy.py", "yield Case(1.0, 2.0, 0.25)", "yield Case(1.0, 2.0, 1.0)")
        code, said = self.run_all()
        self.assertEqual(code, 1, said)
        self.assertIn("1 ok, 1 failed, 0 passed before, 0 can't run\nas x86-64: 1 ok, 0 failed", said)

    def test_names_and_allocations_are_answered_there_too(self):
        self.write("tests/toy/test_toy.py", NAMES)
        code, said = self.run_all()
        self.assertEqual(code, 0, said)
        self.assertIn("as x86-64: 2 ok, 0 failed", said)

    def test_what_that_python_lacks_is_left_out(self):
        self.edit("tests/toy/test_toy.py", "    yield Case(1.0, 2.0, 0.25)", "    if platform.machine() != 'arm64':\n        import a_module_nobody_has\n    yield Case(1.0, 2.0, 0.25)")
        code, said = self.run_all()
        self.assertEqual(code, 0, said)
        self.assertIn("left out       between as x86-64: No module named 'a_module_nobody_has'", said)
        self.assertIn("as x86-64: 1 ok, 0 failed, 0 passed before, 0 can't run, 1 left out", said)
        self.assertNotIn(("between", "x86-64", "ok"), self.rows())
        self.assertIn("as x86-64: 1 tests: 1 passed on this code, 0 not run, 1 more left out", self.ledger("status")[1])

    def test_other_inputs_fail(self):
        self.edit("tests/toy/test_toy.py", "yield Case(1.0, 2.0, 0.25)", "yield Case(1.0, 2.0, 0.25 if platform.machine() == 'arm64' else 0.5)")
        self.assertIn("between as x86-64: the x86-64 Python made other inputs", self.run_all()[1])

    def test_a_crash_there_fails_that_half_alone(self):
        self.edit("tests/toy/test_toy.py", "    if (t < 0.0f) return a;", "#ifdef __x86_64__\n    *reinterpret_cast<volatile int*>(8) = 1;\n#endif")
        _, said = self.run_all()
        self.assertIn("between as x86-64: it crashed (SIGSEGV)", said)
        self.assertIn("as x86-64: 1 ok, 1 failed", said)

    def test_waiting_for_the_builder_takes_none_of_its_time(self):
        self.write("tests/toy/test_toy.py", "from harness.program import program\n\nprogram('echo', target='echo', script='tests/toy/asks.py', x86_64=True)\n")
        self.write("tests/toy/asks.py", "import os, subprocess\n\nsubprocess.run([os.environ['MSR_PROGRAM']], input=b'four', check=True)\n")
        self.write("tools/ninja", '#!/bin/sh\nprintf "#!/bin/sh\\ncat\\n" > "$2/echo"\nchmod +x "$2/echo"\n')
        (self.root / "tools/ninja").chmod(0o755)
        for folder in ("build", "build/x86_64"):
            self.write(f"{folder}/build.ninja", "")
        with open(self.root / "build/x86_64.lock", "w") as lock, mock.patch.dict(os.environ, PATH=f"{self.root / 'tools'}:{os.environ['PATH']}", MSR_BUILD=str(self.root / "build")):
            fcntl.flock(lock, fcntl.LOCK_EX)
            done = threading.Timer(8, fcntl.flock, (lock, fcntl.LOCK_UN))
            done.start()
            code, said = self.run_all("--secs", "4")
            self.assertTrue(done.finished.is_set(), "it waited: " + said)
            done.join()
        self.assertEqual(code, 0, said)
        self.assertIn("as x86-64: 1 ok, 0 failed", said)
        self.assertLess(json.loads((self.root / "ledger.jsonl").read_text().splitlines()[-1])["secs"], 4)


class WaitingForTheBuilder(Scratch):
    def test_it_takes_none_of_the_tests_time(self):
        self.write("tests/toy/test_toy.py", "from harness.program import program\n\nprogram('echo', target='echo')\n")
        self.write("tools/ninja", '#!/bin/sh\nprintf "#!/bin/sh\\necho done\\n" > "$2/echo"\nchmod +x "$2/echo"\n')
        (self.root / "tools/ninja").chmod(0o755)
        self.write("build/build.ninja", "")
        with open(self.root / "build/ninja.lock", "w") as lock, mock.patch.dict(os.environ, PATH=f"{self.root / 'tools'}:{os.environ['PATH']}", MSR_BUILD=str(self.root / "build")):
            fcntl.flock(lock, fcntl.LOCK_EX)
            done = threading.Timer(8, fcntl.flock, (lock, fcntl.LOCK_UN))
            done.start()
            code, said = self.run_all("--secs", "4")
            self.assertTrue(done.finished.is_set(), "it waited: " + said)
            done.join()
        self.assertEqual(code, 0, said)
        self.assertIn("1 ok, 0 failed", said)
        self.assertLess(json.loads((self.root / "ledger.jsonl").read_text().splitlines()[-1])["secs"], 4)


class OnAPC(Scratch):
    """tools/pc_tests.py, with this machine as the PC, whose compiler sets ON_THE_PC."""
    TESTS = FLOATS
    PROGRAM = "\nfrom harness.program import program\n\nprogram('echo', target='echo', script='tests/toy/asks.py', x86_64=True)\n"

    def setUp(self):
        super().setUp()
        shutil.rmtree(self.root / "pc", ignore_errors=True)
        self.tool("other_compiler", '#!/bin/sh\nexec c++ -DON_THE_PC "$@"\n')

    def tool(self, name, text):
        self.write(f"made_up/{name}", text)
        (self.root / "made_up" / name).chmod(0o755)

    def on_pc(self, does="run", *args, env=""):
        subprocess.run(["git", "-C", self.root, "add", "src", "shared", "tests", "tools", "CMakeLists.txt"], check=True)
        there = dict(os.environ, MSR_TEST_LEDGER=str(self.root / "ledger.jsonl"), MSR_PC=f"env CXX={self.root}/made_up/other_compiler {env}", MSR_PC_FOLDER=str(self.root / "pc"))
        done = subprocess.run([sys.executable, self.root / "tools/pc_tests.py", does, *(args or ["*"])], env=there, capture_output=True, text=True)
        return done.returncode, done.stdout + done.stderr

    def test_a_pass_there(self):
        self.assertIn("left out       between: its ARM64 half hasn't passed on this code", self.on_pc()[1])
        self.run_all()
        self.assertIn("on a PC: 0 passed on this code, 2 not run", self.on_pc("status")[1])
        code, said = self.on_pc()
        self.assertEqual(code, 0, said)
        self.assertIn("on a PC: 2 ok, 0 failed, 0 passed before, 0 left out", said)
        rows = [row for row in map(json.loads, (self.root / "ledger.jsonl").read_text().splitlines()) if row.get("half")]
        self.assertEqual([(row["test"], row["half"], row["result"]) for row in rows], [("between", "x86-64", "ok"), ("length", "x86-64", "ok")])
        self.assertRegex(rows[0]["machine"], r"^\w+ \w+, .*\d")
        self.assertFalse((self.root / "pc/batch").exists())
        self.assertIn("on a PC: 2 passed on this code, 0 not run", self.on_pc("status")[1])
        self.edit("tests/toy/test_toy.py", "if (t < 0.0f) return a;", "if (t < 0.0f) return a + 0.0f;")   # the same answers here, from other code
        self.run_all()
        self.assertIn("NOT RUN        between: changed since it passed: code", self.on_pc("status")[1])

    def test_one_batch_at_a_time(self):
        self.run_all()
        half, folder = ROOT / "tests/harness/pc_half.py", str(self.root / "pc")
        first = subprocess.Popen([sys.executable, half, "batch", folder, "2", "60"], stdin=subprocess.PIPE, stdout=subprocess.PIPE)
        self.addCleanup(first.communicate)
        self.addCleanup(first.kill)
        self.assertIn(b"ready", first.stdout.readline())
        code, said = self.on_pc()
        self.assertEqual(code, 1, said)
        self.assertIn("another batch is running in that folder on the PC", said)
        self.assertEqual([row for row in map(json.loads, (self.root / "ledger.jsonl").read_text().splitlines()) if row.get("half")], [])
        first.kill()                                 # and its lock is gone
        first.wait()
        self.assertIn("on a PC: 2 ok, 0 failed", self.on_pc()[1])

    def test_a_wrong_answer_there(self):
        self.edit("tests/toy/test_toy.py", "    if (t < 0.0f)", "#ifdef ON_THE_PC\n    if (a > 1e30f) return -a;\n#endif\n    if (t < 0.0f)")
        self.run_all()
        code, said = self.on_pc()
        self.assertEqual(code, 1, said)
        self.assertIn("failed         between on a PC: case 1 of 2, arguments 0x7F800000, 0xFF800000, 0x3F000000: the original returned 0x7FC00000, ours 0xFF800000", said)
        self.assertIn("on a PC: 1 ok, 1 failed", said)
        self.assertIn("NOT RUN        between: it failed", self.on_pc("status")[1])

    def test_what_an_addition_says_of_itself_is_no_answer(self):
        self.edit("tests/toy/test_toy.py", "import platform\n", """import os
from harness.additions import Addition
class Told(Addition):
    def key(self, case):
        return os.environ.get("CXX", "c++")
""")
        self.edit("tests/toy/test_toy.py", 'returns="f32", glue=', 'returns="f32", additions=[Told()], glue=')
        self.run_all()
        self.assertIn("ok             between on a PC: the same answers", self.on_pc()[1])

    def test_a_crash_there_fails_its_test_alone(self):
        self.edit("tests/toy/test_toy.py", "    if (t < 0.0f)", "#ifdef ON_THE_PC\n    *reinterpret_cast<volatile int*>(8) = 1;\n#endif\n    if (t < 0.0f)")
        self.run_all()
        said = self.on_pc()[1]
        self.assertIn("failed         between on a PC: it crashed (SIGSEGV)", said)
        self.assertIn("on a PC: 1 ok, 1 failed", said)

    def test_a_program(self):
        self.write("tests/toy/test_toy.py", self.PROGRAM)
        self.write("tests/toy/asks.py", "import os, subprocess\n\nsubprocess.run([os.environ['MSR_PROGRAM'], 'two words'], input=b'four', check=True)\n")
        self.tool("cmake", '#!/bin/sh\nmkdir -p "$4"\ntouch "$4/build.ninja"\n')
        self.tool("ninja", '#!/bin/sh\nprintf "#!/bin/sh\\necho \\"\\$1\\"\\ncat\\n$MORE\\n" > "$2/echo"\nchmod +x "$2/echo"\n')
        self.write("build/build.ninja", "")
        with mock.patch.dict(os.environ, PATH=f"{self.root / 'made_up'}:{os.environ['PATH']}", MSR_BUILD=str(self.root / "build")):
            self.run_all()
            code, said = self.on_pc()
            self.assertEqual(code, 0, said)
            self.assertIn("ok             echo on a PC: the same 14 bytes", said)
            code, said = self.on_pc("run", "echo", "--force", "--reason", "x", env="MORE=echo")
            self.assertEqual(code, 1, said)
            self.assertIn("failed         echo on a PC: the output differs from byte 14 of 14", said)
            code, said = self.on_pc("run", "echo", "--force", "--reason", "x", env="MORE=exit\\ 3")
            self.assertIn("failed         echo on a PC: exit code 3 there, 0 here", said)


class OneBuilderAtATime(unittest.TestCase):
    """The tests of several runs that share a program, with a made-up cmake and ninja that fail when another one is at work."""
    BUSY = 'mkdir "$MSR_BUILD/busy" || exit 1\nsleep 0.2\nrmdir "$MSR_BUILD/busy"\n'

    def test_the_build_folder(self):
        with tempfile.TemporaryDirectory() as folder:
            tools, build = Path(folder) / "tools", Path(folder) / "build"
            for made in (tools, build):
                made.mkdir()
            (build / "build.ninja").write_text("")
            (tools / "ninja").write_text("#!/bin/sh\n" + self.BUSY + 'echo built >> "$MSR_BUILD/built"\n')
            (tools / "ninja").chmod(0o755)
            asks = "import sys; sys.path.insert(0, 'tests'); from harness.program import Program; Program('toy', 'toy', None, [], [], [], None).build()"
            env = dict(os.environ, MSR_BUILD=str(build), PATH=f"{tools}:{os.environ['PATH']}")
            started = [subprocess.Popen([sys.executable, "-c", asks], cwd=ROOT, env=env, stderr=subprocess.PIPE, text=True) for _ in range(5)]
            for each in started:
                said = each.communicate(timeout=60)[1]
                self.assertEqual(each.returncode, 0, said)
            self.assertEqual((build / "built").read_text(), "built\n" * 5)

    def test_the_x86_64_folder(self):
        with tempfile.TemporaryDirectory() as folder:
            tools, build = Path(folder) / "tools", Path(folder) / "build"
            tools.mkdir()
            for tool, does in (("cmake", 'mkdir -p "$MSR_BUILD/x86_64"\necho made >> "$MSR_BUILD/x86_64/build.ninja"\n'), ("ninja", 'echo built >> "$MSR_BUILD/built"\n')):
                (tools / tool).write_text("#!/bin/sh\n" + self.BUSY + does)
                (tools / tool).chmod(0o755)
            asks = "import sys, types; sys.path.insert(0, 'tests'); from harness import x86_64; x86_64._programs(types.SimpleNamespace(target='toy'))"
            env = dict(os.environ, MSR_BUILD=str(build), PATH=f"{tools}:{os.environ['PATH']}")
            build.mkdir()
            started = [subprocess.Popen([sys.executable, "-c", asks], cwd=ROOT, env=env, stderr=subprocess.PIPE, text=True) for _ in range(5)]
            for each in started:
                said = each.communicate(timeout=60)[1]
                self.assertEqual(each.returncode, 0, said)
            self.assertEqual((build / "built").read_text(), "built\n" * 5)
            self.assertEqual((build / "x86_64/build.ninja").read_text(), "made\n")


class ObjectsAndGlobals(Failing):
    TESTS = OBJECTS

    def test_they_pass_and_what_makes_them_due(self):
        code, said = self.run_all()
        self.assertEqual(code, 0, said)
        self.edit("src/toy.h", "    float d;      // +0x0C", "    float d;      // +0x0C\n    int unused;   // +0x10")   # the inputs of the test on it
        self.assertEqual(set(self.due()), {"ones"})
        self.write("src/toy.h", TOY)
        self.edit("tests/toy/test_toy.py", "self.asked += 1", "self.asked = 1")   # an addition reaches only its own test
        self.assertEqual(self.due(), {"ticks": "changed since it passed: original"})

    def test_what_differs_is_named(self):
        self.edit("tests/toy/test_toy.py", "{1, {1, 1}, 1}", "{1, {1, 2}, 1}")
        self.failed("ones: case 0 of 3", "the first in msr::toy::Four::b[1] (+0x8)", "3 ok, 1 failed")

    def test_a_member_ours_does_not_have(self):
        self.edit("src/toy.h", "    float d;      // +0x0C\n", "    static constexpr uint32_t k3dsSize = 0x10;\n")
        self.edit("tests/toy/test_toy.py", "{1, {1, 1}, 1}", "{1, {1, 1}}")
        self.edit("tests/toy/test_toy.py", ', {"d": 8}', "")
        self.failed("msr::toy::Four at +0xC, where ours has no member", "3 ok, 1 failed")

    def test_a_global_that_differs(self):
        self.edit("tests/toy/test_toy.py", "g_kept = value;", "g_kept = value + 1;")
        self.failed("keeps: case 0 of 2", "the first in msr::toy::g_kept (+0x0): the original left 0x07, ours 0x08")

    def test_a_global_that_is_not_listed(self):
        self.edit("tests/toy/test_toy.py", "g_kept = value;", "g_kept = value; g_beside = 1;")
        self.failed("keeps: case 0 of 2: ours wrote msr::toy::g_beside, which the case doesn't list")

    def test_the_original_writes_a_global_that_is_not_listed(self):
        self.edit("tests/toy/test_toy.py", '7, uses=[Global("g_kept", value=5)]', "7")
        self.edit("tests/toy/test_toy.py", "g_kept = value;", "if (value == 0) g_kept = value;")
        self.failed("the original wrote 4 bytes of the game's own data at 0x00762C40")

    def test_an_offset_that_is_wrong(self):
        self.edit("src/toy.h", "// +0x04\n};", "// +0x08\n};")
        self.failed("derives: ", "3 ok, 1 failed")

    def test_what_an_addition_saw_is_compared(self):
        self.edit("tests/toy/test_toy.py", "        return 1\n", "        return 2\n")
        self.failed("ticks: case 0 of 1", "Clock: the original's 1, ours 2")

    def test_a_second_vtable(self):
        self.write("tests/toy/second.py", '''import ctypes, sys
from pathlib import Path
sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
from harness import native
from harness.layout import Layouts
from harness.memory import Case, Memory, Object
glue = """#include <new>
namespace msr {
// vtable 0x006CC000
struct A { virtual int a() { return 1; } int x; };   // +0x04
// vtable 0x006CC010
struct B { virtual int b() { return 2; } int y; };   // +0x04
// vtable 0x006CC020, +0x08 0x006CC030
struct C : A,   // +0x00
           B {  // +0x08
    int b() override { return 3; }
};
// vtable 0x006CC040, +0x08 0x006CC050
struct D : C { int b() override { return 4; } };
struct E { D d; };   // +0x04
}
using namespace msr;
int run(B* b) { return b->b(); }
extern "C" int ours(E* e) { const int was = run(&e->d); new (&e->d) C; return was; }
"""
layouts = Layouts("second", glue)
path = native.library("second", [], glue, layouts.table())
layouts.load(path)
memory = Memory(Case(Object("E")), layouts)
item = memory.items[0]
said = ctypes.CDLL(str(path)).ours(ctypes.c_void_p(item.here))
after = next(iter(memory.after().values()))
words = lambda data, at: [hex(int.from_bytes(data[at + i:at + i + 4], "little")) for i in (4, 12)]
print(said, *words(item.image, 0), *words(after, item.there - 0x08000000))
from harness.layout import Plain, _vtable_at
for table in ([0, 7, 1, 1, 0, 7, -16, 7] + [1] * 8, [0, 7] + [1] * 5000):   # the next class's lies after this one's; no end
    c, table = Plain("Odd", "p"), (ctypes.c_int64 * len(table))(*table)
    c.native_vtable = ctypes.addressof(table) + 16
    try:
        print(_vtable_at(c, 16))
    except RuntimeError as why:
        print(why)
''')
        done = subprocess.run([sys.executable, self.root / "tests/toy/second.py"], capture_output=True, text=True)
        self.assertEqual(done.stdout, "4 0x6cc040 0x6cc050 0x6cc020 0x6cc030\n" + 2 * ": Odd's vtable for its part 16 bytes in isn't after its first, where this compiler should have put it\n", done.stderr)

    def test_reading_classes(self):
        self.write("tests/toy/read.py", """import json, sys
from pathlib import Path
sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
from harness import native
from harness.layout import Layouts
said = []
for text, _ in json.load(sys.stdin):
    (native.ROOT / "src/types.h").write_text("#include <cstdint>\\nnamespace msr {\\n" + text + "\\n}\\n")
    try:
        glue = '#include "types.h"\\nextern "C" void ours() {}\\n'
        layouts = Layouts("reading", glue)
        layouts.load(native.library(f"reading{len(said)}", [], glue, layouts.table()))
        said.append([leaf[:6] for leaf in layouts.find("C").leaves])
    except RuntimeError as why:
        said.append(str(why))
print(json.dumps(said))
""")
        done = subprocess.run([sys.executable, self.root / "tests/toy/read.py"], input=json.dumps(CLASSES), capture_output=True, text=True)
        self.assertEqual(done.returncode, 0, done.stderr)
        for (text, wanted), said in zip(CLASSES, json.loads(done.stdout), strict=True):
            with self.subTest(text):
                self.assertEqual(said, wanted) if isinstance(wanted, list) else self.assertIn(wanted, said)


class TheCap(unittest.TestCase):
    """capped.py by hand, and what it counts."""

    HOLDS = "import sys, time; x = b'x' * int(sys.argv[1]); print('holds', flush=True); time.sleep(float(sys.argv[2]))"

    def capped(self, *arguments):
        done = subprocess.run([sys.executable, ROOT / "tests/harness/capped.py", *arguments], capture_output=True, text=True, timeout=60)
        return done.returncode, done.stderr

    def test_over_the_cap(self):
        code, said = self.capped("--mem-gb", "0.2", "--", sys.executable, "-c", self.HOLDS, "500_000_000", "30")
        self.assertEqual(code, 125, said)
        self.assertIn("over the 0.2 GB cap", said)

    def test_over_the_time(self):
        code, said = self.capped("--secs", "1", "--", sys.executable, "-c", self.HOLDS, "1", "30")
        self.assertEqual(code, 124, said)
        code, said = self.capped("--secs", "2", "--", "sh", "-c", "sleep 30; exit 3")
        self.assertRegex(said, r"over the 2 s limit; at work were .*\bsleep \(S\S* \S+, 0\.\d\d GB\)")

    def test_the_program_s_own_end(self):
        self.assertEqual(self.capped("--", "sh", "-c", "exit 3")[0], 3)

    def test_what_ps_does_not_see(self):
        """A process that ps calls small, and the footprint large, counts as large: graphics memory is in the footprint alone."""
        sys.path.insert(0, str(ROOT / "tests"))
        from harness import capped
        asked, capped.footprint_kb = capped.footprint_kb, lambda pid: 3 << 20
        try:
            running = capped.Capped(["sleep", "30"], 2, 30)
            running.wait()
        finally:
            capped.footprint_kb = asked
        self.assertIn("killed: 3.00 GB", running.why or "")

    @unittest.skipUnless(sys.platform == "darwin", "the footprint is macOS's")
    def test_the_footprint_is_read(self):
        sys.path.insert(0, str(ROOT / "tests"))
        from harness import capped
        with subprocess.Popen([sys.executable, "-c", self.HOLDS, "300_000_000", "30"], stdout=subprocess.PIPE) as holder:
            try:
                holder.stdout.readline()
                self.assertGreater(capped.footprint_kb(holder.pid), 290_000)
                self.assertLess(capped.footprint_kb(holder.pid), 600_000)
            finally:
                holder.kill()


# Goes wrong in the way it is asked to, but only while somebody handles the signal: else it says so and ends, so that it never stays behind.
CRASHES = """#include <csignal>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <initializer_list>
#include <sys/wait.h>
#include <unistd.h>
int main(int, char** asked) {
    for (const int signal : {SIGSEGV, SIGBUS, SIGILL, SIGFPE, SIGTRAP, SIGABRT}) {
        struct sigaction now;
        if (sigaction(signal, nullptr, &now) != 0 || now.sa_handler == SIG_DFL) return std::printf("nobody handles signal %d\\n", signal), 99;
    }
    const char* how = asked[1];
    if (std::strncmp(how, "child ", 6) == 0) {
        if (const pid_t child = fork()) {
            int status = 0;
            waitpid(child, &status, 0);
            return WIFEXITED(status) ? WEXITSTATUS(status) : 98;
        }
        how += 6;
    }
    void* volatile taken = std::malloc(100);
    if (std::strcmp(how, "frees twice") == 0) std::free(taken), std::free(taken);
    if (std::strcmp(how, "traps") == 0) __builtin_debugtrap();
    if (std::strcmp(how, "reads through null") == 0) return *static_cast<int* volatile>(nullptr);
    if (std::strcmp(how, "aborts") == 0) std::abort();
    return 97;
}
"""


@unittest.skipUnless(sys.platform == "darwin", "only macOS holds a crashed program")
class ACrash(Scratch):
    """It ends a program that has no handler of its own at once, by hand and under the ledger."""

    TESTS = "from harness.program import program\n\nfor how in {!r}:\n    program(how.replace(' ', '_'), script='tests/toy/crashes.py', arguments=[how])\n"
    HOW = {"frees twice": ("SIGTRAP", "SIGABRT"), "traps": ("SIGTRAP",), "reads through null": ("SIGSEGV",), "aborts": ("SIGABRT",)}
    HOW.update({f"child {how}": names for how, names in HOW.items()})
    TESTS = TESTS.format(list(HOW))

    def setUp(self):
        super().setUp()
        self.program = self.root / "crashes"
        self.write("crashes.cpp", CRASHES)
        subprocess.run(["c++", "-std=c++20", "-w", self.root / "crashes.cpp", "-o", self.program], check=True)
        self.write("tests/toy/crashes.py", f"import subprocess, sys\nsys.exit(subprocess.run([{str(self.program)!r}, *sys.argv[1:]]).returncode)\n")

    def test_by_hand(self):
        subprocess.run([sys.executable, self.root / "tests/harness/capped.py", "--", "true"], capture_output=True)   # builds the library
        for how, names in self.HOW.items():
            started = time.time()
            done = subprocess.run([sys.executable, self.root / "tests/harness/capped.py", "--secs", "20", "--", self.program, how],
                                  capture_output=True, text=True, timeout=60, env={k: v for k, v in os.environ.items() if k != "DYLD_INSERT_LIBRARIES"})
            with self.subTest(how):
                self.assertIn(done.returncode, [getattr(signal, name) for name in names], done.stdout + done.stderr)
                self.assertTrue(any(f"it crashed ({name})" in done.stderr for name in names), done.stderr)
                self.assertLess(time.time() - started, 1.5)   # a second for the program, the rest for Python

    def test_under_the_ledger(self):
        code, said = self.run_all()
        self.assertEqual(code, 1, said)
        self.assertIn(f"0 ok, {len(self.HOW)} failed", said)
        self.assertEqual(said.count("it crashed (SIG"), len(self.HOW), said)
        self.assertNotIn("nobody handles", said)


if __name__ == "__main__":
    unittest.main()   # with the names of the classes to run
